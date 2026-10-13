#pragma once

#include "vec3.hpp"
#include <array>

namespace scene {

// Column-major storage, compatible with GLSL std140.
struct alignas(16) Mat4 {
    std::array<float,16> data{};
    float& at(int r,int c);
    float at(int r,int c) const;
    static Mat4 identity();
};

float radians(float degrees);
Mat4 operator*(const Mat4& a,const Mat4& b);
std::array<float,4> transform(const Mat4& m,std::array<float,4> v);
Mat4 translation(Vec3 t);
Mat4 scaling(Vec3 s);
Mat4 rotation(Vec3 d);
Mat4 slope_transform(Vec3 degrees);
Mat4 look_at(Vec3 eye,Vec3 target);
Mat4 perspective(float fov,float aspect,float n,float f);
Mat4 orthographic(float height,float aspect,float n,float f);

} // namespace scene
