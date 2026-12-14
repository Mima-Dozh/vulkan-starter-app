#pragma once

namespace scene {

float degrees_to_radians(float degrees);

struct Vec3 {
    float x, y, z;
};

Vec3 operator+(Vec3 left, Vec3 right);
Vec3 operator-(Vec3 left, Vec3 right);
Vec3 operator*(Vec3 left, float scalar);
float dot(Vec3 left, Vec3 right);
Vec3 cross(Vec3 left, Vec3 right);
Vec3 normalize_vector(Vec3 left);

} // namespace scene
