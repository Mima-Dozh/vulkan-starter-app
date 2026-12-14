#include "gpu_upload.hpp"
#include "gpu_upload_internal.hpp"
#include "graphics_internal.hpp"
#include <stdexcept>
#include <string>

namespace application {
namespace {
auto& context = graphics::internal::context;
VkCommandPool upload_command_pool{};
void check_vk_result(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + ": " + std::to_string(result));
}
} // namespace
void initialize_upload_context() {
    VkCommandPoolCreateInfo info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    info.queueFamilyIndex = context.graphics_queue_index;
    check_vk_result(vkCreateCommandPool(context.device, &info, nullptr, &upload_command_pool),
                    "Create upload pool");
}
void shutdown_upload_context() {
    if (upload_command_pool)
        vkDestroyCommandPool(context.device, upload_command_pool, nullptr);
    upload_command_pool = {};
}
void internal::execute_upload_and_wait(
    const std::function<void(VkCommandBuffer)>& record_commands) {
    VkCommandBuffer command_buffer{};
    VkCommandBufferAllocateInfo allocation{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocation.commandPool = upload_command_pool;
    allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocation.commandBufferCount = 1;
    check_vk_result(vkAllocateCommandBuffers(context.device, &allocation, &command_buffer),
                    "Allocate upload command");
    VkFence fence{};
    try {
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check_vk_result(vkBeginCommandBuffer(command_buffer, &begin), "Begin upload");
        record_commands(command_buffer);
        check_vk_result(vkEndCommandBuffer(command_buffer), "End upload");
        VkFenceCreateInfo info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        check_vk_result(vkCreateFence(context.device, &info, nullptr, &fence),
                        "Create upload fence");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command_buffer;
        check_vk_result(vkQueueSubmit(context.graphics_queue, 1, &submit, fence), "Submit upload");
        check_vk_result(vkWaitForFences(context.device, 1, &fence, VK_TRUE, UINT64_MAX),
                        "Wait for upload");
    } catch (...) {
        vkDeviceWaitIdle(context.device);
        if (fence)
            vkDestroyFence(context.device, fence, nullptr);
        vkFreeCommandBuffers(context.device, upload_command_pool, 1, &command_buffer);
        throw;
    }
    vkDestroyFence(context.device, fence, nullptr);
    vkFreeCommandBuffers(context.device, upload_command_pool, 1, &command_buffer);
}
} // namespace application
