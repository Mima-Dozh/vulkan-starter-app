#pragma once
#include "vec3.hpp"
#include <vector>
#include <array>
namespace scene {
struct Light {
    std::array<float, 3> color;
    float intensity;

    Light(std::array<float, 3> color, float intensity) : color(color), intensity(intensity) {}
};
struct DirectionalLight : public Light {
    Vec3 direction{-0.5f, -1, -0.6f};
    bool enabled = true;

    DirectionalLight() : Light({1, 0.95f, 0.85f}, 1) {}
};
struct PointLight : public Light {
    Vec3 position{-2, 2, 2};

    PointLight() : Light({1, 0.5f, 0.2f}, 12) {}
};
struct SpotLight : public Light {
    Vec3 position{2, 3, 2}, direction{-0.4f, -1, -0.4f};
    Vec3 rotation{}; // Euler angles in degrees, applied to direction.
    float inner_angle = 15, outer_angle = 25;

    SpotLight() : Light({0.3f, 0.6f, 1}, 30) {}
};
struct Lighting {
    DirectionalLight directional;
    std::array<float, 3> ambient{0.18f, 0.23f, 0.3f};
    float ambient_intensity = 0.3f;
    bool show_sources = true, show_cones = true, floor = true;
    std::vector<PointLight> points{PointLight{}};
    std::vector<SpotLight> spots{SpotLight{}};
};
} // namespace scene
