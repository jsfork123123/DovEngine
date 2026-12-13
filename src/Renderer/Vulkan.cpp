#include <DovEngine/RHI.hpp>
#include <volk.h>
#include "Shaders.hpp"
#include <cstring>
#include <algorithm>
#include <array>
namespace Dov {
namespace {
void require(VkResult r, const char *op) {
    if (r != VK_SUCCESS)
        throw std::runtime_error(std::string(op) + " failed (VkResult " + std::to_string(int(r)) + ")");
}
#define VK_OK(call) require((call), #call)
struct Buffer {
    VkBuffer handle{};
    VkDeviceMemory memory{};
    void *mapped{};
    VkDeviceSize capacity{};
};
struct Target {
    VkImage image{};
    VkImageView view{};
    VkDeviceMemory memory{};
};
class Vulkan final : public DovRHI {
    VkInstance instance{};
    VkPhysicalDevice gpu{};
    VkDevice dev{};
    VkQueue queue{};
    uint32_t family{};
    VkCommandPool pool{};
    VkCommandBuffer cmd{};
    VkFence fence{};
    VkRenderPass pass{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkShaderModule vs{}, fsModule{};
    VkFramebuffer fb{};
    Target color, depth;
    Buffer upload, download, atlas;
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool descriptors{};
    VkDescriptorSet textures{};
    Image image;
    std::string info;
    VkFormat zFormat = VK_FORMAT_D32_SFLOAT;
    void release(Buffer &b) {
        if (b.mapped)
            vkUnmapMemory(dev, b.memory);
        vkDestroyBuffer(dev, b.handle, nullptr);
        vkFreeMemory(dev, b.memory, nullptr);
        b = {};
    }
    void release(Target &t) {
        vkDestroyImageView(dev, t.view, nullptr);
        vkDestroyImage(dev, t.image, nullptr);
        vkFreeMemory(dev, t.memory, nullptr);
        t = {};
    }
    void clearTargets() {
        vkDestroyFramebuffer(dev, fb, nullptr);
        fb = {};
        release(color);
        release(depth);
        release(download);
    }
    void allocate(VkMemoryRequirements req, VkMemoryPropertyFlags flags, VkDeviceMemory &memory) {
        VkPhysicalDeviceMemoryProperties props{};
        vkGetPhysicalDeviceMemoryProperties(gpu, &props);
        for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
            if ((req.memoryTypeBits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags) {
                VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
                a.allocationSize = req.size;
                a.memoryTypeIndex = i;
                VK_OK(vkAllocateMemory(dev, &a, nullptr, &memory));
                return;
            }
        }
        throw std::runtime_error("No compatible Vulkan memory type");
    }
    void buffer(Buffer &b, VkDeviceSize bytes, VkBufferUsageFlags usage) {
        VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        c.size = bytes;
        c.usage = usage;
        VK_OK(vkCreateBuffer(dev, &c, nullptr, &b.handle));
        VkMemoryRequirements req{};
        vkGetBufferMemoryRequirements(dev, b.handle, &req);
        allocate(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, b.memory);
        VK_OK(vkBindBufferMemory(dev, b.handle, b.memory, 0));
        VK_OK(vkMapMemory(dev, b.memory, 0, bytes, 0, &b.mapped));
        b.capacity = bytes;
    }
    void target(Target &t, bool z, uint32_t w, uint32_t h) {
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType = VK_IMAGE_TYPE_2D;
        ci.extent = {w, h, 1};
        ci.mipLevels = ci.arrayLayers = 1;
        ci.format = z ? zFormat : VK_FORMAT_R8G8B8A8_UNORM;
        ci.samples = VK_SAMPLE_COUNT_1_BIT;
        ci.usage = z ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
                     : (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        VK_OK(vkCreateImage(dev, &ci, nullptr, &t.image));
        VkMemoryRequirements req{};
        vkGetImageMemoryRequirements(dev, t.image, &req);
        allocate(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, t.memory);
        VK_OK(vkBindImageMemory(dev, t.image, t.memory, 0));
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = t.image;
        v.viewType = VK_IMAGE_VIEW_TYPE_2D;
        v.format = ci.format;
        v.subresourceRange.aspectMask = z ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
        v.subresourceRange.levelCount = v.subresourceRange.layerCount = 1;
        VK_OK(vkCreateImageView(dev, &v, nullptr, &t.view));
    }
    void resize(uint32_t w, uint32_t h) {
        clearTargets();
        image.resize(w, h);
        target(color, false, w, h);
        target(depth, true, w, h);
        buffer(download, image.pixels.size(), VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        VkImageView views[]{color.view, depth.view};
        VkFramebufferCreateInfo c{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        c.renderPass = pass;
        c.attachmentCount = 2;
        c.pAttachments = views;
        c.width = w;
        c.height = h;
        c.layers = 1;
        VK_OK(vkCreateFramebuffer(dev, &c, nullptr, &fb));
    }
    void makePass() {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(gpu, zFormat, &props);
        if (!(props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
            zFormat = VK_FORMAT_D16_UNORM;
        VkAttachmentDescription a[2]{};
        for (auto &d : a) {
            d.samples = VK_SAMPLE_COUNT_1_BIT;
            d.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            d.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            d.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            d.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        }
        a[0].format = VK_FORMAT_R8G8B8A8_UNORM;
        a[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        a[0].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        a[1].format = zFormat;
        a[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        VkAttachmentReference c{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
            z{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{};
        sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = 1;
        sub.pColorAttachments = &c;
        sub.pDepthStencilAttachment = &z;
        VkSubpassDependency dep{0,
                                VK_SUBPASS_EXTERNAL,
                                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                VK_PIPELINE_STAGE_TRANSFER_BIT,
                                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                VK_ACCESS_TRANSFER_READ_BIT,
                                0};
        VkRenderPassCreateInfo ci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        ci.attachmentCount = 2;
        ci.pAttachments = a;
        ci.subpassCount = 1;
        ci.pSubpasses = &sub;
        ci.dependencyCount = 1;
        ci.pDependencies = &dep;
        VK_OK(vkCreateRenderPass(dev, &ci, nullptr, &pass));
    }
    void module(VkShaderModule &shader, std::span<const uint32_t> code) {
        VkShaderModuleCreateInfo m{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        m.codeSize = code.size_bytes();
        m.pCode = code.data();
        VK_OK(vkCreateShaderModule(dev, &m, nullptr, &shader));
    }
    void makeTextures() {
        VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1,
                                             VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        info.bindingCount = 1;
        info.pBindings = &binding;
        VK_OK(vkCreateDescriptorSetLayout(dev, &info, nullptr, &setLayout));
        VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &size;
        VK_OK(vkCreateDescriptorPool(dev, &poolInfo, nullptr, &descriptors));
        VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        alloc.descriptorPool = descriptors;
        alloc.descriptorSetCount = 1;
        alloc.pSetLayouts = &setLayout;
        VK_OK(vkAllocateDescriptorSets(dev, &alloc, &textures));
    }
    void updateTextures(const Frame &f) {
        size_t bytes = f.texels.size() * 4;
        if (bytes > atlas.capacity) {
            release(atlas);
            buffer(atlas, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            VkDescriptorBufferInfo buf{atlas.handle, 0, bytes};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = textures;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            write.pBufferInfo = &buf;
            vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
        }
        std::memcpy(atlas.mapped, f.texels.data(), bytes);
    }
    void makePipeline() {
        module(vs, Shader::vertSpv);
        module(fsModule, Shader::fragSpv);
        VkPipelineShaderStageCreateInfo stages[2]{};
        for (int i = 0; i < 2; ++i) {
            stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[i].pName = "main";
            stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
            stages[i].module = i ? fsModule : vs;
        }
        VkVertexInputBindingDescription binding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription attrs[]{
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
            {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, color)},
            {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
            {3, 0, VK_FORMAT_R32G32B32_UINT, offsetof(Vertex, info)},
            {4, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)},
            {5, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, surface)}};
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        vi.vertexBindingDescriptionCount = 1;
        vi.pVertexBindingDescriptions = &binding;
        vi.vertexAttributeDescriptionCount = 6;
        vi.pVertexAttributeDescriptions = attrs;
        VkPipelineInputAssemblyStateCreateInfo ia{
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        vp.viewportCount = vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rs.lineWidth = 1;
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_NONE;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        ds.depthTestEnable = ds.depthWriteEnable = VK_TRUE;
        ds.depthCompareOp = VK_COMPARE_OP_LESS;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = 15;
        VkPipelineColorBlendStateCreateInfo bs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        bs.attachmentCount = 1;
        bs.pAttachments = &blend;
        VkDynamicState dyn[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dy.dynamicStateCount = 2;
        dy.pDynamicStates = dyn;
        VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4)};
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pl.setLayoutCount = 1;
        pl.pSetLayouts = &setLayout;
        pl.pushConstantRangeCount = 1;
        pl.pPushConstantRanges = &range;
        VK_OK(vkCreatePipelineLayout(dev, &pl, nullptr, &layout));
        VkGraphicsPipelineCreateInfo pc{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pc.layout = layout;
        pc.renderPass = pass;
        pc.stageCount = 2;
        pc.pStages = stages;
        pc.pVertexInputState = &vi;
        pc.pInputAssemblyState = &ia;
        pc.pViewportState = &vp;
        pc.pRasterizationState = &rs;
        pc.pMultisampleState = &ms;
        pc.pDepthStencilState = &ds;
        pc.pColorBlendState = &bs;
        pc.pDynamicState = &dy;
        VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &pipeline));
    }

  public:
    ~Vulkan() override {
        if (dev) {
            vkDeviceWaitIdle(dev);
            clearTargets();
            release(upload);
            vkDestroyFence(dev, fence, nullptr);
            vkDestroyCommandPool(dev, pool, nullptr);
            vkDestroyPipeline(dev, pipeline, nullptr);
            vkDestroyPipelineLayout(dev, layout, nullptr);
            vkDestroyDescriptorPool(dev, descriptors, nullptr);
            vkDestroyDescriptorSetLayout(dev, setLayout, nullptr);
            release(atlas);
            vkDestroyShaderModule(dev, vs, nullptr);
            vkDestroyShaderModule(dev, fsModule, nullptr);
            vkDestroyRenderPass(dev, pass, nullptr);
            vkDestroyDevice(dev, nullptr);
        }
        if (instance)
            vkDestroyInstance(instance, nullptr);
    }
    void init(bool validation) {
        VK_OK(volkInitialize());
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "DovEngine";
        app.apiVersion = VK_API_VERSION_1_0;
        VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ci.pApplicationInfo = &app;
        const char *layer = "VK_LAYER_KHRONOS_validation";
        if (validation) {
            ci.enabledLayerCount = 1;
            ci.ppEnabledLayerNames = &layer;
        }
        VK_OK(vkCreateInstance(&ci, nullptr, &instance));
        volkLoadInstance(instance);
        uint32_t count = 0;
        VK_OK(vkEnumeratePhysicalDevices(instance, &count, nullptr));
        std::vector<VkPhysicalDevice> devices(count);
        VK_OK(vkEnumeratePhysicalDevices(instance, &count, devices.data()));
        int best = -1;
        for (auto g : devices) {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(g, &props);
            int rank = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU     ? 3
                       : props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2
                                                                                    : 1;
            uint32_t n = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(g, &n, nullptr);
            std::vector<VkQueueFamilyProperties> families(n);
            vkGetPhysicalDeviceQueueFamilyProperties(g, &n, families.data());
            for (uint32_t i = 0; i < n; ++i)
                if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && rank > best) {
                    best = rank;
                    gpu = g;
                    family = i;
                    info = std::string("Vulkan / ") + props.deviceName;
                }
        }
        if (!gpu)
            throw std::runtime_error("No Vulkan graphics queue");
        float priority = 1;
        VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        q.queueFamilyIndex = family;
        q.queueCount = 1;
        q.pQueuePriorities = &priority;
        VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        d.queueCreateInfoCount = 1;
        d.pQueueCreateInfos = &q;
        VK_OK(vkCreateDevice(gpu, &d, nullptr, &dev));
        vkGetDeviceQueue(dev, family, 0, &queue);
        VkCommandPoolCreateInfo p{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        p.queueFamilyIndex = family;
        p.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        VK_OK(vkCreateCommandPool(dev, &p, nullptr, &pool));
        VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        a.commandPool = pool;
        a.commandBufferCount = 1;
        VK_OK(vkAllocateCommandBuffers(dev, &a, &cmd));
        VkFenceCreateInfo f{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VK_OK(vkCreateFence(dev, &f, nullptr, &fence));
        makePass();
        makeTextures();
        makePipeline();
        log(info);
    }
    std::string device() const override { return info; }
    const Image &render(const Frame &f, int w, int h) override {
        if (w != image.width || h != image.height || !fb)
            resize(w, h);
        updateTextures(f);
        auto bytes = f.vertices.size() * sizeof(Vertex);
        if (bytes > upload.capacity) {
            release(upload);
            buffer(upload, std::max<size_t>(bytes * 2, 65536), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        }
        if (bytes)
            std::memcpy(upload.mapped, f.vertices.data(), bytes);
        VK_OK(vkResetCommandBuffer(cmd, 0));
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VK_OK(vkBeginCommandBuffer(cmd, &begin));
        VkClearValue cv[2]{};
        cv[0].color = {{f.clear.x, f.clear.y, f.clear.z, 1}};
        cv[1].depthStencil = {1, 0};
        VkRenderPassBeginInfo passInfo{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        passInfo.renderPass = pass;
        passInfo.framebuffer = fb;
        passInfo.renderArea.extent = {uint32_t(w), uint32_t(h)};
        passInfo.clearValueCount = 2;
        passInfo.pClearValues = cv;
        vkCmdBeginRenderPass(cmd, &passInfo, VK_SUBPASS_CONTENTS_INLINE);
        if (bytes) {
            VkViewport vp{0, 0, float(w), float(h), 0, 1};
            vkCmdSetViewport(cmd, 0, 1, &vp);
            vkCmdSetScissor(cmd, 0, 1, &passInfo.renderArea);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            VkDeviceSize offset = 0;
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &textures, 0,
                                    nullptr);
            vkCmdBindVertexBuffers(cmd, 0, 1, &upload.handle, &offset);
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &f.vp);
            vkCmdDraw(cmd, uint32_t(f.vertices.size()), 1, 0, 0);
        }
        vkCmdEndRenderPass(cmd);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {uint32_t(w), uint32_t(h), 1};
        vkCmdCopyImageToBuffer(cmd, color.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, download.handle, 1,
                               &copy);
        VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier,
                             0, nullptr, 0, nullptr);
        VK_OK(vkEndCommandBuffer(cmd));
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        si.commandBufferCount = 1;
        si.pCommandBuffers = &cmd;
        VK_OK(vkResetFences(dev, 1, &fence));
        VK_OK(vkQueueSubmit(queue, 1, &si, fence));
        VK_OK(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX));
        std::memcpy(image.pixels.data(), download.mapped, image.pixels.size());
        return image;
    }
};
} // namespace
std::unique_ptr<DovRHI> vulkan(bool validation) {
    auto v = std::make_unique<Vulkan>();
    v->init(validation);
    return v;
}
std::unique_ptr<DovRHI> renderer(std::string api) {
    if (api == "OpenGL")
        return openGL();
    try {
        return vulkan(std::getenv("DOV_VALIDATION") != nullptr);
    } catch (std::exception &e) {
        if (api == "Vulkan")
            throw;
        log(std::string("Vulkan unavailable: ") + e.what());
        return openGL();
    }
}
} // namespace Dov
