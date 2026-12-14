#include "vertex.hpp"
#include "uniform.hpp"
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
void require(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}
int main() {
    try {
        const auto mesh = scene::create_parallelepiped_mesh();
        const auto indexed = scene::create_indexed_parallelepiped_mesh();
        for (std::size_t i = 0; i < mesh.size(); ++i) {
            require(indexed.indices[i] < indexed.vertices.size(), "index out of bounds");
            const auto& vertex = indexed.vertices[indexed.indices[i]];
            require(vertex.position.x == mesh[i].position.x &&
                        vertex.position.y == mesh[i].position.y &&
                        vertex.position.z == mesh[i].position.z,
                    "indexed geometry differs from triangle mesh");
            require(vertex.uv == mesh[i].uv, "indexed UV seam mismatch");
        }
        for (std::size_t i = 0; i < mesh.size(); i += 3) {
            const auto a = mesh[i].uv, b = mesh[i + 1].uv, c = mesh[i + 2].uv;
            const float area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            require(std::abs(area) > 0.99f, "degenerate face texture coordinates");
        }
        for (const auto& vertex : scene::create_sphere_mesh()) {
            require(vertex.uv[0] >= 0 && vertex.uv[0] <= 1 && vertex.uv[1] >= 0 &&
                        vertex.uv[1] <= 1,
                    "sphere UV bounds");
        }
        std::size_t files = 0;
        for (const auto& entry : std::filesystem::directory_iterator(CG_TEXTURE_DIR)) {
            if (entry.path().extension() != ".png")
                continue;
            int width = 0, height = 0, channels = 0;
            auto* pixels = stbi_load(entry.path().string().c_str(), &width, &height, &channels, 4);
            require(pixels != nullptr, "cannot decode texture asset");
            const bool valid = width == 256 && height == 256;
            stbi_image_free(pixels);
            require(valid, "unexpected texture dimensions");
            ++files;
        }
        require(files == 7, "missing material maps");
        require(offsetof(application::TexturePushConstants, animated) == 8,
                "push-constant shader layout");
        std::cout << "PASS: nondegenerate UVs, sphere UVs, PNG decoding, push-constant layout\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
