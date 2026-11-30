#pragma once
#include "Window.h"
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

namespace crg::renderer {

    constexpr static uint32_t VULKAN_VERSION { VK_API_VERSION_1_4 };

    struct RenderContext {
        RenderContext(Window* window);

        VkInstance vulkanInstance;

    private:
        bool initializeVulkan();
        bool createVulkanInstance();

    };




}
