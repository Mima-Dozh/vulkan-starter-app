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
#include <limits>

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <iostream>
#include <cstdlib>

// CG Lab #2, variant 3: rendering, user interface, camera and animation.
// Drag over the scene to orbit, scroll to zoom, Space to pause/resume.
namespace application {
namespace {
auto& context=graphics::internal::context;
void check(VkResult r,const char* operation) {
    if(r!=VK_SUCCESS)throw std::runtime_error(std::string(operation)+": VkResult "+std::to_string(r));
}
Buffer vertices,grid,scene_buffer,point_buffer,spot_buffer,marker_buffer,cone_buffer;
VkDeviceSize point_capacity=0,spot_capacity=0,marker_capacity=0,cone_capacity=0;
VkDeviceSize storage_limit=0;
VkDescriptorSet scene_set{};
VkDescriptorSetLayout scene_layout{};
constexpr std::size_t grid_index=0, floor_index=1, marker_index=2, object_offset=3;
std::vector<Buffer> uniforms;
std::vector<VkDescriptorSet> sets;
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
        {1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(scene::Vertex,color)},
        {2,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(scene::Vertex,normal)}};
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount=1; input.pVertexBindingDescriptions=&binding;
    input.vertexAttributeDescriptionCount=3; input.pVertexAttributeDescriptions=attributes;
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
void write_descriptor(VkDescriptorSet set,uint32_t binding,VkDescriptorType type,const Buffer& buffer,VkDeviceSize bytes) {
    VkDescriptorBufferInfo info{buffer.handle,0,bytes};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet=set; write.dstBinding=binding; write.descriptorCount=1;
    write.descriptorType=type; write.pBufferInfo=&info;
    vkUpdateDescriptorSets(context.device,1,&write,0,nullptr);
}
void upload(Buffer& buffer,VkDeviceSize& capacity,VkBufferUsageFlags usage,const void* data,VkDeviceSize bytes) {
    const auto needed=std::max<VkDeviceSize>(16,bytes);
    if(usage==VK_BUFFER_USAGE_STORAGE_BUFFER_BIT && needed>storage_limit)
        throw std::runtime_error("Lights exceed device maxStorageBufferRange");
    if(needed>capacity) {
        auto replacement=create_buffer(context.allocator,needed,usage);
        destroy(context.allocator,buffer); buffer=replacement; capacity=needed;
    }
    if(bytes)std::memcpy(buffer.mapped,data,static_cast<std::size_t>(bytes));
    check(vmaFlushAllocation(context.allocator,buffer.allocation,0,needed),"Flush dynamic buffer");
}
// Called only after the previous frame's fence has completed.
void ensure_object_capacity(std::size_t object_count) {
    if(object_count>std::numeric_limits<uint32_t>::max()-object_offset-1)
        throw std::length_error("Too many objects for Vulkan descriptors");
    const auto needed=object_count+object_offset;
    if(needed<=sets.size())return;
    const auto capacity=std::max(needed,std::min(sets.size()*2,
        static_cast<std::size_t>(std::numeric_limits<uint32_t>::max()-1)));
    std::vector<Buffer> replacement(capacity);
    std::vector<VkDescriptorSet> new_sets(capacity);
    std::vector<VkDescriptorSetLayout> layouts(capacity,set_layout);
    VkDescriptorPool new_pool{};
    VkDescriptorSet new_scene{};
    try {
        VkDescriptorPoolSize sizes[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,static_cast<uint32_t>(capacity+1)},
                                    {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2}};
        VkDescriptorPoolCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        info.maxSets=static_cast<uint32_t>(capacity+1); info.poolSizeCount=2; info.pPoolSizes=sizes;
        check(vkCreateDescriptorPool(context.device,&info,nullptr,&new_pool),"Grow descriptor pool");
        VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocation.descriptorPool=new_pool; allocation.descriptorSetCount=static_cast<uint32_t>(capacity);
        allocation.pSetLayouts=layouts.data();
        check(vkAllocateDescriptorSets(context.device,&allocation,new_sets.data()),"Allocate object descriptors");
        for(std::size_t i=0;i<capacity;++i) {
            replacement[i]=create_buffer(context.allocator,sizeof(Uniform),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
            write_descriptor(new_sets[i],0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,replacement[i],sizeof(Uniform));
        }
        allocation.descriptorSetCount=1; allocation.pSetLayouts=&scene_layout;
        check(vkAllocateDescriptorSets(context.device,&allocation,&new_scene),"Allocate scene descriptor");
        write_descriptor(new_scene,0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,scene_buffer,sizeof(SceneUniform));
    } catch(...) {
        if(new_pool)vkDestroyDescriptorPool(context.device,new_pool,nullptr);
        for(auto& buffer:replacement)destroy(context.allocator,buffer);
        throw;
    }
    if(pool)vkDestroyDescriptorPool(context.device,pool,nullptr);
    for(auto& buffer:uniforms)destroy(context.allocator,buffer);
    pool=new_pool; scene_set=new_scene;
    uniforms.swap(replacement); sets.swap(new_sets);
}
void update_uniform(std::size_t index,const scene::Mat4& model,std::array<float,4> tint,
                    bool vertex_colors,bool unlit=false,std::array<float,4> specular={1,1,1,64}) {
    Uniform u{model,tint,specular,{vertex_colors?1.0f:0.0f,unlit?1.0f:0.0f,0,0}};
    std::memcpy(uniforms[index].mapped,&u,sizeof(u));
    check(vmaFlushAllocation(context.allocator,uniforms[index].allocation,0,sizeof(u)),"Flush uniform");
}
Float4 vector4(scene::Vec3 v,float w=0) { return {v.x,v.y,v.z,w}; }
Float4 color4(std::array<float,3> c,float w) { return {c[0],c[1],c[2],w}; }

scene::State state;
double previous_time=-1;
void edit_vec3(const char* label,scene::Vec3& v,float step,float low,float high) {
    float values[]={v.x,v.y,v.z};
    if(ImGui::DragFloat3(label,values,step,low,high,"%.2f",ImGuiSliderFlags_AlwaysClamp))
        v={values[0],values[1],values[2]};
}
void draw_camera_controls() {
    if(!ImGui::CollapsingHeader("01  Camera"))return;
    auto eye=scene::camera_position(state); const auto old_eye=eye;
    edit_vec3("Camera position",eye,0.05f,-40,40);
    state.camera_target=state.camera_target+(eye-old_eye);
    ImGui::SliderFloat("Yaw",&state.yaw,-180,180);
    ImGui::SliderFloat("Pitch",&state.pitch,-80,80);
    ImGui::SliderFloat("Roll",&state.roll,-180,180);
    ImGui::SliderFloat("Distance",&state.distance,3,22);
    ImGui::RadioButton("Perspective",&state.projection,0); ImGui::SameLine();
    ImGui::RadioButton("Orthographic",&state.projection,1);
    if(state.projection==0)ImGui::SliderFloat("FOV",&state.fov,20,90,"%.0f deg",ImGuiSliderFlags_AlwaysClamp);
    else ImGui::SliderFloat("View height",&state.ortho_height,2,16,"%.1f",ImGuiSliderFlags_AlwaysClamp);
}
void draw_objects_controls() {
    if(!ImGui::CollapsingHeader("02  Objects & transform"))return;
    ImGui::Text("Objects: %zu",state.objects.size());
    if(ImGui::Button("Add parallelepiped"))state.add_object();
    ImGui::SameLine();
    ImGui::BeginDisabled(state.objects.empty());
    if(ImGui::Button("Delete selected"))state.remove_selected_object();
    ImGui::EndDisabled();
    if(state.objects.empty())ImGui::TextDisabled("No objects. Add a parallelepiped to begin.");
    else {
        const auto selected_label="Object "+std::to_string(state.selected+1);
        if(ImGui::BeginCombo("Selected object",selected_label.c_str())) {
            for(std::size_t i=0;i<state.objects.size();++i) {
                const auto label="Object "+std::to_string(i+1);
                if(ImGui::Selectable(label.c_str(),state.selected==i))state.selected=i;
            }
            ImGui::EndCombo();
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
        ImGui::Separator();
        ImGui::Text("Material");
        ImGui::ColorEdit3("Albedo",object.color.data());
        ImGui::ColorEdit3("Specular color",object.specular.data());
        ImGui::SliderFloat("Shininess",&object.shininess,1,256);
    }
}
void draw_animation_controls() {
    if(!ImGui::CollapsingHeader("03  Animation"))return;
    if(ImGui::Button(state.playing?"Pause":"Play",{90,0}))state.playing=!state.playing;
    ImGui::SameLine(); if(ImGui::Button("Rewind"))scene::rewind_animation(state);
    ImGui::SameLine(); ImGui::TextDisabled("t = %.1f",state.animation_time);
    ImGui::SliderFloat("Speed",&state.speed,0,3,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Radius",&state.radius,0,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Height",&state.height,0,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Frequency",&state.frequency,1,5,"%.1f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Spin",&state.spin,0,120,"%.0f deg/s",ImGuiSliderFlags_AlwaysClamp);
}
bool begin_light_panel(const char* id) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg,{0.055f,0.085f,0.12f,1});
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,6);
    const bool visible=ImGui::BeginChild(id,{0,0},
        ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY);
    ImGui::PushItemWidth(-100);
    return visible;
}
void end_light_panel() {
    ImGui::PopItemWidth();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}
void draw_lighting_controls() {
    if(!ImGui::CollapsingHeader("04  Lighting"))return;
    auto& lights=state.lighting;
    if(ImGui::Button("Directional only")) { lights.points.clear(); lights.spots.clear(); lights.directional.enabled=true; }
    ImGui::SameLine(); if(ImGui::Button("Lighting demo"))lights=scene::Lighting{};
    ImGui::ColorEdit3("Ambient color",lights.ambient.data());
    ImGui::SliderFloat("Ambient intensity",&lights.ambient_intensity,0,2);
    if(begin_light_panel("Directional panel")) {
        ImGui::Checkbox("Directional light",&lights.directional.enabled);
        if(ImGui::TreeNode("Directional parameters")) {
            edit_vec3("Direction",lights.directional.direction,0.02f,-1,1);
            ImGui::ColorEdit3("Color",lights.directional.color.data());
            ImGui::SliderFloat("Intensity",&lights.directional.intensity,0,5);
            ImGui::TreePop();
        }
    }
    end_light_panel();
    ImGui::Text("Point lights: %zu",lights.points.size());
    ImGui::BeginDisabled((lights.points.size()+1)*sizeof(PointUniform)>storage_limit);
    if(ImGui::Button("Add point"))lights.points.push_back(scene::PointLight{});
    ImGui::EndDisabled();
    for(std::size_t i=0;i<lights.points.size();) {
        ImGui::PushID(static_cast<int>(i)); bool remove=false;
        if(begin_light_panel("Point panel") && ImGui::TreeNode("Point","Point %zu",i+1)) {
            auto& light=lights.points[i];
            edit_vec3("Position",light.position,0.05f,-20,20);
            ImGui::ColorEdit3("Color",light.color.data());
            ImGui::SliderFloat("Intensity",&light.intensity,0,100);
            remove=ImGui::Button("Remove point"); ImGui::TreePop();
        }
        end_light_panel();
        ImGui::PopID();
        if(remove)lights.points.erase(lights.points.begin()+static_cast<std::ptrdiff_t>(i)); else ++i;
    }
    ImGui::Text("Spot lights: %zu",lights.spots.size());
    ImGui::BeginDisabled((lights.spots.size()+1)*sizeof(SpotUniform)>storage_limit);
    if(ImGui::Button("Add spot"))lights.spots.push_back(scene::SpotLight{});
    ImGui::EndDisabled();
    for(std::size_t i=0;i<lights.spots.size();) {
        ImGui::PushID(static_cast<int>(i)); bool remove=false;
        if(begin_light_panel("Spot panel") && ImGui::TreeNode("Spot","Spot %zu",i+1)) {
            auto& light=lights.spots[i];
            edit_vec3("Position",light.position,0.05f,-20,20);
            ImGui::SliderFloat("Horizontal rotation",&light.rotation.y,-180,180,"%.0f deg",ImGuiSliderFlags_AlwaysClamp);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Rotate around Y in the horizontal XZ plane.");
            ImGui::SliderFloat("Vertical rotation",&light.rotation.x,-180,180,"%.0f deg",ImGuiSliderFlags_AlwaysClamp);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Rotate around X in the YZ plane, before horizontal rotation.");
            if(ImGui::Button("Reset rotation"))light.rotation={};
            ImGui::ColorEdit3("Color",light.color.data());
            ImGui::SliderFloat("Intensity",&light.intensity,0,150);
            ImGui::SliderFloat("Inner angle",&light.inner_angle,0,light.outer_angle,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Outer angle",&light.outer_angle,light.inner_angle,80,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
            remove=ImGui::Button("Remove spot"); ImGui::TreePop();
        }
        end_light_panel();
        ImGui::PopID();
        if(remove)lights.spots.erase(lights.spots.begin()+static_cast<std::ptrdiff_t>(i)); else ++i;
    }
    ImGui::Checkbox("Show light markers",&lights.show_sources);
    ImGui::Checkbox("Show spotlight cones",&lights.show_cones);
    ImGui::Checkbox("Lit floor",&lights.floor);
    ImGui::Checkbox("Ground grid",&state.grid);
}
} // namespace
bool initialize() {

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
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(context.physical_device,&properties);
        storage_limit=properties.limits.maxStorageBufferRange;
        std::vector<scene::Vertex> lines;
        for(int i=-10;i<=10;++i) {
            float p=i*0.5f;
            scene::Vec3 c=i==0?scene::Vec3{0.22f,0.34f,0.43f}:scene::Vec3{0.12f,0.18f,0.23f};
            lines.push_back({{p,-1.24f,-5},c}); lines.push_back({{p,-1.24f,5},c});
            lines.push_back({{-5,-1.24f,p},c}); lines.push_back({{5,-1.24f,p},c});
        }
        grid_vertices=static_cast<uint32_t>(lines.size());
        grid=create_buffer(context.allocator,lines.size()*sizeof(scene::Vertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,lines.data());
        VkDescriptorSetLayoutBinding binding{0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layout.bindingCount=1; layout.pBindings=&binding;
        check(vkCreateDescriptorSetLayout(context.device,&layout,nullptr,&set_layout),"Create descriptor layout");
        VkDescriptorSetLayoutBinding scene_bindings[]={
            {0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {2,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
        layout.bindingCount=3; layout.pBindings=scene_bindings;
        check(vkCreateDescriptorSetLayout(context.device,&layout,nullptr,&scene_layout),"Create scene layout");
        scene_buffer=create_buffer(context.allocator,sizeof(SceneUniform),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        ensure_object_capacity(state.objects.size());
        const VkDescriptorSetLayout pipeline_sets[]={scene_layout,set_layout};
        VkPipelineLayoutCreateInfo pipeline_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pipeline_info.setLayoutCount=2; pipeline_info.pSetLayouts=pipeline_sets;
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
    vkDestroyDescriptorSetLayout(context.device,scene_layout,nullptr); scene_layout={};
    for(auto& u:uniforms)destroy(context.allocator,u);
    uniforms.clear(); sets.clear(); scene_set={};
    destroy(context.allocator,vertices); destroy(context.allocator,scene_buffer);
    destroy(context.allocator,point_buffer); destroy(context.allocator,spot_buffer);
    destroy(context.allocator,marker_buffer); destroy(context.allocator,cone_buffer);
    point_capacity=spot_capacity=marker_capacity=cone_capacity=0; destroy(context.allocator,grid);
}
void update(double time) {
    const double dt=previous_time<0?0:std::clamp(time-previous_time,0.0,0.1);
    previous_time=time;
    scene::advance_animation(state,dt);
    static unsigned smoke_frame=0;
    if(std::getenv("CG_SMOKE_TEST")) {
        ++smoke_frame;
        if(smoke_frame==15) { state.lighting.points.clear(); state.lighting.spots.clear(); }
        if(smoke_frame==30) { state.lighting.points.resize(20); state.lighting.spots.resize(20);
            for(int i=0;i<40;++i)state.add_object(); }
        if(smoke_frame==45) {
            state.lighting=scene::Lighting{}; state.lighting.spots[0].inner_angle=25;
            state.lighting.spots[0].outer_angle=25; state.lighting.spots[0].direction={0,0,0};
            state.objects[0].scale={1.8f,0.5f,1.2f}; state.objects[0].slope={60,80,100};
        }
        if(smoke_frame==60) { state.projection=1; state.roll=20; state.lighting.show_sources=false; }
        if(smoke_frame==65)while(!state.objects.empty())state.remove_selected_object();
        if(smoke_frame==70)state.add_object();
        if(smoke_frame==75)state=scene::State{};
    }
    auto& io=ImGui::GetIO();
    state.panel_width=std::min(350.0f,io.DisplaySize.x*0.43f);
    ImGui::SetNextWindowPos({0,0});
    ImGui::SetNextWindowSize({state.panel_width,io.DisplaySize.y});
    ImGui::Begin("Lab controls",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|
        ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextColored({0.38f,0.82f,0.91f,1},"COMPUTER GRAPHICS / LAB 02");
    ImGui::Text("CAMERA & LIGHTING");
    ImGui::TextDisabled("Variant 03  /  Vulkan");
    ImGui::PushItemWidth(-100);

    draw_camera_controls();
    draw_objects_controls();
    draw_animation_controls();
    draw_lighting_controls();
    ImGui::Checkbox("Procedural vertex colors",&state.vertex_colors);
    if(ImGui::Button("Reset scene"))state=scene::State{};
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
    ensure_object_capacity(state.objects.size());
    const float display_width=ImGui::GetIO().DisplaySize.x;
    // prepare() has already waited for the previous frame's fence: host writes are safe.
    const auto extent=context.swapchain_extent;
    const auto left=static_cast<uint32_t>(std::clamp(state.panel_width/std::max(display_width,1.0f),0.0f,0.75f)*extent.width);
    const auto width=std::max(1U,extent.width-left);
    const auto vp=scene::projection(state,static_cast<float>(width)/std::max(1U,extent.height))*scene::view(state);
    for(std::size_t i=0;i<state.objects.size();++i) {
        const auto& o=state.objects[i];
        update_uniform(object_offset+i,scene::model(state,i),o.color,state.vertex_colors,false,color4(o.specular,o.shininess));
    }
    update_uniform(grid_index,scene::Mat4::identity(),{1,1,1,1},true,true);
    update_uniform(marker_index,scene::Mat4::identity(),{1,1,1,1},true,true);
    update_uniform(floor_index,scene::translation({0,-1.35f,0})*scene::scaling({10,0.2f,10}),
                   {0.32f,0.36f,0.42f,1},false,false,{0.15f,0.15f,0.15f,32});
    const auto& lights=state.lighting;
    SceneUniform scene_data{vp,vector4(scene::camera_position(state),state.projection==1?1.f:0.f),
        vector4(scene::normalized(state.camera_target-scene::camera_position(state))),
        color4(lights.ambient,lights.ambient_intensity),vector4(scene::light_direction(lights.directional.direction)),
        color4(lights.directional.color,lights.directional.enabled?lights.directional.intensity:0.f),
        {static_cast<uint32_t>(lights.points.size()),static_cast<uint32_t>(lights.spots.size()),0,0}};
    std::memcpy(scene_buffer.mapped,&scene_data,sizeof(scene_data));
    check(vmaFlushAllocation(context.allocator,scene_buffer.allocation,0,sizeof(scene_data)),"Flush scene");
    std::vector<PointUniform> points;
    for(const auto& light:lights.points)points.push_back({vector4(light.position),color4(light.color,light.intensity)});
    std::vector<SpotUniform> spots;
    for(const auto& light:lights.spots)spots.push_back({vector4(light.position),color4(light.color,light.intensity),
        vector4(scene::spot_direction(light)),
        {std::cos(scene::radians(light.inner_angle)),std::cos(scene::radians(light.outer_angle)),0,0}});
    // Empty vectors still bind a valid zeroed element; counts prevent access to it.
    if(points.empty())points.push_back({});
    if(spots.empty())spots.push_back({});
    upload(point_buffer,point_capacity,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,points.data(),points.size()*sizeof(PointUniform));
    upload(spot_buffer,spot_capacity,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,spots.data(),spots.size()*sizeof(SpotUniform));
    write_descriptor(scene_set,1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,point_buffer,points.size()*sizeof(PointUniform));
    write_descriptor(scene_set,2,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,spot_buffer,spots.size()*sizeof(SpotUniform));
    const auto markers=scene::light_markers(lights),cones=scene::light_cones(lights);
    upload(marker_buffer,marker_capacity,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,markers.data(),markers.size()*sizeof(scene::Vertex));
    upload(cone_buffer,cone_capacity,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,cones.data(),cones.size()*sizeof(scene::Vertex));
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
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,0,1,&scene_set,0,nullptr);
    VkDeviceSize offset=0;
    if(state.grid) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,line_pipeline);
        vkCmdBindVertexBuffers(cmd,0,1,&grid.handle,&offset);
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,1,1,&sets[grid_index],0,nullptr);
        vkCmdDraw(cmd,grid_vertices,1,0,0);
    }
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,solid_pipeline);
    vkCmdBindVertexBuffers(cmd,0,1,&vertices.handle,&offset);
    if(lights.floor) {
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,1,1,&sets[floor_index],0,nullptr);
        vkCmdDraw(cmd,36,1,0,0);
    }
    for(std::size_t i=0;i<state.objects.size();++i) {
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,1,1,&sets[object_offset+i],0,nullptr);
        vkCmdDraw(cmd,36,1,0,0);
    }
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_layout,1,1,&sets[marker_index],0,nullptr);
    if(!markers.empty()) {
        vkCmdBindVertexBuffers(cmd,0,1,&marker_buffer.handle,&offset);
        vkCmdDraw(cmd,static_cast<uint32_t>(markers.size()),1,0,0);
    }
    if(!cones.empty()) {
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,line_pipeline);
        vkCmdBindVertexBuffers(cmd,0,1,&cone_buffer.handle,&offset);
        vkCmdDraw(cmd,static_cast<uint32_t>(cones.size()),1,0,0);
    }
    vkCmdEndRenderPass(cmd);
    check(vkEndCommandBuffer(cmd),"End frame");
}
} // namespace application
