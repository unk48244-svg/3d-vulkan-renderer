#include <iostream>
#include <stdexcept>

#include "vk/vk_context.hpp"
#include "vk/vk_renderer.hpp"

int main()
{
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return 1;
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    GLFWwindow* window = glfwCreateWindow(
        1280, 720, "Vulkan Renderer", nullptr, nullptr
    );

    if (!window)
    {
        std::cerr << "Failed to create window\n";
        glfwTerminate();
        return 1;
    }

    try
    {
        VKContext context(window);
        VKRenderer renderer(context, window);

        std::cout << "Renderer started successfully\n";

        while (!glfwWindowShouldClose(window))
        {
            glfwPollEvents();
            renderer.draw();
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << '\n';
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}