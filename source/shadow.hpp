#pragma once
#include "texture.hpp"
#include <array>

namespace application {
// A depth-only image for the sun and one for the first spotlight.
inline constexpr uint32_t shadow_resolution = 2048;
struct ShadowMap {
    Texture texture;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
};
struct ShadowResources {
    std::array<ShadowMap, 2> maps;
    VkSampler sampler{};
    VkFormat format = VK_FORMAT_UNDEFINED;
    PFN_vkCmdBeginRenderingKHR begin_rendering{};
    PFN_vkCmdEndRenderingKHR end_rendering{};
};
void initialize_shadows(ShadowResources& shadows);
void destroy_shadows(ShadowResources& shadows);
void begin_shadow_pass(ShadowResources& shadows, uint32_t index, VkCommandBuffer command);
void end_shadow_pass(ShadowResources& shadows, uint32_t index, VkCommandBuffer command);
}
