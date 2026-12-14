#pragma once

#include "graphics_internal.hpp"
#include "state.hpp"
#include <cstddef>

namespace application::renderer {
// Owns scene GPU resources, shader modules and graphics pipelines.
bool initialize(std::size_t initial_object_count);
void shutdown();
// Device limit used by the UI to disable adding too many lights.
VkDeviceSize storage_buffer_limit();
// The caller must wait for the previous frame before updating shared GPU buffers.
void render(const graphics::internal::FrameData& frame, const scene::State& state,
            float display_width, float texture_time);
} // namespace application::renderer
