#include "state.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>


int main() {
    scene::State state;
    state.animation_time=1.25;
    const auto existing=scene::model(state,0);
    const auto color=state.objects[0].color;
    for(int i=0;i<1000;++i)state.add_object();
    if(state.objects.size()!=config::initial_objects+1000 ||
       state.selected!=state.objects.size()-1 || scene::model(state,0).data!=existing.data ||
       state.objects[0].color!=color) {
        std::cerr<<"Adding objects changed existing objects or animation\n";
        return 1;
    }
    const auto last=scene::model(state,state.selected);
    for(float value:last.data)if(!std::isfinite(value))return 1;
    state=scene::State{};
    state.add_object();
    state.animation_time=2.5;
    const auto survivor=scene::model(state,2);
    state.selected=1;
    state.remove_selected_object();
    if(state.objects.size()!=2 || state.selected!=1 || scene::model(state,1).data!=survivor.data) {
        std::cerr<<"Deletion changed surviving object's animation\n";
        return 1;
    }
    state.remove_selected_object();
    if(state.selected!=0 || state.objects.size()!=1)return 1;
    state.remove_selected_object();
    state.remove_selected_object();
    if(!state.objects.empty() || state.selected!=0)return 1;
    state.add_object();
    if(state.objects.size()!=1 || state.selected!=0)return 1;
    state=scene::State{};
    constexpr double step=0.0001;
    for(float speed : {10.0f,35.0f,120.0f}) {
        state.spin=speed;
        for(double axis_rate : {0.37,1.0,0.19}) {
            for(int turn : {1,2,10,100}) {
                const double boundary=turn*360.0/(speed*axis_rate);
                for(std::size_t object=0;object<state.objects.size();++object) {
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
