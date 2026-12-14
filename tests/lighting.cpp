#include "support/lighting_reference.hpp"
#include "support/state_reference.hpp"
#include "uniform.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
void require(bool x, const char* message) {
    if (!x)
        throw std::runtime_error(message);
}
bool near(float x, float y) {
    return std::abs(x - y) < 1e-4f;
}
int main() {
    try {
        const auto mesh = scene::create_parallelepiped_mesh();
        for (std::size_t i = 0; i < mesh.size(); i += 3) {
            const auto& a = mesh[i];
            const auto& b = mesh[i + 1];
            const auto& c = mesh[i + 2];
            require(near(scene::dot(a.normal, a.normal), 1), "normal not unit length");
            require(near(scene::dot(a.normal, b.position - a.position), 0),
                    "normal not perpendicular");
            require(near(scene::dot(a.normal, c.position - a.position), 0),
                    "normal not perpendicular");
            require(scene::dot(a.normal, a.position) > 0, "inward normal");
        }
        require(scene::calculate_spotlight_factor(1, 15, 25) == 1, "spot center");
        require(scene::calculate_spotlight_factor(0, 15, 25) == 0, "spot outside");
        const float inner = std::cos(scene::degrees_to_radians(15)),
                    outer = std::cos(scene::degrees_to_radians(25));
        require(near(scene::calculate_spotlight_factor((inner + outer) / 2, 15, 25), .5f),
                "spot smooth falloff");
        require(scene::calculate_spotlight_factor(1, 20, 20) == 1 &&
                    scene::calculate_spotlight_factor(0, 20, 20) == 0,
                "equal spot angles");
        require(scene::calculate_spotlight_factor(1, 0, 0) == 1, "zero angle cone");
        scene::SpotLight spot;
        spot.direction = {0, 0, -1};
        spot.rotation = {0, 90, 0};
        auto direction = scene::calculate_spotlight_direction(spot);
        require(near(direction.x, -1) && near(direction.y, 0) && near(direction.z, 0),
                "spot yaw rotation");
        spot.rotation = {90, 0, 0};
        direction = scene::calculate_spotlight_direction(spot);
        require(near(direction.x, 0) && near(direction.y, 1) && near(direction.z, 0),
                "spot pitch rotation");
        spot.direction = {1, 0, 0};
        spot.rotation = {0, 0, 90};
        direction = scene::calculate_spotlight_direction(spot);
        require(near(direction.x, 0) && near(direction.y, 1) && near(direction.z, 0),
                "spot roll rotation");
        scene::Lighting rotated_lights;
        rotated_lights.spots = {spot};
        const auto cone = scene::create_spotlight_cone_mesh(rotated_lights);
        const auto axis = cone[1].position - cone[0].position;
        require(near(axis.x, direction.x * 1.4f) && near(axis.y, direction.y * 1.4f) &&
                    near(axis.z, direction.z * 1.4f),
                "cone follows spot rotation");
        require(near(cone[0].position.x, spot.position.x) &&
                    near(cone[0].position.y, spot.position.y) &&
                    near(cone[0].position.z, spot.position.z),
                "rotation preserves spot position");
        spot.rotation = {};
        require(near(scene::calculate_spotlight_direction(spot).x, 1), "reset spot rotation");
        spot.direction = {0, 0, 0};
        spot.rotation = {30, 60, 90};
        direction = scene::calculate_spotlight_direction(spot);
        require(near(scene::dot(direction, direction), 1), "rotated zero-direction fallback");
        scene::Lighting lights;
        lights.points.resize(1);
        lights.spots.clear();
        const auto create_sphere_mesh = scene::create_light_marker_mesh(lights);
        require(!create_sphere_mesh.empty() && create_sphere_mesh.size() % 3 == 0,
                "sphere triangles");
        for (const auto& vertex : create_sphere_mesh) {
            const auto delta = vertex.position - lights.points[0].position;
            require(near(scene::dot(delta, delta), 0.09f * 0.09f), "sphere radius");
        }
        for (std::size_t i = 0; i < create_sphere_mesh.size(); i += 3) {
            const auto a = create_sphere_mesh[i].position, b = create_sphere_mesh[i + 1].position,
                       c = create_sphere_mesh[i + 2].position;
            require(scene::dot(scene::cross(b - a, c - a), a - lights.points[0].position) > 0,
                    "sphere outward triangles");
        }
        lights.points.resize(100);
        lights.spots.resize(100);
        require(scene::create_light_marker_mesh(lights).size() ==
                    100 * create_sphere_mesh.size() + 100 * 36,
                "dynamic marker count");
        for (const auto& vertex : scene::create_spotlight_cone_mesh(lights))
            require(std::isfinite(vertex.position.x + vertex.position.y + vertex.position.z),
                    "invalid cone vertex");
        lights.spots[0].direction = {0, 0, 0};
        lights.spots[1].direction = {0, 1, 0};
        lights.spots[2].direction = {0, -1, 0};
        for (const auto& vertex : scene::create_spotlight_cone_mesh(lights))
            require(std::isfinite(vertex.position.x + vertex.position.y + vertex.position.z),
                    "vertical cone");
        lights.show_cones = false;
        require(scene::create_spotlight_cone_mesh(lights).empty(), "hidden cones");
        lights.show_sources = false;
        require(scene::create_light_marker_mesh(lights).empty(), "hidden markers");
        lights.points.clear();
        lights.spots.clear();
        lights.show_sources = true;
        require(scene::create_light_marker_mesh(lights).empty(), "empty lights");
        scene::State state;
        const auto before = scene::calculate_camera_position(state);
        state.camera_target = {1, 2, 3};
        const auto after = scene::calculate_camera_position(state);
        require(near(after.x - before.x, 1) && near(after.y - before.y, 2) &&
                    near(after.z - before.z, 3),
                "camera translation");
        state.roll = 35;
        const auto eye = scene::calculate_camera_position(state);
        const auto view_eye =
            scene::transform(scene::calculate_view_matrix(state), {eye.x, eye.y, eye.z, 1});
        require(near(view_eye[0], 0) && near(view_eye[1], 0) && near(view_eye[2], 0),
                "camera view with roll");
        std::cout
            << "PASS: normals, spot falloff, dynamic lights, gizmos, camera and GPU layouts\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
