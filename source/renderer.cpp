#include "renderer.hpp"
#include "vertex.hpp"
#include "buffer.hpp"
#include "uniform.hpp"
#include "gpu_resources.hpp"
#include "gpu_upload.hpp"
#include "material.hpp"
#include "shadow.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace application::renderer {
namespace {
auto& context = graphics::internal::context;
void check_vk_result(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + ": VkResult " + std::to_string(result));
}
Buffer vertices, indices, grid, scene_buffer, point_buffer, spot_buffer, marker_buffer, cone_buffer;
float texture_time_seconds = 0;
VkDeviceSize point_capacity = 0, spot_capacity = 0;
uint32_t sphere_vertex_count = 0;
constexpr uint32_t cone_vertex_count = 146;
VkDeviceSize storage_limit = 0;
VkDescriptorSet scene_descriptor_set{};
VkDescriptorSetLayout scene_descriptor_layout{};
constexpr std::size_t grid_index = 0, floor_index = 1, point_marker_index = 2,
                      spot_marker_index = 3, cone_index = 4, object_offset = 5;
Buffer object_uniform_buffer;
VkDeviceSize object_uniform_stride = 0;
std::size_t object_uniform_capacity = 0;
VkDescriptorPool descriptor_pool{};
VkPipelineLayout pipeline_layout{};
VkPipeline solid_pipeline{}, line_pipeline{}, shadow_pipeline{};
ShadowResources shadow_resources;
uint32_t grid_vertices = 0;
// Shader paths come from CMake, so launching from another directory also works.
VkShaderModule load_shader(const char* name) {
    const auto path = std::filesystem::path(CG_SHADER_DIR) / name;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error("Cannot open shader: " + path.string());
    const std::streamoff size = file.tellg();
    if (size < 20 || size % sizeof(uint32_t) != 0)
        throw std::runtime_error("Invalid SPIR-V size: " + path.string());
    std::vector<uint32_t> code(static_cast<std::size_t>(size) / sizeof(uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(code.data()), size) || code[0] != 0x07230203)
        throw std::runtime_error("Invalid SPIR-V shader: " + path.string());
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = code.size() * sizeof(uint32_t);
    info.pCode = code.data();
    VkShaderModule module{};
    check_vk_result(vkCreateShaderModule(context.device, &info, nullptr, &module), "Create shader");
    return module;
}
VkPipeline make_pipeline(VkShaderModule vertex_shader, VkShaderModule fragment_shader,
                         VkPrimitiveTopology topology, bool shadow = false) {
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertex_shader;
    stages[0].pName = "main";
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragment_shader;
    stages[1].pName = "main";
    VkVertexInputBindingDescription binding{0, sizeof(scene::Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(scene::Vertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(scene::Vertex, color)},
        {2, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(scene::Vertex, normal)},
        {3, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(scene::Vertex, uv)}};
    VkPipelineVertexInputStateCreateInfo input{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = shadow ? 1 : 4;
    input.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = topology;
    VkPipelineViewportStateCreateInfo viewport{
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1;
    raster.depthBiasEnable = shadow ? VK_TRUE : VK_FALSE;
    VkPipelineMultisampleStateCreateInfo samples{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable = VK_TRUE;
    depth.depthWriteEnable = VK_TRUE;
    depth.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState attachment{};
    attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = shadow ? 0 : 1;
    blend.pAttachments = &attachment;
    VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = shadow ? 3 : 2;
    dynamic.pDynamicStates = dynamic_states;
    VkGraphicsPipelineCreateInfo pipeline{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipeline.stageCount = shadow ? 1 : 2;
    pipeline.pStages = stages;
    pipeline.pVertexInputState = &input;
    pipeline.pInputAssemblyState = &assembly;
    pipeline.pViewportState = &viewport;
    pipeline.pRasterizationState = &raster;
    pipeline.pMultisampleState = &samples;
    pipeline.pDepthStencilState = &depth;
    pipeline.pColorBlendState = &blend;
    pipeline.pDynamicState = &dynamic;
    pipeline.layout = pipeline_layout;
    VkPipelineRenderingCreateInfoKHR rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR};
    rendering.depthAttachmentFormat = shadow_resources.format;
    pipeline.pNext = shadow ? &rendering : nullptr;
    pipeline.renderPass = shadow ? VK_NULL_HANDLE : context.render_pass;
    VkPipeline result{};
    check_vk_result(
        vkCreateGraphicsPipelines(context.device, VK_NULL_HANDLE, 1, &pipeline, nullptr, &result),
        "Create scene pipeline");
    return result;
}
void write_descriptor(VkDescriptorSet set, uint32_t binding, VkDescriptorType type,
                      const Buffer& buffer, VkDeviceSize bytes) {
    VkDescriptorBufferInfo info{buffer.handle, 0, bytes};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = set;
    write.dstBinding = binding;
    write.descriptorCount = 1;
    write.descriptorType = type;
    write.pBufferInfo = &info;
    vkUpdateDescriptorSets(context.device, 1, &write, 0, nullptr);
}
void upload_host_buffer(Buffer& buffer, VkDeviceSize& capacity, VkBufferUsageFlags usage,
                        const void* data, VkDeviceSize bytes) {
    const auto needed = std::max<VkDeviceSize>(16, bytes);
    if (usage == VK_BUFFER_USAGE_STORAGE_BUFFER_BIT && needed > storage_limit)
        throw std::runtime_error("Lights exceed device maxStorageBufferRange");
    if (needed > capacity) {
        auto replacement = create_host_visible_buffer(context.allocator, needed, usage);
        destroy(context.allocator, buffer);
        buffer = replacement;
        capacity = needed;
    }
    if (bytes)
        std::memcpy(buffer.mapped, data, static_cast<std::size_t>(bytes));
    check_vk_result(vmaFlushAllocation(context.allocator, buffer.allocation, 0, needed),
                    "Flush dynamic buffer");
}
// All material sets point to the same buffer; a draw selects a model by dynamic offset.
void ensure_object_capacity(std::size_t object_count) {
    const auto limit = std::numeric_limits<uint32_t>::max() / object_uniform_stride;
    if (object_count > limit - object_offset)
        throw std::length_error("Too many objects for dynamic uniform offsets");
    const auto needed = object_count + object_offset;
    if (needed <= object_uniform_capacity)
        return;
    const auto capacity =
        std::max(needed, std::min(object_uniform_capacity * 2, std::size_t(limit)));
    auto replacement = create_host_visible_buffer(
        context.allocator, capacity * object_uniform_stride, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    update_material_uniform_descriptors(replacement);
    destroy(context.allocator, object_uniform_buffer);
    object_uniform_buffer = replacement;
    object_uniform_capacity = capacity;
}
void update_uniform(std::size_t index, const ObjectUniform& object_uniform) {
    std::memcpy(static_cast<unsigned char*>(object_uniform_buffer.mapped) +
                    index * object_uniform_stride,
                &object_uniform, sizeof(object_uniform));
}
void bind_model(VkCommandBuffer command_buffer, std::size_t index, int material = 0,
                bool animated = false, float scale = 1) {
    const uint32_t offset = static_cast<uint32_t>(index * object_uniform_stride);
    bind_material(command_buffer, pipeline_layout, offset, material,
                  TexturePushConstants{texture_time_seconds, scale, animated ? 1U : 0U, 0});
}
Float4 pack_vector4(scene::Vec3 vector, float w = 0) {
    return {vector.x, vector.y, vector.z, w};
}
Float4 pack_color4(std::array<float, 3> color, float w) {
    return {color[0], color[1], color[2], w};
}

} // namespace

VkDeviceSize storage_buffer_limit() { return storage_limit; }

bool initialize(std::size_t initial_object_count) {
    try {
        initialize_upload_context();
        initialize_shadows(shadow_resources);
        const auto mesh = scene::create_indexed_parallelepiped_mesh();
        vertices = upload_device_local_buffer(mesh.vertices.data(), sizeof(mesh.vertices),
                                              VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        indices = upload_device_local_buffer(mesh.indices.data(), sizeof(mesh.indices),
                                             VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        const auto sphere = scene::create_sphere_mesh();
        sphere_vertex_count = static_cast<uint32_t>(sphere.size());
        marker_buffer =
            upload_device_local_buffer(sphere.data(), sphere.size() * sizeof(scene::Vertex),
                                       VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        // The cone shader generates positions from gl_VertexIndex; valid dummy inputs keep the
        // shared pipeline usable.
        const std::array<scene::Vertex, cone_vertex_count> cone_inputs{};
        cone_buffer = upload_device_local_buffer(cone_inputs.data(), sizeof(cone_inputs),
                                                 VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(context.physical_device, &properties);
        storage_limit = properties.limits.maxStorageBufferRange;
        const auto alignment =
            std::max<VkDeviceSize>(1, properties.limits.minUniformBufferOffsetAlignment);
        object_uniform_stride = (sizeof(ObjectUniform) + alignment - 1) / alignment * alignment;
        std::vector<scene::Vertex> lines;
        for (int i = -10; i <= 10; ++i) {
            float grid_coordinate = i * 0.5f;
            scene::Vec3 color =
                i == 0 ? scene::Vec3{0.22f, 0.34f, 0.43f} : scene::Vec3{0.12f, 0.18f, 0.23f};
            lines.push_back({{grid_coordinate, -1.24f, -5}, color});
            lines.push_back({{grid_coordinate, -1.24f, 5}, color});
            lines.push_back({{-5, -1.24f, grid_coordinate}, color});
            lines.push_back({{5, -1.24f, grid_coordinate}, color});
        }
        grid_vertices = static_cast<uint32_t>(lines.size());
        grid = upload_device_local_buffer(lines.data(), lines.size() * sizeof(scene::Vertex),
                                          VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        VkDescriptorSetLayoutBinding scene_bindings[] = {
            {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1,
             VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1,
             VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1,
             VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        layout.bindingCount = 5;
        layout.pBindings = scene_bindings;
        check_vk_result(
            vkCreateDescriptorSetLayout(context.device, &layout, nullptr, &scene_descriptor_layout),
            "Create scene layout");
        scene_buffer = create_host_visible_buffer(context.allocator, sizeof(SceneUniform),
                                                  VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1},
                                        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
                                        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2}};
        VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool_info.maxSets = 1;
        pool_info.poolSizeCount = 3;
        pool_info.pPoolSizes = sizes;
        check_vk_result(
            vkCreateDescriptorPool(context.device, &pool_info, nullptr, &descriptor_pool),
            "Create scene descriptor pool");
        VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocation.descriptorPool = descriptor_pool;
        allocation.descriptorSetCount = 1;
        allocation.pSetLayouts = &scene_descriptor_layout;
        check_vk_result(
            vkAllocateDescriptorSets(context.device, &allocation, &scene_descriptor_set),
            "Allocate scene set");
        write_descriptor(scene_descriptor_set, 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, scene_buffer,
                         sizeof(SceneUniform));
        for (uint32_t i = 0; i < shadow_resources.maps.size(); ++i) {
            VkDescriptorImageInfo image{shadow_resources.sampler, shadow_resources.maps[i].texture.view,
                                        VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = scene_descriptor_set;
            write.dstBinding = 3 + i;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &image;
            vkUpdateDescriptorSets(context.device, 1, &write, 0, nullptr);
        }
        initialize_materials();
        ensure_object_capacity(initial_object_count);
        const VkDescriptorSetLayout pipeline_sets[] = {scene_descriptor_layout,
                                                       get_material_descriptor_layout()};
        VkPipelineLayoutCreateInfo pipeline_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pipeline_info.setLayoutCount = 2;
        pipeline_info.pSetLayouts = pipeline_sets;
        const VkPushConstantRange push_ranges[] = {
            {VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(TexturePushConstants)},
            {VK_SHADER_STAGE_VERTEX_BIT, sizeof(TexturePushConstants), sizeof(uint32_t)}};
        pipeline_info.pushConstantRangeCount = 2;
        pipeline_info.pPushConstantRanges = push_ranges;
        check_vk_result(
            vkCreatePipelineLayout(context.device, &pipeline_info, nullptr, &pipeline_layout),
            "Create pipeline layout");
        VkShaderModule vertex_shader = load_shader("scene.vert.spv"), fragment_shader{}, shadow_shader{};
        try {
            fragment_shader = load_shader("scene.frag.spv");
            shadow_shader = load_shader("shadow.vert.spv");
            shadow_pipeline = make_pipeline(shadow_shader, VK_NULL_HANDLE, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, true);
            solid_pipeline =
                make_pipeline(vertex_shader, fragment_shader, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
            line_pipeline =
                make_pipeline(vertex_shader, fragment_shader, VK_PRIMITIVE_TOPOLOGY_LINE_LIST);
        } catch (...) {
            vkDestroyShaderModule(context.device, vertex_shader, nullptr);
            if (shadow_shader)
                vkDestroyShaderModule(context.device, shadow_shader, nullptr);
            if (fragment_shader)
                vkDestroyShaderModule(context.device, fragment_shader, nullptr);
            throw;
        }
        vkDestroyShaderModule(context.device, vertex_shader, nullptr);
        vkDestroyShaderModule(context.device, fragment_shader, nullptr);
        vkDestroyShaderModule(context.device, shadow_shader, nullptr);
        return true;
    } catch (const std::exception& error) {
        renderer::shutdown();
        std::cerr << error.what() << '\n';
        return false;
    } catch (...) {
        renderer::shutdown();
        throw;
    }
}
void shutdown() {
    if (!context.device)
        return;
    vkDeviceWaitIdle(context.device);
    vkDestroyPipeline(context.device, shadow_pipeline, nullptr);
    shadow_pipeline = {};
    destroy_shadows(shadow_resources);
    vkDestroyPipeline(context.device, solid_pipeline, nullptr);
    solid_pipeline = {};
    vkDestroyPipeline(context.device, line_pipeline, nullptr);
    line_pipeline = {};
    vkDestroyPipelineLayout(context.device, pipeline_layout, nullptr);
    pipeline_layout = {};
    vkDestroyDescriptorPool(context.device, descriptor_pool, nullptr);
    descriptor_pool = {};
    shutdown_materials();
    vkDestroyDescriptorSetLayout(context.device, scene_descriptor_layout, nullptr);
    scene_descriptor_layout = {};
    destroy(context.allocator, object_uniform_buffer);
    object_uniform_capacity = 0;
    scene_descriptor_set = {};
    destroy(context.allocator, indices);
    shutdown_upload_context();
    destroy(context.allocator, vertices);
    destroy(context.allocator, scene_buffer);
    destroy(context.allocator, point_buffer);
    destroy(context.allocator, spot_buffer);
    destroy(context.allocator, marker_buffer);
    destroy(context.allocator, cone_buffer);
    point_capacity = spot_capacity = 0;
    sphere_vertex_count = 0;
    destroy(context.allocator, grid);
}
void render(const graphics::internal::FrameData& frame, const scene::State& state,
            float display_width, float texture_time) {
    texture_time_seconds = texture_time;
    if (!frame.command_buffer || !frame.framebuffer)
        throw std::runtime_error("Cannot render an invalid frame");
    ensure_object_capacity(state.objects.size());
    // prepare() has already waited for the previous frame's fence: host writes are safe.
    const auto extent = context.swapchain_extent;
    const auto left = static_cast<uint32_t>(
        std::clamp(state.panel_width / std::max(display_width, 1.0f), 0.0f, 0.75f) * extent.width);
    const auto width = std::max(1U, extent.width - left);
    for (std::size_t i = 0; i < state.objects.size(); ++i) {
        const auto& object = state.objects[i];
        ObjectUniform parameters;
        parameters.position_phase = pack_vector4(object.position, object.animation_phase);
        parameters.rotation = pack_vector4(object.rotation);
        parameters.scale = pack_vector4(object.scale);
        parameters.slope = pack_vector4(object.slope);
        parameters.tint = object.color;
        parameters.specular = pack_color4(object.specular, object.shininess);
        parameters.options = {0, 0, 0, 1};
        update_uniform(object_offset + i, parameters);
    }
    ObjectUniform parameters;
    parameters.options = {1, 1, 0, 0};
    update_uniform(grid_index, parameters);
    parameters.options = {0, 1, 1, 0};
    update_uniform(point_marker_index, parameters);
    parameters.options = {0, 1, 2, 0};
    update_uniform(spot_marker_index, parameters);
    parameters.options = {0, 1, 3, 0};
    update_uniform(cone_index, parameters);
    parameters.options = {0, 0, 0, 0};
    parameters.position_phase = {0, -1.35f, 0, 0};
    parameters.scale = {10, 0.2f, 10, 0};
    parameters.specular = {0.15f, 0.15f, 0.15f, 32};
    update_uniform(floor_index, parameters);
    check_vk_result(
        vmaFlushAllocation(context.allocator, object_uniform_buffer.allocation, 0,
                           (state.objects.size() + object_offset) * object_uniform_stride),
        "Flush dynamic uniforms");
    const auto& lights = state.lighting;
    SceneUniform scene_data{pack_vector4(state.camera_target, state.distance),
                            {state.yaw, state.pitch, state.roll, state.projection == 1 ? 1.f : 0.f},
                            {state.field_of_view_degrees, state.orthographic_height,
                             static_cast<float>(width) / std::max(1U, extent.height), 0.1f},
                            {100, static_cast<float>(state.animation_time_seconds),
                             static_cast<float>(std::fmod(state.rotation_angle, 360.0)), 0},
                            {state.radius, state.height, state.vertical_frequency, 0},
                            pack_color4(lights.ambient, lights.ambient_intensity),
                            pack_vector4(lights.directional.direction),
                            pack_color4(lights.directional.color, lights.directional.enabled
                                                                      ? lights.directional.intensity
                                                                      : 0.f),
                            {static_cast<uint32_t>(lights.points.size()),
                             static_cast<uint32_t>(lights.spots.size()), 0, 0},
                            {state.shadow_area, state.shadow_distance, state.shadow_far, state.shadow_pcf ? 1.f : 0.f},
                            pack_vector4(state.shadow_center),
                            {state.sun_shadows && lights.directional.enabled ? 1.f : 0.f,
                             state.spot_shadows && !lights.spots.empty() ? 1.f : 0.f, 0, 0}};
    std::memcpy(scene_buffer.mapped, &scene_data, sizeof(scene_data));
    check_vk_result(
        vmaFlushAllocation(context.allocator, scene_buffer.allocation, 0, sizeof(scene_data)),
        "Flush scene");
    std::vector<PointLightUniform> points;
    for (const auto& light : lights.points)
        points.push_back({pack_vector4(light.position), pack_color4(light.color, light.intensity)});
    std::vector<SpotLightUniform> spots;
    for (const auto& light : lights.spots)
        spots.push_back({pack_vector4(light.position),
                         pack_color4(light.color, light.intensity),
                         pack_vector4(light.direction),
                         {light.inner_angle, light.outer_angle, 0, 0},
                         pack_vector4(light.rotation)});
    // Empty vectors still bind a valid zeroed element; counts prevent access to it.
    if (points.empty())
        points.push_back({});
    if (spots.empty())
        spots.push_back({});
    upload_host_buffer(point_buffer, point_capacity, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                       points.data(), points.size() * sizeof(PointLightUniform));
    upload_host_buffer(spot_buffer, spot_capacity, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, spots.data(),
                       spots.size() * sizeof(SpotLightUniform));
    write_descriptor(scene_descriptor_set, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, point_buffer,
                     points.size() * sizeof(PointLightUniform));
    write_descriptor(scene_descriptor_set, 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, spot_buffer,
                     spots.size() * sizeof(SpotLightUniform));
    const auto command_buffer = frame.command_buffer;
    check_vk_result(vkResetCommandBuffer(command_buffer, 0), "Reset frame");
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check_vk_result(vkBeginCommandBuffer(command_buffer, &begin), "Begin frame");

    for (uint32_t map = 0; map < shadow_resources.maps.size(); ++map) {
        begin_shadow_pass(shadow_resources, map, command_buffer);
        VkViewport shadow_viewport{0, 0, float(shadow_resolution), float(shadow_resolution), 0, 1};
        VkRect2D shadow_scissor{{0, 0}, {shadow_resolution, shadow_resolution}};
        vkCmdSetViewport(command_buffer, 0, 1, &shadow_viewport);
        vkCmdSetScissor(command_buffer, 0, 1, &shadow_scissor);
        vkCmdSetDepthBias(command_buffer, state.shadow_bias, 0, state.shadow_slope_bias);
        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_pipeline);
        vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 0, 1,
                                &scene_descriptor_set, 0, nullptr);
        vkCmdPushConstants(command_buffer, pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT,
                           sizeof(TexturePushConstants), sizeof(map), &map);
        const VkDeviceSize vertex_offset = 0;
        vkCmdBindVertexBuffers(command_buffer, 0, 1, &vertices.handle, &vertex_offset);
        vkCmdBindIndexBuffer(command_buffer, indices.handle, 0, VK_INDEX_TYPE_UINT16);
        if (scene_data.shadow_options[map] > 0.5f) {
            if (lights.floor) {
                bind_model(command_buffer, floor_index);
                vkCmdDrawIndexed(command_buffer, 36, 1, 0, 0, 0);
            }
            for (std::size_t i = 0; i < state.objects.size(); ++i) {
                bind_model(command_buffer, object_offset + i);
                vkCmdDrawIndexed(command_buffer, 36, 1, 0, 0, 0);
            }
        }
        end_shadow_pass(shadow_resources, map, command_buffer);
    }
    VkClearValue clear[2]{};
    clear[0].color = {{0.025f, 0.04f, 0.065f, 1}};
    clear[1].depthStencil = {1, 0};
    VkRenderPassBeginInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    pass.renderPass = context.render_pass;
    pass.framebuffer = frame.framebuffer;
    pass.renderArea.extent = extent;
    pass.clearValueCount = 2;
    pass.pClearValues = clear;
    vkCmdBeginRenderPass(command_buffer, &pass, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport viewport{static_cast<float>(left),          0, static_cast<float>(width),
                        static_cast<float>(extent.height), 0, 1};
    VkRect2D scissor{{static_cast<int32_t>(left), 0}, {width, extent.height}};
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 0, 1,
                            &scene_descriptor_set, 0, nullptr);
    VkDeviceSize offset = 0;
    if (state.grid) {
        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, line_pipeline);
        vkCmdBindVertexBuffers(command_buffer, 0, 1, &grid.handle, &offset);
        bind_model(command_buffer, grid_index);
        vkCmdDraw(command_buffer, grid_vertices, 1, 0, 0);
    }
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, solid_pipeline);
    vkCmdBindVertexBuffers(command_buffer, 0, 1, &vertices.handle, &offset);
    vkCmdBindIndexBuffer(command_buffer, indices.handle, 0, VK_INDEX_TYPE_UINT16);
    if (lights.floor) {
        bind_model(command_buffer, floor_index, 3, false, 8);
        vkCmdDrawIndexed(command_buffer, 36, 1, 0, 0, 0);
    }
    for (std::size_t i = 0; i < state.objects.size(); ++i) {
        const auto& object = state.objects[i];
        bind_model(command_buffer, object_offset + i, object.material, object.animated_texture,
                   object.texture_scale);
        vkCmdDrawIndexed(command_buffer, 36, 1, 0, 0, 0);
    }
    if (lights.show_sources) {
        if (!lights.points.empty()) {
            bind_model(command_buffer, point_marker_index);
            vkCmdBindVertexBuffers(command_buffer, 0, 1, &marker_buffer.handle, &offset);
            vkCmdDraw(command_buffer, sphere_vertex_count,
                      static_cast<uint32_t>(lights.points.size()), 0, 0);
        }
        if (!lights.spots.empty()) {
            bind_model(command_buffer, spot_marker_index);
            vkCmdBindVertexBuffers(command_buffer, 0, 1, &vertices.handle, &offset);
            vkCmdDrawIndexed(command_buffer, 36, static_cast<uint32_t>(lights.spots.size()), 0, 0,
                             0);
            if (lights.show_cones) {
                bind_model(command_buffer, cone_index);
                vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, line_pipeline);
                vkCmdBindVertexBuffers(command_buffer, 0, 1, &cone_buffer.handle, &offset);
                vkCmdDraw(command_buffer, cone_vertex_count,
                          static_cast<uint32_t>(lights.spots.size()), 0, 0);
            }
        }
    }
    vkCmdEndRenderPass(command_buffer);
    check_vk_result(vkEndCommandBuffer(command_buffer), "End frame");
}
} // namespace application::renderer
