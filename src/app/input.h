// Input adaptation: GLFW callbacks that translate keys, mouse and window events into commands for the controllers.
// No exception may cross a GLFW callback (C boundary): see runGuarded().
#pragma once

#include <functional>

struct Application;
struct GLFWwindow;

// Stores 'application' as the window's user pointer and installs every callback
void install_callbacks(GLFWwindow* window, Application& application);

// Each key is translated into ONE command for the controller (keyboard.cpp)
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);

// Mouse, scroll and window-size callbacks (mouse_input.cpp)
void framebuffer_size_callback(GLFWwindow* window, int w, int h);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);

// Runs 'f' keeping every controller operation transactional: after a std::exception the state stays consistent and the
// error is reported. An exception of any other type cannot be assumed recoverable: the window is asked to close
// cleanly.
void runGuarded(GLFWwindow* window, const std::function<void()>& f);
