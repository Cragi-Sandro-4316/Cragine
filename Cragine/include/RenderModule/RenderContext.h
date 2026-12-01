#pragma once
#include "Window.h"
#include <cstdint>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>


namespace crg::renderer {

    constexpr static uint32_t VULKAN_VERSION { VK_API_VERSION_1_4 };

    struct RenderContext {
        RenderContext(Window* window);

        ~RenderContext();

        VkInstance instance = nullptr;
        VkPhysicalDevice physicalDevice = nullptr;
        VkDevice device = nullptr;
        VkSurfaceKHR surface = nullptr;
        // VmaAllocator vmaAllocator = nullptr;

        uint32_t gfxQueueFamIdx = UINT32_MAX;
        VkQueue gfxQueue = nullptr;

    private:
        bool initializeVulkan(Window* window);
        bool createVulkanInstance();
        bool createSurface(Window* window);

        VkPhysicalDevice findPhysicalDevice();

        bool findGraphicsQueue();
        bool createDevice();
        bool initializeVMA();
    };




}
