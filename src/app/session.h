// A running game: everything that owns OpenGL resources (HUD, controllers, cubes) plus the per-frame behavior shared
// by the interactive loop and the development modes. It lives inside the OpenGL context: it must be destroyed
// BEFORE the window.
//
// Split across several files by concern:
//   session.cpp     construction, cube size, settings, capture, shutdown
//   screens.cpp     menu / tutorial / demonstration actions
//   camera_keys.cpp held keys: camera movement and manual light
//   main_loop.cpp   the fixed-step interactive loop
//   verify.cpp, bench.cpp   development modes
#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include "app_paths.h"
#include "application.h"
#include "options.h"
#include "renderer.h"

struct GLFWwindow;

class Session {
public:
    Session(GLFWwindow* window, Application& application, const Options& options, const AppPaths& paths,
            Renderer& renderer);
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // Runs the requested mode (--verify, --bench or the interactive loop) and shuts down. Returns the exit code.
    int run();

    // ---- Collaborators (public: the modes and the loop are free functions that work on a Session) ----
    GLFWwindow* window;
    Application& application;
    const Options& options;
    const AppPaths& paths;
    Renderer& renderer;
    Hud hud;
    CubeController controller;
    std::unique_ptr<ControllerN> controllerN;   // != nullptr: 2x2, 4x4 or 5x5 cube

    // ---- Behavior ----
    void report(const std::string& message);   // console + HUD
    void changeSize(int size);
    void drawScene(int width, int height);
    void serviceWindow();   // keeps the window responsive during long runs without the main loop
    void saveCurrentSettings();
    void makeCapture();

    bool pressed(int key) const;   // held by the user or "held" by the demonstration
    void updateCameraKeys(float dt);
    // Frames the 3x3 animations and gives the user's view back when they stop (framing.h). Called at the end of
    // updateCameraKeys, after the arrows, the auto orbit and the preset-view transition had their say.
    void updateFraming(float dt, bool viewTransition);
    // Development option --animation: started when the HUD layout is known (or after a few frames without a HUD)
    bool pendingAnimations_ = false;
    int pendingFrames_ = 0;
    void updateManualLight(float dt);

    void updateGuide(float dt);   // demonstration actions and tutorial advance (once per frame)
    void onScreenChange();        // after a screen change (by click or key)
    void syncScreenTracking(guide::Screen screen) { previousScreen_ = screen; }   // tests that set the screen by hand

    // State used while the tutorial runs: snapshot of what it changes, to restore on leaving it
    void restoreSnapshot();

private:
    struct Snapshot {
        bool valid = false;
        Lighting lighting;
        Camera camera;
        int size = 3;
        int speed = Rubik::STEPS_PER_TURN;
    };

    void loadSettings();
    void shutdown();
    void takeSnapshot();
    void applyPreparation(unsigned flags);
    void runAction(const guide::Action& action);
    void advanceDemos(float dt);

    std::filesystem::path pathSettings_;
    double lastAttention_ = 0.0;
    Snapshot snapshot_;
    guide::Screen previousScreen_ = guide::Screen::Game;
    bool orbitBeforeMenu_ = false;
    bool captureFailed_ = false;   // a screenshot could not be written (decides the exit code of --capture)
};

// Development modes and the loop (verify.cpp, bench.cpp, main_loop.cpp)
int run_verify(Session& session);
void run_bench(Session& session);
void run_main_loop(Session& session);
