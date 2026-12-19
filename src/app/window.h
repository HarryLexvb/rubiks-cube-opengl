// GLFW initialization, OpenGL 3.3 core window/context creation and glad loading, released in the destructor.
#pragma once

#include <string>

struct GLFWwindow;
struct Options;

class GlfwWindow {
public:
    enum class Status { Ok, InitFailed, WindowFailed, LoaderFailed };

    explicit GlfwWindow(const Options& options);
    ~GlfwWindow();
    GlfwWindow(const GlfwWindow&) = delete;
    GlfwWindow& operator=(const GlfwWindow&) = delete;

    bool ok() const { return status_ == Status::Ok; }
    GLFWwindow* get() const { return window_; }
    // Process exit code for a failed start. exit_code::Skipped ONLY with --verify/--probe-gl and only when the GLFW
    // error says that there is no display or no OpenGL 3.3 context (environment); everything else is
    // exit_code::Failure.
    int failureExitCode() const;
    // "OpenGL <version> | <renderer>" of the current context (after a successful start)
    std::string contextDescription() const;

private:
    Status status_ = Status::InitFailed;
    bool initialized_ = false;
    bool skippable_ = false;   // --verify / --probe-gl: an environment without display/OpenGL is a skip, not a failure
    bool environmentIssue_ = false;   // the GLFW error code says: no display, no platform, or OpenGL 3.3 unavailable
    GLFWwindow* window_ = nullptr;
};
