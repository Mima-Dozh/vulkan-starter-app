#pragma once

#include "vec3.hpp"
#include <array>
#include <cstdint>

namespace scene {

struct Vertex { Vec3 position,color; };

extern const std::array<Vec3,8> positions;
extern const std::array<std::uint16_t,36> triangles;
std::array<Vertex,8> parallelepiped();

} // namespace scene
