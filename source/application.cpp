#include "application.hpp"
#include "state.hpp"
#include "config.hpp"
#include "graphics_internal.hpp"
#include "vertex.hpp"
#include "buffer.hpp"
#include "uniform.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <iostream>

// CG Lab #1, variant 3: rendering, user interface, camera and animation.
// Drag over the scene to orbit, scroll to zoom, Space to pause/resume.
namespace application {
namespace {
auto& context=graphics::internal::context;
void check(VkResult r,const char* operation) {
    if(r!=VK_SUCCESS)throw std::runtime_error(std::string(operation)+": VkResult "+std::to_string(r));
}
Buffer vertices,indices,grid;
constexpr uint32_t grid_index=config::max_objects;
constexpr uint32_t descriptor_count=grid_index+1; // Objects plus the ground grid.
std::array<Buffer,descriptor_count> uniforms{};
std::array<VkDescriptorSet,descriptor_count> sets{};
VkDescriptorSetLayout set_layout{};
VkDescriptorPool pool{};
VkPipelineLayout pipeline_layout{};
VkPipeline solid_pipeline{},line_pipeline{};
uint32_t grid_vertices=0;
// Shader paths come from CMake, so launching from another directory also works.
VkShaderModule load_shader(const char* name) {
    const auto path=std::filesystem::path(CG_SHADER_DIR)/name;
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file)throw std::runtime_error("Cannot open shader: "+path.string());
    const std::streamoff size=file.tellg();
    if(size<20 || size%sizeof(uint32_t)!=0)
        throw std::runtime_error("Invalid SPIR-V size: "+path.string());
    std::vector<uint32_t> code(static_cast<std::size_t>(size)/sizeof(uint32_t));
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(code.data()),size) || code[0]!=0x07230203)
        throw std::runtime_error("Invalid SPIR-V shader: "+path.string());
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize=code.size()*sizeof(uint32_t); info.pCode=code.data();
    VkShaderModule module{};
    check(vkCreateShaderModule(context.device,&info,nullptr,&module),"Create shader");
    return module;
}
VkPipeline make_pipeline(VkShaderModule vert,VkShaderModule frag,VkPrimitiveTopology topology) {
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType=stages[1].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT; stages[0].module=vert; stages[0].pName="main";
    stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module=frag; stages[1].pName="main";
    VkVertexInputBindingDescription binding{0,sizeof(scene::Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attributes[]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(scene::Vertex,position)},
        {1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(scene::Vertex,color)}};
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount=1; input.pVertexBindingDescriptions=&binding;
    input.vertexAttributeDescriptionCount=2; input.pVertexAttributeDescriptions=attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology=topology;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount=viewport.scissorCount=1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode=VK_POLYGON_MODE_FILL; raster.cullMode=VK_CULL_MODE_NONE;
    raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE; raster.lineWidth=1;
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable=VK_TRUE; depth.depthWriteEnable=VK_TRUE; depth.depthCompareOp=VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState attachment{};
    attachment.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount=1; blend.pAttachments=&attachment;
    VkDynamicState dynamic_states[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount=2; dynamic.pDynamicStates=dynamic_states;
    VkGraphicsPipelineCreateInfo pipeline{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipeline.stageCount=2; pipeline.pStages=stages; pipeline.pVertexInputState=&input;
    pipeline.pInputAssemblyState=&assembly; pipeline.pViewportState=&viewport;
    pipeline.pRasterizationState=&raster; pipeline.pMultisampleState=&samples;
    pipeline.pDepthStencilState=&depth; pipeline.pColorBlendState=&blend; pipeline.pDynamicState=&dynamic;
    pipeline.layout=pipeline_layout; pipeline.renderPass=context.render_pass;
    VkPipeline result{};
    check(vkCreateGraphicsPipelines(context.device,VK_NULL_HANDLE,1,&pipeline,nullptr,&result),"Create scene pipeline");
    return result;
}
void update_uniform(std::size_t index,const scene::Mat4& mvp,std::array<float,4> tint,bool vertex_colors) {
    Uniform u{mvp,tint,{vertex_colors?1.0f:0.0f,0,0,0}};
    std::memcpy(uniforms[index].mapped,&u,sizeof(u));
    check(vmaFlushAllocation(context.allocator,uniforms[index].allocation,0,sizeof(u)),"Flush uniform");
}

scene::State state;
double previous_time=-1;
void heading(const char* text) {
    ImGui::Spacing();
    ImGui::TextColored({0.38f,0.82f,0.91f,1},"%s",text);
    ImGui::Separator();
}
void edit_vec3(const char* label,scene::Vec3& v,float step,float low,float high) {
    float values[]={v.x,v.y,v.z};
    if(ImGui::DragFloat3(label,values,step,low,high,"%.2f",ImGuiSliderFlags_AlwaysClamp))
        v={values[0],values[1],values[2]};
}
} // namespace
bool initialize() {
    const int object_count=2; // Initial number of objects: 1 to config::max_objects.
    state.count=std::clamp(object_count,1,static_cast<int>(state.objects.size()));

    ImGui::StyleColorsDark();
    auto& style=ImGui::GetStyle();
    style.WindowPadding={18,12}; style.FramePadding={8,3};
    style.ItemSpacing={8,5}; style.FrameRounding=4; style.GrabRounding=4;
    style.Colors[ImGuiCol_WindowBg]={0.01f,0.015f,0.02f,1};
    style.Colors[ImGuiCol_FrameBg]={0.1f,0.15f,0.2f,1};
    style.Colors[ImGuiCol_Button]={0.1f,0.3f,0.4f,1};
    style.Colors[ImGuiCol_ButtonHovered]={0.15f,0.45f,0.55f,1};
    style.Colors[ImGuiCol_CheckMark]={0.4f,0.9f,0.9f,1};
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;
    try {
        const auto mesh=scene::parallelepiped();
        vertices=create_buffer(context.allocator,sizeof(mesh),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,mesh.data());
        indices=create_buffer(context.allocator,sizeof(scene::triangles),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,scene::triangles.data());
        std::vector<scene::Vertex> lines;
        for(int i=-10;i<=10;++i) {
            float p=i*0.5f;
            scene::Vec3 c=i==0?scene::Vec3{0.22f,0.34f,0.43f}:scene::Vec3{0.12f,0.18f,0.23f};
            lines.push_back({{p,-1.25f,-5},c}); lines.push_back({{p,-1.25f,5},c});
            lines.push_back({{-5,-1.25f,p},c}); lines.push_back({{5,-1.25f,p},c});
        }
        grid_vertices=static_cast<uint32_t>(lines.size());
        grid=create_buffer(context.allocator,lines.size()*sizeof(scene::Vertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,lines.data());
        VkDescriptorSetLayoutBinding binding{0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layout.bindingCount=1; layout.pBindings=&binding;
        check(vkCreateDescriptorSetLayout(context.device,&layout,nullptr,&set_layout),"Create descriptor layout");
        VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,descriptor_count};
        VkDescriptorPoolCreateInfo descriptor_pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        descriptor_pool.maxSets=descriptor_count; descriptor_pool.poolSizeCount=1; descriptor_pool.pPoolSizes=&size;
        check(vkCreateDescriptorPool(context.device,&descriptor_pool,nullptr,&pool),"Create descriptor pool");
        std::array<VkDescriptorSetLayout,descriptor_count> layouts{};
        layouts.fill(set_layout);
        VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocation.descriptorPool=pool; allocation.descriptorSetCount=descriptor_count; allocation.pSetLayouts=layouts.data();
        check(vkAllocateDescriptorSets(context.device,&allocation,sets.data()),"Allocate descriptors");
        for(std::size_t i=0;i<sets.size();++i) {
            uniforms[i]=create_buffer(context.allocator,sizeof(Uniform),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
            VkDescriptorBufferInfo buffer{uniforms[i].handle,0,sizeof(Uniform)};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet=sets[i]; write.dstBinding=0; write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; write.pBufferInfo=&buffer;
            vkUpdateDescriptorSets(context.device,1,&write,0,nullptr);
        }
        VkPipelineLayoutCreateInfo pipeline_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pipeline_info.setLayoutCount=1; pipeline_info.pSetLayouts=&set_layout;
        check(vkCreatePipelineLayout(context.device,&pipeline_info,nullptr,&pipeline_layout),"Create pipeline layout");
        VkShaderModule vert=load_shader("scene.vert.spv"),frag{};
        try {
            frag=load_shader("scene.frag.spv");
            solid_pipeline=make_pipeline(vert,frag,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
            line_pipeline=make_pipeline(vert,frag,VK_PRIMITIVE_TOPOLOGY_LINE_LIST);
        } catch(...) {
            vkDestroyShaderModule(context.device,vert,nullptr);
            if(frag)vkDestroyShaderModule(context.device,frag,nullptr);
            throw;
        }
        vkDestroyShaderModule(context.device,vert,nullptr); vkDestroyShaderModule(context.device,frag,nullptr);
        return true;
    } catch(const std::exception& error) {
        shutdown();
        std::cerr<<error.what()<<'\n';
        return false;
    } catch(...) {
        shutdown();
        throw;
    }
}
void shutdown() {
    if(!context.device)return;
    vkDeviceWaitIdle(context.device);
    vkDestroyPipeline(context.device,solid_pipeline,nullptr); solid_pipeline={};
    vkDestroyPipeline(context.device,line_pipeline,nullptr); line_pipeline={};
    vkDestroyPipelineLayout(context.device,pipeline_layout,nullptr); pipeline_layout={};
    vkDestroyDescriptorPool(context.device,pool,nullptr); pool={};
    vkDestroyDescriptorSetLayout(context.device,set_layout,nullptr); set_layout={};
    for(auto& u:uniforms)destroy(context.allocator,u);
    destroy(context.allocator,vertices); destroy(context.allocator,indices); destroy(context.allocator,grid);
}
void update(double time) {
    const double dt=previous_time<0?0:std::clamp(time-previous_time,0.0,0.1);
    previous_time=time;
    scene::advance_animation(state,dt);
    auto& io=ImGui::GetIO();
    state.panel_width=std::min(350.0f,io.DisplaySize.x*0.43f);
    ImGui::SetNextWindowPos({0,0});
    ImGui::SetNextWindowSize({state.panel_width,io.DisplaySize.y});
    ImGui::Begin("Lab controls",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|
        ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextColored({0.38f,0.82f,0.91f,1},"COMPUTER GRAPHICS / LAB 01");
    ImGui::Text("PARALLELEPIPED");
    ImGui::TextDisabled("Variant 03  /  Vulkan");
    ImGui::PushItemWidth(-100);
    heading("01  Projection");
    ImGui::RadioButton("Perspective",&state.projection,0); ImGui::SameLine();
    ImGui::RadioButton("Orthographic",&state.projection,1);
    if(state.projection==0)ImGui::SliderFloat("FOV",&state.fov,20,90,"%.0f deg",ImGuiSliderFlags_AlwaysClamp);
    else ImGui::SliderFloat("View height",&state.ortho_height,2,16,"%.1f",ImGuiSliderFlags_AlwaysClamp);
    heading("02  Objects & transform");
    ImGui::SliderInt("Count",&state.count,1,config::max_objects,"%d",ImGuiSliderFlags_AlwaysClamp);
    state.count=std::clamp(state.count,1,config::max_objects);
    state.selected=std::clamp(state.selected,0,state.count-1);
    for(int i=0;i<state.count;++i) {
        if(i%3!=0)ImGui::SameLine();
        char label[20]; std::snprintf(label,sizeof(label),"Object %d",i+1);
        if(ImGui::RadioButton(label,state.selected==i))state.selected=i;
    }
    auto& object=state.objects[state.selected];
    edit_vec3("Position",object.position,0.03f,-8,8);
    edit_vec3("Rotation",object.rotation,0.5f,-180,180);
    edit_vec3("Scale",object.scale,0.01f,0.1f,3);
    float slopes[]={object.slope.x,object.slope.y,object.slope.z};
    if(ImGui::SliderFloat3("Slope",slopes,20,160,"%.0f deg",ImGuiSliderFlags_AlwaysClamp))
        object.slope={slopes[0],slopes[1],slopes[2]};
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Local X / Y / Z inclination, applied in that order. 90 degrees: no inclination.");
    ImGui::TextDisabled("Drag X / Y / Z values to edit.");
    heading("03  Animation");
    if(ImGui::Button(state.playing?"Pause":"Play",{90,0}))state.playing=!state.playing;
    ImGui::SameLine(); if(ImGui::Button("Rewind"))scene::rewind_animation(state);
    ImGui::SameLine(); ImGui::TextDisabled("t = %.1f",state.animation_time);
    ImGui::SliderFloat("Speed",&state.speed,0,3,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Radius",&state.radius,0,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Height",&state.height,0,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Frequency",&state.frequency,1,5,"%.1f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Spin",&state.spin,0,120,"%.0f deg/s",ImGuiSliderFlags_AlwaysClamp);
    if(ImGui::CollapsingHeader("Camera & scene")) {
        ImGui::SliderFloat("Yaw",&state.yaw,-180,180,"%.0f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Pitch",&state.pitch,-80,80,"%.0f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Distance",&state.distance,3,22,"%.1f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::Checkbox("Ground grid",&state.grid);
        if(ImGui::Button("Reset scene"))state=scene::State{};
    }
    heading("04  Color");
    ImGui::ColorEdit3("Tint",object.color.data(),ImGuiColorEditFlags_Float);
    ImGui::Checkbox("Procedural vertex colors",&state.vertex_colors);
    ImGui::PopItemWidth(); ImGui::End();
    if(!io.WantCaptureMouse && io.MousePos.x>state.panel_width) {
        if(ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            state.yaw=std::remainder(state.yaw+io.MouseDelta.x*0.35f,360.0f);
            state.pitch=std::clamp(state.pitch+io.MouseDelta.y*0.3f,-80.0f,80.0f);
        }
        state.distance=std::clamp(state.distance-io.MouseWheel*0.5f,3.0f,22.0f);
        if(state.projection==1)state.ortho_height=std::clamp(state.ortho_height-io.MouseWheel*0.35f,2.0f,16.0f);
    }
    if(!io.WantCaptureKeyboard && ImGui::IsKeyPressed(ImGuiKey_Space))state.playing=!state.playing;
    auto* overlay=ImGui::GetForegroundDrawList();
    overlay->AddText({state.panel_width+24,22},IM_COL32(170,192,215,255),
        state.projection==0?"PERSPECTIVE / 3D SCENE":"ORTHOGRAPHIC / 3D SCENE");
    overlay->AddText({state.panel_width+24,io.DisplaySize.y-30},IM_COL32(132,154,176,255),
        "Drag: orbit camera    Scroll: zoom    Space: play / pause");
}
void render(const graphics::internal::FrameData& frame) {
    if(!frame.command_buffer || !frame.framebuffer)
        throw std::runtime_error("Cannot render an invalid frame");
    state.count=std::clamp(state.count,1,config::max_objects);
    const float display_width=ImGui::GetIO().DisplaySize.x;
    // prepare() has already waited for the previous frame's fence: host writes are safe.
    const auto extent=context.swapchain_extent;
    const auto left=static_cast<uint32_t>(std::clamp(state.panel_width/std::max(display_width,1.0f),0.0f,0.75f)*extent.width);
    const auto width=std::max(1U,extent.width-left);
    const auto vp=scene::projection(state,static_cast<float>(width)/std::max(1U,extent.height))*scene::view(state);
    for(int i=0;i<state.count;++i)update_uniform(i,vp*scene::model(state,i),state.objects[i].color,state.vertex_colors);
    update_uniform(grid_index,vp,{1,1,1,1},true);
    const auto cmd=frame.command_buffer;
    check(vkResetCommandBuffer(cmd,0),"Reset frame");
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(cmd,&begin),"Begin frame");
    VkClearValue clear[2]{};
    clear[0].color={{0.025f,0.04f,0.065f,1}}; clear[1].depthStencil={1,0};
    VkRenderPassBeginInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    pass.renderPass=context.render_pass; pass.framebuffer=frame.framebuffer;
    pass.renderArea.extent=extent; pass.clearValueCount=2; pass.pClearValues=clear;
    vkCmdBeginRenderPass(cmd,&pass,VK_SUBPASS_CONTENTS_INLINE);
    VkViewport viewport{static_cast<float>(left),0,static_cast<float>(width),static_cast<float>(extent.height),0,1};
    VkRect2D scissor{{static_cast<int32_t>(left),0},{width,extent.height}};
    vkCmdSetViewport(cmd,0,1,&viewport); vkCmdSetScissor(cmd,0,1,&scissor);
    VkDeviceSize offset=0;
    if(state.grid) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,line_pipeline);
        vkCmdBindVertexBuffers(cmd,0,1,&grid.handle,&offset);
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&sets[grid_index],0,nullptr);
        vkCmdDraw(cmd,grid_vertices,1,0,0);
    }
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,solid_pipeline);
    vkCmdBindVertexBuffers(cmd,0,1,&vertices.handle,&offset);
    vkCmdBindIndexBuffer(cmd,indices.handle,0,VK_INDEX_TYPE_UINT16);
    for(int i=0;i<state.count;++i) {
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&sets[i],0,nullptr);
        vkCmdDrawIndexed(cmd,static_cast<uint32_t>(scene::triangles.size()),1,0,0,0);
    }
    vkCmdEndRenderPass(cmd);
    check(vkEndCommandBuffer(cmd),"End frame");
}
} // namespace application
