// Held keys, proportional to time: camera movement (arrows) and manual light (A/D, U/J, O/P).
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "session.h"

// A key counts as pressed if the user holds it or the demonstration is "holding" it
bool Session::pressed(int key) const { return glfwGetKey(window, key) == GLFW_PRESS || application.demoHoldsKey(key); }

// Shift + arrows MOVE the camera (left/right sideways, up/down up and down); without Shift: zoom and orbit
void Session::updateCameraKeys(float dt) {
    Camera& camera = application.camera;
    CameraTransition& transition = application.transition;
    const bool viewTransition = transition.active;
    const bool caps = pressed(GLFW_KEY_LEFT_SHIFT) || pressed(GLFW_KEY_RIGHT_SHIFT);
    if (caps) {
        const float v = camera.MovementSpeed * dt;
        bool moved = false;
        if (pressed(GLFW_KEY_LEFT)) {
            camera.ProcessKeyboard(LEFT, dt);
            moved = true;
        }
        if (pressed(GLFW_KEY_RIGHT)) {
            camera.ProcessKeyboard(RIGHT, dt);
            moved = true;
        }
        if (pressed(GLFW_KEY_UP)) {
            camera.Position += camera.Up * v;
            moved = true;
        }
        if (pressed(GLFW_KEY_DOWN)) {
            camera.Position -= camera.Up * v;
            moved = true;
        }
        if (moved) transition.active = false;
    } else {
        if (pressed(GLFW_KEY_UP)) camera.ProcessKeyboard(FORWARD, dt);
        if (pressed(GLFW_KEY_DOWN)) camera.ProcessKeyboard(BACKWARD, dt);
    }
    // Left / right (without Shift): orbit around the cube (the camera moves toward that side)
    float turn = 0.0f;
    if (!caps && pressed(GLFW_KEY_LEFT)) turn += app_const::KEY_ORBIT_SPEED * dt;
    if (!caps && pressed(GLFW_KEY_RIGHT)) turn -= app_const::KEY_ORBIT_SPEED * dt;
    if (application.hudState.autoOrbit) turn += app_const::AUTO_ORBIT_SPEED * dt;
    if (turn != 0.0f) {
        transition.active = false;
        camera.Orbit(controller.primary().centerCurrent(), turn, 0.0f);
    }
    transition.advance(camera, dt);
    updateFraming(dt, viewTransition || transition.active);
}

void Session::updateFraming(float dt, bool viewTransition) {
    Application& a = application;
    if (pendingAnimations_ && (hud.insetLeft() > 0.0f || hud.insetRight() > 0.0f || ++pendingFrames_ > 4)) {
        pendingAnimations_ = false;
        if (options.animSnake) controller.toggleSnake();
        if (options.animBreathing) controller.toggleBreathing();
        if (options.animExpansion) controller.toggleExpansion();
    }
    framing::SceneView view;
    view.animating = !controllerN && controller.choreographies().anyActive();
    view.aspect = a.height > 0 ? static_cast<float>(a.width) / static_cast<float>(a.height) : 1.0f;
    view.viewTransition = viewTransition;
    if (controllerN)
        view.primary = {controllerN->cube().centerCurrent(), controllerN->cube().radiusCurrent()};
    else
        view.primary = {controller.primary().centerCurrent(), controller.primary().radiusCurrent()};
    // The HUD columns that are on screen: every framing (animation, restore, Fit view at rest) keeps the cube clear of
    // them
    if (hud.insetLeft() > 0.0f || hud.insetRight() > 0.0f) {
        view.insetLeft = hud.insetLeft();
        view.insetRight = hud.insetRight();
    }
    if (view.animating) {
        view.envelope = controller.animationSpheres();
        view.now = controller.sceneSpheres();
    }
    a.autoFrame.update(a.camera, view, dt);
    // Depth precision: with the scene far away (the animations) the near plane moves out; at rest it is the default
    if (view.animating || a.autoFrame.busy())
        a.camera.Near =
            framing::near_plane(a.camera, view.animating ? view.now : std::vector<framing::Sphere>{view.primary});
    else
        a.camera.Near = NEAR_PLANE;
    a.hudState.autoFraming = a.autoFrame.engaged();
    a.hudState.manualDuringAnimation = a.autoFrame.released();
}

// Manual light: A/D = X, U/J = Y, O/P = Z
void Session::updateManualLight(float dt) {
    glm::vec3 dir(0.0f);
    if (pressed(GLFW_KEY_D)) dir.x += 1.0f;
    if (pressed(GLFW_KEY_A)) dir.x -= 1.0f;
    if (pressed(GLFW_KEY_U)) dir.y += 1.0f;
    if (pressed(GLFW_KEY_J)) dir.y -= 1.0f;
    if (pressed(GLFW_KEY_P)) dir.z += 1.0f;
    if (pressed(GLFW_KEY_O)) dir.z -= 1.0f;
    controller.moveLight(dir, dt, application.camera.Position);
}
