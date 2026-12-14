#include "material.hpp"
#include "graphics_internal.hpp"
#include <array>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace application {
namespace {
auto& context = graphics::internal::context;
void check_vk_result(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + ": VkResult " + std::to_string(result));
}
std::array<Material, 4> materials{
    {{"Brick", "brick_albedo.png", nullptr, nullptr},
     {"Brushed metal", "metal_albedo.png", "metal_specular.png", nullptr},
     {"Plasma", "plasma_albedo.png", "plasma_specular.png", "plasma_emissive.png"},
     {"Floor tiles", "tiles_albedo.png", nullptr, nullptr}}};
Texture black;
VkSampler sampler{};
std::vector<VkDescriptorSet> material_descriptor_sets;
VkDescriptorSetLayout material_descriptor_layout{};
VkDescriptorPool descriptor_pool{};
} // namespace

void initialize_materials() {
    VkDescriptorSetLayoutBinding bindings[] = {
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1,
         VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layout.bindingCount = 4;
    layout.pBindings = bindings;
    check_vk_result(
        vkCreateDescriptorSetLayout(context.device, &layout, nullptr, &material_descriptor_layout),
        "Create descriptor layout");
    black = create_black_texture();
    for (auto& material : materials) {
        const auto root = std::filesystem::path(CG_TEXTURE_DIR);
        material.albedo = load_texture(root / material.albedo_path, true);
        if (material.specular_path)
            material.specular = load_texture(root / material.specular_path, false);
        if (material.emissive_path)
            material.emissive = load_texture(root / material.emissive_path, true);
    }
    VkSamplerCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    info.magFilter = info.minFilter = VK_FILTER_LINEAR;
    info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    info.addressModeU = info.addressModeV = info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    check_vk_result(vkCreateSampler(context.device, &info, nullptr, &sampler),
                    "Create texture sampler");
    const auto count = static_cast<uint32_t>(materials.size());
    VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, count},
                                    {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, count * 3}};
    VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pool_info.maxSets = count;
    pool_info.poolSizeCount = 2;
    pool_info.pPoolSizes = sizes;
    check_vk_result(vkCreateDescriptorPool(context.device, &pool_info, nullptr, &descriptor_pool),
                    "Create material descriptor pool");
    material_descriptor_sets.resize(count);
    std::vector<VkDescriptorSetLayout> layouts(count, material_descriptor_layout);
    VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocation.descriptorPool = descriptor_pool;
    allocation.descriptorSetCount = count;
    allocation.pSetLayouts = layouts.data();
    check_vk_result(
        vkAllocateDescriptorSets(context.device, &allocation, material_descriptor_sets.data()),
        "Allocate material sets");
    for (std::size_t i = 0; i < materials.size(); ++i) {
        const auto& material = materials[i];
        const VkImageView views[] = {material.albedo.view,
                                     material.specular.view ? material.specular.view : black.view,
                                     material.emissive.view ? material.emissive.view : black.view};
        for (uint32_t j = 0; j < 3; ++j) {
            VkDescriptorImageInfo image{sampler, views[j],
                                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = material_descriptor_sets[i];
            write.dstBinding = j + 1;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &image;
            vkUpdateDescriptorSets(context.device, 1, &write, 0, nullptr);
        }
    }
}

void shutdown_materials() {
    if (!context.device)
        return;
    vkDestroyDescriptorPool(context.device, descriptor_pool, nullptr);
    descriptor_pool = {};
    material_descriptor_sets.clear();
    vkDestroyDescriptorSetLayout(context.device, material_descriptor_layout, nullptr);
    material_descriptor_layout = {};
    if (sampler)
        vkDestroySampler(context.device, sampler, nullptr);
    sampler = {};
    for (auto& material : materials) {
        destroy(material.albedo);
        destroy(material.specular);
        destroy(material.emissive);
    }
    destroy(black);
}

VkDescriptorSetLayout get_material_descriptor_layout() {
    return material_descriptor_layout;
}
std::span<const Material> get_materials() {
    return materials;
}
std::span<const VkDescriptorSet> get_material_descriptor_sets() {
    return material_descriptor_sets;
}

void update_material_uniform_descriptors(const Buffer& buffer) {
    VkDescriptorBufferInfo info{buffer.handle, 0, sizeof(ObjectUniform)};
    for (auto set : material_descriptor_sets) {
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = set;
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        write.pBufferInfo = &info;
        vkUpdateDescriptorSets(context.device, 1, &write, 0, nullptr);
    }
}

void bind_material(VkCommandBuffer command_buffer, VkPipelineLayout layout, uint32_t offset,
                   int material, const TexturePushConstants& push) {
    const auto set = material_descriptor_sets.at(static_cast<std::size_t>(material));
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 1, 1, &set, 1,
                            &offset);
    vkCmdPushConstants(command_buffer, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push),
                       &push);
}

} // namespace application
