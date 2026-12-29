#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <vector>
#include <string>
#include <iostream>
#include <stdexcept>

class VKContext
{
public:
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;

    VKContext(GLFWwindow* window)
    {
        createInstance();

        try
        {
            if (glfwCreateWindowSurface(
                instance, window, nullptr, &surface) != VK_SUCCESS)
                throw std::runtime_error("Failed to create surface");

            selectGPU();
            createDevice();
        }
        catch (...)
        {
            cleanup();
            throw;
        }

        std::cout << "Vulkan context created\n";
    }

    ~VKContext()
    {
        cleanup();
    }

    VKContext(const VKContext&) = delete;
    VKContext& operator=(const VKContext&) = delete;

private:
    void createInstance()
    {
        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "Vulkan Renderer";
        app.apiVersion = VK_API_VERSION_1_0;

        uint32_t count = 0;
        const char** extensions =
            glfwGetRequiredInstanceExtensions(&count);

        if (!extensions)
            throw std::runtime_error("Vulkan is not available");

        VkInstanceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        info.pApplicationInfo = &app;
        info.enabledExtensionCount = count;
        info.ppEnabledExtensionNames = extensions;

        if (vkCreateInstance(&info, nullptr, &instance) != VK_SUCCESS)
            throw std::runtime_error("Failed to create instance");
    }

    void selectGPU()
    {
        uint32_t count = 0;
        vkEnumeratePhysicalDevices(instance, &count, nullptr);

        std::vector<VkPhysicalDevice> devices(count);
        vkEnumeratePhysicalDevices(instance, &count, devices.data());

        for (auto gpu : devices)
        {
            uint32_t extCount = 0;
            vkEnumerateDeviceExtensionProperties(
                gpu, nullptr, &extCount, nullptr);

            std::vector<VkExtensionProperties> extensions(extCount);
            vkEnumerateDeviceExtensionProperties(
                gpu, nullptr, &extCount, extensions.data());

            bool supported = false;

            for (const auto& ext : extensions)
            {
                if (std::string(ext.extensionName) ==
                    VK_KHR_SWAPCHAIN_EXTENSION_NAME)
                    supported = true;
            }

            if (!supported)
                continue;

            uint32_t familyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(
                gpu, &familyCount, nullptr);

            std::vector<VkQueueFamilyProperties> families(familyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(
                gpu, &familyCount, families.data());

            for (uint32_t i = 0; i < familyCount; ++i)
            {
                VkBool32 present = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(
                    gpu, i, surface, &present);

                if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
                    && present)
                {
                    physicalDevice = gpu;
                    queueFamily = i;
                    return;
                }
            }
        }

        throw std::runtime_error("No suitable GPU found");
    }

    void createDevice()
    {
        float priority = 1.0f;

        VkDeviceQueueCreateInfo queueInfo{};
        queueInfo.sType =
            VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueInfo.queueFamilyIndex = queueFamily;
        queueInfo.queueCount = 1;
        queueInfo.pQueuePriorities = &priority;

        const char* extensions[] = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };

        VkDeviceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        info.queueCreateInfoCount = 1;
        info.pQueueCreateInfos = &queueInfo;
        info.enabledExtensionCount = 1;
        info.ppEnabledExtensionNames = extensions;

        if (vkCreateDevice(physicalDevice, &info, nullptr,
                           &device) != VK_SUCCESS)
            throw std::runtime_error("Failed to create device");

        vkGetDeviceQueue(device, queueFamily, 0, &queue);

        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(physicalDevice, &props);

        std::cout << "GPU: " << props.deviceName << '\n';
    }

    void cleanup()
    {
        if (device)
        {
            vkDeviceWaitIdle(device);
            vkDestroyDevice(device, nullptr);
        }

        if (surface)
            vkDestroySurfaceKHR(instance, surface, nullptr);

        if (instance)
            vkDestroyInstance(instance, nullptr);
    }
};