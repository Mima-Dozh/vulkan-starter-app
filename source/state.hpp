#pragma once

#include "object.hpp"
#include "config.hpp"
#include "mat4.hpp"
#include <array>

namespace scene {

struct State {
    std::array<Object,config::max_objects> objects{};
    int count=config::max_objects < 2 ? config::max_objects : 2;
    int selected=0,projection=0;
    bool vertex_colors=true,grid=true,playing=false;
    float speed=1,radius=0.7f,height=0.45f,frequency=2,spin=35;
    double animation_time=0;
    double rotation_angle=0;
    float fov=45,ortho_height=9,yaw=24,pitch=24,distance=10,panel_width=330;
    State();
};

void advance_animation(State& state,double dt);
void rewind_animation(State& state);

Vec3 trajectory(const State& s,int i);
Mat4 model(const State& s,int i);
Mat4 view(const State& s);
Mat4 projection(const State& s,float aspect);

} // namespace scene
