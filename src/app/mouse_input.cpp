// Mouse, scroll and framebuffer-size callbacks: a drag on a sticker turns that layer; a drag on empty space orbits the
// camera.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <glm/gtc/matrix_transform.hpp>

#include "application.h"
#include "input.h"
#include "mouse_drag.h"

namespace {

using app_const::EXTRA_FRAMES;

bool onMenuOrKeys(const Application& a) {
    return a.guideState.screen == guide::Screen::Menu || a.guideState.screen == guide::Screen::Keys;
}

glm::mat4 projectionOf(const Application& a) {
    const float aspect = static_cast<float>(a.width) / static_cast<float>(a.height);
    return glm::perspective(glm::radians(a.camera.Zoom), aspect, a.camera.Near, a.camera.Far);
}

// The cursor position is in WINDOW coordinates and picking works in framebuffer PIXELS: convert
glm::vec2 cursorInPixels(GLFWwindow* window, double x, double y) {
    int vw = 0, vh = 0, fw = 0, fh = 0;
    glfwGetWindowSize(window, &vw, &vh);
    glfwGetFramebufferSize(window, &fw, &fh);
    if (vw <= 0 || vh <= 0 || fw <= 0 || fh <= 0) return glm::vec2(static_cast<float>(x), static_cast<float>(y));
    return glm::vec2(static_cast<float>(x * fw / vw), static_cast<float>(y * fh / vh));
}

// Sticker under the cursor at the press, if the cube is at rest
void pickSticker(Application& a) {
    const bool modeN = a.controllerN != nullptr;
    if ((modeN ? !a.controllerN->idle() : !cubeTouchable(*a.controller)) || a.height <= 0) return;
    const picking::Ray r = picking::ray_from_screen(a.camera.GetViewMatrix(), projectionOf(a), a.startDrag.x,
                                                    a.startDrag.y, a.width, a.height);
    const picking::Hit g = modeN ? picking::hit(r, a.controllerN->cube().centers(), a.controllerN->cube().step() * 0.5f)
                                 : picking::hit(r, pieceCenters(a.controller->primary()), app_const::EDGE * 0.75f);
    if (g.has) {
        a.hit = g;
        a.mouseMode = Application::MouseMode::Layer;
    }
}

// Decides the layer turn from the drag and executes it (one turn per drag)
void dragLayer(Application& a, const glm::vec2& drag) {
    const glm::mat4 proj = projectionOf(a);
    if (a.controllerN) {
        const RubikN& cn = a.controllerN->cube();
        const auto turnN =
            picking::any_layer_turn_from_drag(a.hit, cn.centerCurrent(), cn.step(), cn.n(), drag, cn.centers(),
                                              a.camera.GetViewMatrix(), proj, a.width, a.height);
        if (turnN && a.controllerN->idle()) {
            a.controllerN->manualTurn(*turnN);
            a.guideState.tutorial.event(guide::Event::MouseTurn);
        }
    } else {
        const auto turn = picking::turn_from_drag(a.hit, a.controller->primary().centerCurrent(), app_const::PIECE_STEP,
                                                  drag, pieceCenters(a.controller->primary()), a.camera.GetViewMatrix(),
                                                  proj, a.width, a.height);
        if (turn && cubeTouchable(*a.controller)) {
            a.controller->manualTurn(*turn);
            a.guideState.tutorial.event(guide::Event::MouseTurn);
        }
    }
    a.mouseMode = Application::MouseMode::Nothing;
    a.hit = picking::Hit();
}

void orbitCamera(Application& a, float xpos, float ypos) {
    if (a.firstMouse) {
        a.lastX = xpos;
        a.lastY = ypos;
        a.firstMouse = false;
    }
    const float xoffset = xpos - a.lastX;
    const float yoffset = a.lastY - ypos;   // window Y coordinates go from top to bottom
    a.lastX = xpos;
    a.lastY = ypos;
    a.transition.active = false;
    const glm::vec3 target = a.controller ? a.controller->primary().centerCurrent() : glm::vec3(0.0f);
    a.camera.Orbit(target, xoffset * a.camera.MouseSensitivity, yoffset * a.camera.MouseSensitivity);
    if (xoffset != 0.0f || yoffset != 0.0f) a.guideState.tutorial.event(guide::Event::OrbitedCamera);
}

void mouseButtonImpl(GLFWwindow* window, int button, int action) {
    Application& a = application_of(window);
    a.framesExtra = EXTRA_FRAMES;
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (action == GLFW_RELEASE) {
        mouse_drag::release(a);
        return;
    }
    if (action != GLFW_PRESS || a.controller == nullptr) return;
    double x = 0.0, y = 0.0;
    glfwGetCursorPos(window, &x, &y);
    mouse_drag::press(a, {glm::vec2(static_cast<float>(x), static_cast<float>(y)), cursorInPixels(window, x, y)},
                      a.hud && a.hud->mouseCapture());
}

void mouseMoveImpl(GLFWwindow* window, double xposIn, double yposIn) {
    Application& a = application_of(window);
    a.framesExtra = 6;
    mouse_drag::move(
        a, {glm::vec2(static_cast<float>(xposIn), static_cast<float>(yposIn)), cursorInPixels(window, xposIn, yposIn)},
        glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
}

}   // namespace

namespace mouse_drag {

// Left button: on a sticker it starts a layer turn; on empty space, camera orbit
void press(Application& a, const Cursor& at, bool overHud) {
    if (onMenuOrKeys(a)) return;
    if (overHud) {
        a.mouseMode = Application::MouseMode::Nothing;
        return;
    }
    a.startDrag = at.pixels;
    a.firstMouse = true;
    a.mouseMode = Application::MouseMode::Camera;
    pickSticker(a);
}

void release(Application& a) {
    a.mouseMode = Application::MouseMode::Nothing;
    a.hit = picking::Hit();
}

void move(Application& a, const Cursor& at, bool leftDown) {
    if (a.mouseMode == Application::MouseMode::Nothing || !leftDown) {
        a.firstMouse = true;
        return;
    }
    if (a.mouseMode == Application::MouseMode::Layer) {
        const glm::vec2 drag = at.pixels - a.startDrag;
        if (glm::length(drag) < app_const::DRAG_THRESHOLD || a.controller == nullptr || a.height <= 0) return;
        dragLayer(a, drag);
        return;
    }
    orbitCamera(a, at.window.x, at.window.y);
}

}   // namespace mouse_drag

void framebuffer_size_callback(GLFWwindow* window, int w, int h) {
    Application& a = application_of(window);
    a.framesExtra = EXTRA_FRAMES;
    a.width = w;
    a.height = h;
    glViewport(0, 0, static_cast<GLsizei>(w), static_cast<GLsizei>(h));
}

void scroll_callback(GLFWwindow* window, double /*xoffset*/, double yoffset) {
    Application& a = application_of(window);
    a.framesExtra = EXTRA_FRAMES;
    if (a.hud && a.hud->mouseCapture()) return;
    if (onMenuOrKeys(a)) return;
    a.camera.ProcessMouseScroll(static_cast<float>(yoffset));
    a.guideState.tutorial.event(guide::Event::Zoom);
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int /*mods*/) {
    runGuarded(window, [&] { mouseButtonImpl(window, button, action); });
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    runGuarded(window, [&] { mouseMoveImpl(window, xpos, ypos); });
}
