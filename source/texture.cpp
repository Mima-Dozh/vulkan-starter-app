#include "texture.hpp"
#include "buffer.hpp"
#include "gpu_upload_internal.hpp"
#include "graphics_internal.hpp"
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <memory>
#include <stdexcept>
#include <string>

namespace application {
namespace {
auto& context = graphics::internal::context;
void check_vk_result(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + ": " + std::to_string(result));
}
Texture upload_texture_pixels(const unsigned char* pixels, uint32_t width, uint32_t height,
                              bool use_srgb) {
    Texture result;
    Buffer staging_buffer{};
    try {
        staging_buffer =
            create_host_visible_buffer(context.allocator, VkDeviceSize(width) * height * 4,
                                       VK_BUFFER_USAGE_TRANSFER_SRC_BIT, pixels);
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = use_srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
        info.extent = {width, height, 1};
        info.mipLevels = info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        VmaAllocationCreateInfo allocation{};
        allocation.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        allocation.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        check_vk_result(vmaCreateImage(context.allocator, &info, &allocation, &result.image,
                                       &result.allocation, nullptr),
                        "Create texture");
        internal::execute_upload_and_wait([&](VkCommandBuffer command_buffer) {
            VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = result.image;
            barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(command_buffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                 VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                                 &barrier);
            VkBufferImageCopy copy{};
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.imageExtent = {width, height, 1};
            vkCmdCopyBufferToImage(command_buffer, staging_buffer.handle, result.image,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            vkCmdPipelineBarrier(command_buffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr,
                                 1, &barrier);
        });
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = result.image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = info.format;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        check_vk_result(vkCreateImageView(context.device, &view, nullptr, &result.view),
                        "Create texture view");
        destroy(context.allocator, staging_buffer);
        return result;
    } catch (...) {
        destroy(context.allocator, staging_buffer);
        destroy(result);
        throw;
    }
}
} // namespace
Texture load_texture(const std::filesystem::path& path, bool use_srgb) {
    int width = 0, height = 0, channels = 0;
    std::unique_ptr<unsigned char, decltype(&stbi_image_free)> pixels(
        stbi_load(path.string().c_str(), &width, &height, &channels, 4), stbi_image_free);
    if (!pixels)
        throw std::runtime_error("Cannot load texture " + path.string() + ": " +
                                 stbi_failure_reason());
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(context.physical_device, &properties);
    if (width <= 0 || height <= 0 || uint32_t(width) > properties.limits.maxImageDimension2D ||
        uint32_t(height) > properties.limits.maxImageDimension2D)
        throw std::runtime_error("Texture dimensions exceed GPU limits: " + path.string());
    return upload_texture_pixels(pixels.get(), uint32_t(width), uint32_t(height), use_srgb);
}
Texture create_black_texture() {
    const unsigned char black[] = {0, 0, 0, 255};
    return upload_texture_pixels(black, 1, 1, false);
}
void destroy(Texture& texture) {
    if (texture.view)
        vkDestroyImageView(context.device, texture.view, nullptr);
    if (texture.image)
        vmaDestroyImage(context.allocator, texture.image, texture.allocation);
    texture = {};
}
} // namespace application
