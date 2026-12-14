#include "support/state_reference.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

void require(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}
bool near(float a, float b) {
    return std::abs(a - b) < 0.0001f;
}
scene::Vec3 direction(const scene::Mat4& matrix, scene::Vec3 vector) {
    auto value = scene::transform(matrix, {vector.x, vector.y, vector.z, 0});
    return {value[0], value[1], value[2]};
}
scene::Vec3 slopes(int axis, float angle) {
    scene::Vec3 value{90, 90, 90};
    if (axis == 0)
        value.x = angle;
    if (axis == 1)
        value.y = angle;
    if (axis == 2)
        value.z = angle;
    return value;
}
int main() {
    try {
        scene::State state;
        auto& object = state.objects[0];
        object.rotation = {17, 31, -25};
        object.scale = {2, 0.7f, 1.5f};
        for (int axis = 0; axis < 3; ++axis) {
            for (float angle : {20.f, 60.f, 90.f, 120.f, 160.f}) {
                object.slope = slopes(axis, angle);
                const auto matrix = scene::calculate_model_matrix(state, 0);
                const scene::Vec3 edges[] = {direction(matrix, {1, 0, 0}),
                                             direction(matrix, {0, 1, 0}),
                                             direction(matrix, {0, 0, 1})};
                const auto a = scene::normalize_vector(edges[axis]),
                           b = scene::normalize_vector(edges[(axis + 1) % 3]);
                require(near(scene::dot(a, b), std::cos(scene::degrees_to_radians(angle))),
                        "Incorrect single-axis angle after scaling and rotation");
                require(near(scene::dot(edges[0], edges[0]), 4) &&
                            near(scene::dot(edges[1], edges[1]), 0.49f) &&
                            near(scene::dot(edges[2], edges[2]), 2.25f),
                        "Single-axis slope changed edge lengths");
            }
        }
        require(scene::create_slope_matrix({90, 90, 90}).data == scene::Mat4::identity().data,
                "90 degrees must preserve the rectangular box");
        // Every combination remains a non-degenerate affine parallelepiped.
        for (float x : {20.f, 60.f, 90.f, 160.f})
            for (float y : {20.f, 90.f, 120.f, 160.f})
                for (float z : {20.f, 90.f, 160.f}) {
                    const auto m = scene::create_slope_matrix({x, y, z});
                    const auto a = direction(m, {1, 0, 0}), b = direction(m, {0, 1, 0}),
                               c = direction(m, {0, 0, 1});
                    const float determinant = scene::dot(a, scene::cross(b, c));
                    const float expected = std::sin(scene::degrees_to_radians(x)) *
                                           std::sin(scene::degrees_to_radians(y)) *
                                           std::sin(scene::degrees_to_radians(z));
                    require(determinant > 0 && near(determinant, expected),
                            "Combined slope is degenerate or incorrect");
                    const auto sum = direction(m, {1, 1, 1}), edges = a + b + c;
                    require(near(sum.x, edges.x) && near(sum.y, edges.y) && near(sum.z, edges.z),
                            "Opposite edges lost parallelism");
                }
        for (int axis = 0; axis < 3; ++axis)
            for (float angle : {0.f, 180.f, std::numeric_limits<float>::quiet_NaN()}) {
                bool rejected = false;
                try {
                    (void)scene::create_slope_matrix(slopes(axis, angle));
                } catch (const std::invalid_argument&) {
                    rejected = true;
                }
                require(rejected, "Invalid slope accepted");
            }
        std::cout << "PASS: X/Y/Z slopes, combinations, rotation, scaling and bounds\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
