#pragma once

#include <vulkan/vulkan_core.h>
#include <vk_mem_alloc.h>

namespace application {

struct Buffer {
    VkBuffer handle{};
    VmaAllocation allocation{};
    void* mapped{};
};

Buffer create_host_visible_buffer(VmaAllocator allocator, VkDeviceSize size,
                                  VkBufferUsageFlags usage, const void* data = nullptr);
void destroy(VmaAllocator allocator, Buffer& buffer);

} // namespace application
