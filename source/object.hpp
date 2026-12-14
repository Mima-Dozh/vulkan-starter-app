#pragma once

#include "vec3.hpp"
#include <array>

namespace scene {

struct Object {
    Vec3 position{0, 0, 0}, rotation{0, 0, 0}, scale{1, 1, 1};
    std::array<float, 4> color{1, 1, 1, 1};
    std::array<float, 3> specular{1, 1, 1};
    float shininess = 64;
    int material = 0;
    bool animated_texture = false;
    float texture_scale = 1;
    float animation_phase = 0;
    Vec3 slope{90, 90, 90}; // Local X/Y/Z inclinations in degrees; 90 is neutral.
};

} // namespace scene
