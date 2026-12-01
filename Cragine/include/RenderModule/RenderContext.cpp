#include "RenderContext.h"
#include "utils/Logger.h"
#include <cstdint>
#include <vulkan/vulkan_core.h>
#include <volk.h>
#include <GLFW/glfw3.h>

namespace crg::renderer {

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

    RenderContext::RenderContext(Window* window) {

        if (!initializeVulkan(window)) {

        }
    }

    bool RenderContext::initializeVulkan(Window* window) {
        if (!createVulkanInstance()) {
            LOG_CORE_ERROR("Couldn't create a Vulkan instance");
            return false;
        }

        LOG_CORE_INFO("True");

        if (!createSurface(window)) {
            LOG_CORE_ERROR("Counldn't create window surface");
            return false;
        }

        if (physicalDevice = findPhysicalDevice(); !physicalDevice) {
            LOG_CORE_ERROR("Unable to find an appropriate physical device");
            return false;
        }

        if (!findGraphicsQueue()) {
            LOG_CORE_ERROR("Unable to find a compatible graphics queue");
            return false;
        }

        if (!createDevice()) {
            LOG_CORE_ERROR("Couldn't create the logical GPU device");
            return false;
        }

        return true;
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

        if (vkCreateInstance(&instCreateInfo, nullptr, &instance) != VK_SUCCESS) {
            return false;
        }

        volkLoadInstance(instance);
        return true;
    }

    bool RenderContext::createSurface(Window* window) {
        if (glfwCreateWindowSurface(instance, window->getGlfwWindow(), nullptr, &surface) != VK_SUCCESS) {
            return false;
        }
        return true;
    }


    VkPhysicalDevice RenderContext::findPhysicalDevice() {
        uint32_t deviceCount = 0;
        vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);

        std::vector<VkPhysicalDevice> physicalDevices(deviceCount);
        vkEnumeratePhysicalDevices(instance, &deviceCount, physicalDevices.data());

        VkPhysicalDevice physicalDevice = nullptr;
        if (deviceCount) {
            physicalDevice = physicalDevices[0];

            for (auto& pDev : physicalDevices) {
                VkPhysicalDeviceProperties props{};
                vkGetPhysicalDeviceProperties(pDev, &props);
                if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
                    physicalDevice = pDev;
                    break;
                }
            }
        }

        return physicalDevice;
    }

    bool RenderContext::findGraphicsQueue() {

        uint32_t queueFamCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamCount, nullptr);

        std::vector<VkQueueFamilyProperties2> queueFamProps(queueFamCount, {
            .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2
        });
        vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamCount, queueFamProps.data());

        for (int currentFamIdx = 0; currentFamIdx < queueFamProps.size(); currentFamIdx++) {
            VkBool32 hasPresentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, currentFamIdx, surface, &hasPresentSupport);
            const auto& props = queueFamProps[currentFamIdx];

            if (props.queueFamilyProperties.queueFlags & VK_QUEUE_GRAPHICS_BIT && hasPresentSupport) {
                gfxQueueFamIdx = currentFamIdx;
                return true;
            }
        }

        return false;
    }

    bool RenderContext::createDevice() {

        VkPhysicalDeviceVulkan14Features supportedFeatures14 {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
            .pNext = nullptr
        };

        VkPhysicalDeviceVulkan13Features supportedFeatures13 {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = &supportedFeatures14
        };

        VkPhysicalDeviceVulkan12Features supportedFeatures12 {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .pNext = &supportedFeatures13
        };

        VkPhysicalDeviceFeatures2 supportedFeatures {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &supportedFeatures12
        };

        vkGetPhysicalDeviceFeatures2(physicalDevice, &supportedFeatures);

        if (
            !supportedFeatures13.dynamicRendering ||
            !supportedFeatures13.synchronization2 ||
            !supportedFeatures12.timelineSemaphore
        ) {
            LOG_CORE_ERROR("Physical device doesn't meet the feature requirements");
            return false;
        }

        VkPhysicalDeviceVulkan14Features features14 {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
            .pNext = nullptr
        };

        VkPhysicalDeviceVulkan13Features features13 {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = &features14,
            .synchronization2 = VK_TRUE,
            .dynamicRendering = VK_TRUE
        };

        VkPhysicalDeviceVulkan12Features features12 {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .pNext = &features13,
            .timelineSemaphore = VK_TRUE
        };

        VkPhysicalDeviceFeatures2 features {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &features12
        };

        std::vector<float> queuePriorities {1.0f};
        VkDeviceQueueCreateInfo gfxQueueInfo {
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .queueFamilyIndex = gfxQueueFamIdx,
            .queueCount = 1,
            .pQueuePriorities = queuePriorities.data()
        };

        const std::vector<const char*> deviceExtensions { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

        VkDeviceCreateInfo devCreateInfo {
            .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .pNext = &features,
            .queueCreateInfoCount = 1,
            .pQueueCreateInfos = &gfxQueueInfo,
            .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
            .ppEnabledExtensionNames = deviceExtensions.data(),
            .pEnabledFeatures = nullptr
        };

        if (vkCreateDevice(physicalDevice, &devCreateInfo, nullptr, &device) != VK_SUCCESS) {
            return false;
        }

        vkGetDeviceQueue(device, gfxQueueFamIdx, 0, &gfxQueue);
        if (!gfxQueue) {
            LOG_CORE_ERROR("Couldn't get the graphics queue");
            return false;
        }

        return true;
    }


    bool RenderContext::initializeVMA() {

        return true;
    }



    RenderContext::~RenderContext() {

        vkDeviceWaitIdle(device);

        // ...



        if (surface) {
            vkDestroySurfaceKHR(instance, surface, nullptr);
        }

        if (device) {
            vkDestroyDevice(device, nullptr);
        }

        if (instance) {
            vkDestroyInstance(instance, nullptr);
        }
        volkFinalize();

    }

}
