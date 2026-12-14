#include "buffer.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace {
std::array<unsigned char, 16> memory{};
bool fail_flush = false, fail_create = false;
int destroyed = 0;
} // namespace

// Substitute only VMA's allocation API to exercise failure cleanup without a GPU.
extern "C" VkResult vmaCreateBuffer(VmaAllocator, const VkBufferCreateInfo*,
                                    const VmaAllocationCreateInfo*, VkBuffer* buffer,
                                    VmaAllocation* allocation, VmaAllocationInfo* info) {
    if (fail_create)
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    *buffer = reinterpret_cast<VkBuffer>(std::uintptr_t{1});
    *allocation = reinterpret_cast<VmaAllocation>(std::uintptr_t{1});
    info->pMappedData = memory.data();
    return VK_SUCCESS;
}
extern "C" VkResult vmaFlushAllocation(VmaAllocator, VmaAllocation, VkDeviceSize, VkDeviceSize) {
    return fail_flush ? VK_ERROR_MEMORY_MAP_FAILED : VK_SUCCESS;
}
extern "C" void vmaDestroyBuffer(VmaAllocator, VkBuffer, VmaAllocation) {
    ++destroyed;
}

int main() {
    const int data = 42;
    auto allocator = reinterpret_cast<VmaAllocator>(std::uintptr_t{1});
    auto buffer = application::create_host_visible_buffer(allocator, sizeof(data),
                                                          VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, &data);
    if (destroyed != 0)
        return 1;
    application::destroy(allocator, buffer);
    application::destroy(allocator, buffer);
    if (destroyed != 1 || buffer.handle || buffer.allocation || buffer.mapped)
        return 1;
    fail_flush = true;
    try {
        (void)application::create_host_visible_buffer(allocator, sizeof(data),
                                                      VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, &data);
        return 1;
    } catch (const std::runtime_error&) {
    }
    if (destroyed != 2)
        return 1;
    fail_create = true;
    try {
        (void)application::create_host_visible_buffer(allocator, sizeof(data),
                                                      VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, &data);
        return 1;
    } catch (const std::runtime_error&) {
    }
    if (destroyed != 2)
        return 1;
    std::cout << "PASS: successful buffers and allocation/flush failure cleanup\n";
}
