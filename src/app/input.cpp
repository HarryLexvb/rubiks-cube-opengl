#define GLFW_INCLUDE_NONE
#include "input.h"

#include <GLFW/glfw3.h>

#include <exception>
#include <iostream>

#include "application.h"

void install_callbacks(GLFWwindow* window, Application& application) {
    glfwSetWindowUserPointer(window, &application);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetKeyCallback(window, key_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
}

void runGuarded(GLFWwindow* window, const std::function<void()>& f) {
    try {
        f();
    } catch (const std::exception& e) {
        std::cout << "Operation not performed (" << e.what() << "); the state is preserved" << std::endl;
    } catch (...) {
        std::cout << "Unexpected error; closing the application" << std::endl;
        glfwSetWindowShouldClose(window, true);
    }
}
