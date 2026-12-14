// Final screen pass. Keep the low-cost direct path when no processing is requested.
struct ScenePipelines {
    VkRenderPass pass{};
    VkPipeline opaque{}, blend{}, canvas{};
};
ScenePipelines variants[9]{};
int resolveAA(int requested) const {
    if (requested <= 0)
        return 0;
    for (int count : {8, 4, 2})
        if (requested >= count && variants[count].pass)
            return count;
    return 1;
}
VkFormat sceneFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
VkDescriptorSetLayout screenSet{};
VkDescriptorPool screenPool{};
VkSampler screenSampler{};
VkPipelineLayout screenLayout{};
VkPipeline screenPipeline{}, multisampleScreen{};
VkShaderModule multisampleFS{};
std::optional<Mat4> lastVP[2];
VkShaderModule screenVS{}, screenFS{};
void releaseScreen(Slot &slot) {
    auto &s = slot.screen;
    vkDestroyFramebuffer(dev, s.fb, nullptr);
    release(s.color);
    release(s.multi);
    release(s.previous);
    release(s.depth);
    s.fb = {};
    s.width = s.height = 0;
}
void closeComposition() {
    for (auto &slot : slots)
        releaseScreen(slot);
    for (auto &hdr : variants) {
        vkDestroyPipeline(dev, hdr.opaque, nullptr);
        vkDestroyPipeline(dev, hdr.blend, nullptr);
        vkDestroyPipeline(dev, hdr.canvas, nullptr);
        vkDestroyRenderPass(dev, hdr.pass, nullptr);
    }
    vkDestroyPipeline(dev, multisampleScreen, nullptr);
    vkDestroyShaderModule(dev, multisampleFS, nullptr);
    vkDestroyPipeline(dev, screenPipeline, nullptr);
    vkDestroyShaderModule(dev, screenVS, nullptr);
    vkDestroyShaderModule(dev, screenFS, nullptr);
    vkDestroyPipelineLayout(dev, screenLayout, nullptr);
    vkDestroyDescriptorPool(dev, screenPool, nullptr);
    vkDestroyDescriptorSetLayout(dev, screenSet, nullptr);
    vkDestroySampler(dev, screenSampler, nullptr);
}
void scenePass(ScenePipelines &out, VkGraphicsPipelineCreateInfo pc, VkSampleCountFlagBits samples) {
    bool multi = samples != VK_SAMPLE_COUNT_1_BIT;
    VkAttachmentDescription a[3]{};
    for (auto &d : a) {
        d.samples = VK_SAMPLE_COUNT_1_BIT;
        d.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        d.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        d.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        d.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    }
    a[0].format = sceneFormat;
    a[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    a[2] = a[0];
    a[2].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    a[0].samples = a[1].samples = samples;
    if (multi) {
        a[0].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }
    a[1].format = zFormat;
    a[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    VkAttachmentReference c{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
        z{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &c;
    sub.pDepthStencilAttachment = &z;
    VkAttachmentReference resolve{2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    if (multi)
        sub.pResolveAttachments = &resolve;
    constexpr VkPipelineStageFlags stages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                            VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    constexpr VkAccessFlags writes =
        VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    VkSubpassDependency deps[]{{VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, stages,
                                VK_ACCESS_SHADER_READ_BIT, writes, 0},
                               {0, VK_SUBPASS_EXTERNAL, stages, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, writes,
                                VK_ACCESS_SHADER_READ_BIT, 0}};
    VkRenderPassCreateInfo ci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    ci.attachmentCount = multi ? 3 : 2;
    ci.pAttachments = a;
    ci.subpassCount = 1;
    ci.pSubpasses = &sub;
    ci.dependencyCount = 2;
    ci.pDependencies = deps;
    VK_OK(vkCreateRenderPass(dev, &ci, nullptr, &out.pass));
    VkSpecializationMapEntry entry{0, 0, sizeof(VkBool32)};
    VkBool32 linear = VK_TRUE;
    VkSpecializationInfo spec{1, &entry, sizeof(linear), &linear};
    VkPipelineShaderStageCreateInfo shaders[]{pc.pStages[0], pc.pStages[1]};
    shaders[1].pSpecializationInfo = &spec;
    pc.pStages = shaders;
    pc.renderPass = out.pass;
    auto ms = *pc.pMultisampleState;
    ms.rasterizationSamples = samples;
    pc.pMultisampleState = &ms;
    auto depthState = *pc.pDepthStencilState;
    pc.pDepthStencilState = &depthState;
    depthState.depthWriteEnable = VK_TRUE;
    VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &out.opaque));
    depthState.depthWriteEnable = VK_FALSE;
    VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &out.blend));
    depthState.depthTestEnable = VK_FALSE;
    VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &out.canvas));
}
void initComposition(VkGraphicsPipelineCreateInfo pc) {
    VkFormatProperties props{};
    vkGetPhysicalDeviceFormatProperties(gpu, sceneFormat, &props);
    constexpr VkFormatFeatureFlags needed =
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
        VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
    if ((props.optimalTilingFeatures & needed) != needed)
        sceneFormat = VK_FORMAT_R8G8B8A8_UNORM;
    scenePass(variants[1], pc, VK_SAMPLE_COUNT_1_BIT);
    auto counts = [&](VkFormat fmt, VkImageUsageFlags use) {
        VkImageFormatProperties caps{};
        return vkGetPhysicalDeviceImageFormatProperties(gpu, fmt, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL,
                                                        use, 0, &caps) == VK_SUCCESS
                   ? caps.sampleCounts
                   : 0u;
    };
    auto supported =
        counts(sceneFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) &
        counts(zFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT) &
        properties.limits.framebufferColorSampleCounts & properties.limits.framebufferDepthSampleCounts;
    for (auto count : {VK_SAMPLE_COUNT_2_BIT, VK_SAMPLE_COUNT_4_BIT, VK_SAMPLE_COUNT_8_BIT})
        if (supported & count)
            scenePass(variants[count], pc, count);
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.magFilter = si.minFilter = VK_FILTER_LINEAR;
    VK_OK(vkCreateSampler(dev, &si, nullptr, &screenSampler));
    VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
                                         VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    VkDescriptorSetLayoutBinding bindings[]{
        binding,
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
    info.bindingCount = 3;
    info.pBindings = bindings;
    VK_OK(vkCreateDescriptorSetLayout(dev, &info, nullptr, &screenSet));
    VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4},
                                 {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 2}};
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets = 2;
    poolInfo.poolSizeCount = 2;
    poolInfo.pPoolSizes = sizes;
    VK_OK(vkCreateDescriptorPool(dev, &poolInfo, nullptr, &screenPool));
    VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    alloc.descriptorPool = screenPool;
    alloc.descriptorSetCount = 1;
    alloc.pSetLayouts = &screenSet;
    for (auto &slot : slots)
        VK_OK(vkAllocateDescriptorSets(dev, &alloc, &slot.screen.set));
    VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 1;
    pl.pSetLayouts = &screenSet;
    pl.pushConstantRangeCount = 1;
    pl.pPushConstantRanges = &range;
    VK_OK(vkCreatePipelineLayout(dev, &pl, nullptr, &screenLayout));
    module(screenVS, Shader::screenSpv);
    module(screenFS, Shader::composeSpv);
    VkPipelineShaderStageCreateInfo shaders[]{pc.pStages[0], pc.pStages[1]};
    shaders[0].module = screenVS;
    shaders[1].module = screenFS;
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    pc.layout = screenLayout;
    pc.pStages = shaders;
    pc.pVertexInputState = &vi;
    pc.pDepthStencilState = &ds;
    VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &screenPipeline));
    module(multisampleFS, Shader::composeMSSpv);
    shaders[1].module = multisampleFS;
    VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &multisampleScreen));
}
void screenTargets(Slot &slot, uint32_t w, uint32_t h) {
    auto &s = slot.screen;
    int count = std::max(stats.aa, 1);
    auto samples = VkSampleCountFlagBits(count);
    if (s.width == w && s.height == h && s.samples == count)
        return;
    releaseScreen(slot);
    target(s.color, false, w, h, sceneFormat, VK_IMAGE_USAGE_SAMPLED_BIT);
    s.samples = count;
    target(s.depth, true, w, h, zFormat, VK_IMAGE_USAGE_SAMPLED_BIT, samples);
    if (count > 1)
        target(s.multi, false, w, h, sceneFormat, 0, samples);
    VkImageView views[]{count > 1 ? s.multi.view : s.color.view, s.depth.view, s.color.view};
    VkFramebufferCreateInfo c{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    c.renderPass = variants[count].pass;
    c.attachmentCount = count > 1 ? 3 : 2;
    c.pAttachments = views;
    c.width = w;
    c.height = h;
    c.layers = 1;
    VK_OK(vkCreateFramebuffer(dev, &c, nullptr, &s.fb));
    VkDescriptorImageInfo image{screenSampler, s.color.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = s.set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
    VkDescriptorImageInfo depthInfo{shadowSampler, s.depth.view,
                                    VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
    write.dstBinding = 1;
    write.pImageInfo = &depthInfo;
    vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
    buffer(s.previous, sizeof(Mat4), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    VkDescriptorBufferInfo previous{s.previous.handle, 0, sizeof(Mat4)};
    write.dstBinding = 2;
    write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.pBufferInfo = &previous;
    vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
    s.width = w;
    s.height = h;
}
void composite(Slot &slot, const Frame &frame, const VkRenderPassBeginInfo &output) {
    auto cmd = slot.cmd;
    auto rect = output.renderArea;
    vkCmdBeginRenderPass(cmd, &output, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp{0, 0, float(rect.extent.width), float(rect.extent.height), 0, 1};
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &rect);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      slot.screen.samples > 1 ? multisampleScreen : screenPipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, screenLayout, 0, 1, &slot.screen.set, 0,
                            nullptr);
    auto &p = frame.post;
    glm::vec4 params[]{{p.hdr ? p.exposure : 0.f, p.hdr && p.aces ? 1.f : 0.f, stats.aa == 1 ? 1.f : 0.f,
                        frame.ortho ? 1.f : 0.f},
                       {p.grade, p.contrast},
                       {p.bloom, p.threshold, p.saturation, p.vignette},
                       {p.ssao, p.radius, p.dof, p.focus},
                       {p.blur, p.ssr, 0, 0},
                       frame.projection};
    vkCmdPushConstants(cmd, screenLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(params), &params);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    ++stats.drawCalls;
    vkCmdEndRenderPass(cmd);
}
