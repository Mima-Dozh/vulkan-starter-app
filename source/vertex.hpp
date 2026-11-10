#pragma once

#include "vec3.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace scene {

struct Vertex { Vec3 position,color; Vec3 normal{0,1,0}; };

extern const std::array<Vec3,8> positions;
extern const std::array<std::uint16_t,36> triangles;
std::array<Vertex,36> parallelepiped();
std::vector<Vertex> sphere();

} // namespace scene
