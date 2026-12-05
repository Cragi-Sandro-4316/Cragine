#pragma once

#include "Ecs/Ecs.h"
#include "Ecs/SystemParams/ResParam.h"
#include "RenderModule/RenderContext.h"
#include "Window.h"
#include "utils/Logger.h"
#include <cstdint>
#include <vulkan/vulkan_core.h>

namespace crg::renderer {


    static void render(
        ResMut<RenderContext> rRenderContext,
        Res<Window> rWindow
    ) {
        auto& rc = rRenderContext.get();
        auto& window = rWindow.get();

        if (rc.requireSwapchainRecreate) {
            vkDeviceWaitIdle(rc.device);
            rc.destroySwapchain();
            rc.createSwapchain(window.getWidth(), window.getHeight());
            rc.requireSwapchainRecreate = false;
        }

        const uint32_t frameResIndex = rc.frameIndex++ % MAX_FRAMES_IN_FLIGHT;
        const uint64_t signalValue = rc.nextSignalValue++;
        const uint64_t waitValue = signalValue - MAX_FRAMES_IN_FLIGHT;

        VkSemaphoreWaitInfo waitInfo {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
            .semaphoreCount = 1,
            .pSemaphores = &rc.timelineSemaphore,
            .pValues = &waitValue
        };

        vkWaitSemaphores(rc.device, &waitInfo, UINT64_MAX);

        FrameResources& res = rc.frameResources[frameResIndex];
        vkResetCommandPool(rc.device, res.commandPool, 0);

        VkSemaphore imageAquireSemaphore = rc.frameResources[frameResIndex].imageAcquiredSemaphore;

        uint32_t imageIndex = 0;
        VkResult acquireResult = vkAcquireNextImageKHR(
            rc.device,
            rc.swapchain,
            UINT64_MAX,
            imageAquireSemaphore,
            VK_NULL_HANDLE,
            &imageIndex
        );

        if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR) {
            rc.requireSwapchainRecreate = true;
            return;
        }
        else if (acquireResult == VK_SUBOPTIMAL_KHR) {
            rc.requireSwapchainRecreate = true;
        }

        VkCommandBufferBeginInfo cmdBeginInfo {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
        };

        vkBeginCommandBuffer(res.commandBuffer, &cmdBeginInfo);

        std::vector<VkImageMemoryBarrier2> layoutBarriers {
            VkImageMemoryBarrier2 {
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                .srcAccessMask = 0,
                .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT_KHR,
                .dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .image = rc.swapchainImages[imageIndex],
                .subresourceRange {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            },
            VkImageMemoryBarrier2 {
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                .srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
                .srcAccessMask = 0,
                .dstStageMask =
                    VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                    VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                .dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
                .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                .image = rc.depthImage,
                .subresourceRange {
                    .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1
                }
            }
        };

        VkDependencyInfo depInfo {
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .imageMemoryBarrierCount = static_cast<uint32_t>(layoutBarriers.size()),
            .pImageMemoryBarriers = layoutBarriers.data()
        };
        vkCmdPipelineBarrier2(res.commandBuffer, &depInfo);


        VkRenderingAttachmentInfo colorAttachInfo {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = rc.swapchainImageViews[imageIndex],
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue { .color { 0.01f, 0.01f, 0.01f, 1 } }
        };

        VkRenderingAttachmentInfo depthAttachInfo {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = rc.depthImageView,
            .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .clearValue { .depthStencil { 1.0f, 0 } }
        };


        VkRenderingInfo renderingInfo {
            .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
            .renderArea {
                .offset { .x = 0, .y = 0 },
                .extent { .width = rc.swapchainWidth, .height = rc.swapchainHeight }
            },
            .layerCount = 1,
            .colorAttachmentCount = 1,
            .pColorAttachments = &colorAttachInfo,
            .pDepthAttachment = &depthAttachInfo
        };

        vkCmdBeginRendering(res.commandBuffer, &renderingInfo);

        {
            VkViewport viewport {
                .x = 0, .y = 0,
                .width = static_cast<float>(rc.swapchainWidth),
                .height = static_cast<float>(rc.swapchainHeight)
            };

            vkCmdSetViewport(res.commandBuffer, 0, 1, &viewport);

            VkRect2D scissor {
                .offset { .x = 0, . y = 0 },
                .extent { .width = rc.swapchainWidth, .height = rc.swapchainHeight }
            };
            vkCmdSetScissor(res.commandBuffer, 0, 1, &scissor);

            vkCmdBindPipeline(res.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, rc.pipeline);
            vkCmdDraw(res.commandBuffer, 3, 1, 0, 0);
        }

        vkCmdEndRendering(res.commandBuffer);

        VkImageMemoryBarrier2 presentLayoutBarrier {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            .srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_NONE,
            .dstAccessMask = 0,
            .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            .image = rc.swapchainImages[imageIndex],
            .subresourceRange = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer = 0,
                .layerCount = 1
            }
        };

        VkDependencyInfo presentDepInfo {
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &presentLayoutBarrier
        };
        vkCmdPipelineBarrier2(res.commandBuffer, &presentDepInfo);

        vkEndCommandBuffer(res.commandBuffer);


        VkSemaphoreSubmitInfo imageAcquireWaitInfo {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = imageAquireSemaphore,
            .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT_KHR
        };

        std::vector<VkSemaphoreSubmitInfo> semaphoreSignals {
            VkSemaphoreSubmitInfo {
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = rc.renderCompleteSemaphores[imageIndex],
                .stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT
            },
            VkSemaphoreSubmitInfo {
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = rc.timelineSemaphore,
                .value = signalValue,
                .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
            }
        };

        VkCommandBufferSubmitInfo cmdSubmitInfo {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = res.commandBuffer
        };
        VkSubmitInfo2 submitInfo {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .waitSemaphoreInfoCount = 1,
            .pWaitSemaphoreInfos = &imageAcquireWaitInfo,
            .commandBufferInfoCount = 1,
            .pCommandBufferInfos = &cmdSubmitInfo,
            .signalSemaphoreInfoCount = static_cast<uint32_t>(semaphoreSignals.size()),
            .pSignalSemaphoreInfos = semaphoreSignals.data()
        };
        vkQueueSubmit2(rc.gfxQueue, 1, &submitInfo, VK_NULL_HANDLE);

        VkPresentInfoKHR presentInfo {
            .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
            .waitSemaphoreCount = 1,
            .pWaitSemaphores = &rc.renderCompleteSemaphores[imageIndex],
            .swapchainCount = 1,
            .pSwapchains = &rc.swapchain,
            .pImageIndices = &imageIndex,
            .pResults = nullptr
        };

        vkQueuePresentKHR(rc.gfxQueue, &presentInfo);
    }


}
