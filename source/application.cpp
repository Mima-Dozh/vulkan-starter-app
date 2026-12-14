#include "application.hpp"
#include "renderer.hpp"
#include "state.hpp"
#include "material.hpp"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

// Scene controls, user interface, camera and animation timing.
namespace application {
namespace {
float texture_time_seconds = 0;
scene::State state;
double previous_time = -1;
void edit_vec3(const char* label, scene::Vec3& vector, float step, float low, float high) {
    float values[] = {vector.x, vector.y, vector.z};
    if (ImGui::DragFloat3(label, values, step, low, high, "%.2f", ImGuiSliderFlags_AlwaysClamp))
        vector = {values[0], values[1], values[2]};
}
void draw_shadow_controls() {
    if (!ImGui::CollapsingHeader("05  Shadows", ImGuiTreeNodeFlags_DefaultOpen)) return;
    ImGui::Checkbox("Sun shadows", &state.sun_shadows);
    ImGui::Checkbox("First spotlight shadows", &state.spot_shadows);
    if (state.lighting.spots.empty()) ImGui::TextDisabled("Add a spotlight in Lighting.");
    ImGui::Checkbox("Smooth edges (3x3 PCF)", &state.shadow_pcf);
    ImGui::SliderFloat("Sun coverage", &state.shadow_area, 4, 40, "%.1f units", ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextDisabled("Coverage: %.1f x %.1f (%.1f square units)", state.shadow_area, state.shadow_area, state.shadow_area * state.shadow_area);
    ImGui::SliderFloat("Depth bias", &state.shadow_bias, 0, 8, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Slope bias", &state.shadow_slope_bias, 0, 8, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextDisabled("2048 x 2048 depth maps / sun + spotlight");
}
void draw_camera_controls() {
    if (!ImGui::CollapsingHeader("01  Camera"))
        return;
    auto camera_position = scene::calculate_camera_position(state);
    const auto previous_camera_position = camera_position;
    edit_vec3("Camera position", camera_position, 0.05f, -40, 40);
    state.camera_target = state.camera_target + (camera_position - previous_camera_position);
    ImGui::SliderFloat("Yaw", &state.yaw, -180, 180);
    ImGui::SliderFloat("Pitch", &state.pitch, -80, 80);
    ImGui::SliderFloat("Roll", &state.roll, -180, 180);
    ImGui::SliderFloat("Distance", &state.distance, 3, 22);
    ImGui::RadioButton("Perspective", &state.projection, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Orthographic", &state.projection, 1);
    if (state.projection == 0)
        ImGui::SliderFloat("FOV", &state.field_of_view_degrees, 20, 90, "%.0f deg",
                           ImGuiSliderFlags_AlwaysClamp);
    else
        ImGui::SliderFloat("View height", &state.orthographic_height, 2, 16, "%.1f",
                           ImGuiSliderFlags_AlwaysClamp);
}
void draw_material_controls(scene::Object& object) {
    const auto materials = get_materials();
    if (object.material < 0 || static_cast<std::size_t>(object.material) >= materials.size())
        throw std::out_of_range("Invalid material index");
    ImGui::Text("Material");
    if (ImGui::BeginCombo("Texture", materials[object.material].name)) {
        for (std::size_t i = 0; i < materials.size(); ++i) {
            if (ImGui::Selectable(materials[i].name, object.material == int(i)))
                object.material = int(i);
        }
        ImGui::EndCombo();
    }
    ImGui::Checkbox("Animated sampling", &object.animated_texture);
    ImGui::SliderFloat("Texture scale", &object.texture_scale, 0.25f, 8, "%.2fx",
                       ImGuiSliderFlags_AlwaysClamp);
    ImGui::ColorEdit3("Albedo tint", object.color.data());
    ImGui::ColorEdit3("Specular color", object.specular.data());
    ImGui::SliderFloat("Shininess", &object.shininess, 1, 256);
}
void draw_objects_controls() {
    if (!ImGui::CollapsingHeader("02  Objects & transform", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    ImGui::Text("Objects: %zu", state.objects.size());
    if (ImGui::Button("Add parallelepiped"))
        state.add_object();
    ImGui::SameLine();
    ImGui::BeginDisabled(state.objects.empty());
    if (ImGui::Button("Delete selected"))
        state.remove_selected_object();
    ImGui::EndDisabled();
    if (state.objects.empty())
        ImGui::TextDisabled("No objects. Add a parallelepiped to begin.");
    else {
        const auto selected_label = "Object " + std::to_string(state.selected_object_index + 1);
        if (ImGui::BeginCombo("Selected object", selected_label.c_str())) {
            for (std::size_t i = 0; i < state.objects.size(); ++i) {
                const auto label = "Object " + std::to_string(i + 1);
                if (ImGui::Selectable(label.c_str(), state.selected_object_index == i))
                    state.selected_object_index = i;
            }
            ImGui::EndCombo();
        }
        auto& object = state.objects[state.selected_object_index];
        edit_vec3("Position", object.position, 0.03f, -8, 8);
        edit_vec3("Rotation", object.rotation, 0.5f, -180, 180);
        edit_vec3("Scale", object.scale, 0.01f, 0.1f, 3);
        float slopes[] = {object.slope.x, object.slope.y, object.slope.z};
        if (ImGui::SliderFloat3("Slope", slopes, 20, 160, "%.0f deg", ImGuiSliderFlags_AlwaysClamp))
            object.slope = {slopes[0], slopes[1], slopes[2]};
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip(
                "Local X / Y / Z inclination, applied in that order. 90 degrees: no inclination.");
        ImGui::TextDisabled("Drag X / Y / Z values to edit.");
        ImGui::Separator();
        draw_material_controls(object);
    }
}
void draw_animation_controls() {
    if (!ImGui::CollapsingHeader("03  Animation"))
        return;
    if (ImGui::Button(state.animation_playing ? "Pause" : "Play", {90, 0}))
        state.animation_playing = !state.animation_playing;
    ImGui::SameLine();
    if (ImGui::Button("Rewind"))
        scene::rewind_animation(state);
    ImGui::SameLine();
    ImGui::TextDisabled("t = %.1f", state.animation_time_seconds);
    ImGui::SliderFloat("Speed", &state.speed, 0, 3, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Radius", &state.radius, 0, 2, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Height", &state.height, 0, 2, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Frequency", &state.vertical_frequency, 1, 5, "%.1f",
                       ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Spin", &state.spin_degrees_per_second, 0, 120, "%.0f deg/s",
                       ImGuiSliderFlags_AlwaysClamp);
}
bool begin_light_panel(const char* id) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, {0.055f, 0.085f, 0.12f, 1});
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6);
    const bool visible =
        ImGui::BeginChild(id, {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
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
    if (!ImGui::CollapsingHeader("04  Lighting"))
        return;
    auto& lights = state.lighting;
    if (ImGui::Button("Directional only")) {
        lights.points.clear();
        lights.spots.clear();
        lights.directional.enabled = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Lighting demo"))
        lights = scene::Lighting{};
    ImGui::ColorEdit3("Ambient color", lights.ambient.data());
    ImGui::SliderFloat("Ambient intensity", &lights.ambient_intensity, 0, 2);
    if (begin_light_panel("Directional panel")) {
        ImGui::Checkbox("Directional light", &lights.directional.enabled);
        if (ImGui::TreeNode("Directional parameters")) {
            edit_vec3("Direction", lights.directional.direction, 0.02f, -1, 1);
            ImGui::ColorEdit3("Color", lights.directional.color.data());
            ImGui::SliderFloat("Intensity", &lights.directional.intensity, 0, 5);
            ImGui::TreePop();
        }
    }
    end_light_panel();
    ImGui::Text("Point lights: %zu", lights.points.size());
    ImGui::BeginDisabled((lights.points.size() + 1) * sizeof(PointLightUniform) > renderer::storage_buffer_limit());
    if (ImGui::Button("Add point"))
        lights.points.push_back(scene::PointLight{});
    ImGui::EndDisabled();
    for (std::size_t i = 0; i < lights.points.size();) {
        ImGui::PushID(static_cast<int>(i));
        bool remove = false;
        if (begin_light_panel("Point panel") && ImGui::TreeNode("Point", "Point %zu", i + 1)) {
            auto& light = lights.points[i];
            edit_vec3("Position", light.position, 0.05f, -20, 20);
            ImGui::ColorEdit3("Color", light.color.data());
            ImGui::SliderFloat("Intensity", &light.intensity, 0, 100);
            remove = ImGui::Button("Remove point");
            ImGui::TreePop();
        }
        end_light_panel();
        ImGui::PopID();
        if (remove)
            lights.points.erase(lights.points.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }
    ImGui::Text("Spot lights: %zu", lights.spots.size());
    ImGui::BeginDisabled((lights.spots.size() + 1) * sizeof(SpotLightUniform) > renderer::storage_buffer_limit());
    if (ImGui::Button("Add spot"))
        lights.spots.push_back(scene::SpotLight{});
    ImGui::EndDisabled();
    for (std::size_t i = 0; i < lights.spots.size();) {
        ImGui::PushID(static_cast<int>(i));
        bool remove = false;
        if (begin_light_panel("Spot panel") && ImGui::TreeNode("Spot", "Spot %zu", i + 1)) {
            auto& light = lights.spots[i];
            edit_vec3("Position", light.position, 0.05f, -20, 20);
            ImGui::SliderFloat("Horizontal rotation", &light.rotation.y, -180, 180, "%.0f deg",
                               ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Rotate around Y in the horizontal XZ plane.");
            ImGui::SliderFloat("Vertical rotation", &light.rotation.x, -180, 180, "%.0f deg",
                               ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Rotate around X in the YZ plane, before horizontal rotation.");
            if (ImGui::Button("Reset rotation"))
                light.rotation = {};
            ImGui::ColorEdit3("Color", light.color.data());
            ImGui::SliderFloat("Intensity", &light.intensity, 0, 150);
            ImGui::SliderFloat("Inner angle", &light.inner_angle, 0, light.outer_angle, "%.1f deg",
                               ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Outer angle", &light.outer_angle, light.inner_angle, 80, "%.1f deg",
                               ImGuiSliderFlags_AlwaysClamp);
            remove = ImGui::Button("Remove spot");
            ImGui::TreePop();
        }
        end_light_panel();
        ImGui::PopID();
        if (remove)
            lights.spots.erase(lights.spots.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }
    ImGui::Checkbox("Show light markers", &lights.show_sources);
    ImGui::Checkbox("Show spotlight cones", &lights.show_cones);
    ImGui::Checkbox("Lit floor", &lights.floor);
    ImGui::Checkbox("Ground grid", &state.grid);
}
} // namespace

bool initialize() {
    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    style.WindowPadding = {18, 12};
    style.FramePadding = {8, 3};
    style.ItemSpacing = {8, 5};
    style.FrameRounding = 4;
    style.GrabRounding = 4;
    style.Colors[ImGuiCol_WindowBg] = {0.01f, 0.015f, 0.02f, 1};
    style.Colors[ImGuiCol_FrameBg] = {0.1f, 0.15f, 0.2f, 1};
    style.Colors[ImGuiCol_Button] = {0.1f, 0.3f, 0.4f, 1};
    style.Colors[ImGuiCol_ButtonHovered] = {0.15f, 0.45f, 0.55f, 1};
    style.Colors[ImGuiCol_CheckMark] = {0.4f, 0.9f, 0.9f, 1};
    auto& imgui_io = ImGui::GetIO();
    imgui_io.IniFilename = nullptr;
    return renderer::initialize(state.objects.size());
}

void shutdown() { renderer::shutdown(); }

void update(double time) {
    const double delta_seconds = previous_time < 0 ? 0 : std::clamp(time - previous_time, 0.0, 0.1);
    previous_time = time;
    scene::advance_animation(state, delta_seconds);
    texture_time_seconds = static_cast<float>(time);
    auto& imgui_io = ImGui::GetIO();
    state.panel_width = std::min(350.0f, imgui_io.DisplaySize.x * 0.43f);
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({state.panel_width, imgui_io.DisplaySize.y});
    ImGui::Begin("Lab controls", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextColored({0.38f, 0.82f, 0.91f, 1}, "COMPUTER GRAPHICS / LAB 04");
    ImGui::Text("SHADOW MAPPING");
    ImGui::TextDisabled("Variant 03  /  Vulkan");
    ImGui::PushItemWidth(-100);

    draw_camera_controls();
    draw_objects_controls();
    draw_animation_controls();
    draw_lighting_controls();
    draw_shadow_controls();
    if (ImGui::Button("Reset scene"))
        state = scene::State{};
    ImGui::PopItemWidth();
    ImGui::End();
    if (!imgui_io.WantCaptureMouse && imgui_io.MousePos.x > state.panel_width) {
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            state.yaw = std::remainder(state.yaw + imgui_io.MouseDelta.x * 0.35f, 360.0f);
            state.pitch = std::clamp(state.pitch + imgui_io.MouseDelta.y * 0.3f, -80.0f, 80.0f);
        }
        state.distance = std::clamp(state.distance - imgui_io.MouseWheel * 0.5f, 3.0f, 22.0f);
        if (state.projection == 1)
            state.orthographic_height =
                std::clamp(state.orthographic_height - imgui_io.MouseWheel * 0.35f, 2.0f, 16.0f);
    }
    if (!imgui_io.WantCaptureKeyboard && ImGui::IsKeyPressed(ImGuiKey_Space))
        state.animation_playing = !state.animation_playing;
    auto* overlay = ImGui::GetForegroundDrawList();
    overlay->AddText({state.panel_width + 24, 22}, IM_COL32(170, 192, 215, 255),
                     state.projection == 0 ? "PERSPECTIVE / 3D SCENE" : "ORTHOGRAPHIC / 3D SCENE");
    overlay->AddText({state.panel_width + 24, imgui_io.DisplaySize.y - 30},
                     IM_COL32(132, 154, 176, 255),
                     "Drag: orbit camera    Scroll: zoom    Space: play / pause");
}
void render(const graphics::internal::FrameData& frame) {
    renderer::render(frame, state, ImGui::GetIO().DisplaySize.x, texture_time_seconds);
}
} // namespace application
