#pragma once

#include "object.hpp"
#include "config.hpp"
#include <vector>
#include "lighting.hpp"

namespace scene {

struct State {
    std::vector<Object> objects;
    std::size_t selected_object_index = 0;
    int projection = 0;
    bool grid = true, animation_playing = false;
    float speed = 1, radius = 0.7f, height = 0.45f, vertical_frequency = 2,
          spin_degrees_per_second = 35;
    double animation_time_seconds = 0;
    double rotation_angle = 0;
    float field_of_view_degrees = 45, orthographic_height = 9, yaw = 24, pitch = 24, distance = 10,
          panel_width = 330;
    Vec3 camera_target{0, 0, 0};
    float roll = 0;
    Lighting lighting;
    bool sun_shadows = true, spot_shadows = true, shadow_pcf = true;
    float shadow_area = 16, shadow_distance = 25, shadow_far = 60;
    float shadow_bias = 1.25f, shadow_slope_bias = 1.75f;
    Vec3 shadow_center{0, 0, 0};
    State();
    void add_object();
    void remove_selected_object();
};

void advance_animation(State& state, double delta_seconds);
void rewind_animation(State& state);

Vec3 calculate_camera_position(const State& state);

} // namespace scene
