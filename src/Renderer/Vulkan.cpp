#include <DovEngine/RHI.hpp>
#include <volk.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#ifdef _WIN32
#include <windows.h>
#include "DriverSelection.hpp"
#include <vulkan/vulkan_win32.h>
#elif defined(__linux__)
struct xcb_connection_t;
using xcb_window_t = uint32_t;
using xcb_visualid_t = uint32_t;
#include <vulkan/vulkan_xcb.h>
#endif
#include "Shaders.hpp"
#include "MipChain.hpp"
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
    bool requestVsync = true;
    uint32_t timestampBits{};
    std::map<VkDeviceMemory, VkDeviceSize> localAllocations;
    struct Slot {
        VkQueryPool queries{};
        bool timed = false;
        struct Screen {
            Target color, depth, multi;
            Buffer previous;
            int samples{};
            VkFramebuffer fb{};
            VkDescriptorSet set{};
            uint32_t width{}, height{};
        } screen;
        struct Shadow {
            Target depth;
            std::vector<VkImageView> views;
            std::vector<VkFramebuffer> targets;
            uint32_t side{};
            bool initialized{};
        } shadow;
        VkCommandBuffer cmd{};
        VkFence fence{};
        VkSemaphore acquired{};
        VkDescriptorSet textures{};
        Buffer atlas, upload, instances;
        size_t atlasSize{};
        std::vector<std::shared_ptr<const IndexedMesh>> retained;
    };
    Slot slots[2]{};
    unsigned current{};
    struct Resident {
        Buffer data;
        Buffer staging;
        VkDeviceSize offset{};
        std::weak_ptr<const IndexedMesh> source;
    };
    std::map<const IndexedMesh *, Resident> cache;
    struct Backbuffer {
        VkImageView view{};
        VkFramebuffer fb{};
        Target depth;
        VkSemaphore rendered{};
    };
    std::vector<Backbuffer> backbuffers;
    VkSurfaceKHR surface{};
    SDL_Window *window{};
    VkSwapchainKHR swapchain{};
    VkExtent2D extent{};
    VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    VkColorSpaceKHR space{};
    bool dirty = true, checkExtent = false, failed = false;
    VkSurfaceTransformFlagBitsKHR surfaceTransform{};
    RenderStats stats{};
    std::vector<Instance> packed;

    VkRenderPass pass{}, previewPass{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{}, transparent{}, canvas{};
    VkShaderModule vs{}, fsModule{};
    VkFramebuffer fb{};
    Target color, depth;
    Buffer download;
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool descriptors{};
    Image image;
    std::string info;
    VkFormat zFormat = VK_FORMAT_D32_SFLOAT;
    void freeAllocation(VkDeviceMemory memory) {
        auto it = localAllocations.find(memory);
        if (it != localAllocations.end()) {
            stats.localBytes -= it->second;
            localAllocations.erase(it);
        }
        vkFreeMemory(dev, memory, nullptr);
    }
    void release(Buffer &b) {
        if (b.mapped)
            vkUnmapMemory(dev, b.memory);
        vkDestroyBuffer(dev, b.handle, nullptr);
        freeAllocation(b.memory);
        b = {};
    }
    void release(Target &t) {
        vkDestroyImageView(dev, t.view, nullptr);
        vkDestroyImage(dev, t.image, nullptr);
        freeAllocation(t.memory);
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
                if (props.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
                    localAllocations[memory] = req.size;
                    stats.localBytes += req.size;
                }
                return;
            }
        }
        throw std::runtime_error("No compatible Vulkan memory type");
    }
    void buffer(Buffer &b, VkDeviceSize bytes, VkBufferUsageFlags usage, bool local = false) {
        VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        c.size = bytes;
        c.usage = usage;
        VK_OK(vkCreateBuffer(dev, &c, nullptr, &b.handle));
        VkMemoryRequirements req{};
        vkGetBufferMemoryRequirements(dev, b.handle, &req);
        allocate(req,
                 local ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
                       : VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                 b.memory);
        VK_OK(vkBindBufferMemory(dev, b.handle, b.memory, 0));
        if (!local)
            VK_OK(vkMapMemory(dev, b.memory, 0, bytes, 0, &b.mapped));
        b.capacity = bytes;
    }
    void target(Target &t, bool z, uint32_t w, uint32_t h, VkFormat overrideFormat = VK_FORMAT_UNDEFINED,
                VkImageUsageFlags extra = 0, VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT) {
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType = VK_IMAGE_TYPE_2D;
        ci.extent = {w, h, 1};
        ci.mipLevels = ci.arrayLayers = 1;
        ci.format = overrideFormat ? overrideFormat : (z ? zFormat : format);
        ci.samples = samples;
        ci.usage = z ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
                     : (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                        (overrideFormat ? 0u : unsigned(VK_IMAGE_USAGE_TRANSFER_SRC_BIT)));
        ci.usage |= extra;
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
        c.renderPass = previewPass ? previewPass : pass;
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
        a[0].format = format;
        a[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        a[0].finalLayout = surface ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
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
        // Chain the automatic layout transition to the acquire semaphore wait.
        if (surface) {
            constexpr VkPipelineStageFlags stages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                                    VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                                    VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dep = {VK_SUBPASS_EXTERNAL,
                   0,
                   stages,
                   stages,
                   VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                   VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                   0};
        }
        ci.dependencyCount = 1;
        ci.pDependencies = &dep;
        VK_OK(vkCreateRenderPass(dev, &ci, nullptr, &pass));
        if (surface) {
            a[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            VK_OK(vkCreateRenderPass(dev, &ci, nullptr, &previewPass));
        }
    }
    void module(VkShaderModule &shader, std::span<const uint32_t> code) {
        VkShaderModuleCreateInfo m{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        m.codeSize = code.size_bytes();
        m.pCode = code.data();
        VK_OK(vkCreateShaderModule(dev, &m, nullptr, &shader));
    }
#include "SampledImages.inl"
#include "ShadowPass.inl"
#include "Composition.inl"
    void makeTextures() {
        initImages();
        VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1,
                                             VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        VkDescriptorSetLayoutBinding bindings[]{
            binding,
            {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        info.bindingCount = 2;
        info.pBindings = bindings;
        VK_OK(vkCreateDescriptorSetLayout(dev, &info, nullptr, &setLayout));
        VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
                                     {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2}};
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.maxSets = 2;
        poolInfo.poolSizeCount = 2;
        poolInfo.pPoolSizes = sizes;
        VK_OK(vkCreateDescriptorPool(dev, &poolInfo, nullptr, &descriptors));
        VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        alloc.descriptorPool = descriptors;
        alloc.descriptorSetCount = 1;
        alloc.pSetLayouts = &setLayout;
        for (auto &slot : slots)
            VK_OK(vkAllocateDescriptorSets(dev, &alloc, &slot.textures));
    }
    void updateTextures(Slot &slot, const Frame &f) {
        auto &atlas = slot.atlas;
        size_t bytes = f.texels.size() * 4;
        if (bytes > atlas.capacity) {
            release(atlas);
            buffer(atlas, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
            VkDescriptorBufferInfo buf{atlas.handle, 0, bytes};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = slot.textures;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            write.pBufferInfo = &buf;
            vkUpdateDescriptorSets(dev, 1, &write, 0, nullptr);
        }
        // Avoid re-sending unchanged shadow atlases and debug overlays.
        if (slot.atlasSize != bytes || std::memcmp(atlas.mapped, f.texels.data(), bytes) != 0) {
            std::memcpy(atlas.mapped, f.texels.data(), bytes);
            slot.atlasSize = bytes;
            stats.uploadedBytes += bytes;
        }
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
        VkVertexInputBindingDescription bindings[] = {{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX},
                                                      {1, sizeof(Instance), VK_VERTEX_INPUT_RATE_INSTANCE}};
        VkVertexInputAttributeDescription attrs[]{
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
            {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, color)},
            {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
            {3, 0, VK_FORMAT_R32G32B32_UINT, offsetof(Vertex, info)},
            {4, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)},
            {5, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, surface)},
            {6, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0},
            {7, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 16},
            {8, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 32},
            {9, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 48},
            {10, 1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Instance, color)},
            {11, 1, VK_FORMAT_R32G32B32_UINT, offsetof(Instance, info)},
            {12, 1, VK_FORMAT_R32G32_SFLOAT, offsetof(Instance, surface)},
            {13, 1, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Instance, uvTransform)},
            {14, 1, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Instance, glow)},
            {15, 1, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Instance, options)}};
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        vi.vertexBindingDescriptionCount = 2;
        vi.pVertexBindingDescriptions = bindings;
        vi.vertexAttributeDescriptionCount = std::size(attrs);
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
        blend.blendEnable = VK_TRUE;
        blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        VkPipelineColorBlendStateCreateInfo bs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        bs.attachmentCount = 1;
        bs.pAttachments = &blend;
        VkDynamicState dyn[]{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dy.dynamicStateCount = 2;
        dy.pDynamicStates = dyn;
        VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4)};
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        VkDescriptorSetLayout layouts[]{setLayout, sampledLayout};
        pl.setLayoutCount = 2;
        pl.pSetLayouts = layouts;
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
        ds.depthWriteEnable = VK_FALSE;
        VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &transparent));
        ds.depthTestEnable = VK_FALSE;
        VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &canvas));
        ds.depthTestEnable = VK_TRUE;
        initComposition(pc);
        initShadows();
        stages[1].module = shadowFragment;
        pc.renderPass = shadowPass;
        ds.depthWriteEnable = VK_TRUE;
        bs.attachmentCount = 0;
        VK_OK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pc, nullptr, &shadowPipeline));
    }

    template <typename T> void stream(Buffer &b, const std::vector<T> &data) {
        size_t bytes = data.size() * sizeof(T);
        if (!bytes)
            return;
        if (bytes > b.capacity) {
            release(b);
            buffer(b, std::max<size_t>(bytes + bytes / 2, 4096), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        }
        std::memcpy(b.mapped, data.data(), bytes);
        stats.uploadedBytes += bytes;
    }

    // One immutable device-local allocation per mesh, with an aligned index tail.
    // The submitting slot keeps the staging allocation alive until its fence signals.
    void ensureMesh(const std::shared_ptr<const IndexedMesh> &mesh, VkCommandBuffer cmd) {
        auto [it, created] = cache.try_emplace(mesh.get());
        if (!created)
            return;
        auto &g = it->second;
        g.source = mesh;
        g.offset = mesh->vertices.size() * sizeof(Vertex);
        auto bytes = g.offset + mesh->indices.size() * sizeof(uint32_t);
        buffer(g.data, bytes,
               VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
                   VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
               true);
        buffer(g.staging, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        std::memcpy(g.staging.mapped, mesh->vertices.data(), g.offset);
        std::memcpy(static_cast<char *>(g.staging.mapped) + g.offset, mesh->indices.data(), bytes - g.offset);
        VkBufferCopy region{0, 0, bytes};
        vkCmdCopyBuffer(cmd, g.staging.handle, g.data.handle, 1, &region);
        VkMemoryBarrier ready{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        ready.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        ready.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1,
                             &ready, 0, nullptr, 0, nullptr);
        ++stats.uploads;
        stats.uploadedBytes += bytes;
    }
    void clearSwapchain() {
        for (auto &b : backbuffers) {
            vkDestroyFramebuffer(dev, b.fb, nullptr);
            release(b.depth);
            vkDestroyImageView(dev, b.view, nullptr);
            vkDestroySemaphore(dev, b.rendered, nullptr);
        }
        backbuffers.clear();
        if (swapchain)
            vkDestroySwapchainKHR(dev, swapchain, nullptr);
        swapchain = {};
    }
    bool rebuild(uint32_t w, uint32_t h) {
        VkSurfaceCapabilitiesKHR caps{};
        VK_OK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps));
        auto size = caps.currentExtent;
        if (size.width == UINT32_MAX) {
            size.width = std::clamp(w, caps.minImageExtent.width, caps.maxImageExtent.width);
            size.height = std::clamp(h, caps.minImageExtent.height, caps.maxImageExtent.height);
        }
        if (!size.width || !size.height)
            return false;
        // SUBOPTIMAL still permits presentation, and may persist indefinitely.
        // Recheck the surface without tearing down a usable swapchain every frame.
        checkExtent = false;
        if (!dirty && size.width == extent.width && size.height == extent.height &&
            caps.currentTransform == surfaceTransform)
            return true;
        dirty = true;
        VK_OK(vkDeviceWaitIdle(dev));
        VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        ci.surface = surface;
        ci.minImageCount = caps.minImageCount + 1;
        if (caps.maxImageCount)
            ci.minImageCount = std::min(ci.minImageCount, caps.maxImageCount);
        ci.imageFormat = format;
        ci.imageColorSpace = space;
        ci.imageExtent = size;
        ci.imageArrayLayers = 1;
        ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        ci.preTransform = caps.currentTransform;
        ci.compositeAlpha =
            VkCompositeAlphaFlagBitsKHR(caps.supportedCompositeAlpha & (0u - caps.supportedCompositeAlpha));
        ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        if (!requestVsync) {
            uint32_t count = 0;
            VK_OK(vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &count, nullptr));
            std::vector<VkPresentModeKHR> modes(count);
            VK_OK(vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &count, modes.data()));
            for (auto mode : {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR})
                if (std::find(modes.begin(), modes.end(), mode) != modes.end()) {
                    ci.presentMode = mode;
                    break;
                }
        }
        stats.vsync = ci.presentMode == VK_PRESENT_MODE_FIFO_KHR;
        ci.clipped = VK_TRUE;
        ci.oldSwapchain = swapchain;
        VkSwapchainKHR next{};
        auto r = vkCreateSwapchainKHR(dev, &ci, nullptr, &next);
        // The old chain is retired by vkCreateSwapchainKHR even on failure.
        clearSwapchain();
        if (r == VK_ERROR_OUT_OF_DATE_KHR)
            return false;
        VK_OK(r);
        swapchain = next;
        surfaceTransform = caps.currentTransform;
        uint32_t count = 0;
        VK_OK(vkGetSwapchainImagesKHR(dev, swapchain, &count, nullptr));
        std::vector<VkImage> images(count);
        VK_OK(vkGetSwapchainImagesKHR(dev, swapchain, &count, images.data()));
        backbuffers.resize(count);
        for (unsigned i = 0; i < count; ++i) {
            auto &b = backbuffers[i];
            VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
            v.image = images[i];
            v.format = format;
            v.viewType = VK_IMAGE_VIEW_TYPE_2D;
            v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            VK_OK(vkCreateImageView(dev, &v, nullptr, &b.view));
            target(b.depth, true, size.width, size.height);
            VkImageView views[]{b.view, b.depth.view};
            VkFramebufferCreateInfo frame{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            frame.renderPass = pass;
            frame.attachmentCount = 2;
            frame.pAttachments = views;
            frame.width = size.width;
            frame.height = size.height;
            frame.layers = 1;
            VK_OK(vkCreateFramebuffer(dev, &frame, nullptr, &b.fb));
            // A present wait can outlive the graphics fence. Reuse only on reacquisition.
            VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
            VK_OK(vkCreateSemaphore(dev, &sem, nullptr, &b.rendered));
        }
        ++stats.rebuilds;
        extent = size;
        dirty = false;
        return true;
    }

  public:
    ~Vulkan() override {
        if (dev) {
            vkDeviceWaitIdle(dev);
            clearTargets();
            clearSwapchain();
            closeComposition();
            for (auto &slot : slots) {
                vkDestroyQueryPool(dev, slot.queries, nullptr);
                freeShadow(slot);
                release(slot.upload);
                release(slot.instances);
                release(slot.atlas);
                vkDestroySemaphore(dev, slot.acquired, nullptr);
                vkDestroyFence(dev, slot.fence, nullptr);
            }
            for (auto &[key, g] : cache) {
                release(g.data);
                release(g.staging);
            }
            vkDestroyCommandPool(dev, pool, nullptr);
            vkDestroyPipeline(dev, shadowPipeline, nullptr);
            vkDestroyRenderPass(dev, shadowPass, nullptr);
            vkDestroyShaderModule(dev, shadowFragment, nullptr);
            vkDestroySampler(dev, shadowSampler, nullptr);
            vkDestroyPipeline(dev, transparent, nullptr);
            vkDestroyPipeline(dev, canvas, nullptr);
            vkDestroyPipeline(dev, pipeline, nullptr);
            vkDestroyPipelineLayout(dev, layout, nullptr);
            closeImages();
            vkDestroyDescriptorPool(dev, descriptors, nullptr);
            vkDestroyDescriptorSetLayout(dev, setLayout, nullptr);
            vkDestroyShaderModule(dev, vs, nullptr);
            vkDestroyShaderModule(dev, fsModule, nullptr);
            vkDestroyRenderPass(dev, previewPass, nullptr);
            vkDestroyRenderPass(dev, pass, nullptr);
            vkDestroyDevice(dev, nullptr);
        }
        if (surface) {
            if (window)
                SDL_Vulkan_DestroySurface(instance, surface, nullptr);
            else
                vkDestroySurfaceKHR(instance, surface, nullptr);
        }
        if (instance)
            vkDestroyInstance(instance, nullptr);
    }
    void init(bool validation, Surface target) {
        VK_OK(volkInitialize());
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "DovEngine";
        app.apiVersion = VK_API_VERSION_1_0;
        VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ci.pApplicationInfo = &app;
        const char *layer = "VK_LAYER_KHRONOS_validation";
#ifndef NDEBUG
        // Debug builds opt in when the SDK layer is installed.
        if (!validation) {
            uint32_t count = 0;
            if (vkEnumerateInstanceLayerProperties(&count, nullptr) == VK_SUCCESS && count) {
                std::vector<VkLayerProperties> layers(count);
                if (vkEnumerateInstanceLayerProperties(&count, layers.data()) == VK_SUCCESS)
                    validation = std::any_of(layers.begin(), layers.end(), [layer](const auto &item) {
                        return std::strcmp(item.layerName, layer) == 0;
                    });
            }
        }
#endif
        if (validation) {
            ci.enabledLayerCount = 1;
            ci.ppEnabledLayerNames = &layer;
        }
        window = target.window;
        const char *nativeExt[] = {VK_KHR_SURFACE_EXTENSION_NAME,
#ifdef _WIN32
                                   "VK_KHR_win32_surface"
#else
                                   "VK_KHR_xcb_surface"
#endif
        };
        if (window) {
            ci.ppEnabledExtensionNames = SDL_Vulkan_GetInstanceExtensions(&ci.enabledExtensionCount);
            if (!ci.ppEnabledExtensionNames)
                throw std::runtime_error(SDL_GetError());
        } else if (target.native) {
            ci.ppEnabledExtensionNames = nativeExt;
            ci.enabledExtensionCount = 2;
        }
        VK_OK(vkCreateInstance(&ci, nullptr, &instance));
        volkLoadInstance(instance);
        if (window) {
            if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface))
                throw std::runtime_error(SDL_GetError());
        } else if (target.native) {
#ifdef _WIN32
            auto create = reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(
                vkGetInstanceProcAddr(instance, "vkCreateWin32SurfaceKHR"));
            VkWin32SurfaceCreateInfoKHR desc{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
            desc.hinstance = GetModuleHandleW(nullptr);
            desc.hwnd = reinterpret_cast<HWND>(target.native);
#elif defined(__linux__)
            auto create = reinterpret_cast<PFN_vkCreateXcbSurfaceKHR>(
                vkGetInstanceProcAddr(instance, "vkCreateXcbSurfaceKHR"));
            VkXcbSurfaceCreateInfoKHR desc{VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR};
            desc.connection = static_cast<xcb_connection_t *>(target.connection);
            desc.window = uint32_t(target.native);
#endif
#if defined(_WIN32) || defined(__linux__)
            if (!create)
                throw std::runtime_error("No native surface support");
            VK_OK(create(instance, &desc, nullptr, &surface));
#else
            throw std::runtime_error("Unsupported window system");
#endif
        }
        uint32_t count = 0;
        VK_OK(vkEnumeratePhysicalDevices(instance, &count, nullptr));
        std::vector<VkPhysicalDevice> devices(count);
        VK_OK(vkEnumeratePhysicalDevices(instance, &count, devices.data()));
        // Validate each adapter before ranking it. A broken or incompatible
        // ICD must not prevent another available adapter from being tried.
        struct Candidate {
            VkPhysicalDevice gpu;
            VkPhysicalDeviceProperties props;
            uint32_t family, timestampBits;
            VkFormat format;
            VkColorSpaceKHR space;
            int rank;
        };
        std::vector<Candidate> candidates;
        devices.resize(count);
        for (auto g : devices) {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(g, &props);
            int rank = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3
                       : props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
            VkFormat candidateFormat = VK_FORMAT_R8G8B8A8_UNORM;
            VkColorSpaceKHR candidateSpace{};
            if (surface) {
                uint32_t num = 0;
                if (vkEnumerateDeviceExtensionProperties(g, nullptr, &num, nullptr) != VK_SUCCESS || !num)
                    continue;
                std::vector<VkExtensionProperties> exts(num);
                if (vkEnumerateDeviceExtensionProperties(g, nullptr, &num, exts.data()) != VK_SUCCESS)
                    continue;
                exts.resize(num);
                if (std::none_of(exts.begin(), exts.end(), [](auto &x) {
                        return !std::strcmp(x.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
                    }))
                    continue;
                VkSurfaceCapabilitiesKHR caps{};
                if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g, surface, &caps) != VK_SUCCESS ||
                    !(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))
                    continue;
                uint32_t n = 0;
                if (vkGetPhysicalDeviceSurfaceFormatsKHR(g, surface, &n, nullptr) != VK_SUCCESS || !n)
                    continue;
                std::vector<VkSurfaceFormatKHR> formats(n);
                if (vkGetPhysicalDeviceSurfaceFormatsKHR(g, surface, &n, formats.data()) != VK_SUCCESS)
                    continue;
                formats.resize(n);
                auto it = std::find_if(formats.begin(), formats.end(), [](auto &v) {
                    return v.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
                           (v.format == VK_FORMAT_B8G8R8A8_UNORM || v.format == VK_FORMAT_R8G8B8A8_UNORM ||
                            v.format == VK_FORMAT_UNDEFINED);
                });
                if (it == formats.end())
                    continue;
                candidateFormat = it->format == VK_FORMAT_UNDEFINED ? VK_FORMAT_B8G8R8A8_UNORM : it->format;
                candidateSpace = it->colorSpace;
                uint32_t modes = 0;
                if (vkGetPhysicalDeviceSurfacePresentModesKHR(g, surface, &modes, nullptr) != VK_SUCCESS || !modes)
                    continue;
            }
            VkFormatProperties depth{};
            vkGetPhysicalDeviceFormatProperties(g, VK_FORMAT_D32_SFLOAT, &depth);
            if (!(depth.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) {
                vkGetPhysicalDeviceFormatProperties(g, VK_FORMAT_D16_UNORM, &depth);
                if (!(depth.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
                    continue;
            }
            uint32_t n = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(g, &n, nullptr);
            std::vector<VkQueueFamilyProperties> families(n);
            vkGetPhysicalDeviceQueueFamilyProperties(g, &n, families.data());
            for (uint32_t i = 0; i < n; ++i) {
                if (!families[i].queueCount || !(families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))
                    continue;
                if (surface) {
                    VkBool32 supported{};
                    if (vkGetPhysicalDeviceSurfaceSupportKHR(g, i, surface, &supported) != VK_SUCCESS || !supported)
                        continue;
                }
                candidates.push_back({g, props, i, families[i].timestampValidBits,
                                      candidateFormat, candidateSpace, rank});
                break;
            }
        }
        std::stable_sort(candidates.begin(), candidates.end(),
                         [](const auto &a, const auto &b) { return a.rank > b.rank; });
        std::string failures;
        for (const auto &candidate : candidates) {
            float priority = 1;
            VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
            q.queueFamilyIndex = candidate.family;
            q.queueCount = 1;
            q.pQueuePriorities = &priority;
            VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
            VkPhysicalDeviceFeatures available{}, requested{};
            vkGetPhysicalDeviceFeatures(candidate.gpu, &available);
            requested.samplerAnisotropy = available.samplerAnisotropy;
            requested.textureCompressionBC = available.textureCompressionBC;
            d.pEnabledFeatures = &requested;
            d.queueCreateInfoCount = 1;
            d.pQueueCreateInfos = &q;
            const char *extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
            if (surface) {
                d.enabledExtensionCount = 1;
                d.ppEnabledExtensionNames = &extension;
            }
            VkDevice next{};
            const auto result = vkCreateDevice(candidate.gpu, &d, nullptr, &next);
            if (result != VK_SUCCESS) {
                failures += std::string(" / ") + candidate.props.deviceName + ": " + std::to_string(int(result));
                continue;
            }
            dev = next;
            gpu = candidate.gpu;
            properties = candidate.props;
            family = candidate.family;
            timestampBits = candidate.timestampBits;
            enabled = requested;
            format = candidate.format;
            space = candidate.space;
            info = std::string("Vulkan / ") + candidate.props.deviceName;
            if (surface)
                info += " / swapchain";
            break;
        }
        if (!dev)
            throw std::runtime_error("No compatible Vulkan graphics/presentation device" + failures);
        vkGetDeviceQueue(dev, family, 0, &queue);
        VkCommandPoolCreateInfo p{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        p.queueFamilyIndex = family;
        p.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        VK_OK(vkCreateCommandPool(dev, &p, nullptr, &pool));
        VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        a.commandPool = pool;
        a.commandBufferCount = 1;
        VkFenceCreateInfo f{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        f.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for (auto &slot : slots) {
            if (timestampBits) {
                VkQueryPoolCreateInfo queries{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
                queries.queryType = VK_QUERY_TYPE_TIMESTAMP;
                queries.queryCount = 2;
                if (vkCreateQueryPool(dev, &queries, nullptr, &slot.queries) != VK_SUCCESS)
                    slot.queries = {};
            }
            VK_OK(vkAllocateCommandBuffers(dev, &a, &slot.cmd));
            VK_OK(vkCreateFence(dev, &f, nullptr, &slot.fence));
            if (surface)
                VK_OK(vkCreateSemaphore(dev, &sem, nullptr, &slot.acquired));
        }
        makePass();
        makeTextures();
        makePipeline();
        log(info);
    }
#ifdef _WIN32
    Drivers::Adapter adapter() const {
        return {properties.deviceName, properties.vendorID, properties.deviceID, properties.driverVersion,
                properties.apiVersion, properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 :
                properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1};
    }
#endif
    std::string device() const override { return info; }
    bool presenting() const override { return surface != VK_NULL_HANDLE; }
    bool indexed() const override { return true; }
    RenderStats counters() const override { return stats; }
    const Image &render(const Frame &f, int w, int h) override {
        draw(f, w, h, false);
        return image;
    }
    void present(const Frame &f, int w, int h) override {
        if (!surface)
            throw std::logic_error("Missing surface");
        if (w > 0 && h > 0)
            draw(f, w, h, true);
    }

  private:
    void draw(const Frame &f, int w, int h, bool display) {
        if (failed)
            throw std::runtime_error("Vulkan submission aborted");
        auto &slot = slots[current];
        auto cmd = slot.cmd;
        auto fence = slot.fence;
        VK_OK(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX));
        if (slot.timed) {
            uint64_t ticks[2]{};
            if (vkGetQueryPoolResults(dev, slot.queries, 0, 2, sizeof(ticks), ticks, sizeof(uint64_t),
                                      VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
                uint64_t mask = UINT64_MAX >> (64 - timestampBits);
                stats.gpuMs =
                    double((ticks[1] - ticks[0]) & mask) * properties.limits.timestampPeriod * 1.e-6;
            }
        }
        if (display && requestVsync != f.vsync) {
            requestVsync = f.vsync;
            dirty = true;
        }
        for (auto &ref : slot.retained) {
            auto &g = cache.at(ref.get());
            if (g.staging.handle)
                release(g.staging);
        }
        slot.retained.clear();
        retireImages();
        for (auto it = cache.begin(); it != cache.end();) {
            if (it->second.source.expired()) {
                release(it->second.data);
                it = cache.erase(it);
            } else
                ++it;
        }
        uint32_t idx = 0;
        if (display) {
            if (dirty || checkExtent || w != int(extent.width) || h != int(extent.height)) {
                if (!rebuild(w, h))
                    return;
            }
            auto r = vkAcquireNextImageKHR(dev, swapchain, UINT64_MAX, slot.acquired, VK_NULL_HANDLE, &idx);
            if (r == VK_ERROR_OUT_OF_DATE_KHR) {
                dirty = true;
                return;
            }
            if (r == VK_SUBOPTIMAL_KHR)
                checkExtent = true;
            else
                VK_OK(r);
            w = int(extent.width);
            h = int(extent.height);
        } else if (w != image.width || h != image.height || !fb)
            resize(w, h);
        failed = true;
        updateTextures(slot, f);
        packed.clear();
        packed.emplace_back();
        for (auto &batch : f.batches)
            packed.insert(packed.end(), batch.instances.begin(), batch.instances.end());
        auto firstCaster = uint32_t(packed.size());
        for (auto &batch : f.casters)
            packed.insert(packed.end(), batch.instances.begin(), batch.instances.end());
        shadowTargets(slot, f);
        stats.aa = resolveAA(f.post.aa);
        auto scaled = [&](int dim) {
            return std::clamp(uint32_t(std::round(dim * std::clamp(f.scale, .25f, 2.f))), 1u,
                              std::min(8192u, properties.limits.maxImageDimension2D));
        };
        stats.renderWidth = scaled(w);
        stats.renderHeight = scaled(h);
        bool process = f.post.hdr || stats.aa != 0 || f.post.effects() || f.scale != 1;
        auto &hdr = variants[std::max(stats.aa, 1)];
        stats.hdr = f.post.hdr && sceneFormat == VK_FORMAT_R16G16B16A16_SFLOAT;
        if (process)
            screenTargets(slot, stats.renderWidth, stats.renderHeight);
        else if (slot.screen.fb)
            releaseScreen(slot);
        auto &history = lastVP[display ? 1 : 0];
        if (process) {
            Mat4 previous = history && f.post.blur > 0 ? (*history) * glm::inverse(f.vp) : Mat4(1);
            std::memcpy(slot.screen.previous.mapped, &previous, sizeof(previous));
        }
        history = f.vp;
        stream(slot.instances, packed);
        stream(slot.upload, f.vertices);
        VK_OK(vkResetCommandBuffer(cmd, 0));
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VK_OK(vkBeginCommandBuffer(cmd, &begin));
        if (slot.queries) {
            vkCmdResetQueryPool(cmd, slot.queries, 0, 2);
            vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, slot.queries, 0);
        }
        auto fallback = bindMaterial(f.background, cmd);
        stats.drawCalls = 0;
        for (auto &batch : f.batches) {
            slot.retained.push_back(batch.mesh);
            ensureMesh(batch.mesh, cmd);
            bindMaterial(batch.textures, cmd);
        }
        renderShadows(slot, f, firstCaster);
        VkClearValue cv[2]{};
        cv[0].color = {{f.clear.x, f.clear.y, f.clear.z, 1}};
        cv[1].depthStencil = {1, 0};
        VkRenderPassBeginInfo passInfo{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        passInfo.renderPass = display || !previewPass ? pass : previewPass;
        passInfo.framebuffer = display ? backbuffers[idx].fb : fb;
        passInfo.renderArea.extent = {uint32_t(w), uint32_t(h)};
        passInfo.clearValueCount = 2;
        passInfo.pClearValues = cv;
        auto output = passInfo;
        passInfo.renderArea.extent = {stats.renderWidth, stats.renderHeight};
        if (process) {
            passInfo.renderPass = hdr.pass;
            passInfo.framebuffer = slot.screen.fb;
            for (int i = 0; i < 3; i++) {
                float c = f.clear[i];
                cv[0].color.float32[i] = c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f);
            }
        }
        vkCmdBeginRenderPass(cmd, &passInfo, VK_SUBPASS_CONTENTS_INLINE);
        if (!f.vertices.empty() || !f.batches.empty()) {
            VkViewport vp{0, 0, float(stats.renderWidth), float(stats.renderHeight), 0, 1};
            vkCmdSetViewport(cmd, 0, 1, &vp);
            vkCmdSetScissor(cmd, 0, 1, &passInfo.renderArea);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, process ? hdr.opaque : pipeline);
            VkDeviceSize offset = 0;
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &slot.textures, 0,
                                    nullptr);
            vkCmdBindVertexBuffers(cmd, 1, 1, &slot.instances.handle, &offset);
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Mat4), &f.vp);
            auto worldVertices = f.vertices.size() - f.canvasVertices;
            if (worldVertices) {
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &fallback, 0,
                                        nullptr);
                vkCmdBindVertexBuffers(cmd, 0, 1, &slot.upload.handle, &offset);
                vkCmdDraw(cmd, uint32_t(worldVertices), 1, 0, 0);
                ++stats.drawCalls;
            }
            uint32_t first = 1;
            bool blending = false;
            for (auto &batch : f.batches) {
                if (batch.transparent && !blending) {
                    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                      process ? hdr.blend : transparent);
                    blending = true;
                }
                auto &g = cache.at(batch.mesh.get());
                auto binding = materials.at(batch.textures).set;
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &binding, 0,
                                        nullptr);
                vkCmdBindVertexBuffers(cmd, 0, 1, &g.data.handle, &offset);
                vkCmdBindIndexBuffer(cmd, g.data.handle, g.offset, VK_INDEX_TYPE_UINT32);
                vkCmdDrawIndexed(cmd, uint32_t(batch.mesh->indices.size()), uint32_t(batch.instances.size()),
                                 0, 0, first);
                first += uint32_t(batch.instances.size());
                ++stats.drawCalls;
            }
            if (f.canvasVertices) {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, process ? hdr.canvas : canvas);
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &fallback, 0,
                                        nullptr);
                vkCmdBindVertexBuffers(cmd, 0, 1, &slot.upload.handle, &offset);
                vkCmdDraw(cmd, uint32_t(f.canvasVertices), 1, uint32_t(worldVertices), 0);
                ++stats.drawCalls;
            }
        }
        vkCmdEndRenderPass(cmd);
        if (process)
            composite(slot, f, output);
        if (!display) {
            if (previewPass) {
                VkImageMemoryBarrier complete{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
                complete.image = color.image;
                complete.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                complete.srcQueueFamilyIndex = complete.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                complete.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                complete.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                complete.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                complete.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
                vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                     VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &complete);
            }
            VkBufferImageCopy copy{};
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.imageExtent = {uint32_t(w), uint32_t(h), 1};
            vkCmdCopyImageToBuffer(cmd, color.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, download.handle, 1,
                                   &copy);
            VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1,
                                 &barrier, 0, nullptr, 0, nullptr);
        }
        if (slot.queries)
            vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, slot.queries, 1);
        VK_OK(vkEndCommandBuffer(cmd));
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        si.commandBufferCount = 1;
        si.pCommandBuffers = &cmd;
        VkPipelineStageFlags wait =
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        if (display) {
            si.waitSemaphoreCount = si.signalSemaphoreCount = 1;
            si.pWaitSemaphores = &slot.acquired;
            si.pWaitDstStageMask = &wait;
            si.pSignalSemaphores = &backbuffers[idx].rendered;
        }
        VK_OK(vkResetFences(dev, 1, &fence));
        VK_OK(vkQueueSubmit(queue, 1, &si, fence));
        slot.timed = slot.queries != VK_NULL_HANDLE;
        if (display) {
            VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
            present.waitSemaphoreCount = present.swapchainCount = 1;
            present.pWaitSemaphores = &backbuffers[idx].rendered;
            present.pSwapchains = &swapchain;
            present.pImageIndices = &idx;
            auto r = vkQueuePresentKHR(queue, &present);
            if (r == VK_ERROR_OUT_OF_DATE_KHR)
                dirty = true;
            else if (r == VK_SUBOPTIMAL_KHR)
                checkExtent = true;
            else
                VK_OK(r);

        } else {
            VK_OK(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX));
            std::memcpy(image.pixels.data(), download.mapped, image.pixels.size());
            if (format == VK_FORMAT_B8G8R8A8_UNORM)
                for (size_t i = 0; i < image.pixels.size(); i += 4)
                    std::swap(image.pixels[i], image.pixels[i + 2]);
            ++stats.readbacks;
        }
        current = (current + 1) % 2;
        ++stats.frames;
        failed = false;
    }
};
} // namespace
#ifdef _WIN32
Drivers::Adapter probeVulkanWindow(HWND hwnd) {
    Vulkan renderer;
    renderer.init(std::getenv("DOV_VALIDATION") != nullptr, {nullptr, reinterpret_cast<uintptr_t>(hwnd)});
    auto scene=Scene::demo();
    auto camera=scene.camera().value();
    auto frame=compose(scene,scene.cameras.at(camera),scene.world(camera),1,false,true);
    for(int i=0;i<3;i++)renderer.present(frame,96,96);
    if(renderer.counters().frames<2)throw std::runtime_error("Vulkan presentation failed");
    return renderer.adapter();
}
#endif
std::unique_ptr<DovRHI> vulkan(bool validation, Surface surface) {
    auto v = std::make_unique<Vulkan>();
    v->init(validation, surface);
    return v;
}
std::unique_ptr<DovRHI> renderer(std::string api, Surface surface) {
    if (api == "OpenGL") {
        log("OpenGL is deprecated; use Vulkan for new projects.");
        return openGL();
    }
    // Auto is a legacy project setting. It now selects Vulkan without fallback.
    return vulkan(std::getenv("DOV_VALIDATION") != nullptr, surface);
}
} // namespace Dov
