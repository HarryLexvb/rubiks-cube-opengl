// Menu, tutorial and demonstrations: what the program does for the user while it teaches.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>

#include "input.h"
#include "session.h"

// Snapshot of what the tutorial is going to change (lights, camera, size, speed): restored on leaving it, so the
// tutorial leaves no changes in the game or in settings.ini.
void Session::takeSnapshot() {
    snapshot_.lighting = controller.lighting();
    snapshot_.camera = application.camera;
    snapshot_.size = application.hudState.size;
    snapshot_.speed = controllerN ? controllerN->speed() : controller.speed();
    snapshot_.valid = true;
}

void Session::restoreSnapshot() {
    if (!snapshot_.valid) return;
    snapshot_.valid = false;
    application.demos.clear();
    controller.lighting() = snapshot_.lighting;
    application.camera = snapshot_.camera;
    application.transition.active = false;
    application.autoFrame.cancel();   // the camera was just replaced: the framing must not "restore" anything
    changeSize(snapshot_.size);
    controller.setSpeed(snapshot_.speed);
    if (controllerN) controllerN->setSpeed(snapshot_.speed);
    application.hudState.autoOrbit = false;
}

// Preparations the tutorial requests before each step (see guide::Preparation)
void Session::applyPreparation(unsigned flags) {
    if (flags & guide::P_BASE) {
        application.hudState.visible = true;
        application.hudState.help = false;
        application.hudState.autoOrbit = false;
        controller.setSpeed(Rubik::STEPS_PER_TURN);
        if (controllerN) controllerN->setSpeed(Rubik::STEPS_PER_TURN);
    }
    if (flags & guide::P_SIZE_3) changeSize(3);
    if (flags & guide::P_DEFAULT_LIGHTS) controller.lighting() = Lighting();
    if (flags & guide::P_CUBE_SOLVED) {
        try {
            if (controllerN)
                controllerN->reset(controllerN->size());
            else
                controller.resetAll(app_const::INITIAL_SEPARATION);
        } catch (const std::exception& e) { report(std::string("Could not prepare the cube (") + e.what() + ")"); }
    }
    if (flags & guide::P_CUBE_SCRAMBLED) {
        if (controllerN)
            controllerN->scrambleRandom();
        else
            scrambleRandom(controller, application.scrambles);
    }
    // front view slightly farther than the normal one: the tutorial panel covers the lower part of the screen
    if (flags & guide::P_FRONT_VIEW)
        application.transition.start(application.camera, controller.primary().centerCurrent(),
                                     glm::vec3(0.0f, 0.0f, 10.5f));
}

// What the program does for the user in the demonstration. Keys go through the SAME path as the user's.
void Session::runAction(const guide::Action& ac) {
    using T = guide::Action::Type;
    switch (ac.type) {
    case T::Key:
        application.syntheticKey = true;
        key_callback(window, ac.key, 0, GLFW_PRESS, ac.mods);
        application.syntheticKey = false;
        break;
    case T::Keep:
    case T::Orbit:
    case T::Zoom:
        application.demos.push_back({ac, ac.sec});
        break;
    case T::Notation:
        if (controllerN)
            controllerN->runNotation(ac.text);
        else
            controller.runNotation(ac.text);
        break;
    }
}

// Continuous demonstration actions: orbit and zoom advance in proportion to time; "hold a key" is resolved in pressed()
void Session::advanceDemos(float dt) {
    for (Application::DemoActive& d : application.demos) {
        const float chunk = std::min(dt, std::max(d.remaining, 0.0f));
        d.remaining -= dt;
        if (d.action.type == guide::Action::Type::Orbit && d.action.sec > 0.0f) {
            application.transition.active = false;
            application.camera.Orbit(controller.primary().centerCurrent(),
                                     static_cast<float>(d.action.value) / d.action.sec * chunk, 0.0f);
        } else if (d.action.type == guide::Action::Type::Zoom) {
            application.camera.ProcessMouseScroll(static_cast<float>(d.action.value) * chunk * 6.0f);
        }
    }
    application.demos.erase(std::remove_if(application.demos.begin(), application.demos.end(),
                                           [](const Application::DemoActive& d) { return d.remaining <= 0.0f; }),
                            application.demos.end());
}

// Demonstrations and tutorial advance (once per frame)
void Session::updateGuide(float dt) {
    advanceDemos(dt);
    guide::Guide& gs = application.guideState;
    if (gs.screen != guide::Screen::Tutorial) return;
    const bool sceneIdle = controller.idle() && (!controllerN || controllerN->idle()) &&
                           !application.transition.active && application.demos.empty();
    gs.tutorial.advance(dt, sceneIdle);
    if (const unsigned prep = gs.tutorial.takePreparation()) applyPreparation(prep);
    for (const guide::Action& ac : gs.tutorial.takeActions()) runAction(ac);
}

// Screen change (by click or key): snapshot on entering the tutorial, restore on leaving it, background cube turning in
// the menu
void Session::onScreenChange() {
    guide::Guide& gs = application.guideState;
    if (gs.screen == previousScreen_) return;
    const guide::Screen newScreen = gs.screen;
    if (newScreen == guide::Screen::Tutorial && previousScreen_ != guide::Screen::Tutorial) takeSnapshot();
    if (previousScreen_ == guide::Screen::Tutorial && newScreen != guide::Screen::Tutorial) {
        gs.tutorial.quit();
        restoreSnapshot();
    }
    if (newScreen == guide::Screen::Menu) {
        orbitBeforeMenu_ = application.hudState.autoOrbit;
        application.hudState.autoOrbit = true;
    } else if (previousScreen_ == guide::Screen::Menu)
        application.hudState.autoOrbit = orbitBeforeMenu_;
    previousScreen_ = newScreen;
}
