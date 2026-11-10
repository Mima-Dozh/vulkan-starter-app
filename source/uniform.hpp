#pragma once
#include "mat4.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace application {
using Float4=std::array<float,4>;
struct alignas(16) SceneUniform {
    scene::Mat4 view_projection;
    Float4 camera,view_direction,ambient,direction,directional_color;
    std::array<std::uint32_t,4> counts;
};
struct alignas(16) Uniform {
    scene::Mat4 model;
    Float4 tint,specular,options;
};
struct alignas(16) PointUniform { Float4 position,color; };
struct alignas(16) SpotUniform { Float4 position,color,direction,angles; };
static_assert(sizeof(SceneUniform)==160 && offsetof(SceneUniform,counts)==144);
static_assert(sizeof(Uniform)==112 && offsetof(Uniform,specular)==80 && offsetof(Uniform,options)==96);
static_assert(sizeof(PointUniform)==32 && sizeof(SpotUniform)==64);
}
