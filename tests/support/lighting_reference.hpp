#pragma once

// CPU reference helpers used only by the lighting tests.
#include "lighting.hpp"
#include "vertex.hpp"

namespace scene {
inline Vec3 normalize_light_direction(Vec3 direction) {
    return dot(direction, direction) > 1e-10f ? normalize_vector(direction) : Vec3{0, -1, 0};
}
Vec3 calculate_spotlight_direction(const SpotLight& light);
float calculate_spotlight_factor(float cosine, float inner_degrees, float outer_degrees);
std::vector<Vertex> create_light_marker_mesh(const Lighting& lights);
std::vector<Vertex> create_spotlight_cone_mesh(const Lighting& lights);
} // namespace scene
