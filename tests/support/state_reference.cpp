// CPU reference calculations for scene tests. Rendering uses GLSL.
#include "state_reference.hpp"
#include <cmath>

namespace scene {
Vec3 calculate_animation_offset(const State& state, std::size_t object_index) {
    float phase = state.objects[object_index].animation_phase,
          animation_phase_time = static_cast<float>(state.animation_time_seconds) + phase;
    return {state.radius * (std::sin(animation_phase_time) - std::sin(phase)),
            state.height * (std::sin(state.vertical_frequency * animation_phase_time) -
                            std::sin(state.vertical_frequency * phase)),
            0.5f * state.radius * (std::sin(2 * animation_phase_time) - std::sin(2 * phase))};
}
Mat4 calculate_model_matrix(const State& state, std::size_t object_index) {
    const auto& object = state.objects[object_index];
    const double angle = state.rotation_angle;
    // Wrap each axis after applying its rate, so full turns stay continuous.
    const Vec3 angles{static_cast<float>(std::fmod(angle, 360.0)),
                      static_cast<float>(std::fmod(angle, 360.0)),
                      static_cast<float>(std::fmod(angle, 360.0))};
    return create_translation_matrix(object.position +
                                     calculate_animation_offset(state, object_index)) *
           create_rotation_matrix(object.rotation + angles) * create_slope_matrix(object.slope) *
           create_scale_matrix(object.scale);
}
Mat4 calculate_view_matrix(const State& state) {
    return create_rotation_matrix({0, 0, -state.roll}) *
           create_look_at_matrix(calculate_camera_position(state), state.camera_target);
}
} // namespace scene
