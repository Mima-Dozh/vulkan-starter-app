#pragma once
#include <vulkan/vulkan_core.h>
#include <vk_mem_alloc.h>
#include <filesystem>

namespace application {
struct Texture {
    VkImage image{};
    VmaAllocation allocation{};
    VkImageView view{};
};
Texture load_texture(const std::filesystem::path& path, bool use_srgb);
Texture create_black_texture();
void destroy(Texture& texture);
} // namespace application
