#pragma once
#include "Window.h"
#include <cstdint>
#include <vector>
#include <volk.h>
#include <vk_mem_alloc.h>
#include <vulkan/vulkan_core.h>
#include <shaderc/shaderc.hpp>
#include <array>

namespace crg::renderer {

    constexpr static uint32_t VULKAN_VERSION { VK_API_VERSION_1_4 };
    constexpr static VkFormat SWAPCHAIN_FORMAT { VK_FORMAT_B8G8R8A8_SRGB };
    constexpr static VkFormat DEPTH_FORMAT { VK_FORMAT_D32_SFLOAT };
    constexpr static uint32_t MAX_FRAMES_IN_FLIGHT { 2 };


    struct FrameResources {
        VkCommandPool commandPool = nullptr;
        VkCommandBuffer commandBuffer = nullptr;
        VkSemaphore imageAcquiredSemaphore = nullptr;
    };


    struct RenderContext {
    public:
        RenderContext(Window* window);

        ~RenderContext();


        VkInstance instance = nullptr;
        VkPhysicalDevice physicalDevice = nullptr;
        VkDevice device = nullptr;
        VkSurfaceKHR surface = nullptr;
        VmaAllocator vmaAllocator = nullptr;

        uint32_t gfxQueueFamIdx = UINT32_MAX;
        VkQueue gfxQueue = nullptr;

        uint32_t swapchainWidth = 0;
        uint32_t swapchainHeight = 0;
        VkSwapchainKHR swapchain = nullptr;

        std::vector<VkImage> swapchainImages;
        std::vector<VkImageView> swapchainImageViews;
        std::vector<VkSemaphore> renderCompleteSemaphores;

        bool requireSwapchainRecreate = false;

        VkImage depthImage = nullptr;
        VkImageView depthImageView = nullptr;
        VmaAllocation depthImageAllocation = nullptr;




        VkShaderModule vertShader = nullptr;
        VkShaderModule fragShader = nullptr;

        VkPipeline pipeline = nullptr;
        VkPipelineLayout pipelineLayout = nullptr;



        VkSemaphore timelineSemaphore = nullptr;
        std::array<FrameResources, MAX_FRAMES_IN_FLIGHT> frameResources;

        uint32_t frameIndex = 0;
        uint64_t nextSignalValue = MAX_FRAMES_IN_FLIGHT + 1;

        void destroySwapchain();
        bool createSwapchain(uint32_t width, uint32_t height);

    private:
        bool initializeVulkan(Window* window);
        bool createVulkanInstance();
        bool createSurface(Window* window);

        VkPhysicalDevice findPhysicalDevice();

        bool findGraphicsQueue();
        bool createDevice();
        bool initializeVMA();


        bool createShaders();

        VkShaderModule createShaderModule(const std::string& fileName, shaderc_shader_kind kind) const;
        VkPipeline createGraphicsPipeline();

        bool createSyncResources();

        bool createCommandBuffers();
    };




}
