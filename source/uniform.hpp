#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace application {
struct TexturePushConstants {
    float time = 0;
    float scale = 1;
    std::uint32_t animated = 0;
    float padding = 0;
};
static_assert(sizeof(TexturePushConstants) == 16);
using Float4 = std::array<float, 4>;
struct alignas(16) SceneUniform {
    Float4 camera_target_distance, camera_angles_projection, projection_parameters;
    Float4 clip_animation, animation_parameters;
    Float4 ambient, direction, directional_color;
    std::array<std::uint32_t, 4> counts;
    Float4 shadow_parameters; // area, sun distance, far, PCF enabled
    Float4 shadow_center; // xyz target, unused
    Float4 shadow_options; // sun enabled, spotlight enabled, unused, unused
};
struct alignas(16) ObjectUniform {
    Float4 position_phase{}, rotation{}, scale{1, 1, 1, 0}, slope{90, 90, 90, 0};
    Float4 tint{1, 1, 1, 1}, specular{1, 1, 1, 64}, options{};
};
struct alignas(16) PointLightUniform {
    Float4 position, color;
};
struct alignas(16) SpotLightUniform {
    Float4 position, color, direction, angles, rotation;
};
static_assert(sizeof(SceneUniform) == 192 && offsetof(SceneUniform, counts) == 128);
static_assert(sizeof(ObjectUniform) == 112 && offsetof(ObjectUniform, specular) == 80 &&
              offsetof(ObjectUniform, options) == 96);
static_assert(sizeof(SpotLightUniform) == 80 && offsetof(SpotLightUniform, rotation) == 64);
static_assert(sizeof(PointLightUniform) == 32);
} // namespace application
