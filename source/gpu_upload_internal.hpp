#pragma once
#include <vulkan/vulkan_core.h>
#include <functional>

// Shared implementation detail of GPU buffer and texture loading.
namespace application::internal {
void execute_upload_and_wait(const std::function<void(VkCommandBuffer)>& record_commands);
}
