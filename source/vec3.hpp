#pragma once


namespace scene {

struct Vec3 { float x,y,z; };

Vec3 operator+(Vec3 a,Vec3 b);
Vec3 operator-(Vec3 a,Vec3 b);
Vec3 operator*(Vec3 a,float s);
float dot(Vec3 a,Vec3 b);
Vec3 cross(Vec3 a,Vec3 b);
Vec3 normalized(Vec3 a);

} // namespace scene
