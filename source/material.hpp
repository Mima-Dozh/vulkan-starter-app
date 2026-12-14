#pragma once

#include "texture.hpp"
#include "buffer.hpp"
#include "uniform.hpp"
#include <span>

namespace application {
struct Material {
    const char* name;
    const char* albedo_path;
    const char* specular_path;
    const char* emissive_path;
    Texture albedo{}, specular{}, emissive{};
};
// Call shutdown_materials after GPU work completes, including failed initialization.
void initialize_materials();
void shutdown_materials();
VkDescriptorSetLayout get_material_descriptor_layout();
std::span<const Material> get_materials();
std::span<const VkDescriptorSet> get_material_descriptor_sets();
void update_material_uniform_descriptors(const Buffer& buffer);
void bind_material(VkCommandBuffer command_buffer, VkPipelineLayout layout, uint32_t offset,
                   int material, const TexturePushConstants& push);
} // namespace application
