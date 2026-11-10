#pragma once

#include "object.hpp"
#include "config.hpp"
#include "mat4.hpp"
#include <vector>
#include "lighting.hpp"

namespace scene {

struct State {
    std::vector<Object> objects;
    std::size_t selected=0;
    int projection=0;
    bool vertex_colors=false,grid=true,playing=false;
    float speed=1,radius=0.7f,height=0.45f,frequency=2,spin=35;
    double animation_time=0;
    double rotation_angle=0;
    float fov=45,ortho_height=9,yaw=24,pitch=24,distance=10,panel_width=330;
    Vec3 camera_target{0,0,0};
    float roll=0;
    Lighting lighting;
    State();
    void add_object();
    void remove_selected_object();
};

void advance_animation(State& state,double dt);
void rewind_animation(State& state);

Vec3 trajectory(const State& s,std::size_t i);
Mat4 model(const State& s,std::size_t i);
Vec3 camera_position(const State& s);
Mat4 view(const State& s);
Mat4 projection(const State& s,float aspect);

} // namespace scene
