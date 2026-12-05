#include <fstream>
#include <shaderc/env.h>
#include <shaderc/shaderc.h>
#include <shaderc/shaderc.hpp>
#include <shaderc/status.h>
#include <sstream>
#include <vk_mem_alloc.h>
#include <vulkan/vulkan_core.h>
#define VOLK_IMPLEMENTATION
#define VMA_IMPLEMENTATION
#include "RenderContext.h"
#include "utils/Logger.h"
#include <cstdint>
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
            LOG_CORE_ERROR("Failed to initialize vulkan");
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

        if (!initializeVMA()) {
            LOG_CORE_ERROR("Unable to initialize VMA");
            return false;
        }

        if ( !createSwapchain(window->getWidth(), window->getHeight()) ) {
            LOG_CORE_INFO("Unable to create swapchain");
            return false;
        }

        if (!createShaders()) {
            LOG_CORE_ERROR("Error creating shader modules");
            return false;
        }

        if (pipeline = createGraphicsPipeline(); !pipeline) {
            LOG_CORE_ERROR("Unable to initialize graphics pipeline");
            return false;
        }

        if (!createSyncResources()) {
            LOG_CORE_ERROR("Couldn't create sync related resources");
            return false;
        }

        if (!createCommandBuffers()) {
            LOG_CORE_ERROR("Couldn't create command buffer objects");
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


        uint32_t formatCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
        std::vector<VkSurfaceFormatKHR> surfaceFormats(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, surfaceFormats.data());

        bool formatSupported = false;
        for (const VkSurfaceFormatKHR& surfFormat : surfaceFormats) {
            if (surfFormat.format == SWAPCHAIN_FORMAT) {
                formatSupported = true;
                break;
            }
        }

        if (!formatSupported) {
            LOG_CORE_ERROR("Requested swapchain format is not supported by the surface");
            return nullptr;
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

        VmaVulkanFunctions vmaFuncInfo{};
        VmaAllocatorCreateInfo vmaAllocInfo {
            .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
            .physicalDevice = physicalDevice,
            .device = device,
            .pVulkanFunctions = &vmaFuncInfo,
            .instance = instance,
            .vulkanApiVersion = VULKAN_VERSION
        };

        vmaImportVulkanFunctionsFromVolk(&vmaAllocInfo, &vmaFuncInfo);

        if (vmaCreateAllocator(&vmaAllocInfo, &vmaAllocator) != VK_SUCCESS) {
            return false;
        }

        return true;
    }

    bool RenderContext::createSwapchain(uint32_t width, uint32_t height) {

        swapchainWidth = width;
        swapchainHeight = height;

        VkSurfaceCapabilitiesKHR surfaceCaps{};
        if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &surfaceCaps) != VK_SUCCESS) {
            LOG_CORE_ERROR("Couldn't get the surface capabilities");
            return false;
        }

        uint32_t requestedImageCount = std::max(2u, surfaceCaps.minImageCount);
        if (surfaceCaps.maxImageCount > 0) {
            requestedImageCount = std::min(requestedImageCount, surfaceCaps.maxImageCount);
        }

        VkSwapchainCreateInfoKHR swapchainCreateInfo {
            .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
            .surface = surface,
            .minImageCount = requestedImageCount,
            .imageFormat = SWAPCHAIN_FORMAT,
            .imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR,
            .imageExtent = { .width = swapchainWidth, .height = swapchainHeight },
            .imageArrayLayers = 1,
            .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
            .preTransform = surfaceCaps.currentTransform,
            .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            .presentMode = VK_PRESENT_MODE_FIFO_KHR
        };

        if (vkCreateSwapchainKHR(device, &swapchainCreateInfo, nullptr, &swapchain) != VK_SUCCESS) {
            LOG_CORE_ERROR("Error creating swapchain");
            return false;
        }

        uint32_t imageCount = 0;
        vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
        swapchainImages.resize(imageCount);
        vkGetSwapchainImagesKHR(device, swapchain, &imageCount, swapchainImages.data());
        swapchainImageViews.resize(imageCount);

        for (size_t i = 0; i < swapchainImages.size(); i++) {
            VkImageViewCreateInfo imgViewInfo {
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = swapchainImages[i],
                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = SWAPCHAIN_FORMAT,
                .subresourceRange {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            };

            if (vkCreateImageView(device, &imgViewInfo, nullptr, &swapchainImageViews[i]) != VK_SUCCESS) {
                LOG_CORE_ERROR("Error creating swapchain image view {}", i);
                return false;
            }
        }

        renderCompleteSemaphores.resize(swapchainImages.size());
        for (VkSemaphore& semaphore : renderCompleteSemaphores) {
            VkSemaphoreCreateInfo semaphoreInfo {
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
            };
            if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore) != VK_SUCCESS) {
                LOG_CORE_ERROR("Error creating the render-complete semaphore");
                return false;
            }
        }

        VkImageCreateInfo depthCreateInfo {
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = VK_IMAGE_TYPE_2D,
            .format = DEPTH_FORMAT,
            .extent = { .width = swapchainWidth, .height = swapchainHeight, .depth = 1 },
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
        };

        VmaAllocationCreateInfo allocInfo {
            .flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
            .usage = VMA_MEMORY_USAGE_AUTO
        };

        if (vmaCreateImage(vmaAllocator, &depthCreateInfo, &allocInfo, &depthImage, &depthImageAllocation, nullptr) != VK_SUCCESS) {
            LOG_CORE_ERROR("Error allocating depth image");
            return false;
        }

        VkImageViewCreateInfo depthImgViewInfo {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = depthImage,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = DEPTH_FORMAT,
            .subresourceRange {
                .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
                .levelCount = 1,
                .layerCount = 1
            }
        };

        if (vkCreateImageView(device, &depthImgViewInfo, nullptr, &depthImageView) != VK_SUCCESS) {
            LOG_CORE_ERROR("Error creating depth image view");
            return false;
        }

        return true;
    }

    void RenderContext::destroySwapchain() {

        for (VkImageView& swapchainImgView : swapchainImageViews) {
            vkDestroyImageView(device, swapchainImgView, nullptr);
        }
        swapchainImageViews.clear();

        for (VkSemaphore& semaphore : renderCompleteSemaphores) {
            vkDestroySemaphore(device, semaphore, nullptr);
        }
        renderCompleteSemaphores.clear();

        if (swapchain) {
            vkDestroySwapchainKHR(device, swapchain, nullptr);
            swapchain = nullptr;
        }

        if (depthImageView) {
            vkDestroyImageView(device, depthImageView, nullptr);
            vmaDestroyImage(vmaAllocator, depthImage, depthImageAllocation);
            depthImage = nullptr;
        }
    }

    bool RenderContext::createShaders() {

        if (vertShader = createShaderModule("shader.vert", shaderc_vertex_shader); !vertShader) {
            return false;
        }

        if (fragShader = createShaderModule("shader.frag", shaderc_fragment_shader); !fragShader) {
            return false;
        }

        return true;
    }

    std::string readTextFile(const std::string& filePath) {
        std::ifstream infile(filePath);
        if (infile.is_open()) {
            std::stringstream buffer;
            buffer << infile.rdbuf();
            const std::string output = buffer.str();
            infile.close();
            return output;
        }
        return "";
    }

    VkShaderModule RenderContext::createShaderModule(const std::string& fileName, shaderc_shader_kind kind) const {
        const std::string shaderPath = "../assets/shaders/" + fileName;
        const std::string src = readTextFile(shaderPath);
        if (src.empty()) {
            LOG_CORE_ERROR("Specified shader file doesn't exist: " + shaderPath);
            return nullptr;
        }

        LOG_CORE_INFO("Compiling shader: {}", shaderPath);
        shaderc::Compiler compiler;
        shaderc::CompileOptions opts;
        opts.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_4);
        opts.SetOptimizationLevel(shaderc_optimization_level_performance);
        auto result = compiler.CompileGlslToSpv(src, kind, fileName.c_str(), opts);

        if (result.GetCompilationStatus() != shaderc_compilation_status_success) {
            LOG_CORE_INFO("Shader compilation error: {}", result.GetErrorMessage());
            return nullptr;
        }

        const size_t shaderSize = (result.cend() - result.cbegin()) * sizeof(uint32_t);

        VkShaderModuleCreateInfo moduleCreateInfo {
            .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .codeSize = shaderSize,
            .pCode = result.cbegin()
        };

        VkShaderModule shaderModule = nullptr;
        if (vkCreateShaderModule(device, &moduleCreateInfo, nullptr, &shaderModule) != VK_SUCCESS) {
            LOG_CORE_ERROR("Error creating sahder module");
            return nullptr;
        }

        return shaderModule;
    }

    VkPipeline RenderContext::createGraphicsPipeline() {

        VkPipelineLayoutCreateInfo pipelineLayoutInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .setLayoutCount = 0,
            .pushConstantRangeCount = 0
        };

        if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
            LOG_CORE_ERROR("Unable to create pipeline layout");
            return nullptr;
        }

        const char* entryPoint = "main";

        std::vector<VkPipelineShaderStageCreateInfo> shaderStages {
            VkPipelineShaderStageCreateInfo {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_VERTEX_BIT,
                .module = vertShader,
                .pName = entryPoint
            },
            VkPipelineShaderStageCreateInfo {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
                .module = fragShader,
                .pName = entryPoint
            }
        };

        VkPipelineVertexInputStateCreateInfo vertInputInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
        };

        VkPipelineInputAssemblyStateCreateInfo inputAssemblyInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST
        };

        VkPipelineDepthStencilStateCreateInfo depthStencilInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .depthTestEnable = VK_TRUE,
            .depthWriteEnable = VK_TRUE,
            .depthCompareOp = VK_COMPARE_OP_LESS,
            .stencilTestEnable = VK_FALSE
        };

        VkPipelineViewportStateCreateInfo viewportInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .viewportCount = 1,
            .pViewports = nullptr,
            .scissorCount = 1,
            .pScissors = nullptr
        };

        VkPipelineRasterizationStateCreateInfo rasterInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .polygonMode = VK_POLYGON_MODE_FILL,
            .cullMode = VK_CULL_MODE_BACK_BIT,
            .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
            .lineWidth = 1.0f
        };

        VkPipelineMultisampleStateCreateInfo multiSampleInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT
        };

        VkPipelineColorBlendAttachmentState attachState {
            .blendEnable = VK_FALSE,
            .colorWriteMask =
                VK_COLOR_COMPONENT_R_BIT |
                VK_COLOR_COMPONENT_G_BIT |
                VK_COLOR_COMPONENT_B_BIT |
                VK_COLOR_COMPONENT_A_BIT
        };

        VkPipelineColorBlendStateCreateInfo blendInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .attachmentCount = 1,
            .pAttachments = &attachState
        };

        std::vector<VkDynamicState> dynamicState {
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR
        };

        VkPipelineDynamicStateCreateInfo dynamicStateInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
            .dynamicStateCount = static_cast<uint32_t>(dynamicState.size()),
            .pDynamicStates = dynamicState.data()
        };

        VkPipelineRenderingCreateInfo renderInfo {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
            .colorAttachmentCount = 1,
            .pColorAttachmentFormats = &SWAPCHAIN_FORMAT,
            .depthAttachmentFormat = DEPTH_FORMAT
        };

        VkGraphicsPipelineCreateInfo pipelineInfo {
            .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            .pNext = &renderInfo,
            .stageCount = static_cast<uint32_t>(shaderStages.size()),
            .pStages = shaderStages.data(),
            .pVertexInputState = &vertInputInfo,
            .pInputAssemblyState = &inputAssemblyInfo,
            .pViewportState = &viewportInfo,
            .pRasterizationState = &rasterInfo,
            .pMultisampleState = &multiSampleInfo,
            .pDepthStencilState = &depthStencilInfo,
            .pColorBlendState = &blendInfo,
            .pDynamicState = &dynamicStateInfo,
            .layout = pipelineLayout,
            .renderPass = VK_NULL_HANDLE
        };

        VkPipeline newPipeline;
        if (vkCreateGraphicsPipelines(device, nullptr, 1, &pipelineInfo, nullptr, &newPipeline) != VK_SUCCESS) {
            LOG_CORE_ERROR("Error creating the pipeline");
            return nullptr;
        }

        return newPipeline;
    }

    bool RenderContext::createSyncResources() {

        VkSemaphoreTypeCreateInfo semaphoreTypeInfo {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
            .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
            .initialValue = MAX_FRAMES_IN_FLIGHT
        };

        VkSemaphoreCreateInfo semaphoreInfo {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
            .pNext = &semaphoreTypeInfo
        };

        if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &timelineSemaphore) != VK_SUCCESS) {
            LOG_CORE_ERROR("Unable to create timeline semaphore");
            return false;
        }

        for (FrameResources& res : frameResources) {
            VkSemaphoreCreateInfo semaphoreInfo {
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
            };
            if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &res.imageAcquiredSemaphore) != VK_SUCCESS) {
                LOG_CORE_ERROR("Error creating the per-frame image-aquire semaphore");
                return false;
            }
        }

        return true;
    }

    bool RenderContext::createCommandBuffers() {

        for (FrameResources& res : frameResources) {
            VkCommandPoolCreateInfo poolInfo {
                .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                .queueFamilyIndex = gfxQueueFamIdx
            };

            if (vkCreateCommandPool(device, &poolInfo, nullptr, &res.commandPool) != VK_SUCCESS) {
                LOG_CORE_ERROR("Unable to create command buffer pool");
                return false;
            }

             VkCommandBufferAllocateInfo cmdAllocInfo {
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                .commandPool = res.commandPool,
                .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                .commandBufferCount = 1
            };

             if (vkAllocateCommandBuffers(device, &cmdAllocInfo, &res.commandBuffer) != VK_SUCCESS) {
                 LOG_CORE_ERROR("Unable to allocate command buffer");
                 return false;
             }

        }

        return true;
    }

    RenderContext::~RenderContext() {

        vkDeviceWaitIdle(device);

        // ...

        if (timelineSemaphore) {
            vkDestroySemaphore(device, timelineSemaphore, nullptr);
        }

        for (auto& res : frameResources) {
            vkDestroySemaphore(device, res.imageAcquiredSemaphore, nullptr);
            vkDestroyCommandPool(device, res.commandPool, nullptr);
        }




        if (pipelineLayout) {
            vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        }

        if (pipeline) {
            vkDestroyPipeline(device, pipeline, nullptr);
        }

        if (vertShader) {
            vkDestroyShaderModule(device, vertShader, nullptr);
        }

        if (fragShader) {
            vkDestroyShaderModule(device, fragShader, nullptr);
        }




        destroySwapchain();

        if (vmaAllocator) {
            vmaDestroyAllocator(vmaAllocator);
        }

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
