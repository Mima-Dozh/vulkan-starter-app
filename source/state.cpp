#include "state.hpp"
#include <cmath>
#include <algorithm>

namespace scene {

State::State() {
    for (std::size_t object_index = 0; object_index < config::initial_object_count; ++object_index)
        add_object();
    objects[0].position = {-1.6f, 0, 0};
    objects[0].color = {1, 1, 1, 1};
    objects[0].material = 0;
    objects[1].position = {1.6f, 0, 0};
    objects[1].color = {1, 1, 1, 1};
    objects[1].material = 2;
    objects[1].animated_texture = true;
    objects[1].rotation = {0, 25, 0};
}
void State::add_object() {
    Object object;
    const auto object_index = objects.size();
    object.animation_phase = static_cast<float>(object_index) * 2 * std::acos(-1.0f) / 3;
    object.position = {static_cast<float>(object_index % 5) * 2.5f - 5, 0,
                       -static_cast<float>(object_index / 5) * 2.5f};
    objects.push_back(object);
    selected_object_index = objects.size() - 1;
}

void State::remove_selected_object() {
    if (objects.empty())
        return;
    objects.erase(objects.begin() + static_cast<std::ptrdiff_t>(selected_object_index));
    selected_object_index =
        objects.empty() ? 0 : std::min(selected_object_index, objects.size() - 1);
}

void advance_animation(State& state, double delta_seconds) {
    if (!state.animation_playing)
        return;
    const double elapsed = delta_seconds * state.speed;
    state.animation_time_seconds += elapsed;
    state.rotation_angle += elapsed * state.spin_degrees_per_second;
}
void rewind_animation(State& state) {
    state.animation_time_seconds = 0;
    state.rotation_angle = 0;
}

Vec3 calculate_camera_position(const State& state) {
    float yaw_radians = degrees_to_radians(state.yaw),
          pitch_radians = degrees_to_radians(state.pitch);
    return state.camera_target +
           Vec3{state.distance * std::cos(pitch_radians) * std::sin(yaw_radians),
                state.distance * std::sin(pitch_radians),
                state.distance * std::cos(pitch_radians) * std::cos(yaw_radians)};
}

} // namespace scene
