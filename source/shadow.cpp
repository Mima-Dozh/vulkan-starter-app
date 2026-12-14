#include "shadow.hpp"
#include "graphics_internal.hpp"
#include <stdexcept>

namespace application {
namespace {
auto& context = graphics::internal::context;
void check(VkResult result, const char* message) {
    if (result != VK_SUCCESS) throw std::runtime_error(message);
}
void transition(ShadowMap& map, VkCommandBuffer command, VkImageLayout next) {
    const bool writing = next == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    const bool first = map.layout == VK_IMAGE_LAYOUT_UNDEFINED;
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.oldLayout = map.layout;
    barrier.newLayout = next;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = map.texture.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
    barrier.srcAccessMask = first ? 0 : writing ? VK_ACCESS_SHADER_READ_BIT : VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = writing ? VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT : VK_ACCESS_SHADER_READ_BIT;
    const VkPipelineStageFlags depth_stages = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    vkCmdPipelineBarrier(command,
        first ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : writing ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : depth_stages,
        writing ? depth_stages : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0, 0, nullptr, 0, nullptr, 1, &barrier);
    map.layout = next;
}
}
void initialize_shadows(ShadowResources& shadows) {
    shadows.begin_rendering = reinterpret_cast<PFN_vkCmdBeginRenderingKHR>(vkGetDeviceProcAddr(context.device, "vkCmdBeginRenderingKHR"));
    shadows.end_rendering = reinterpret_cast<PFN_vkCmdEndRenderingKHR>(vkGetDeviceProcAddr(context.device, "vkCmdEndRenderingKHR"));
    if (!shadows.begin_rendering || !shadows.end_rendering)
        throw std::runtime_error("Dynamic rendering entry points unavailable");
    // Nearest comparison sampling plus shader PCF works without optional linear depth filtering.
    for (auto format : {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM}) {
        VkFormatProperties properties{};
        vkGetPhysicalDeviceFormatProperties(context.physical_device, format, &properties);
        const auto required = VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        if ((properties.optimalTilingFeatures & required) == required) {
            shadows.format = format;
            break;
        }
    }
    if (shadows.format == VK_FORMAT_UNDEFINED)
        throw std::runtime_error("No sampleable depth format for shadow mapping");
    VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sampler.magFilter = sampler.minFilter = VK_FILTER_NEAREST;
    sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    sampler.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    sampler.compareEnable = VK_TRUE;
    sampler.compareOp = VK_COMPARE_OP_LESS;
    check(vkCreateSampler(context.device, &sampler, nullptr, &shadows.sampler), "Create shadow comparison sampler");
    for (auto& map : shadows.maps) {
        VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        image.imageType = VK_IMAGE_TYPE_2D;
        image.format = shadows.format;
        image.extent = {shadow_resolution, shadow_resolution, 1};
        image.mipLevels = image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        VmaAllocationCreateInfo allocation{};
        allocation.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        check(vmaCreateImage(context.allocator, &image, &allocation, &map.texture.image, &map.texture.allocation, nullptr), "Allocate shadow image");
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = map.texture.image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = shadows.format;
        view.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(context.device, &view, nullptr, &map.texture.view), "Create shadow image view");
    }
}
void destroy_shadows(ShadowResources& shadows) {
    for (auto& map : shadows.maps) destroy(map.texture);
    vkDestroySampler(context.device, shadows.sampler, nullptr);
    shadows = {};
}
void begin_shadow_pass(ShadowResources& shadows, uint32_t index, VkCommandBuffer command) {
    auto& map = shadows.maps.at(index);
    transition(map, command, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    VkRenderingAttachmentInfoKHR depth{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO_KHR};
    depth.imageView = map.texture.view;
    depth.imageLayout = map.layout;
    depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depth.clearValue.depthStencil = {1, 0};
    VkRenderingInfoKHR rendering{VK_STRUCTURE_TYPE_RENDERING_INFO_KHR};
    rendering.renderArea.extent = {shadow_resolution, shadow_resolution};
    rendering.layerCount = 1;
    rendering.pDepthAttachment = &depth;
    shadows.begin_rendering(command, &rendering);
}
void end_shadow_pass(ShadowResources& shadows, uint32_t index, VkCommandBuffer command) {
    shadows.end_rendering(command);
    transition(shadows.maps.at(index), command, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
}
}
