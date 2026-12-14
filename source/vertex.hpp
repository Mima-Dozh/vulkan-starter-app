#pragma once

#include "vec3.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace scene {

struct Vertex {
    Vec3 position, color;
    Vec3 normal{0, 1, 0};
    std::array<float, 2> uv{};
};

std::array<Vertex, 36> create_parallelepiped_mesh();
std::vector<Vertex> create_sphere_mesh();
struct IndexedParallelepiped {
    std::array<Vertex, 24> vertices;
    std::array<std::uint16_t, 36> indices;
};
IndexedParallelepiped create_indexed_parallelepiped_mesh();

} // namespace scene
