#include "vertex.hpp"
#include <cmath>

namespace scene {
namespace {

// Unit cube centered at the origin: scale directly sets the edge lengths.
const std::array<Vec3, 8> positions = {{{-0.5f, -0.5f, -0.5f},
                                        {0.5f, -0.5f, -0.5f},
                                        {0.5f, 0.5f, -0.5f},
                                        {-0.5f, 0.5f, -0.5f},
                                        {-0.5f, -0.5f, 0.5f},
                                        {0.5f, -0.5f, 0.5f},
                                        {0.5f, 0.5f, 0.5f},
                                        {-0.5f, 0.5f, 0.5f}}};
const std::array<std::uint16_t, 36> triangles = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7,
                                                 0, 4, 7, 0, 7, 3, 1, 2, 6, 1, 6, 5,
                                                 0, 1, 5, 0, 5, 4, 3, 7, 6, 3, 6, 2};
} // namespace

std::array<Vertex, 36> create_parallelepiped_mesh() {
    std::array<Vertex, 36> vertices{};
    for (std::size_t i = 0; i < triangles.size(); i += 3) {
        const auto a = positions[triangles[i]], b = positions[triangles[i + 1]],
                   c = positions[triangles[i + 2]];
        const auto normal = normalize_vector(cross(b - a, c - a));
        for (std::size_t j = 0; j < 3; ++j) {
            const auto position = positions[triangles[i + j]];
            const std::array<float, 2> uv =
                std::abs(normal.x) > 0.5f
                    ? std::array{position.z + 0.5f, 0.5f - position.y}
                    : (std::abs(normal.y) > 0.5f
                           ? std::array{position.x + 0.5f, position.z + 0.5f}
                           : std::array{position.x + 0.5f, 0.5f - position.y});
            vertices[i + j] = {position,
                               {0.3f + 0.7f * (position.x + 0.5f),
                                0.3f + 0.7f * (position.y + 0.5f),
                                0.3f + 0.7f * (position.z + 0.5f)},
                               normal,
                               uv};
        }
    }
    return vertices;
}
IndexedParallelepiped create_indexed_parallelepiped_mesh() {
    const auto mesh = create_parallelepiped_mesh();
    // Deduplicate within each face, preserving the original triangle winding and UV seams.
    IndexedParallelepiped result{};
    for (std::size_t face_index = 0; face_index < 6; ++face_index) {
        std::size_t unique_vertex_count = 0;
        for (std::size_t j = 0; j < 6; ++j) {
            const auto& source_vertex = mesh[face_index * 6 + j];
            std::size_t existing_vertex_index = 0;
            for (; existing_vertex_index < unique_vertex_count; ++existing_vertex_index) {
                const auto position =
                    result.vertices[face_index * 4 + existing_vertex_index].position;
                if (position.x == source_vertex.position.x &&
                    position.y == source_vertex.position.y &&
                    position.z == source_vertex.position.z)
                    break;
            }
            if (existing_vertex_index == unique_vertex_count)
                result.vertices[face_index * 4 + unique_vertex_count++] = source_vertex;
            result.indices[face_index * 6 + j] =
                static_cast<uint16_t>(face_index * 4 + existing_vertex_index);
        }
    }
    return result;
}
// Sphere of diameter 1 centered at the origin.
std::vector<Vertex> create_sphere_mesh() {
    constexpr int latitude_segments = 12, longitude_segments = 24;
    std::vector<Vertex> mesh;
    mesh.reserve(6 * longitude_segments * (latitude_segments - 1));
    auto create_sphere_vertex = [](int stack, int slice) {
        const float latitude = degrees_to_radians(180.f * stack / latitude_segments);
        const float longitude = degrees_to_radians(360.f * slice / longitude_segments);
        const Vec3 normal = {std::sin(latitude) * std::cos(longitude), std::cos(latitude),
                             std::sin(latitude) * std::sin(longitude)};
        return Vertex{normal * 0.5f,
                      {1, 1, 1},
                      normal,
                      {float(slice) / longitude_segments, float(stack) / latitude_segments}};
    };
    for (int stack = 0; stack < latitude_segments; ++stack) {
        for (int slice = 0; slice < longitude_segments; ++slice) {
            const auto a = create_sphere_vertex(stack, slice),
                       b = create_sphere_vertex(stack, slice + 1);
            const auto c = create_sphere_vertex(stack + 1, slice),
                       d = create_sphere_vertex(stack + 1, slice + 1);
            // One triangle per slice at each pole avoids degenerate faces.
            if (stack > 0)
                mesh.insert(mesh.end(), {a, b, c});
            if (stack < latitude_segments - 1)
                mesh.insert(mesh.end(), {b, d, c});
        }
    }
    return mesh;
}
} // namespace scene
