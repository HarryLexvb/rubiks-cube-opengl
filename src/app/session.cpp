#define GLFW_INCLUDE_NONE
#include "session.h"

#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include "capture.h"
#include "exit_codes.h"
#include "settings_io.h"

namespace {

// Each constructor leaves the cube solved
std::vector<std::unique_ptr<Rubik>> makeCubes(const Renderer& renderer) {
    std::vector<std::unique_ptr<Rubik>> cubes;
    cubes.reserve(app_const::NUMBER_OF_CUBES);
    for (int i = 0; i < app_const::NUMBER_OF_CUBES; ++i)
        cubes.push_back(std::make_unique<Rubik>(glm::vec3(0.0f), app_const::EDGE, app_const::INITIAL_SEPARATION,
                                                renderer.program(), renderer.texture()));
    return cubes;
}

}   // namespace

Session::Session(GLFWwindow* w, Application& app, const Options& opts, const AppPaths& p, Renderer& r)
    : window(w), application(app), options(opts), paths(p), renderer(r),
      // Controller messages go to the console and the HUD (the warm-up reports from another thread: Hud::record is
      // thread-safe)
      controller(makeCubes(r), [this](const std::string& m) { report(m); }), pathSettings_(p.settings()) {
    application.controller = &controller;
    if (!hud.start(window))
        std::cout << "Warning: could not start the HUD; the application continues without it" << std::endl;
    else
        application.hud = &hud;   // after installing our own callbacks: ImGui chains them
    loadSettings();
    if (options.sizeInitial >= 2) changeSize(options.sizeInitial);
    // Development: start the requested animations as if the user had pressed 1, 2 and 3
    // (they start in updateFraming once the HUD layout is known, so the framing never begins under the panels)
    pendingAnimations_ = options.animSnake || options.animBreathing || options.animExpansion;
    controller.setWorkTrace(options.traceWork, options.solveHoldMs);
    controller.warmUpSolver();   // in the background: the first solve is not noticeable
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
}

void Session::report(const std::string& message) {
    std::cout << message << std::endl;
    hud.record(message);
}

// NxN mode: the 3x3 cube (with its solver) always exists; the other sizes have their own controller
void Session::changeSize(int t) {
    t = std::clamp(t, 2, 5);
    if (t == application.hudState.size && (t == 3 || controllerN)) return;
    try {
        if (t == 3) {
            if (controllerN) controller.setSpeed(controllerN->speed());
            application.controllerN = nullptr;
            controllerN.reset();
        } else if (!controllerN) {
            controllerN = std::make_unique<ControllerN>(
                t, renderer.program(), renderer.texture(), [this](const std::string& m) { report(m); },
                controller.speed());
            application.controllerN = controllerN.get();
        } else {
            controllerN->reset(t);
        }
        application.hudState.size = t;
        application.mouseMode = Application::MouseMode::Nothing;
        application.hit = picking::Hit();
        report("Cube " + std::to_string(t) + "x" + std::to_string(t));
    } catch (const std::exception& e) {
        report(std::string("Could not change size (") + e.what() + "); keeping the current one");
    }
}

// Draws the current scene (3x3 or NxN) with the application camera
void Session::drawScene(int width, int height) {
    if (options.verify) serviceWindow();
    if (controllerN)
        renderer.draw(application.camera, width, height, SceneN{controller.lighting(), controllerN->cube()});
    else
        renderer.draw(application.camera, width, height, controller);
}

// Verifications and benchmarks chain many frames WITHOUT going through the main loop. If the window's message queue
// is not serviced, Windows marks it "(not responding)" and paints it white: no run may leave it like that. It is
// serviced (events + buffer swap) at most every 50 ms. The swap happens BEFORE drawing, so the later read of the
// back buffer still sees the frame that was just drawn.
void Session::serviceWindow() {
    const double t = glfwGetTime();
    if (t - lastAttention_ < 0.05) return;
    lastAttention_ = t;
    glfwSwapBuffers(window);
    glfwPollEvents();
}

// Settings saved from the previous session (settings.ini next to the executable)
void Session::loadSettings() {
    if (pathSettings_.empty() || !std::filesystem::exists(pathSettings_)) return;
    const SavedSettings g = load_settings(pathSettings_);
    controller.lighting().setSettings(g.shading);
    controller.lighting().setOptions(g.shadows, g.bevel, g.attenuation);
    controller.setSpeed(g.speed);
    if (options.sizeInitial < 2) changeSize(g.size);
    application.hudState.visible = g.hud;
    if (g.hasCamera) {
        const float yr = glm::radians(g.yaw), pr = glm::radians(g.pitch);
        const glm::vec3 pos(g.camX, g.camY, g.camZ);
        application.camera.LookAt(
            pos + glm::vec3(std::cos(yr) * std::cos(pr), std::sin(pr), std::sin(yr) * std::cos(pr)), pos);
        application.camera.Zoom = g.zoom;
    }
}

void Session::saveCurrentSettings() {
    if (pathSettings_.empty()) return;
    SavedSettings g;
    const Lighting& lighting = controller.lighting();
    const Camera& camera = application.camera;
    g.shading = lighting.settings();
    g.shadows = lighting.shadows();
    g.bevel = lighting.bevel();
    g.attenuation = lighting.attenuation();
    g.speed = controllerN ? controllerN->speed() : controller.speed();
    g.size = application.hudState.size;
    g.hud = application.hudState.visible;
    g.hasCamera = true;
    // never the camera of the automatic framing: the view the user had before the animations (or the one they chose)
    const Camera saved = application.autoFrame.persistent(camera);
    g.camX = saved.Position.x;
    g.camY = saved.Position.y;
    g.camZ = saved.Position.z;
    g.yaw = saved.Yaw;
    g.pitch = saved.Pitch;
    g.zoom = saved.Zoom;
    if (!save_settings(pathSettings_, g))
        std::cout << "Warning: could not save the settings to " << pathSettings_.string() << std::endl;
}

void Session::makeCapture() {
    application.captureRequested = false;
    std::string message;
    if (!saveCapture(paths.captures(), application.width, application.height, message)) captureFailed_ = true;
    report(message);
}

int Session::run() {
    int result = exit_code::Ok;
    if (options.verify) result = run_verify(*this);
    if (options.bench) run_bench(*this);
    if (!options.bench && !options.verify) run_main_loop(*this);
    shutdown();
    // --capture must not report success when the image could not be written (unwritable destination, full disk...)
    if (options.capture && captureFailed_) result = exit_code::Failure;
    return result;
}

// Orderly shutdown: first REQUEST cancellation, then wait (solver threads are not abandoned)
void Session::shutdown() {
    if (application.guideState.screen == guide::Screen::Tutorial)
        restoreSnapshot();   // the tutorial must not end up in settings.ini
    if (!options.bench && !options.capture && !options.verify)
        saveCurrentSettings();   // a benchmark must not overwrite the user's settings
    controller.close();
    application.controller = nullptr;
    application.controllerN = nullptr;
    application.hud = nullptr;
    hud.close();   // with the context current and before destroying the controller
}
