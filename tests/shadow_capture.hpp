#pragma once
// Included by the GPU harness after application.cpp. Render to a private framebuffer
// and read back pixels: verifies actual shadows rather than only successful submission.
namespace shadow_test {
using namespace application;
using application::renderer::context;
using application::renderer::check_vk_result;
struct Target {
    Texture color, depth;
    Buffer readback;
    VkFramebuffer framebuffer{};
    VkCommandPool pool{};
    VkCommandBuffer command{};
    ~Target() {
        vkDeviceWaitIdle(context.device);
        vkDestroyCommandPool(context.device, pool, nullptr);
        vkDestroyFramebuffer(context.device, framebuffer, nullptr);
        destroy(context.allocator, readback);
        destroy(depth);
        destroy(color);
    }
    void create_image(Texture& texture, VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect) {
        VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        image.imageType = VK_IMAGE_TYPE_2D;
        image.extent = {context.swapchain_extent.width, context.swapchain_extent.height, 1};
        image.format = format;
        image.mipLevels = image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.usage = usage;
        VmaAllocationCreateInfo allocation{};
        allocation.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        check_vk_result(vmaCreateImage(context.allocator, &image, &allocation, &texture.image, &texture.allocation, nullptr), "Test image");
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = texture.image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = format;
        view.subresourceRange = {aspect, 0, 1, 0, 1};
        check_vk_result(vkCreateImageView(context.device, &view, nullptr, &texture.view), "Test image view");
    }
    void initialize() {
        VkFormat depth_format = VK_FORMAT_UNDEFINED;
        for (auto format : {VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT}) {
            VkFormatProperties properties{};
            vkGetPhysicalDeviceFormatProperties(context.physical_device, format, &properties);
            if (properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
                depth_format = format;
                break;
            }
        }
        create_image(color, context.swapchain_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
        create_image(depth, depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
        VkImageView views[] = {color.view, depth.view};
        VkFramebufferCreateInfo framebuffer_info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebuffer_info.renderPass = context.render_pass;
        framebuffer_info.attachmentCount = 2;
        framebuffer_info.pAttachments = views;
        framebuffer_info.width = context.swapchain_extent.width;
        framebuffer_info.height = context.swapchain_extent.height;
        framebuffer_info.layers = 1;
        check_vk_result(vkCreateFramebuffer(context.device, &framebuffer_info, nullptr, &framebuffer), "Test framebuffer");
        VkCommandPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool_info.queueFamilyIndex = context.graphics_queue_index;
        pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        check_vk_result(vkCreateCommandPool(context.device, &pool_info, nullptr, &pool), "Test command pool");
        VkCommandBufferAllocateInfo command_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        command_info.commandPool = pool;
        command_info.commandBufferCount = 1;
        command_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        check_vk_result(vkAllocateCommandBuffers(context.device, &command_info, &command), "Test command buffer");
        readback = create_host_visible_buffer(context.allocator,
            VkDeviceSize(context.swapchain_extent.width) * context.swapchain_extent.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    }
    void submit() {
        VkSubmitInfo info{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        info.commandBufferCount = 1;
        info.pCommandBuffers = &command;
        check_vk_result(vkQueueSubmit(context.graphics_queue, 1, &info, VK_NULL_HANDLE), "Test submit");
        check_vk_result(vkQueueWaitIdle(context.graphics_queue), "Test wait");
    }
    std::vector<unsigned char> capture(const char* filename) {
        render({framebuffer, command});
        submit();
        check_vk_result(vkResetCommandBuffer(command, 0), "Test reset");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        check_vk_result(vkBeginCommandBuffer(command, &begin), "Test begin readback");
        VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.image = color.image;
        barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &barrier);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {context.swapchain_extent.width, context.swapchain_extent.height, 1};
        vkCmdCopyImageToBuffer(command, color.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.handle, 1, &copy);
        VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
        host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        host.srcQueueFamilyIndex = host.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        host.buffer = readback.handle;
        host.size = VK_WHOLE_SIZE;
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                             0, 0, nullptr, 1, &host, 0, nullptr);
        check_vk_result(vkEndCommandBuffer(command), "Test end readback");
        submit();
        check_vk_result(vmaInvalidateAllocation(context.allocator, readback.allocation, 0, VK_WHOLE_SIZE), "Test invalidate");
        const auto size = std::size_t(copy.imageExtent.width) * copy.imageExtent.height * 4;
        auto* data = static_cast<unsigned char*>(readback.mapped);
        std::vector<unsigned char> pixels(data, data + size);
        if (context.swapchain_format == VK_FORMAT_B8G8R8A8_SRGB || context.swapchain_format == VK_FORMAT_B8G8R8A8_UNORM) {
            for (std::size_t i = 0; i < size; i += 4) std::swap(pixels[i], pixels[i + 2]);
        } else if (context.swapchain_format != VK_FORMAT_R8G8B8A8_SRGB && context.swapchain_format != VK_FORMAT_R8G8B8A8_UNORM) {
            throw std::runtime_error("Unsupported test readback pixel format");
        }
        if (filename) {
            std::ofstream file(filename, std::ios::binary);
            file << "P6\n" << copy.imageExtent.width << ' ' << copy.imageExtent.height << "\n255\n";
            for (std::size_t i = 0; i < size; i += 4) file.write(reinterpret_cast<const char*>(pixels.data() + i), 3);
        }
        return pixels;
    }
};
void check_shadow_pixels(const std::vector<unsigned char>& lit, const std::vector<unsigned char>& shaded, const char* name) {
    std::size_t darker = 0, brighter = 0;
    for (std::size_t i = 0; i < lit.size(); i += 4) {
        int delta = 0;
        for (int c = 0; c < 3; ++c) delta += int(lit[i + c]) - int(shaded[i + c]);
        if (delta > 20) ++darker;
        if (delta < -3) ++brighter;
    }
    std::cout << name << ": " << darker << " shadowed pixels; " << brighter << " unexpectedly brighter pixels\n";
    if (darker < 100 || brighter > 10) throw std::runtime_error("Shadow image comparison failed");
}
void run() {
    vkDeviceWaitIdle(context.device);
    Target target;
    target.initialize();
    state = scene::State{};
    state.panel_width = 0;
    state.grid = false;
    state.lighting.show_sources = false;
    state.lighting.points.clear();
    state.lighting.spots.clear();
    for (auto& object : state.objects) object.animated_texture = false;
    state.sun_shadows = false;
    auto lit = target.capture("/tmp/lab4-sun-off.ppm");
    state.sun_shadows = true;
    auto shaded = target.capture("/tmp/lab4-sun-on.ppm");
    check_shadow_pixels(lit, shaded, "Sun");
    state.lighting.directional.enabled = false;
    scene::SpotLight spot;
    spot.position = {-3, 6, 4};
    spot.direction = {3, -6, -4};
    spot.inner_angle = 30;
    spot.outer_angle = 40;
    spot.intensity = 100;
    state.lighting.spots = {spot};
    state.spot_shadows = false;
    lit = target.capture("/tmp/lab4-spot-off.ppm");
    state.spot_shadows = true;
    shaded = target.capture("/tmp/lab4-spot-on.ppm");
    check_shadow_pixels(lit, shaded, "Spotlight");
    // Cover the vertical LookAt singularity and a rotated, narrow spotlight.
    state.lighting.directional.enabled = true;
    state.lighting.directional.direction = {0, -1, 0};
    state.lighting.spots[0].rotation = {35, 50, 0};
    state.lighting.spots[0].outer_angle = state.lighting.spots[0].inner_angle = 0;
    state.shadow_area = 4;
    state.shadow_pcf = false;
    target.capture(nullptr);
    state = scene::State{};
}
}
