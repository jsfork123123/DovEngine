// Device-local D16 array, one per in-flight slot. The main fragment shader
// samples completed layers. No CPU access or cross-frame waits are required.
VkSampler shadowSampler{};
VkRenderPass shadowPass{};
VkPipeline shadowPipeline{};
VkShaderModule shadowFragment{};
void initShadows() {
    VkAttachmentDescription a{};
    a.format = VK_FORMAT_D16_UNORM;
    a.samples = VK_SAMPLE_COUNT_1_BIT;
    a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    a.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.pDepthStencilAttachment = &ref;
    VkSubpassDependency deps[2]{};
    auto depthStages = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    deps[0] = {VK_SUBPASS_EXTERNAL,
               0,
               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
               VkPipelineStageFlags(depthStages),
               VK_ACCESS_SHADER_READ_BIT,
               VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
               0};
    deps[1] = {0,
               VK_SUBPASS_EXTERNAL,
               VkPipelineStageFlags(depthStages),
               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
               VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
               VK_ACCESS_SHADER_READ_BIT,
               0};
    VkRenderPassCreateInfo passInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    passInfo.attachmentCount = passInfo.subpassCount = 1;
    passInfo.pAttachments = &a;
    passInfo.pSubpasses = &sub;
    passInfo.dependencyCount = 2;
    passInfo.pDependencies = deps;
    VK_OK(vkCreateRenderPass(dev, &passInfo, nullptr, &shadowPass));
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    si.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    VK_OK(vkCreateSampler(dev, &si, nullptr, &shadowSampler));
    module(shadowFragment, Shader::shadowSpv);
}
void freeShadow(Slot &slot) {
    auto &s = slot.shadow;
    for (auto fb : s.targets)
        vkDestroyFramebuffer(dev, fb, nullptr);
    for (auto view : s.views)
        vkDestroyImageView(dev, view, nullptr);
    release(s.depth);
    s = {};
}
void shadowTargets(Slot &slot, const Frame &frame) {
    auto &s = slot.shadow;
    uint32_t layers = uint32_t(frame.shadowViews.size());
    uint32_t side = layers ? std::min(frame.shadowSize, properties.limits.maxImageDimension2D) : 1u;
    stats.shadowLayers = layers;
    layers = std::max(layers, 1u);
    // Keep both flight slots below 1/4 of the largest local heap (max 512 MiB).
    VkPhysicalDeviceMemoryProperties mem{};
    vkGetPhysicalDeviceMemoryProperties(gpu, &mem);
    VkDeviceSize heap = 0;
    for (unsigned i = 0; i < mem.memoryHeapCount; i++)
        if (mem.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
            heap = std::max(heap, mem.memoryHeaps[i].size);
    auto budget = std::min<VkDeviceSize>(heap / 8, 256ull << 20);
    while (side > 512 && uint64_t(side) * side * layers * 2 > budget)
        side /= 2;
    stats.shadowSize = side;
    if (s.side == side && s.views.size() == layers)
        return;
    freeShadow(slot);
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = VK_FORMAT_D16_UNORM;
    ci.arrayLayers = layers;
    ci.mipLevels = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    for (;;) {
        try {
            ci.extent = {side, side, 1};
            VK_OK(vkCreateImage(dev, &ci, nullptr, &s.depth.image));
            VkMemoryRequirements req;
            vkGetImageMemoryRequirements(dev, s.depth.image, &req);
            allocate(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, s.depth.memory);
            VK_OK(vkBindImageMemory(dev, s.depth.image, s.depth.memory, 0));
            break;
        } catch (const std::runtime_error &) {
            release(s.depth);
            if (side <= 512)
                throw;
            side /= 2;
            stats.shadowSize = side;
        }
    }
    s.side = side;
    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    v.image = s.depth.image;
    v.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    v.format = ci.format;
    v.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, layers};
    VK_OK(vkCreateImageView(dev, &v, nullptr, &s.depth.view));
    VkDescriptorImageInfo image{shadowSampler, s.depth.view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = slot.textures;
    write.dstBinding = 1;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
    s.views.resize(layers);
    s.targets.resize(layers);
    v.viewType = VK_IMAGE_VIEW_TYPE_2D;
    v.subresourceRange.layerCount = 1;
    for (uint32_t i = 0; i < layers; i++) {
        v.subresourceRange.baseArrayLayer = i;
        VK_OK(vkCreateImageView(dev, &v, nullptr, &s.views[i]));
        VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fb.renderPass = shadowPass;
        fb.width = fb.height = side;
        fb.attachmentCount = fb.layers = 1;
        fb.pAttachments = &s.views[i];
        VK_OK(vkCreateFramebuffer(dev, &fb, nullptr, &s.targets[i]));
    }
}
void renderShadows(Slot &slot, const Frame &frame, uint32_t first) {
    auto cmd = slot.cmd;
    auto &s = slot.shadow;
    // Initialize a single white fallback texel for frames with no shadow lights.
    if (frame.shadowViews.empty() && s.initialized)
        return;
    s.initialized = true;
    for (auto &batch : frame.casters) {
        slot.retained.push_back(batch.mesh);
        ensureMesh(batch.mesh, cmd);
        bindMaterial(batch.textures, cmd);
    }
    VkRect2D rect{{0, 0}, {s.side, s.side}};
    VkViewport vp{0, 0, float(s.side), float(s.side), 0, 1};
    VkClearValue clear{};
    clear.depthStencil = {1, 0};
    VkRenderPassBeginInfo passInfo{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    passInfo.renderPass = shadowPass;
    passInfo.renderArea = rect;
    passInfo.clearValueCount = 1;
    passInfo.pClearValues = &clear;
    for (unsigned i = 0; i < s.targets.size(); i++) {
        passInfo.framebuffer = s.targets[i];
        vkCmdBeginRenderPass(cmd, &passInfo, VK_SUBPASS_CONTENTS_INLINE);
        if (!frame.casters.empty()) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPipeline);
            vkCmdSetViewport(cmd, 0, 1, &vp);
            vkCmdSetScissor(cmd, 0, 1, &rect);
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4),
                               &frame.shadowViews.at(i));
            VkDeviceSize offset = 0;
            vkCmdBindVertexBuffers(cmd, 1, 1, &slot.instances.handle, &offset);
            uint32_t instanceIndex = first;
            for (auto &batch : frame.casters) {
                auto &g = cache.at(batch.mesh.get());
                auto binding = materials.at(batch.textures).set;
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &binding, 0,
                                        nullptr);
                vkCmdBindVertexBuffers(cmd, 0, 1, &g.data.handle, &offset);
                vkCmdBindIndexBuffer(cmd, g.data.handle, g.offset, VK_INDEX_TYPE_UINT32);
                vkCmdDrawIndexed(cmd, uint32_t(batch.mesh->indices.size()), uint32_t(batch.instances.size()),
                                 0, 0, instanceIndex);
                instanceIndex += uint32_t(batch.instances.size());
                ++stats.drawCalls;
            }
        }
        vkCmdEndRenderPass(cmd);
    }
}
