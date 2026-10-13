#pragma once

#include "mat4.hpp"
#include <array>
#include <cstddef>

namespace application {

struct alignas(16) Uniform {
    scene::Mat4 mvp;
    std::array<float,4> tint;
    std::array<float,4> options;
};

static_assert(sizeof(Uniform)==96 && offsetof(Uniform,tint)==64 && offsetof(Uniform,options)==80);

} // namespace application
