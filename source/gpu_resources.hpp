#pragma once
#include "buffer.hpp"

namespace application {
Buffer upload_device_local_buffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage);
}
