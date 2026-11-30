#include "RenderContext.h"
#include "GLFW/glfw3.h"
#include "utils/Logger.h"
#include <vulkan/vk_platform.h>
#define VOLK_IMPLEMENTATION
#include <volk.h>
#include <vulkan/vulkan_core.h>

namespace crg::renderer {

    RenderContext::RenderContext(Window* window) {

        if (!initializeVulkan()) {

        }
    }



    VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData
    ) {
        if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
            LOG_CORE_ERROR("Validation layer: {}", pCallbackData->pMessage);
        }

        return VK_FALSE;
    }


    bool RenderContext::createVulkanInstance() {
        if (volkInitialize() != VK_SUCCESS) {
            LOG_CORE_INFO("Error initializing volk");
            return false;
        }

        VkApplicationInfo appInfo {
            .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
            .pApplicationName = "Pipa Engine",
            .apiVersion = VULKAN_VERSION
        };

        uint32_t instExtCount = 0;
        const char* const* extensions = glfwGetRequiredInstanceExtensions(&instExtCount);

        std::vector<const char*> requestedExtensions {
            VK_EXT_DEBUG_UTILS_EXTENSION_NAME
        };

        for (uint32_t i = 0; i < instExtCount; i++) {
            requestedExtensions.push_back(extensions[i]);
        }

        std::vector<const char*> requestedLayers {
            "VK_LAYER_KHRONOS_validation"
        };

        VkDebugUtilsMessengerCreateInfoEXT debugInfo {
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
            .messageSeverity =
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
            .messageType =
                VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
            .pfnUserCallback = debugCallback
        };

        VkInstanceCreateInfo instCreateInfo {
            .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
            .pNext = &debugInfo,
            .pApplicationInfo = &appInfo,
            .enabledLayerCount = static_cast<uint32_t>(requestedLayers.size()),
            .ppEnabledLayerNames = requestedLayers.data(),
            .enabledExtensionCount = static_cast<uint32_t>(requestedExtensions.size()),
            .ppEnabledExtensionNames = requestedExtensions.data()
        };

        if (vkCreateInstance(&instCreateInfo, nullptr, &vulkanInstance) != VK_SUCCESS) {
            return false;
        }

        volkLoadInstance(vulkanInstance);
        return true;
    }


    bool RenderContext::initializeVulkan() {
        if (!createVulkanInstance()) {
            LOG_CORE_ERROR("Couldn't create a Vulkan instance");
            return false;
        }

        LOG_CORE_INFO("True");

//         if (!createSurface()) {
//             LOG_CORE_ERROR("Counldn't create window surface");
//             return false;
//         }
//
//         if (physicalDevice = findPhysicalDevice; !physicalDevice) {
//             LOG_CORE_ERROR("Unable to find an appropriate physical device");
//             return false;
//         }
//
//         if (!findGraphicsQueue()) {
//             LOG_CORE_ERROR("Unable to find a compatible graphics queue");
//             return false;
//         }
        return true;
    }




}
