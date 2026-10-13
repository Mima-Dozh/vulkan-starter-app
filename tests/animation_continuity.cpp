#include "state.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>


int main() {
    scene::State state;
    constexpr double step=0.0001;
    for(float speed : {10.0f,35.0f,120.0f}) {
        state.spin=speed;
        for(double axis_rate : {0.37,1.0,0.19}) {
            for(int turn : {1,2,10,100}) {
                const double boundary=turn*360.0/(speed*axis_rate);
                for(int object=0;object<config::max_objects;++object) {
                    state.animation_time=boundary-step;
                    state.rotation_angle=(boundary-step)*speed;
                    const auto before=scene::model(state,object);
                    state.animation_time=boundary+step;
                    state.rotation_angle=(boundary+step)*speed;
                    const auto after=scene::model(state,object);
                    float difference=0;
                    for(std::size_t i=0;i<before.data.size();++i)
                        difference=std::max(difference,std::abs(before.data[i]-after.data[i]));
                    if(!std::isfinite(difference) || difference>0.01f) {
                        std::cerr<<"Animation jumps at t="<<boundary
                                 <<", spin="<<speed<<", object="<<object<<'\n';
                        return 1;
                    }
                }
            }
        }
    }
    state=scene::State{};
    state.playing=true;
    scene::advance_animation(state,10);
    state.playing=false;
    const auto paused=scene::model(state,0);
    state.spin=100;
    scene::advance_animation(state,1);
    if(scene::model(state,0).data!=paused.data) {
        std::cerr<<"Changing Spin while paused changed the model\n";
        return 1;
    }
    state.playing=true;
    const double old_angle=state.rotation_angle;
    const double old_time=state.animation_time;
    state.speed=2;
    scene::advance_animation(state,0.01);
    if(std::abs(state.rotation_angle-old_angle-2)>1e-9 ||
       std::abs(state.animation_time-old_time-0.02)>1e-9) {
        std::cerr<<"New speed must affect only subsequent frames\n";
        return 1;
    }
    state.spin=0;
    const double stopped_angle=state.rotation_angle;
    scene::advance_animation(state,0.1);
    if(state.rotation_angle!=stopped_angle) {
        std::cerr<<"Zero Spin must keep the accumulated angle\n";
        return 1;
    }
    scene::rewind_animation(state);
    if(state.animation_time!=0 || state.rotation_angle!=0) {
        std::cerr<<"Rewind must reset translation and rotation\n";
        return 1;
    }
    std::cout<<"PASS: full rotations, pause, speed changes and rewind\n";
}
