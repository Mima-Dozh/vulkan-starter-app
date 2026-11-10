#include "state.hpp"
#include <cmath>
#include <algorithm>

namespace scene {

State::State() {
    for(std::size_t i=0;i<config::initial_objects;++i)add_object();
    objects[0].position={-1.6f,0,0}; objects[0].color={0.5f,0.94f,1,1};
    objects[1].position={1.6f,0,0}; objects[1].color={1,0.65f,0.38f,1};
    objects[1].rotation={0,25,0};
}
void State::add_object() {
    Object object;
    const auto i=objects.size();
    object.animation_phase=static_cast<float>(i)*2*std::acos(-1.0f)/3;
    object.position={static_cast<float>(i%5)*2.5f-5,0,-static_cast<float>(i/5)*2.5f};
    objects.push_back(object);
    selected=objects.size()-1;
}

void State::remove_selected_object() {
    if(objects.empty())return;
    objects.erase(objects.begin()+static_cast<std::ptrdiff_t>(selected));
    selected=objects.empty()?0:std::min(selected,objects.size()-1);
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

Vec3 trajectory(const State& s,std::size_t i) {
    float phase=s.objects[i].animation_phase,t=static_cast<float>(s.animation_time)+phase;
    return {s.radius*(std::sin(t)-std::sin(phase)),
            s.height*(std::sin(s.frequency*t)-std::sin(s.frequency*phase)),
            0.5f*s.radius*(std::sin(2*t)-std::sin(2*phase))};
}
Mat4 model(const State& s,std::size_t i) {
    const auto& o=s.objects[i];
    const double angle=s.rotation_angle;
    // Wrap each axis after applying its rate, so full turns stay continuous.
    const Vec3 angles{
        static_cast<float>(std::fmod(angle,360.0)),
        static_cast<float>(std::fmod(angle,360.0)),
        static_cast<float>(std::fmod(angle,360.0))
    };
    return translation(o.position+trajectory(s,i))*rotation(o.rotation+angles)*slope_transform(o.slope)*scaling(o.scale);
}
Vec3 camera_position(const State& s) {
    float y=radians(s.yaw),p=radians(s.pitch);
    return s.camera_target+Vec3{s.distance*std::cos(p)*std::sin(y),s.distance*std::sin(p),s.distance*std::cos(p)*std::cos(y)};
}
Mat4 view(const State& s) {
    return rotation({0,0,-s.roll})*look_at(camera_position(s),s.camera_target);
}
Mat4 projection(const State& s,float aspect) {
    return s.projection==0 ? perspective(s.fov,aspect,0.1f,100) : orthographic(s.ortho_height,aspect,0.1f,100);
}

} // namespace scene
