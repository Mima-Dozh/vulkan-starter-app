#include "gpu_resources.hpp"
#include "gpu_upload_internal.hpp"
#include "graphics_internal.hpp"
#include <stdexcept>
#include <string>

namespace application {
namespace {
auto& context = graphics::internal::context;
void check_vk_result(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + ": " + std::to_string(result));
}
Buffer create_device_local_buffer(VkDeviceSize size, VkBufferUsageFlags usage) {
    Buffer result;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo allocation{};
    allocation.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    allocation.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    check_vk_result(vmaCreateBuffer(context.allocator, &info, &allocation, &result.handle,
                                    &result.allocation, nullptr),
                    "Create GPU buffer");
    return result;
}
} // namespace
Buffer upload_device_local_buffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage) {
    auto staging_buffer =
        create_host_visible_buffer(context.allocator, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, data);
    Buffer result{};
    try {
        result = create_device_local_buffer(size, usage);
        internal::execute_upload_and_wait([&](VkCommandBuffer command_buffer) {
            VkBufferCopy copy{0, 0, size};
            vkCmdCopyBuffer(command_buffer, staging_buffer.handle, result.handle, 1, &copy);
            VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
            vkCmdPipelineBarrier(command_buffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1, &barrier, 0, nullptr, 0,
                                 nullptr);
        });
    } catch (...) {
        destroy(context.allocator, result);
        destroy(context.allocator, staging_buffer);
        throw;
    }
    destroy(context.allocator, staging_buffer);
    return result;
}
} // namespace application
