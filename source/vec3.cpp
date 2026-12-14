#include "vec3.hpp"
#include <cmath>
#include <stdexcept>

namespace scene {

float degrees_to_radians(float degrees) {
    return degrees * std::acos(-1.0f) / 180;
}

Vec3 operator+(Vec3 left, Vec3 right) {
    return {left.x + right.x, left.y + right.y, left.z + right.z};
}
Vec3 operator-(Vec3 left, Vec3 right) {
    return {left.x - right.x, left.y - right.y, left.z - right.z};
}
Vec3 operator*(Vec3 left, float scalar) {
    return {left.x * scalar, left.y * scalar, left.z * scalar};
}
float dot(Vec3 left, Vec3 right) {
    return left.x * right.x + left.y * right.y + left.z * right.z;
}
Vec3 cross(Vec3 left, Vec3 right) {
    return {left.y * right.z - left.z * right.y, left.z * right.x - left.x * right.z,
            left.x * right.y - left.y * right.x};
}
Vec3 normalize_vector(Vec3 left) {
    float length = std::sqrt(dot(left, left));
    if (length < 1e-7f)
        throw std::invalid_argument("Zero vector");
    return left * (1 / length);
}

} // namespace scene
