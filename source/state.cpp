#include "state.hpp"
#include <cmath>

namespace scene {

State::State() {
        objects[0].position={-1.6f,0,0}; objects[0].color={0.5f,0.94f,1,1};
        if constexpr(config::max_objects > 1) {
            objects[1].position={1.6f,0,0}; objects[1].color={1,0.65f,0.38f,1};
            objects[1].rotation={0,25,0};
        }
        if constexpr(config::max_objects > 2) {
            objects[2].position={0,2,-1}; objects[2].scale={0.65f,0.65f,0.65f};
            objects[2].color={0.75f,0.6f,1,1};
        }
        for(int i=3;i<config::max_objects;++i) {
            objects[i].position={((i-3)%3-1)*2.8f,0,-3.0f*(1+(i-3)/3)};
        }
    }

void advance_animation(State& state,double dt) {
    if(!state.playing)return;
    const double elapsed=dt*state.speed;
    state.animation_time+=elapsed;
    state.rotation_angle+=elapsed*state.spin;
}
void rewind_animation(State& state) {
    state.animation_time=0;
    state.rotation_angle=0;
}

Vec3 trajectory(const State& s,int i) {
    float phase=i*2*std::acos(-1.0f)/config::max_objects,t=static_cast<float>(s.animation_time)+phase;
    return {s.radius*(std::sin(t)-std::sin(phase)),
            s.height*(std::sin(s.frequency*t)-std::sin(s.frequency*phase)),
            0.5f*s.radius*(std::sin(2*t)-std::sin(2*phase))};
}
Mat4 model(const State& s,int i) {
    const auto& o=s.objects[i];
    const double angle=s.rotation_angle;
    // Wrap each axis after applying its rate, so full turns stay continuous.
    const Vec3 angles{
        static_cast<float>(std::fmod(angle*0.37,360.0)),
        static_cast<float>(std::fmod(angle,360.0)),
        static_cast<float>(std::fmod(angle*0.19,360.0))
    };
    return translation(o.position+trajectory(s,i))*rotation(o.rotation+angles)*slope_transform(o.slope)*scaling(o.scale);
}
Mat4 view(const State& s) {
    float y=radians(s.yaw),p=radians(s.pitch);
    return look_at({s.distance*std::cos(p)*std::sin(y),s.distance*std::sin(p),s.distance*std::cos(p)*std::cos(y)},{0,0,0});
}
Mat4 projection(const State& s,float aspect) {
    return s.projection==0 ? perspective(s.fov,aspect,0.1f,100) : orthographic(s.ortho_height,aspect,0.1f,100);
}

} // namespace scene
