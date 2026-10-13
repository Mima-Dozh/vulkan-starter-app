#include "buffer.hpp"
#include <cstring>
#include <stdexcept>
#include <string>

namespace application {
namespace {
void check(VkResult result,const char* operation) {
    if(result!=VK_SUCCESS)
        throw std::runtime_error(std::string(operation)+": VkResult "+std::to_string(result));
}
}

Buffer create_buffer(VmaAllocator allocator,VkDeviceSize size,VkBufferUsageFlags usage,const void* data) {
    Buffer result;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size=size; info.usage=usage; info.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    VmaAllocationCreateInfo alloc{};
    alloc.usage=VMA_MEMORY_USAGE_AUTO;
    alloc.flags=VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT|VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VmaAllocationInfo mapped{};
    check(vmaCreateBuffer(allocator,&info,&alloc,&result.handle,&result.allocation,&mapped),"Create buffer");
    result.mapped=mapped.pMappedData;
    try {
        if(data) {
            std::memcpy(result.mapped,data,static_cast<std::size_t>(size));
            check(vmaFlushAllocation(allocator,result.allocation,0,size),"Flush buffer");
        }
    } catch(...) {
        destroy(allocator,result);
        throw;
    }
    return result;
}
void destroy(VmaAllocator allocator,Buffer& b) {
    if(b.handle)vmaDestroyBuffer(allocator,b.handle,b.allocation);
    b={};
}

} // namespace application
