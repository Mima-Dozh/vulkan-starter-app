// Separate GPU integration harness: production main.cpp stays unchanged.
#include "../source/application.cpp"
#include "../source/renderer.cpp"
#include "shadow_capture.hpp"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <backends/imgui_impl_glfw.h>
int main() {
    glfwInitVulkanLoader(vkGetInstanceProcAddr);
    if (!glfwInit())
        return 1;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    auto* window = glfwCreateWindow(960, 640, "Lab 4 GPU test", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    ImGui::CreateContext();
    ImGui_ImplGlfw_InitForVulkan(window, true);
    bool graphics_ready = graphics::internal::initialize(window);
    bool ready = graphics_ready && application::initialize();
    int status = ready ? 0 : 1;
    if (ready) {
        try {
            auto require = [](bool ok, const char* message) {
                if (!ok)
                    throw std::runtime_error(message);
            };
            for (auto* buffer :
                 {&application::renderer::vertices, &application::renderer::indices, &application::renderer::grid}) {
                VkMemoryPropertyFlags flags{};
                vmaGetAllocationMemoryProperties(graphics::internal::context.allocator,
                                                 buffer->allocation, &flags);
                require((flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0,
                        "geometry not device-local");
                require(!buffer->mapped, "geometry unexpectedly CPU-mapped");
            }
            shadow_test::run();
            for (int frame = 0; frame < 100; ++frame) {
                auto& state = application::state;
                if (frame == 10)
                    for (int i = 0; i < 80; ++i)
                        state.add_object();
                if (frame == 20) {
                    state.lighting.points.resize(20);
                    state.lighting.spots.resize(20);
                }
                if (frame == 30)
                    state.lighting.points.clear();
                if (frame == 40) {
                    state.lighting.spots.clear();
                    state.lighting.directional.enabled = false;
                    state.lighting.ambient_intensity = 0;
                }
                if (frame == 50) {
                    state.objects.clear();
                    state.selected_object_index = 0;
                }
                if (frame == 60)
                    state.add_object();
                if (frame == 70) {
                    state = scene::State{};
                    state.projection = 1;
                    state.lighting.show_sources = false;
                }
                if (frame == 80) {
                    state = scene::State{};
                    graphics::internal::resize(960, 640);
                }
                for (std::size_t i = 0; i < state.objects.size(); ++i) {
                    state.objects[i].material =
                        int((frame / 10 + i) % application::get_materials().size());
                    state.objects[i].animated_texture = (i % 2) == 0;
                    state.objects[i].texture_scale = 0.5f + float(i % 4);
                }
                glfwPollEvents();
                ImGui_ImplGlfw_NewFrame();
                ImGui::NewFrame();
                application::update(frame / 30.0);
                ImGui::Render();
                const auto data = graphics::internal::prepare();
                application::render(data);
                graphics::internal::submitAndPresent();
            }
            require(application::get_material_descriptor_sets().size() ==
                        application::get_materials().size(),
                    "descriptor sets grow with model count");
            require(application::renderer::object_uniform_capacity >= 83,
                    "dynamic uniform growth not exercised");
            std::cout << "PASS: 100 GPU frames, all materials, animation, buffer growth, empty "
                         "scene, dark scene, resize\n";
        } catch (const std::exception& e) {
            std::cerr << e.what() << '\n';
            status = 1;
        }
        application::shutdown();
    }
    if (graphics_ready)
        graphics::internal::shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return status;
}
