#include "window.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <iostream>
#include <string>

#include "camera.h"
#include "exit_codes.h"
#include "options.h"

namespace {
// Errors that mean "this machine cannot provide a window/OpenGL 3.3 context" (as opposed to a bug or a broken install)
bool isEnvironmentError(int code, const std::string& description, bool duringInit) {
    switch (code) {
    case GLFW_API_UNAVAILABLE:
    case GLFW_VERSION_UNAVAILABLE:
    case GLFW_FORMAT_UNAVAILABLE:
    case GLFW_PLATFORM_UNAVAILABLE:
        return true;
    case GLFW_PLATFORM_ERROR:   // glfwInit on Linux without a display reports it this way
        return duringInit &&
               (description.find("DISPLAY") != std::string::npos || description.find("display") != std::string::npos);
    default:
        return false;
    }
}
}   // namespace

GlfwWindow::GlfwWindow(const Options& options) : skippable_(options.verify || options.probeGl) {
    if (!glfwInit()) {
        const char* description = nullptr;
        const int code = glfwGetError(&description);
        std::cout << "Could not initialize GLFW" << (description ? std::string(": ") + description : "") << std::endl;
        environmentIssue_ = isEnvironmentError(code, description ? description : "", true);
        return;
    }
    initialized_ = true;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, options.samples);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    const int width = options.windowWidth > 0 ? options.windowWidth : static_cast<int>(SCR_WIDTH);
    const int height = options.windowHeight > 0 ? options.windowHeight : static_cast<int>(SCR_HEIGHT);
    window_ = glfwCreateWindow(width, height, "Rubik's Cube", nullptr, nullptr);
    if (window_ == nullptr) {
        const char* description = nullptr;
        const int code = glfwGetError(&description);
        std::cout << "Failed to create GLFW window" << (description ? std::string(": ") + description : "")
                  << std::endl;
        environmentIssue_ = isEnvironmentError(code, description ? description : "", false);
        status_ = Status::WindowFailed;
        return;
    }
    glfwMakeContextCurrent(window_);
    if (!gladLoadGL(glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        status_ = Status::LoaderFailed;
        return;
    }
    status_ = Status::Ok;
}

GlfwWindow::~GlfwWindow() {
    if (initialized_) glfwTerminate();
}

int GlfwWindow::failureExitCode() const {
    return skippable_ && environmentIssue_ ? exit_code::Skipped : exit_code::Failure;
}

std::string GlfwWindow::contextDescription() const {
    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    return std::string("OpenGL ") + (version ? version : "?") + " | " + (renderer ? renderer : "?");
}
