// Member functions of Vulkan. All image operations run on the graphics queue.
struct Sampled {
    Target image;
    VkSampler sampler{};
    Buffer staging;

    uint64_t revision{}, lastUse{}, created{};
};
std::map<TextureKey, Sampled> samples;
struct MaterialSet {
    VkDescriptorSet set{};
    uint64_t lastUse{};
};
std::map<MaterialTextures, MaterialSet> materials;
uint64_t materialRevision{};
VkDescriptorSetLayout sampledLayout{};
VkDescriptorPool sampledPool{};
VkPhysicalDeviceFeatures enabled{};
VkPhysicalDeviceProperties properties{};

void initImages() {
    VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 7,
                                         VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &binding;
    VK_OK(vkCreateDescriptorSetLayout(dev, &layoutInfo, nullptr, &sampledLayout));
    VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 7168};
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets = 1024;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &size;
    VK_OK(vkCreateDescriptorPool(dev, &poolInfo, nullptr, &sampledPool));
}
void freeImage(Sampled &s) {

    vkDestroySampler(dev, s.sampler, nullptr);
    release(s.image);
    release(s.staging);
    s = {};
}
void retireImages() {
    bool refresh = materialRevision != Assets::revision();
    if (refresh && !materials.empty())
        VK_OK(vkQueueWaitIdle(queue));
    materialRevision = Assets::revision();
    for (auto it = materials.begin(); it != materials.end();) {
        if (refresh || it->second.lastUse + 8 < stats.frames) {
            VK_OK(vkFreeDescriptorSets(dev, sampledPool, 1, &it->second.set));
            it = materials.erase(it);
        } else
            ++it;
    }
    // The slot from two frames ago is fenced. Never free an image referenced by the other slot.
    for (auto it = samples.begin(); it != samples.end();) {
        auto &s = it->second;
        if (s.staging.handle && s.created + 2 <= stats.frames)
            release(s.staging);
        if (refresh || s.lastUse + 60 < stats.frames) {
            freeImage(s);
            it = samples.erase(it);
        } else
            ++it;
    }
}
void closeImages() {
    for (auto &[key, s] : samples)
        freeImage(s);
    vkDestroyDescriptorPool(dev, sampledPool, nullptr);
    vkDestroyDescriptorSetLayout(dev, sampledLayout, nullptr);
}
VkDescriptorImageInfo sample(const TextureKey &key, VkCommandBuffer cmd) {
    auto &s = samples[key];
    s.lastUse = stats.frames;
    if (s.sampler)
        return {s.sampler, s.image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    s.created = s.lastUse = stats.frames;
    s.revision = Assets::revision();
    auto &opt = key.sampling;
    static const Assets::Texture white{1, 1, {0xffffffff}};
    auto src = key.file.empty() ? &white : &Assets::texture(key.file);
    auto limit = std::min(properties.limits.maxImageDimension2D, uint32_t(std::clamp(opt.maxSize, 1, 8192)));
    Assets::Texture resized;
    while (uint32_t(std::max(src->width, src->height)) > limit) {
        resized = Mip::reduce(*src, key.srgb);
        src = &resized;
    }
    VkFormat bcFormat = key.srgb ? VK_FORMAT_BC1_RGB_SRGB_BLOCK : VK_FORMAT_BC1_RGB_UNORM_BLOCK;
    VkFormatProperties support{};
    vkGetPhysicalDeviceFormatProperties(gpu, bcFormat, &support);
    VkFormatProperties floatSupport{};
    vkGetPhysicalDeviceFormatProperties(gpu, VK_FORMAT_R16G16B16A16_SFLOAT, &floatSupport);
    bool hdrTexture = !src->radiance.empty() && (floatSupport.optimalTilingFeatures &
                                                 VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
    bool compressed =
        !hdrTexture && opt.compress && enabled.textureCompressionBC &&
        (support.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) &&
        std::all_of(src->rgba.begin(), src->rgba.end(), [](auto p) { return (p >> 24) == 255; });
    auto format = hdrTexture   ? VK_FORMAT_R16G16B16A16_SFLOAT
                  : compressed ? bcFormat
                               : (key.srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM);
    std::vector<VkBufferImageCopy> regions;
    VkDeviceSize total = 0;
    for (int w = src->width, h = src->height;; w = std::max(1, w / 2), h = std::max(1, h / 2)) {
        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, uint32_t(regions.size()), 0, 1};
        region.bufferOffset = total;
        region.imageExtent = {uint32_t(w), uint32_t(h), 1};
        regions.push_back(region);
        total += compressed ? ((w + 3) / 4) * ((h + 3) / 4) * 8 : w * h * (hdrTexture ? 8 : 4);
        if (w == 1 && h == 1)
            break;
    }
    uint32_t levels = uint32_t(regions.size());
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.extent = regions[0].imageExtent;
    ci.mipLevels = levels;
    ci.arrayLayers = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.format = format;
    ci.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    auto &t = s.image;
    VK_OK(vkCreateImage(dev, &ci, nullptr, &t.image));
    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(dev, t.image, &req);
    allocate(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, t.memory);
    VK_OK(vkBindImageMemory(dev, t.image, t.memory, 0));
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.image = t.image;
    v.viewType = VK_IMAGE_VIEW_TYPE_2D;
    v.format = format;
    v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1};
    VK_OK(vkCreateImageView(dev, &v, nullptr, &t.view));
    buffer(s.staging, total, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    for (auto &region : regions) {
        auto dest = static_cast<uint32_t *>(s.staging.mapped) + region.bufferOffset / 4;
        if (hdrTexture) {
            for (auto v : src->radiance) {
                *dest++ = glm::packHalf2x16(glm::vec2(v));
                *dest++ = glm::packHalf2x16(glm::vec2(v.z, v.w));
            }
        } else if (compressed)
            Mip::bc1(*src, dest);
        else
            std::memcpy(dest, src->rgba.data(), src->rgba.size() * 4);
        if (region.imageSubresource.mipLevel + 1 < levels) {
            resized = Mip::reduce(*src, key.srgb);
            src = &resized;
        }
    }
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.image = t.image;
    barrier.subresourceRange = v.subresourceRange;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                         nullptr, 0, nullptr, 1, &barrier);
    vkCmdCopyBufferToImage(cmd, s.staging.handle, t.image, barrier.newLayout, levels, regions.data());
    barrier.oldLayout = barrier.newLayout;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0,
                         nullptr, 0, nullptr, 1, &barrier);
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.magFilter = si.minFilter = opt.filter ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    si.mipmapMode = opt.filter == 2 ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = si.addressModeV = si.addressModeW = opt.wrap == 1 ? VK_SAMPLER_ADDRESS_MODE_REPEAT
                                                          : opt.wrap == 2
                                                              ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT
                                                              : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.maxLod = opt.filter == 0 ? 0.f : float(levels - 1);
    si.anisotropyEnable = enabled.samplerAnisotropy && opt.filter && opt.anisotropy > 1;
    si.maxAnisotropy = si.anisotropyEnable ? std::min(float(std::clamp(opt.anisotropy, 1, 16)),
                                                      properties.limits.maxSamplerAnisotropy)
                                           : 1.f;
    VK_OK(vkCreateSampler(dev, &si, nullptr, &s.sampler));
    if (!key.file.empty()) {
        ++stats.imageUploads;
        stats.compressedUploads += compressed;
        stats.textureSize = std::max(ci.extent.width, ci.extent.height);
        stats.mipLevels = levels;
        stats.anisotropy = si.maxAnisotropy;
    }
    stats.uploadedBytes += total;
    return {s.sampler, t.view, barrier.newLayout};
}
VkDescriptorSet bindMaterial(const MaterialTextures &keys, VkCommandBuffer cmd) {
    auto &s = materials[keys];
    s.lastUse = stats.frames;
    if (s.set) {
        for (auto &key : keys)
            samples.at(key).lastUse = stats.frames;
        return s.set;
    }
    VkDescriptorImageInfo infos[7];
    for (int i = 0; i < 7; ++i)
        infos[i] = sample(keys[i], cmd);
    VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    alloc.descriptorPool = sampledPool;
    alloc.descriptorSetCount = 1;
    alloc.pSetLayouts = &sampledLayout;
    VK_OK(vkAllocateDescriptorSets(dev, &alloc, &s.set));

    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = s.set;
    write.descriptorCount = 7;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = infos;
    vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
    return s.set;
}
