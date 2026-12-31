#pragma once
// HUD with Dear ImGui: cube state (moves, stopwatch, hint), controls (scramble, solve, step by step,
// undo, notation, speed), lighting panel, camera views, message log and help (F1).
// It only draws and translates clicks into commands for the controller; whatever depends on the window (views, capture,
// settings) is returned as "requests" for main to handle.
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include <imgui.h>
#include "tutorial.h"

struct GLFWwindow;
class CubeController;
class ControllerN;

struct HudState {
    bool visible = true;
    bool help = false;
    bool autoOrbit = false;
    float fps = 0.0f;
    int size = 3;   // cube size on screen (2..5)
    // Camera framing (set by the session each frame, only displayed): the camera frames the animations by itself /
    // the user took the camera during an animation
    bool autoFraming = false, manualDuringAnimation = false;
};

struct HudRequests {
    int view = -1;   // 0 front, 1 isometric, 2 top, 3 back
    bool capture = false;
    bool saveSettings = false;
    bool scramble = false;
    int size = -1;           // >= 2: the user asked for another cube size
    bool notation = false;   // the user ran a sequence from the notation box
    int animation = -1;      // 0 snake, 1 breathing, 2 expansion: the user pressed that animation's button
    bool fitView = false;    // "Fit view": frame the cube (or the running animation); does not touch the puzzle
};

class Hud {
public:
    Hud() = default;
    Hud(const Hud&) = delete;
    Hud& operator=(const Hud&) = delete;
    ~Hud() { close(); }

    // Must be called AFTER installing our own callbacks: ImGui chains them.
    bool start(GLFWwindow* window);
    void close();

    // Controller messages (shown at the bottom left for a few seconds)
    void record(const std::string& m);   // may be called from another thread (the solver warm-up reports)

    bool keyboardCapture() const { return active_ && ImGui::GetIO().WantCaptureKeyboard; }
    bool mouseCapture() const { return active_ && ImGui::GetIO().WantCaptureMouse; }
    // true if drawing must continue even without events (fading messages)
    bool animating() const {
        std::lock_guard<std::mutex> g(mtx_);
        return active_ && !messages_.empty();
    }

    // 'n' is the NxN mode controller (nullptr = 3x3 cube)
    // 'g' is the screen state (menu, game, keys, tutorial)
    HudRequests frame(CubeController& c, ControllerN* n, HudState& e, guide::Guide& g, float dt);
    void draw() const;

    // Part of the window width the panels cover at the left / right (0..1), measured in the last frame: the camera
    // framing keeps the animations clear of them
    float insetLeft() const { return insetLeft_; }
    float insetRight() const { return insetRight_; }
    // Interface scale of the last frame (window height and display scale): 1 = the original 1100x720 look
    float scale() const { return scale_; }

    // For tests only: called inside frame(), where the button code runs
    std::function<void()> inTests;

private:
    struct Message {
        std::string text;
        float life;
    };

    void panelCube(CubeController& c, HudState& e, HudRequests& requests);
    void panelAnimations(const CubeController* c, HudState& e, HudRequests& requests);   // c == nullptr: not available
    void panelN(ControllerN& c, HudState& e, HudRequests& requests);   // NxN mode panel (2x2, 4x4, 5x5)
    void panelLights(CubeController& c);
    void panelView(HudState& e, HudRequests& requests);
    void record(const std::vector<Message>& messages);
    bool beginColumnPanel(const char* name, bool collapsed,
                          ImGuiWindowFlags flags = 0) const;   // stacked in the left column
    void endColumnPanel();   // measures the panel (stack position and insets) and ends it
    void updateScale(const ImVec2& display);

    mutable std::mutex mtx_;
    bool active_ = false;
    char notation_[128] = "";
    ImGuiStyle baseStyle_;   // the style at scale 1
    GLFWwindow* window_ = nullptr;
    float scale_ = 1.0f, appliedScale_ = 0.0f;
    float stackY_ = 10.0f;                         // top of the next panel of the left column
    float insetLeft_ = 0.0f, insetRight_ = 0.0f;   // measured insets (fractions of the width)
    float nextInsetLeft_ = 0.0f, nextInsetRight_ = 0.0f;
    std::deque<Message> messages_;
};
