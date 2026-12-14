#pragma once

#include "state.hpp"
#include "mat4.hpp"

namespace scene {
Vec3 calculate_animation_offset(const State& state, std::size_t object_index);
Mat4 calculate_model_matrix(const State& state, std::size_t object_index);
Mat4 calculate_view_matrix(const State& state);
} // namespace scene
