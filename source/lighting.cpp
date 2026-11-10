#include "lighting.hpp"
#include "mat4.hpp"
#include <algorithm>
#include <cmath>
namespace scene {
Vec3 spot_direction(const SpotLight& light) {
    const auto direction=light_direction(light.direction);
    const auto rotated=transform(rotation(light.rotation),{direction.x,direction.y,direction.z,0});
    return light_direction({rotated[0],rotated[1],rotated[2]});
}
float spot_factor(float cosine,float inner_degrees,float outer_degrees) {
    const float inner=std::cos(radians(inner_degrees)), outer=std::cos(radians(outer_degrees));
    if(inner_degrees==outer_degrees)return cosine>=outer?1.f:0.f;
    float t=std::clamp((cosine-outer)/(inner-outer),0.f,1.f);
    return t*t*(3-2*t);
}
std::vector<Vertex> light_markers(const Lighting& lights) {
    std::vector<Vertex> result;
    if(!lights.show_sources)return result;
    static const auto sphere_mesh=sphere();
    static const auto cube=parallelepiped();
    auto append=[&](const auto& light,const auto& mesh,const Mat4& orientation) {
        for(auto vertex:mesh) {
            const auto position=transform(orientation,{vertex.position.x,vertex.position.y,vertex.position.z,0});
            const auto normal=transform(orientation,{vertex.normal.x,vertex.normal.y,vertex.normal.z,0});
            vertex.position=light.position+Vec3{position[0],position[1],position[2]}*0.18f;
            vertex.normal={normal[0],normal[1],normal[2]};
            vertex.color={light.color[0],light.color[1],light.color[2]};
            result.push_back(vertex);
        }
    };
    for(const auto& light:lights.points)append(light,sphere_mesh,Mat4::identity());
    for(const auto& light:lights.spots) {
        // Align the cube's local -Z face with the base direction, then apply
        // the same rotation as the beam (including rotation around its axis).
        const auto direction=light_direction(light.direction);
        const auto side=normalized(cross(direction,std::abs(direction.y)<0.9f?Vec3{0,1,0}:Vec3{1,0,0}));
        const auto up=cross(side,direction);
        auto basis=Mat4::identity();
        for(int row=0;row<3;++row) {
            basis.at(row,0)=std::array{side.x,side.y,side.z}[row];
            basis.at(row,1)=std::array{up.x,up.y,up.z}[row];
            basis.at(row,2)=-std::array{direction.x,direction.y,direction.z}[row];
        }
        append(light,cube,rotation(light.rotation)*basis);
    }
    return result;
}
std::vector<Vertex> light_cones(const Lighting& lights) {
    std::vector<Vertex> result;
    if(!lights.show_sources || !lights.show_cones)return result;
    auto line=[&](Vec3 a,Vec3 b) { result.push_back({a,{1,1,1}}); result.push_back({b,{1,1,1}}); };
    for(const auto& light:lights.spots) {
        const auto direction=spot_direction(light);
        const auto side=normalized(cross(direction,std::abs(direction.y)<0.9f?Vec3{0,1,0}:Vec3{1,0,0}));
        const auto up=cross(side,direction);
        constexpr float length=1.4f;
        const auto center=light.position+direction*length;
        line(light.position,center);
        for(float angle:{light.inner_angle,light.outer_angle}) {
            const float radius=length*std::tan(radians(angle));
            auto point=[&](int i) {
                const float theta=radians(i*360.f/32);
                return center+side*(radius*std::cos(theta))+up*(radius*std::sin(theta));
            };
            for(int i=0;i<32;++i) {
                line(point(i),point(i+1));
                if(i%8==0)line(light.position,point(i));
            }
        }
    }
    return result;
}
}
