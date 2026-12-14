cmake_minimum_required(VERSION 3.20)
include(FetchContent)

project(vulkan-starter-app LANGUAGES C CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(${PROJECT_NAME}
    source/main.cpp
    source/graphics_internal.cpp
    source/application.cpp
    source/renderer.cpp
    source/vec3.cpp
    source/vertex.cpp
    source/state.cpp
    source/buffer.cpp
    source/material.cpp
    source/gpu_resources.cpp
    source/gpu_upload.cpp
    source/shadow.cpp
    source/texture.cpp
)

if(LINUX)
	target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
elseif(APPLE)
	target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
elseif(WIN32)
	if(MSVC)
		target_compile_options(${PROJECT_NAME} PRIVATE /W4 /wd4201)
		target_link_options(${PROJECT_NAME} PRIVATE /subsystem:windows /entry:mainCRTStartup)
	else()
		target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
		target_link_options(${PROJECT_NAME} PRIVATE -mwindows)
	endif()
	target_compile_definitions(${PROJECT_NAME} PRIVATE -D_USE_MATH_DEFINES)
else()
	message(FATAL_ERROR "${CMAKE_SYSTEM_NAME} is not supported")
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD_REQUIRED TRUE CXX_STANDARD 20)

FetchContent_Declare(
	glfw
	GIT_REPOSITORY https://github.com/glfw/glfw.git
	GIT_TAG 3.5.1
)

FetchContent_Declare(
	vk-bootstrap
	GIT_REPOSITORY https://github.com/charles-lunarg/vk-bootstrap.git
	GIT_TAG v1.4.321
)

FetchContent_Declare(
	VulkanMemoryAllocator
	GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
	GIT_TAG v3.4.0
)

FetchContent_Declare(
	imgui
	GIT_REPOSITORY https://github.com/ocornut/imgui.git
	GIT_TAG v1.92.9
)

find_package(Vulkan REQUIRED)

set(GLFW_LIBRARY_TYPE STATIC)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_BUILD_DOCS OFF)

FetchContent_MakeAvailable(
	glfw
	vk-bootstrap
	VulkanMemoryAllocator
	imgui
)

target_link_libraries(${PROJECT_NAME} PRIVATE
	glfw
	Vulkan::Vulkan
	vk-bootstrap::vk-bootstrap
	GPUOpen::VulkanMemoryAllocator
)

target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE third_party/stb)
target_include_directories(${PROJECT_NAME} PRIVATE ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_sources(${PROJECT_NAME} PRIVATE
	${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
	${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
	${imgui_SOURCE_DIR}/imgui.cpp
	${imgui_SOURCE_DIR}/imgui_draw.cpp
	${imgui_SOURCE_DIR}/imgui_tables.cpp
	${imgui_SOURCE_DIR}/imgui_widgets.cpp
	${imgui_SOURCE_DIR}/imgui_demo.cpp
)

# Compile GLSL into the build directory and rebuild when a shader changes.
find_program(GLSLC_EXECUTABLE NAMES glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
set(SHADER_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shaders")
set(SHADER_BINARIES)
foreach(SHADER scene.vert scene.frag shadow.vert)
    set(SHADER_BINARY "${SHADER_DIRECTORY}/${SHADER}.spv")
    set(SHADER_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/shaders/uniforms.glsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/transforms.glsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/light_sources.glsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow_transforms.glsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadows.glsl")
    if(SHADER STREQUAL "scene.frag")
        list(APPEND SHADER_INCLUDES
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/material.glsl"
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/lighting.glsl")
    endif()
    add_custom_command(
        OUTPUT "${SHADER_BINARY}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_DIRECTORY}"
        COMMAND "${GLSLC_EXECUTABLE}" --target-env=vulkan1.1
                "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER}" -o "${SHADER_BINARY}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER}" ${SHADER_INCLUDES}
        COMMENT "Compiling ${SHADER}"
        VERBATIM
    )
    list(APPEND SHADER_BINARIES "${SHADER_BINARY}")
endforeach()
add_custom_target(shaders DEPENDS ${SHADER_BINARIES})
add_dependencies(${PROJECT_NAME} shaders)
target_compile_definitions(${PROJECT_NAME} PRIVATE CG_SHADER_DIR="${SHADER_DIRECTORY}" CG_TEXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/textures")

include(CTest)
if(BUILD_TESTING)
    add_executable(animation_continuity_test
        tests/animation_continuity.cpp
        source/state.cpp
        tests/support/state_reference.cpp
        source/vec3.cpp
    )
    target_include_directories(animation_continuity_test PRIVATE source)
    target_compile_features(animation_continuity_test PRIVATE cxx_std_20)
    add_test(NAME animation_continuity COMMAND animation_continuity_test)
    add_executable(buffer_failure_test tests/buffer_failure.cpp source/buffer.cpp)
    target_include_directories(buffer_failure_test PRIVATE source)
    target_compile_features(buffer_failure_test PRIVATE cxx_std_20)
    target_link_libraries(buffer_failure_test PRIVATE Vulkan::Vulkan GPUOpen::VulkanMemoryAllocator)
    add_test(NAME buffer_failure COMMAND buffer_failure_test)
    add_executable(edge_angle_test tests/edge_angle.cpp source/state.cpp tests/support/state_reference.cpp source/vec3.cpp)
    target_include_directories(edge_angle_test PRIVATE source)
    target_compile_features(edge_angle_test PRIVATE cxx_std_20)
    add_test(NAME edge_angle COMMAND edge_angle_test)
endif()

if(BUILD_TESTING)
    add_executable(lighting_test tests/lighting.cpp tests/support/lighting_reference.cpp source/vertex.cpp
        source/state.cpp tests/support/state_reference.cpp source/vec3.cpp)
    target_include_directories(lighting_test PRIVATE source)
    target_compile_features(lighting_test PRIVATE cxx_std_20)
    add_test(NAME lighting COMMAND lighting_test)
endif()

if(BUILD_TESTING)
    add_executable(texture_mapping_test tests/texture_mapping.cpp source/vertex.cpp source/vec3.cpp)
    target_include_directories(texture_mapping_test PRIVATE source)
    target_include_directories(texture_mapping_test SYSTEM PRIVATE third_party/stb)
    target_compile_features(texture_mapping_test PRIVATE cxx_std_20)
    target_compile_definitions(texture_mapping_test PRIVATE CG_TEXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/textures")
    add_test(NAME texture_mapping COMMAND texture_mapping_test)

    # Opt-in GPU integration test requires a graphical session and a Vulkan device.
    option(CG_BUILD_RENDER_TEST "Build the Vulkan rendering integration test" OFF)
    if(CG_BUILD_RENDER_TEST)
        get_target_property(RENDER_SOURCES ${PROJECT_NAME} SOURCES)
        list(REMOVE_ITEM RENDER_SOURCES source/main.cpp source/application.cpp source/renderer.cpp)
        add_executable(render_smoke_test tests/render_smoke.cpp ${RENDER_SOURCES})
        target_include_directories(render_smoke_test PRIVATE source ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
        target_include_directories(render_smoke_test SYSTEM PRIVATE third_party/stb)
        target_compile_features(render_smoke_test PRIVATE cxx_std_20)
        target_compile_definitions(render_smoke_test PRIVATE CG_SHADER_DIR="${SHADER_DIRECTORY}" CG_TEXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/textures")
        target_link_libraries(render_smoke_test PRIVATE glfw Vulkan::Vulkan vk-bootstrap::vk-bootstrap GPUOpen::VulkanMemoryAllocator)
        add_dependencies(render_smoke_test shaders)
    endif()
endif()
