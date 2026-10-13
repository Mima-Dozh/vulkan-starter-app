#include "vertex.hpp"

namespace scene {

// Unit cube centered at the origin: scale directly sets the edge lengths.
const std::array<Vec3,8> positions = {{{-0.5f,-0.5f,-0.5f},{0.5f,-0.5f,-0.5f},
    {0.5f,0.5f,-0.5f},{-0.5f,0.5f,-0.5f},{-0.5f,-0.5f,0.5f},{0.5f,-0.5f,0.5f},
    {0.5f,0.5f,0.5f},{-0.5f,0.5f,0.5f}}};
const std::array<std::uint16_t,36> triangles = {
    0,2,1,0,3,2, 4,5,6,4,6,7, 0,4,7,0,7,3,
    1,2,6,1,6,5, 0,1,5,0,5,4, 3,7,6,3,6,2};
std::array<Vertex,8> parallelepiped() {
    std::array<Vertex,8> vertices{};
    for(std::size_t i=0;i<vertices.size();++i) {
        const auto p=positions[i];
        vertices[i]={p,{0.3f+0.7f*(p.x+0.5f),0.3f+0.7f*(p.y+0.5f),0.3f+0.7f*(p.z+0.5f)}};
    }
    return vertices;
}


} // namespace scene
