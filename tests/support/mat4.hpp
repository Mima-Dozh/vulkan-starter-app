#pragma once

#include "vec3.hpp"
#include <array>
#include <cmath>
#include <stdexcept>

namespace scene {

// Column-major storage, compatible with GLSL std140.
struct alignas(16) Mat4 {
    std::array<float, 16> data{};
    float& at(int row, int column);
    float at(int row, int column) const;
    static Mat4 identity();
};

inline float& Mat4::at(int row, int column) {
    return data[column * 4 + row];
}
inline float Mat4::at(int row, int column) const {
    return data[column * 4 + row];
}
inline Mat4 Mat4::identity() {
    Mat4 matrix;
    for (int i = 0; i < 4; ++i)
        matrix.at(i, i) = 1;
    return matrix;
}

inline Mat4 operator*(const Mat4& left, const Mat4& right) {
    Mat4 result;
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            for (int inner_index = 0; inner_index < 4; ++inner_index)
                result.at(row, column) += left.at(row, inner_index) * right.at(inner_index, column);
    return result;
}
inline std::array<float, 4> transform(const Mat4& matrix, std::array<float, 4> vector) {
    std::array<float, 4> result{};
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            result[row] += matrix.at(row, column) * vector[column];
    return result;
}
inline Mat4 create_translation_matrix(Vec3 offset) {
    auto matrix = Mat4::identity();
    matrix.at(0, 3) = offset.x;
    matrix.at(1, 3) = offset.y;
    matrix.at(2, 3) = offset.z;
    return matrix;
}
inline Mat4 create_scale_matrix(Vec3 scale) {
    auto matrix = Mat4::identity();
    matrix.at(0, 0) = scale.x;
    matrix.at(1, 1) = scale.y;
    matrix.at(2, 2) = scale.z;
    return matrix;
}
inline Mat4 create_rotation_matrix(Vec3 angles_degrees) {
    float x = degrees_to_radians(angles_degrees.x), y = degrees_to_radians(angles_degrees.y),
          z = degrees_to_radians(angles_degrees.z);
    auto rotation_x = Mat4::identity(), rotation_y = rotation_x, rotation_z = rotation_x;
    rotation_x.at(1, 1) = rotation_x.at(2, 2) = std::cos(x);
    rotation_x.at(1, 2) = -std::sin(x);
    rotation_x.at(2, 1) = std::sin(x);
    rotation_y.at(0, 0) = rotation_y.at(2, 2) = std::cos(y);
    rotation_y.at(0, 2) = std::sin(y);
    rotation_y.at(2, 0) = -std::sin(y);
    rotation_z.at(0, 0) = rotation_z.at(1, 1) = std::cos(z);
    rotation_z.at(0, 1) = -std::sin(z);
    rotation_z.at(1, 0) = std::sin(z);
    return rotation_z * rotation_y * rotation_x;
}
inline Mat4 create_slope_matrix(Vec3 degrees) {
    for (float angle : {degrees.x, degrees.y, degrees.z}) {
        if (!std::isfinite(angle) || angle <= 0 || angle >= 180)
            throw std::invalid_argument("Slope angles must be between 0 and 180 degrees");
    }
    auto x = Mat4::identity(), y = x, z = x;
    // X inclines the Y edge toward X; Y inclines Z toward Y; Z inclines X toward Z.
    if (degrees.x != 90) {
        x.at(0, 1) = std::cos(degrees_to_radians(degrees.x));
        x.at(1, 1) = std::sin(degrees_to_radians(degrees.x));
    }
    if (degrees.y != 90) {
        y.at(1, 2) = std::cos(degrees_to_radians(degrees.y));
        y.at(2, 2) = std::sin(degrees_to_radians(degrees.y));
    }
    if (degrees.z != 90) {
        z.at(2, 0) = std::cos(degrees_to_radians(degrees.z));
        z.at(0, 0) = std::sin(degrees_to_radians(degrees.z));
    }
    return z * y * x; // Apply local inclinations in X, Y, Z order.
}
inline Mat4 create_look_at_matrix(Vec3 camera_position, Vec3 target) {
    auto forward = normalize_vector(target - camera_position),
         right = normalize_vector(cross(forward, {0, 1, 0})), up = cross(right, forward);
    auto matrix = Mat4::identity();
    matrix.at(0, 0) = right.x;
    matrix.at(0, 1) = right.y;
    matrix.at(0, 2) = right.z;
    matrix.at(0, 3) = -dot(right, camera_position);
    matrix.at(1, 0) = up.x;
    matrix.at(1, 1) = up.y;
    matrix.at(1, 2) = up.z;
    matrix.at(1, 3) = -dot(up, camera_position);
    matrix.at(2, 0) = -forward.x;
    matrix.at(2, 1) = -forward.y;
    matrix.at(2, 2) = -forward.z;
    matrix.at(2, 3) = dot(forward, camera_position);
    return matrix;
}

} // namespace scene
