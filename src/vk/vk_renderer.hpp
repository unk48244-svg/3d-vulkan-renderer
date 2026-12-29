#pragma once

#include "vk_context.hpp"

#include <fstream>
#include <algorithm>
#include <cstdint>

class VKRenderer
{
private:
    VKContext& ctx;
    GLFWwindow* window;

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkFormat format{};
    VkExtent2D extent{};

    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> framebuffers;
    std::vector<VkSemaphore> renderFinished;

    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;

    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;

    VkSemaphore imageAvailable = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;

public:
    VKRenderer(VKContext& context, GLFWwindow* win)
        : ctx(context), window(win)
    {
        try
        {
            createSwapchain();
            createRenderPass();
            createPipeline();
            createFramebuffers();
            createCommands();
            createSync();
        }
        catch (...)
        {
            cleanup();
            throw;
        }

        std::cout << "Renderer created\n";
    }

    ~VKRenderer()
    {
        cleanup();
    }

    VKRenderer(const VKRenderer&) = delete;
    VKRenderer& operator=(const VKRenderer&) = delete;

    void draw()
    {
        vkWaitForFences(ctx.device, 1, &fence, VK_TRUE, UINT64_MAX);

        uint32_t index = 0;

        VkResult result = vkAcquireNextImageKHR(
            ctx.device, swapchain, UINT64_MAX,
            imageAvailable, VK_NULL_HANDLE, &index);

        if (result == VK_ERROR_OUT_OF_DATE_KHR)
        {
            recreate();
            return;
        }

        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
            throw std::runtime_error("Failed to acquire image");

        vkResetCommandBuffer(command, 0);
        record(index);

        vkResetFences(ctx.device, 1, &fence);

        VkPipelineStageFlags stage =
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

        VkSubmitInfo submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &imageAvailable;
        submit.pWaitDstStageMask = &stage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &renderFinished[index];

        if (vkQueueSubmit(ctx.queue, 1, &submit, fence) != VK_SUCCESS)
            throw std::runtime_error("Failed to submit commands");

        VkPresentInfoKHR present{};
        present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &renderFinished[index];
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain;
        present.pImageIndices = &index;

        result = vkQueuePresentKHR(ctx.queue, &present);

        if (result == VK_ERROR_OUT_OF_DATE_KHR ||
            result == VK_SUBOPTIMAL_KHR)
            recreate();
        else if (result != VK_SUCCESS)
            throw std::runtime_error("Failed to present image");
    }

private:
    void createSwapchain()
    {
        VkSurfaceCapabilitiesKHR caps{};
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            ctx.physicalDevice, ctx.surface, &caps);

        uint32_t count = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            ctx.physicalDevice, ctx.surface, &count, nullptr);

        if (!count)
            throw std::runtime_error("No surface formats");

        std::vector<VkSurfaceFormatKHR> formats(count);
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            ctx.physicalDevice, ctx.surface, &count, formats.data());

        VkSurfaceFormatKHR selected = formats[0];

        for (auto f : formats)
        {
            if (f.format == VK_FORMAT_B8G8R8A8_SRGB &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            {
                selected = f;
                break;
            }
        }

        if (selected.format == VK_FORMAT_UNDEFINED)
            selected.format = VK_FORMAT_B8G8R8A8_SRGB;

        format = selected.format;
        extent = caps.currentExtent;

        if (extent.width == UINT32_MAX)
        {
            int w, h;
            glfwGetFramebufferSize(window, &w, &h);

            extent.width = std::clamp(
                (uint32_t)w, caps.minImageExtent.width,
                caps.maxImageExtent.width);

            extent.height = std::clamp(
                (uint32_t)h, caps.minImageExtent.height,
                caps.maxImageExtent.height);
        }

        uint32_t imageCount = caps.minImageCount + 1;

        if (caps.maxImageCount && imageCount > caps.maxImageCount)
            imageCount = caps.maxImageCount;

        VkCompositeAlphaFlagBitsKHR alpha =
            VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

        if (!(caps.supportedCompositeAlpha & alpha))
        {
            for (uint32_t i = 0; i < 4; ++i)
            {
                auto bit = (VkCompositeAlphaFlagBitsKHR)(1u << i);

                if (caps.supportedCompositeAlpha & bit)
                {
                    alpha = bit;
                    break;
                }
            }
        }

        VkSwapchainCreateInfoKHR info{};
        info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        info.surface = ctx.surface;
        info.minImageCount = imageCount;
        info.imageFormat = format;
        info.imageColorSpace = selected.colorSpace;
        info.imageExtent = extent;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.preTransform = caps.currentTransform;
        info.compositeAlpha = alpha;
        info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        info.clipped = VK_TRUE;

        if (vkCreateSwapchainKHR(ctx.device, &info, nullptr,
                                 &swapchain) != VK_SUCCESS)
            throw std::runtime_error("Failed to create swapchain");

        vkGetSwapchainImagesKHR(ctx.device, swapchain, &count, nullptr);
        images.resize(count);
        vkGetSwapchainImagesKHR(
            ctx.device, swapchain, &count, images.data());

        for (auto image : images)
        {
            VkImageViewCreateInfo vi{};
            vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            vi.image = image;
            vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
            vi.format = format;
            vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            vi.subresourceRange.levelCount = 1;
            vi.subresourceRange.layerCount = 1;

            VkImageView view = VK_NULL_HANDLE;

            if (vkCreateImageView(ctx.device, &vi, nullptr,
                                  &view) != VK_SUCCESS)
                throw std::runtime_error("Failed to create image view");

            views.push_back(view);
        }
    }

    void createRenderPass()
    {
        VkAttachmentDescription attachment{};
        attachment.format = format;
        attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentReference ref{};
        ref.attachment = 0;
        ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &ref;

        VkSubpassDependency dep{};
        dep.srcSubpass = VK_SUBPASS_EXTERNAL;
        dep.dstSubpass = 0;
        dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        info.attachmentCount = 1;
        info.pAttachments = &attachment;
        info.subpassCount = 1;
        info.pSubpasses = &subpass;
        info.dependencyCount = 1;
        info.pDependencies = &dep;

        if (vkCreateRenderPass(ctx.device, &info, nullptr,
                               &renderPass) != VK_SUCCESS)
            throw std::runtime_error("Failed to create render pass");
    }

    VkShaderModule loadShader(const char* path)
    {
        std::ifstream file(path, std::ios::ate | std::ios::binary);

        if (!file)
            throw std::runtime_error(std::string("Shader not found: ") + path);

        size_t size = static_cast<size_t>(file.tellg());

        if (!size || size % 4 != 0)
            throw std::runtime_error("Invalid SPIR-V file");

        std::vector<uint32_t> code(size / 4);
        file.seekg(0);

        if (!file.read(reinterpret_cast<char*>(code.data()), size))
            throw std::runtime_error("Failed to read shader");

        VkShaderModuleCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = size;
        info.pCode = code.data();

        VkShaderModule module = VK_NULL_HANDLE;

        if (vkCreateShaderModule(ctx.device, &info, nullptr,
                                 &module) != VK_SUCCESS)
            throw std::runtime_error("Failed to create shader module");

        return module;
    }

    void createPipeline()
    {
        VkShaderModule vert = loadShader("vk/shaders/vertex.spv");
        VkShaderModule frag = VK_NULL_HANDLE;

        try
        {
            frag = loadShader("vk/shaders/fragment.spv");
        }
        catch (...)
        {
            vkDestroyShaderModule(ctx.device, vert, nullptr);
            throw;
        }

        VkPipelineShaderStageCreateInfo stages[2]{};

        stages[0].sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vert;
        stages[0].pName = "main";

        stages[1].sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = frag;
        stages[1].pName = "main";

        VkPipelineVertexInputStateCreateInfo vertex{};
        vertex.sType =
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        VkPipelineInputAssemblyStateCreateInfo assembly{};
        assembly.sType =
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkViewport viewport{};
        viewport.width = static_cast<float>(extent.width);
        viewport.height = static_cast<float>(extent.height);
        viewport.maxDepth = 1.0f;

        VkRect2D scissor{};
        scissor.extent = extent;

        VkPipelineViewportStateCreateInfo vp{};
        vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        vp.viewportCount = 1;
        vp.pViewports = &viewport;
        vp.scissorCount = 1;
        vp.pScissors = &scissor;

        VkPipelineRasterizationStateCreateInfo raster{};
        raster.sType =
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.lineWidth = 1.0f;
        raster.cullMode = VK_CULL_MODE_NONE;

        VkPipelineMultisampleStateCreateInfo ms{};
        ms.sType =
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo color{};
        color.sType =
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        color.attachmentCount = 1;
        color.pAttachments = &blend;

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType =
            VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;

        if (vkCreatePipelineLayout(ctx.device, &layoutInfo,
                                   nullptr, &layout) != VK_SUCCESS)
        {
            vkDestroyShaderModule(ctx.device, vert, nullptr);
            vkDestroyShaderModule(ctx.device, frag, nullptr);
            throw std::runtime_error("Failed to create pipeline layout");
        }

        VkGraphicsPipelineCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &vertex;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &vp;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &ms;
        info.pColorBlendState = &color;
        info.layout = layout;
        info.renderPass = renderPass;

        VkResult result = vkCreateGraphicsPipelines(
            ctx.device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);

        vkDestroyShaderModule(ctx.device, vert, nullptr);
        vkDestroyShaderModule(ctx.device, frag, nullptr);

        if (result != VK_SUCCESS)
            throw std::runtime_error("Failed to create graphics pipeline");
    }

    void createFramebuffers()
    {
        for (auto view : views)
        {
            VkFramebufferCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            info.renderPass = renderPass;
            info.attachmentCount = 1;
            info.pAttachments = &view;
            info.width = extent.width;
            info.height = extent.height;
            info.layers = 1;

            VkFramebuffer fb = VK_NULL_HANDLE;

            if (vkCreateFramebuffer(ctx.device, &info, nullptr,
                                    &fb) != VK_SUCCESS)
                throw std::runtime_error("Failed to create framebuffer");

            framebuffers.push_back(fb);
        }
    }

    void createCommands()
    {
        VkCommandPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool.queueFamilyIndex = ctx.queueFamily;
        pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

        if (vkCreateCommandPool(ctx.device, &pool, nullptr,
                                &commandPool) != VK_SUCCESS)
            throw std::runtime_error("Failed to create command pool");

        VkCommandBufferAllocateInfo alloc{};
        alloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        alloc.commandPool = commandPool;
        alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        alloc.commandBufferCount = 1;

        if (vkAllocateCommandBuffers(ctx.device, &alloc,
                                     &command) != VK_SUCCESS)
            throw std::runtime_error("Failed to allocate command buffer");
    }

    void createRenderSemaphores()
    {
        VkSemaphoreCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        for (size_t i = 0; i < images.size(); ++i)
        {
            VkSemaphore sem = VK_NULL_HANDLE;

            if (vkCreateSemaphore(ctx.device, &info, nullptr,
                                  &sem) != VK_SUCCESS)
                throw std::runtime_error("Failed to create semaphore");

            renderFinished.push_back(sem);
        }
    }

    void createSync()
    {
        VkSemaphoreCreateInfo sem{};
        sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fi{};
        fi.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        if (vkCreateSemaphore(ctx.device, &sem, nullptr,
                              &imageAvailable) != VK_SUCCESS ||
            vkCreateFence(ctx.device, &fi, nullptr,
                          &fence) != VK_SUCCESS)
            throw std::runtime_error("Failed to create sync objects");

        createRenderSemaphores();
    }

    void record(uint32_t index)
    {
        VkCommandBufferBeginInfo begin{};
        begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

        if (vkBeginCommandBuffer(command, &begin) != VK_SUCCESS)
            throw std::runtime_error("Failed to begin command buffer");

        VkClearValue clear{};
        clear.color = {{0.035f, 0.04f, 0.05f, 1.0f}};

        VkRenderPassBeginInfo pass{};
        pass.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        pass.renderPass = renderPass;
        pass.framebuffer = framebuffers[index];
        pass.renderArea.extent = extent;
        pass.clearValueCount = 1;
        pass.pClearValues = &clear;

        vkCmdBeginRenderPass(command, &pass, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

        // Draw four triangle faces
        vkCmdDraw(command, 12, 1, 0, 0);

        vkCmdEndRenderPass(command);

        if (vkEndCommandBuffer(command) != VK_SUCCESS)
            throw std::runtime_error("Failed to end command buffer");
    }

    void destroySwapchain()
    {
        for (auto fb : framebuffers)
            vkDestroyFramebuffer(ctx.device, fb, nullptr);
        framebuffers.clear();

        if (pipeline)
            vkDestroyPipeline(ctx.device, pipeline, nullptr);
        pipeline = VK_NULL_HANDLE;

        if (layout)
            vkDestroyPipelineLayout(ctx.device, layout, nullptr);
        layout = VK_NULL_HANDLE;

        if (renderPass)
            vkDestroyRenderPass(ctx.device, renderPass, nullptr);
        renderPass = VK_NULL_HANDLE;

        for (auto view : views)
            vkDestroyImageView(ctx.device, view, nullptr);
        views.clear();

        for (auto sem : renderFinished)
            vkDestroySemaphore(ctx.device, sem, nullptr);
        renderFinished.clear();

        if (swapchain)
            vkDestroySwapchainKHR(ctx.device, swapchain, nullptr);
        swapchain = VK_NULL_HANDLE;

        images.clear();
    }

    void recreate()
    {
        int w = 0, h = 0;
        glfwGetFramebufferSize(window, &w, &h);

        while ((w == 0 || h == 0) && !glfwWindowShouldClose(window))
        {
            glfwWaitEvents();
            glfwGetFramebufferSize(window, &w, &h);
        }

        if (glfwWindowShouldClose(window))
            return;

        vkDeviceWaitIdle(ctx.device);
        vkResetCommandBuffer(command, 0);

        destroySwapchain();
        createSwapchain();
        createRenderPass();
        createPipeline();
        createFramebuffers();
        createRenderSemaphores();

        std::cout << "Swapchain recreated\n";
    }

    void cleanup()
    {
        vkDeviceWaitIdle(ctx.device);

        if (commandPool)
            vkDestroyCommandPool(ctx.device, commandPool, nullptr);

        destroySwapchain();

        if (imageAvailable)
            vkDestroySemaphore(ctx.device, imageAvailable, nullptr);

        if (fence)
            vkDestroyFence(ctx.device, fence, nullptr);
    }
};