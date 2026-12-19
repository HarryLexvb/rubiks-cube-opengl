// --verify: real renderer test. Every combination of options draws without OpenGL errors, bloom changes the image, the
// NxN cubes are visible, and the menu, tutorial, HUD, floor and camera keys work through the real callbacks.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <thread>
#include <vector>

#include "ground.h"
#include "input.h"
#include "session.h"

namespace {

using app_const::INITIAL_SEPARATION;
using Pixels = std::vector<unsigned char>;

class Verifier {
public:
    explicit Verifier(Session& session)
        : s(session), application(session.application), controller(session.controller),
          gu(session.application.guideState) {}

    int run();

private:
    Session& s;
    Application& application;
    CubeController& controller;
    guide::Guide& gu;
    int failures = 0, combos = 0;

    void fail(const char* message) {
        std::cout << "VERIFY: " << message << std::endl;
        ++failures;
    }
    void errors(const char* place);
    Pixels readBack() const;
    void draw() { s.drawScene(application.width, application.height); }
    void setShading(bool tonemap, float bloom);

    void optionCombinations();
    void sizeChanges();
    void sizedCubes();
    void sizedCubeVisible();
    void menuAndTutorial();
    void hudDeadlock();
    void floorClearance();
    void cameraKeys();
    void bloomChangesImage();

    // menu and tutorial helpers
    void key(int code, int mods = 0) {
        key_callback(s.window, code, 0, GLFW_PRESS, mods);
        s.onScreenChange();
    }
    void ticks(int n);
    void menuNavigation();
    std::size_t walkTutorial();   // returns the number of steps completed
};

void Verifier::errors(const char* place) {
    bool has = false;
    for (GLenum e = glGetError(); e != GL_NO_ERROR; e = glGetError()) {
        std::cout << "VERIFY: OpenGL error 0x" << std::hex << e << std::dec << " in " << place << std::endl;
        has = true;
    }
    if (has) ++failures;
}

Pixels Verifier::readBack() const {
    Pixels px(static_cast<std::size_t>(application.width) * static_cast<std::size_t>(application.height) * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, application.width, application.height, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    return px;
}

void Verifier::setShading(bool tonemap, float bloom) {
    Lighting::Settings shading = controller.lighting().settings();
    shading.tonemap = tonemap;
    shading.bloom = bloom;
    controller.lighting().setSettings(shading);
}

void Verifier::ticks(int n) {
    for (int i = 0; i < n; ++i) {
        controller.advance();
        if (s.controllerN) s.controllerN->advance();
        application.transition.advance(application.camera, 1.0f / 60.0f);
    }
}

// Tone mapping, sky, soft shadows, skins and bloom levels
void Verifier::optionCombinations() {
    const float blooms[] = {0.0f, 0.35f, 1.5f};
    for (int tm = 0; tm < 2; ++tm)
        for (int sky = 0; sky < 2; ++sky)
            for (int softShadows = 0; softShadows < 2; ++softShadows)
                for (int skin = 0; skin < Lighting::NUM_SKINS; ++skin)
                    for (float bl : blooms) {
                        Lighting::Settings shading = controller.lighting().settings();
                        shading.tonemap = tm != 0;
                        shading.sky = sky != 0;
                        shading.skin = skin;
                        shading.bloom = bl;
                        shading.corners = 0.2f;
                        shading.reflection = 0.5f;
                        controller.lighting().setSettings(shading);
                        controller.lighting().setOptions(softShadows != 0, true, true);
                        for (int i = 0; i < 2; ++i) draw();
                        errors("combination");
                        ++combos;
                    }
}

// Size changes (they recreate the HDR framebuffer), including the minimum
void Verifier::sizeChanges() {
    const int size[][2] = {{640, 480},  {2, 2},     {1, 1},
                           {1100, 720}, {333, 217}, {application.width, application.height}};
    setShading(true, 0.5f);
    for (const auto& t : size) {
        s.drawScene(t[0], t[1]);
        errors("size");
        ++combos;
    }
}

// NxN cubes: each size, with and without bloom, with a half-done turn (the animation is drawn) and with a full scramble
void Verifier::sizedCubes() {
    for (int tn : {2, 4, 5, 3}) {
        s.changeSize(tn);
        if (application.hudState.size != tn) {
            std::cout << "VERIFY: could not change to size " << tn << std::endl;
            ++failures;
            continue;
        }
        for (float bl : {0.0f, 0.35f}) {
            setShading(true, bl);
            ControllerN* n = s.controllerN.get();
            if (n) {
                n->manualTurn(cube_n::Turn{1, 0, 1});
                for (int i = 0; i < 6; ++i) n->advance();   // halfway through a turn
            }
            draw();
            errors("cube size");
            if (n)
                for (int i = 0; i < 200 && !n->idle(); ++i) n->advance();
            ++combos;
        }
        if (ControllerN* n = s.controllerN.get()) {
            n->scrambleRandom();
            for (int i = 0; i < 4000 && !n->idle(); ++i) n->advance();
            draw();
            errors("NxN scramble");
            ++combos;
        }
    }
}

// The NxN cube must be visible (not black) and not identical to the 3x3
void Verifier::sizedCubeVisible() {
    s.changeSize(2);
    draw();
    const Pixels two = readBack();
    s.changeSize(3);
    draw();
    const Pixels three = readBack();
    std::size_t dist = 0;
    for (std::size_t i = 0; i < two.size(); ++i)
        if (two[i] != three[i]) ++dist;
    if (dist == 0) fail("the 2x2 is drawn identically to the 3x3");
}

// menu: game keys do nothing; 1..4 and Esc navigate
void Verifier::menuNavigation() {
    gu.screen = guide::Screen::Menu;
    gu.gameInProgress = false;
    gu.choosingChapter = false;
    s.syncScreenTracking(guide::Screen::Menu);
    key(GLFW_KEY_Q);
    ticks(60);
    if (!controller.history().empty() || controller.primary().busy() || gu.screen != guide::Screen::Menu)
        fail("in the menu the Q key must not turn the cube");
    key(GLFW_KEY_ESCAPE);
    if (gu.screen != guide::Screen::Menu || gu.quitRequest)
        fail("Esc in the initial menu must neither quit nor enter the game");
    key(GLFW_KEY_2);
    if (gu.screen != guide::Screen::Keys) fail("key 2 opens the key list");
    key(GLFW_KEY_ESCAPE);
    if (gu.screen != guide::Screen::Menu) fail("Esc returns from the key list to the menu");
    key(GLFW_KEY_3);
    if (!gu.choosingChapter) fail("key 3 opens the chapter list");
    key(GLFW_KEY_ESCAPE);
    if (gu.choosingChapter || gu.screen != guide::Screen::Menu) fail("Esc closes the chapter list");
    key(GLFW_KEY_1);
    if (gu.screen != guide::Screen::Game || !gu.gameInProgress) fail("key 1 enters the game");
    key(GLFW_KEY_ESCAPE);
    if (gu.screen != guide::Screen::Menu) fail("Esc in the game opens the menu");
    key(GLFW_KEY_ESCAPE);
    if (gu.screen != guide::Screen::Game) fail("Esc in the menu with a game in progress returns to the game");
    key(GLFW_KEY_ESCAPE);
}

// Full tutorial: each step completes with what it expects (real key or event), at simulated time with the real cube
std::size_t Verifier::walkTutorial() {
    key(GLFW_KEY_3);
    key(GLFW_KEY_0);
    if (gu.screen != guide::Screen::Tutorial || !gu.tutorial.active() || gu.tutorial.total() != guide::steps().size())
        fail("3 and 0 start the full tutorial");
    const double tutorialStart = glfwGetTime();
    bool demoAlreadyMoved =
        false;   // in the Q key step the demonstration ALREADY moved the cube and yet the step stays pending
    std::size_t stepsCompleted = 0, actionsRunning = 0;
    int lastIndex = -1;
    while (gu.tutorial.active() && !gu.tutorial.finished() && glfwGetTime() - tutorialStart < 170.0) {
        s.serviceWindow();
        s.updateGuide(1.0f / 60.0f);
        controller.probe();
        ticks(1);
        if (!application.demos.empty()) ++actionsRunning;
        const bool spare =
            controller.idle() && (!s.controllerN || s.controllerN->idle()) && !application.transition.active;
        if (!spare || gu.tutorial.phase() != guide::Tutorial::Phase::Practicing) {
            if (!spare) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        const guide::Step* p = gu.tutorial.step();
        if (static_cast<int>(gu.tutorial.index()) == lastIndex) continue;   // already handled for this step
        lastIndex = static_cast<int>(gu.tutorial.index());
        if (p->cond == guide::Condition::Key) {
            if (p->key == GLFW_KEY_Q && !demoAlreadyMoved) {
                demoAlreadyMoved = controller.movesMade() >= 1;
            }   // the demo already moved the cube
            key(p->key, p->mods);
            if (gu.tutorial.phase() != guide::Tutorial::Phase::Done) {
                std::cout << "VERIFY: the key of step '" << p->title << "' did not complete it" << std::endl;
                ++failures;
                break;
            }
        } else if (p->cond == guide::Condition::Event) {
            if (!gu.tutorial.event(p->event)) {
                std::cout << "VERIFY: the event of step '" << p->title << "' did not complete it" << std::endl;
                ++failures;
                break;
            }
        } else {
            key(GLFW_KEY_ENTER);
        }
        ++stepsCompleted;
    }
    if (!gu.tutorial.finished()) {
        std::cout << "VERIFY: the tutorial did not reach the end (step " << gu.tutorial.index() + 1 << " of "
                  << gu.tutorial.total() << ")" << std::endl;
        ++failures;
    }
    if (stepsCompleted != guide::steps().size()) {
        std::cout << "VERIFY: completed " << stepsCompleted << " steps out of " << guide::steps().size() << std::endl;
        ++failures;
    }
    if (!demoAlreadyMoved) fail("the demonstration must perform the action without completing the step by itself");
    if (actionsRunning == 0) fail("the continuous demonstrations (hold, orbit, zoom) did not run");
    return stepsCompleted;
}

// Menu and tutorial with the real keys (key_callback): key wiring, events, preparations and demonstrations
void Verifier::menuAndTutorial() {
    const int failuresBefore = failures;
    s.changeSize(3);
    controller.resetAll(INITIAL_SEPARATION);
    const Lighting lightingBefore = controller.lighting();
    const glm::vec3 cameraBefore = application.camera.Position;
    const int speedBefore = controller.speed();
    menuNavigation();
    const std::size_t stepsCompleted = walkTutorial();
    // on leaving the tutorial the user's state is restored (lights, camera, size, speed)
    key(GLFW_KEY_ESCAPE);
    if (gu.screen != guide::Screen::Menu || gu.tutorial.active()) fail("Esc leaves the tutorial for the menu");
    const Lighting::Settings& a0 = lightingBefore.settings();
    const Lighting::Settings& a1 = controller.lighting().settings();
    const bool restored = application.hudState.size == 3 && !s.controllerN && controller.speed() == speedBefore &&
                          glm::length(application.camera.Position - cameraBefore) < 1e-4f && a0.skin == a1.skin &&
                          a0.bloom == a1.bloom && a0.sky == a1.sky &&
                          lightingBefore.shadows() == controller.lighting().shadows() &&
                          lightingBefore.bevel() == controller.lighting().bevel() &&
                          lightingBefore.active() == controller.lighting().active();
    if (!restored) fail("leaving the tutorial did not restore the user's camera, lights, size or speed");
    key(GLFW_KEY_ESCAPE);   // back to the game
    std::cout << "VERIFY menu and tutorial: " << (failures == failuresBefore ? "OK" : "FAILED") << " ("
              << stepsCompleted << " steps walked through with the real keys)" << std::endl;
}

// Deadlock regression: a panel button calls the controller, which reports with Hud::record() INSIDE frame().
// If record() waited on a lock that frame() holds, the window would become "not responding". The watchdog aborts if
// that happens.
void Verifier::hudDeadlock() {
    std::atomic<bool> finished(false);
    std::thread watchdog([&finished]() {
        for (int i = 0; i < 150 && !finished.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (!finished.load()) {
            std::cout << "VERIFY: DEADLOCK: reporting from a panel button hangs the interface" << std::endl;
            std::_Exit(1);
        }
    });
    gu.screen = guide::Screen::Game;
    bool hookRan = false;
    s.hud.inTests = [&]() {
        hookRan = true;
        controller.runNotation(
            "R Q");   // invalid notation: the controller reports (just like the Solve button when it starts computing)
        controller.solve();   // no turns and no scrambled cube: it also reports
    };
    s.hud.frame(controller, nullptr, application.hudState, gu, 0.016f);
    s.hud.frame(controller, nullptr, application.hudState, gu, 0.016f);   // fresh messages are drawn on the next one
    s.hud.inTests = nullptr;
    finished = true;
    watchdog.join();
    if (!hookRan) fail("the HUD test hook did not run");
}

// The floor lowers when Snake and Expansion move cubes away and none goes through it; afterwards it returns to its
// normal height
void Verifier::floorClearance() {
    const int failuresBefore = failures;
    s.changeSize(3);
    controller.resetAll(INITIAL_SEPARATION);
    gu.screen = guide::Screen::Game;
    controller.lighting().setOptions(true, true, true);
    float groundLowest = 0.0f, worstClearance = 1e30f;
    auto observe = [&]() {
        draw();
        float minY = 1e30f;
        controller.forEachVisible([&minY](const Rubik& r) { minY = std::min(minY, r.minY()); });
        worstClearance = std::min(
            worstClearance,
            minY - s.renderer.heightGround());   // distance from the lowest point to the floor (must be >= MARGIN)
        groundLowest = std::min(groundLowest, s.renderer.heightGround());
    };
    observe();
    controller.toggleSnake();
    for (int i = 0; i < 1500; ++i) {
        controller.advance();
        if (i % 5 == 0) observe();
    }
    controller.toggleSnake();
    controller.toggleExpansion();
    for (int i = 0; i < 1500; ++i) {
        controller.advance();
        if (i % 5 == 0) observe();
    }
    controller.toggleExpansion();
    for (int i = 0; i < 8; ++i) {
        controller.expand();
        controller.advance();
        observe();
    }
    errors("ground");
    if (worstClearance < ground::MARGIN - 1e-3f) {
        std::cout << "VERIFY: a cube came within " << worstClearance << " of the floor (minimum " << ground::MARGIN
                  << "): it goes through it" << std::endl;
        ++failures;
    }
    if (groundLowest > ground::BASE - 0.3f) {
        std::cout << "VERIFY: the floor did not lower with the animations (minimum " << groundLowest << ")"
                  << std::endl;
        ++failures;
    }
    controller.resetAll(INITIAL_SEPARATION);
    const double riseStart = glfwGetTime();
    while (std::fabs(s.renderer.heightGround() - ground::BASE) > 0.01f && glfwGetTime() - riseStart < 6.0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        observe();
    }
    if (std::fabs(s.renderer.heightGround() - ground::BASE) > 0.01f) {
        std::cout << "VERIFY: the floor did not return to its normal height (" << s.renderer.heightGround() << ")"
                  << std::endl;
        ++failures;
    }
    std::cout << "VERIFY floor: " << (failures == failuresBefore ? "OK" : "FAILED") << " (lowered to " << groundLowest
              << "; minimum clearance " << worstClearance << ")" << std::endl;
}

// Camera keys with the real movement: Shift + arrows MOVE the camera (no rotation); without Shift they orbit and zoom
void Verifier::cameraKeys() {
    const int failuresBefore = failures;
    controller.resetAll(INITIAL_SEPARATION);
    gu.screen = guide::Screen::Game;
    Camera& camera = application.camera;
    // Showing the game screen puts the HUD columns on screen: the framing places the resting cube clear of them ONCE (a
    // glide). Let it finish here so it is not mistaken for camera movement by the checks below.
    for (int i = 0; i < 600; ++i) s.updateCameraKeys(1.0f / 60.0f);
    auto resetCamera = [&]() {
        camera = Camera(glm::vec3(0.0f, 0.0f, 8.0f));
        application.autoFrame.cancel();   // the camera is replaced from outside (the framing must not restore anything)
        camera.MovementSpeed = 5.0f;
        application.transition.active = false;
        application.demos.clear();
    };
    auto holdKeys = [&](std::initializer_list<int> keys) {
        application.demos.clear();
        for (int t : keys) {
            guide::Action a;
            a.type = guide::Action::Type::Keep;
            a.key = t;
            a.sec = 10.0f;
            application.demos.push_back({a, 10.0f});
        }
        for (int i = 0; i < 60; ++i) s.updateCameraKeys(1.0f / 60.0f);
        application.demos.clear();
    };
    auto isClose = [](const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 0.05f; };
    resetCamera();
    const glm::vec3 pos0 = camera.Position, front0 = camera.Front, right0 = camera.Right, up0 = camera.Up;
    const float v = camera.MovementSpeed;
    holdKeys({GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT});
    const bool sideRight = isClose(camera.Position, pos0 + right0 * v) && glm::length(camera.Front - front0) < 1e-5f;
    holdKeys({GLFW_KEY_RIGHT_SHIFT, GLFW_KEY_LEFT});
    const bool sideLeft = isClose(camera.Position, pos0) && glm::length(camera.Front - front0) < 1e-5f;
    holdKeys({GLFW_KEY_LEFT_SHIFT, GLFW_KEY_UP});
    const bool up = isClose(camera.Position, pos0 + up0 * v) && glm::length(camera.Front - front0) < 1e-5f;
    holdKeys({GLFW_KEY_LEFT_SHIFT, GLFW_KEY_DOWN});
    const bool low = isClose(camera.Position, pos0);
    resetCamera();
    holdKeys({GLFW_KEY_UP});
    const bool zoom = isClose(camera.Position, pos0 + front0 * v);
    resetCamera();
    holdKeys({GLFW_KEY_LEFT});
    const float distance = glm::length(camera.Position - controller.primary().centerCurrent());
    const bool orbit = glm::length(camera.Front - front0) > 0.1f && std::fabs(distance - glm::length(pos0)) < 0.05f;
    resetCamera();
    if (!sideRight || !sideLeft) fail("Shift + left/right must move the camera sideways without rotating it");
    if (!up || !low) fail("Shift + up/down must raise and lower the camera");
    if (!zoom) fail("the up arrow (without Shift) must move the camera closer");
    if (!orbit) fail("the left arrow (without Shift) must orbit around the cube at a constant distance");
    std::cout << "VERIFY camera keys: " << (failures == failuresBefore ? "OK" : "FAILED") << std::endl;
}

// Bloom must change the image (with strong reflection there are very bright areas)
void Verifier::bloomChangesImage() {
    Lighting::Settings shading = controller.lighting().settings();
    shading.tonemap = true;
    shading.reflection = 1.0f;
    shading.bloom = 0.0f;
    controller.lighting().setSettings(shading);
    draw();
    const Pixels without = readBack();
    shading.bloom = 1.5f;
    controller.lighting().setSettings(shading);
    draw();
    const Pixels withBloom = readBack();
    errors("readback");
    std::size_t differing = 0, nonBlack = 0;
    for (std::size_t i = 0; i < without.size(); ++i) {
        if (without[i] != withBloom[i]) ++differing;
        if (withBloom[i] > 8) ++nonBlack;
    }
    if (differing == 0) fail("bloom does not change the image");
    if (nonBlack < withBloom.size() / 4) fail("the image is almost black");
    std::cout << "VERIFY " << (failures == 0 ? "OK" : "FAILED") << ": " << combos << " configurations, " << differing
              << " components change with bloom, " << failures << " failures" << std::endl;
}

int Verifier::run() {
    errors("start");
    optionCombinations();
    sizeChanges();
    sizedCubes();
    sizedCubeVisible();
    menuAndTutorial();
    hudDeadlock();
    floorClearance();
    cameraKeys();
    bloomChangesImage();
    return failures == 0 ? 0 : 1;
}

}   // namespace

int run_verify(Session& session) { return Verifier(session).run(); }
