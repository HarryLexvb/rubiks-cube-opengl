// State shared by the GLFW callbacks and the main loop (reached through glfwGetWindowUserPointer), plus the
// constants that describe the scene and the loop. It owns nothing: the controllers and the HUD belong to Session.
#pragma once

#include <vector>

#include <glm/glm.hpp>

#include "camera.h"
#include "controller.h"
#include "controller_n.h"
#include "framing.h"
#include "hud.h"
#include "picking.h"
#include "random.h"
#include "tutorial.h"

struct GLFWwindow;
struct Options;

namespace app_const {
inline constexpr int NUMBER_OF_CUBES = 20;    // 1 primary + 19 copies for the choreographies
inline constexpr float TICK = 1.0f / 60.0f;   // the logic advances at 60 steps per second, independent of the fps
inline constexpr float EDGE = 0.8f;           // edge size of the cubies
inline constexpr float INITIAL_SEPARATION = 0.0f;
inline constexpr float PIECE_STEP =
    EDGE * 1.5f;   // distance between centers of neighboring pieces (piece side = 1.5 * edge)
inline constexpr float DRAG_THRESHOLD = 14.0f;     // drag pixels before deciding the layer turn
inline constexpr float KEY_ORBIT_SPEED = 70.0f;    // degrees per second with the arrow keys
inline constexpr float AUTO_ORBIT_SPEED = 22.0f;   // degrees per second with the automatic orbit
inline constexpr int EXTRA_FRAMES = 12;            // frames drawn after an input (ImGui needs 1-2 to reflect a change)
}   // namespace app_const

struct Application {
    enum class MouseMode { Nothing, Camera, Layer };
    struct DemoActive {
        guide::Action action;
        float remaining;
    };

    Camera camera{glm::vec3(0.0f, 0.0f, 8.0f)};
    // Owns the 3x3 scramble generator (seeded from entropy; only the main thread uses it)
    cube::ScrambleGenerator scrambles = cube::ScrambleGenerator::from_entropy();
    CubeController* controller = nullptr;
    ControllerN* controllerN = nullptr;   // != nullptr: a 2x2, 4x4 or 5x5 cube is shown instead of the 3x3
    int sizeRequest = -1;                 // F3 key: handled by the main loop
    int framesExtra = 0;                  // after each input a few more frames are drawn
    guide::Guide guideState;              // current screen (menu, game, keys, tutorial) and tutorial state
    bool syntheticKey =
        false;   // true while the tutorial presses keys in the demonstration (they do not count as the user's)
    std::vector<DemoActive> demos;   // continuous demonstration actions (hold a key, orbit, zoom)
    Hud* hud = nullptr;
    HudState hudState;
    CameraTransition transition;
    framing::AutoFrame autoFrame;   // frames the 3x3 animations and gives the user's view back afterwards
    MouseMode mouseMode = MouseMode::Nothing;
    picking::Hit hit;   // sticker touched on press (Layer mode)
    glm::vec2 startDrag{0.0f};
    bool captureRequested = false;
    float lastX = SCR_WIDTH / 2.0f, lastY = SCR_HEIGHT / 2.0f;
    bool firstMouse = true;
    int width = SCR_WIDTH, height = SCR_HEIGHT;

    bool demoHoldsKey(int key) const;
};

// Application state of the window the callbacks are attached to
Application& application_of(GLFWwindow* window);

// Initial screen, camera speed and framebuffer size from the command-line options
void configure_application(Application& application, GLFWwindow* window, const Options& options);

// Preset views (keys 4..7): camera destination, looking at the cube center
glm::vec3 destinationView(int i);

// Random 15-move scramble (only when the cube is idle)
void scrambleRandom(CubeController& c, cube::ScrambleGenerator& generator);

// Current centers of the 27 pieces of the primary cube (the cube must be at rest)
std::vector<glm::vec3> pieceCenters(const Rubik& r);

// The cube can be touched with the mouse only when fully at rest (no turns, queue, solver or animations moving it)
bool cubeTouchable(const CubeController& c);
