#include "vertex.hpp"
#include "mat4.hpp"
#include <cmath>

namespace scene {

// Unit cube centered at the origin: scale directly sets the edge lengths.
const std::array<Vec3,8> positions = {{{-0.5f,-0.5f,-0.5f},{0.5f,-0.5f,-0.5f},
    {0.5f,0.5f,-0.5f},{-0.5f,0.5f,-0.5f},{-0.5f,-0.5f,0.5f},{0.5f,-0.5f,0.5f},
    {0.5f,0.5f,0.5f},{-0.5f,0.5f,0.5f}}};
const std::array<std::uint16_t,36> triangles = {
    0,2,1,0,3,2, 4,5,6,4,6,7, 0,4,7,0,7,3,
    1,2,6,1,6,5, 0,1,5,0,5,4, 3,7,6,3,6,2};
std::array<Vertex,36> parallelepiped() {
    std::array<Vertex,36> vertices{};
    for(std::size_t i=0;i<triangles.size();i+=3) {
        const auto a=positions[triangles[i]], b=positions[triangles[i+1]], c=positions[triangles[i+2]];
        const auto normal=normalized(cross(b-a,c-a));
        for(std::size_t j=0;j<3;++j) {
            const auto p=positions[triangles[i+j]];
            vertices[i+j]={p,{0.3f+0.7f*(p.x+0.5f),0.3f+0.7f*(p.y+0.5f),0.3f+0.7f*(p.z+0.5f)},normal};
        }
    }
    return vertices;
}
// Sphere of diameter 1 centered at the origin.
std::vector<Vertex> sphere() {
    constexpr int stacks=12, slices=24;
    std::vector<Vertex> mesh;
    mesh.reserve(6*slices*(stacks-1));
    auto vertex=[](int stack,int slice) {
        const float latitude=radians(180.f*stack/stacks);
        const float longitude=radians(360.f*slice/slices);
        const Vec3 normal={std::sin(latitude)*std::cos(longitude),std::cos(latitude),
                           std::sin(latitude)*std::sin(longitude)};
        return Vertex{normal*0.5f,{1,1,1},normal};
    };
    for(int stack=0;stack<stacks;++stack) {
        for(int slice=0;slice<slices;++slice) {
            const auto a=vertex(stack,slice), b=vertex(stack,slice+1);
            const auto c=vertex(stack+1,slice), d=vertex(stack+1,slice+1);
            // One triangle per slice at each pole avoids degenerate faces.
            if(stack>0)mesh.insert(mesh.end(),{a,b,c});
            if(stack<stacks-1)mesh.insert(mesh.end(),{b,d,c});
        }
    }
    return mesh;
}
} // namespace scene
