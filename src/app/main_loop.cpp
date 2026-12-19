// Interactive loop: fixed time step (60 logic steps per second), drawing, HUD requests and idle sleeping.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdio>
#include <iostream>

#include "input.h"
#include "session.h"

namespace {

using app_const::TICK;

constexpr float MAX_FRAME_DELTA = 0.25f;   // avoids jumps after a pause
constexpr int MAX_STEPS_PER_FRAME = 5;
constexpr double SLOW_FRAME_SECONDS =
    0.040;   // --profile: a "slow" frame takes more than this, not counting the idle wait

// true if something requires drawing and advancing the logic at a constant rate. When false the application sleeps
// until the next event (keyboard, mouse, window) instead of redrawing an unchanged image 60 times per second.
bool hasPendingWork(const Session& s) {
    const Application& a = s.application;
    if (a.framesExtra > 0 || (a.hud && (a.hud->mouseCapture() || a.hud->keyboardCapture())))
        return true;   // HUD interaction: do not sleep
    if (s.controller.workPending() || (a.controllerN && a.controllerN->workPending()) ||
        a.guideState.screen != guide::Screen::Game || !a.demos.empty() || a.transition.active || a.hudState.autoOrbit ||
        (a.hud && a.hud->animating()))
        return true;
    // The camera moves while the key is held: keep drawing without waiting for more events
    static const int cameraKeys[] = {
        GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_A,
        GLFW_KEY_D,  GLFW_KEY_U,    GLFW_KEY_J,    GLFW_KEY_O,     GLFW_KEY_P};   // and the manual light keys
    return std::any_of(std::begin(cameraKeys), std::end(cameraKeys),
                       [&s](int key) { return glfwGetKey(s.window, key) == GLFW_PRESS; });
}

// Time bookkeeping of the loop
struct Clock {
    double last = 0.0;
    float accumulator = 0.0f;
    float fpsSoft = 60.0f;
};

// Logic at 60 steps per second. 'lostTime' is real clock time the logic does not simulate: the stopwatch recovers it.
void advanceLogic(Session& s, Clock& clock, float deltaTime, float lostTime) {
    clock.accumulator += deltaTime;
    int steps = 0;
    while (clock.accumulator >= TICK && steps < MAX_STEPS_PER_FRAME) {
        clock.accumulator -= TICK;
        ++steps;
        s.controller.advance();
        if (s.controllerN) s.controllerN->advance();
    }
    if (steps == MAX_STEPS_PER_FRAME) {
        lostTime += clock.accumulator;
        clock.accumulator = 0.0f;
    }
    if (lostTime > 0.0f) {   // the stopwatch measures monotonic clock time, not simulated steps
        s.controller.addLostTime(lostTime);
        if (s.controllerN) s.controllerN->addLostTime(lostTime);
    }
}

// Actions the panels asked for in the frame that just ran
void applyHudRequests(Session& s, const HudRequests& requests) {
    Application& a = s.application;
    if (requests.notation) a.guideState.tutorial.event(guide::Event::NotationExecuted);
    if (a.guideState.quitRequest) glfwSetWindowShouldClose(s.window, true);
    s.onScreenChange();
    if (requests.size >= 2) s.changeSize(requests.size);
    if (requests.view >= 0)
        a.transition.start(a.camera, s.controller.primary().centerCurrent(), destinationView(requests.view));
    if (requests.scramble) {
        if (s.controllerN)
            s.controllerN->scrambleRandom();
        else
            scrambleRandom(s.controller, s.application.scrambles);
    }
    if (requests.animation >= 0)   // same commands as the keys 1, 2 and 3
        runGuarded(s.window, [&] {
            if (requests.animation == 0)
                s.controller.toggleSnake();
            else if (requests.animation == 1)
                s.controller.toggleBreathing();
            else
                s.controller.toggleExpansion();
        });
    if (requests.fitView) a.autoFrame.requestFit();
    if (requests.capture) a.captureRequested = true;
    if (requests.saveSettings) {
        s.saveCurrentSettings();
        s.report("Settings saved");
    }
}

// Timestamps of the phases of one frame (--profile)
struct FrameTimes {
    double start, logic, hud, draw, hudDraw, swap;
};

void reportSlowFrame(const Session& s, const FrameTimes& t, bool slept) {
    const double tEnd = glfwGetTime();
    const double active = (t.swap - t.start) + (slept ? 0.0 : (tEnd - t.swap));
    if (active > SLOW_FRAME_SECONDS)
        std::printf("SLOW FRAME %.0f ms | logic+guide=%.0f hud(ImGui)=%.0f scene=%.0f hudDraw=%.0f swap=%.0f "
                    "events=%.0f | screen=%d size=%d solver=%d idle=%d\n",
                    active * 1000.0, (t.logic - t.start) * 1000.0, (t.hud - t.logic) * 1000.0,
                    (t.draw - t.hud) * 1000.0, (t.hudDraw - t.draw) * 1000.0, (t.swap - t.hudDraw) * 1000.0,
                    slept ? 0.0 : (tEnd - t.swap) * 1000.0, static_cast<int>(s.application.guideState.screen),
                    s.application.hudState.size, s.controller.solverActive() ? 1 : 0, s.controller.idle() ? 1 : 0);
    std::fflush(stdout);   // with output redirected to a file the log would stay invisible until close
}

// Input, logic and HUD requests of one frame (records the phase timestamps for --profile)
void updateFrame(Session& s, Clock& clock, float deltaTime, float lostTime, FrameTimes& times) {
    Application& a = s.application;
    s.updateCameraKeys(deltaTime);   // arrows (with or without Shift), auto orbit and view transitions
    s.updateManualLight(deltaTime);
    s.updateGuide(deltaTime);   // demonstrations and tutorial (holding a key is resolved in pressed())
    s.controller.probe();       // solver result from the background thread
    advanceLogic(s, clock, deltaTime, lostTime);

    if (deltaTime > 1e-5f && deltaTime < MAX_FRAME_DELTA) clock.fpsSoft += (1.0f / deltaTime - clock.fpsSoft) * 0.1f;
    a.hudState.fps = clock.fpsSoft;
    if (a.sizeRequest >= 2) {
        s.changeSize(a.sizeRequest);
        a.sizeRequest = -1;
    }
    times.logic = glfwGetTime();
    const HudRequests requests = s.hud.frame(s.controller, s.controllerN.get(), a.hudState, a.guideState, deltaTime);
    times.hud = glfwGetTime();
    applyHudRequests(s, requests);
}

// Draws the scene, the HUD and swaps. The capture is taken before the HUD unless the panels were requested.
void drawFrame(Session& s, FrameTimes& times) {
    Application& a = s.application;
    s.drawScene(a.width, a.height);
    if (a.captureRequested && !s.options.captureWithHud)
        s.makeCapture();   // before drawing the HUD: the capture shows only the scene
    times.draw = glfwGetTime();
    s.hud.draw();
    times.hudDraw = glfwGetTime();
    if (a.captureRequested && s.options.captureWithHud) s.makeCapture();   // development option: with the panels
    glfwSwapBuffers(s.window);
    times.swap = glfwGetTime();
}

}   // namespace

void run_main_loop(Session& s) {
    Application& a = s.application;
    Clock clock;
    clock.last = glfwGetTime();
    int framesCapture = 0;
    while (!glfwWindowShouldClose(s.window)) {
        FrameTimes times{};
        times.start = glfwGetTime();
        const float realDelta = static_cast<float>(times.start - clock.last);
        // --capture with --animation: one logic step per frame, so that frame N always shows the same picture
        const float deltaTime = s.options.deterministicFrames()
                                    ? TICK
                                    : std::min(realDelta, MAX_FRAME_DELTA);   // avoids jumps after a pause
        clock.last = times.start;

        updateFrame(s, clock, deltaTime, s.options.deterministicFrames() ? 0.0f : realDelta - deltaTime, times);
        if (s.options.capture && ++framesCapture == s.options.framesTarget) a.captureRequested = true;
        drawFrame(s, times);
        if (s.options.capture && framesCapture >= s.options.framesTarget) break;

        if (a.framesExtra > 0) --a.framesExtra;
        bool slept = false;
        if (hasPendingWork(s)) {
            glfwPollEvents();
        } else {
            // Idle: block until an event arrives (or 0.5 s, just in case). Each event causes at least one
            // redraw on the next loop iteration, so expose/resize/input events are handled immediately.
            glfwWaitEventsTimeout(0.5);
            slept = true;
            clock.last = glfwGetTime();   // the slept time must not turn into a logic jump
            clock.accumulator = 0.0f;
        }
        if (s.options.profile) reportSlowFrame(s, times, slept);
    }
}
