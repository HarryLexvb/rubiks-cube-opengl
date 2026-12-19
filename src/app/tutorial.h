#pragma once
// Guided tutorial and screen state (menu, game, keys, tutorial). PURE logic: no OpenGL, GLFW or ImGui, so it can be
// tested automatically. Session (screens.cpp) runs what the tutorial asks for (preparations and demonstrations) and
// tells it what the user does (keys and mouse events); the UI only draws the state.
//
// Each tutorial step goes through four phases:
//   Preparing      -> leaves the scene in a known state (cube solved or scrambled, front camera, default lights...),
//   always
//                     with the cube at rest.
//   Demonstrating  -> the PROGRAM performs the action (presses the real key, moves the camera...) while the key is
//   highlighted. Practicing     -> "Your turn": waits for the user to do the same (the key, or an event such as
//   dragging with the mouse). Done           -> congratulates and, after a moment, moves on to the next step.
// Informational steps (no action) wait for the Next button / Enter key.
//
// Key codes are GLFW's (keyboard.cpp checks this with static_assert), so this file does not depend on GLFW.
#include <cstddef>
#include <string>
#include <vector>

namespace guide {

// Key codes (GLFW_KEY_* values)
namespace k {
constexpr int SPACE = 32, EQUAL = 61, MINUS = 45;
constexpr int N0 = 48, N1 = 49, N2 = 50, N3 = 51, N4 = 52, N5 = 53, N6 = 54, N7 = 55, N8 = 56, N9 = 57;
constexpr int A = 65, B = 66, C = 67, D = 68, E = 69, F = 70, G = 71, H = 72, I = 73, J = 74, K = 75, L = 76, M = 77,
              N = 78, O = 79, P = 80, Q = 81, R = 82, S = 83, T = 84, U = 85, V = 86, W = 87, X = 88, Y = 89, Z = 90;
constexpr int SHIFT_LEFT = 340, SHIFT_RIGHT = 344;
constexpr int ESC = 256, ENTER = 257, TAB = 258, BACKSPACE = 259, RIGHT = 262, LEFT = 263, DOWN = 264, UP = 265;
constexpr int F1 = 290, F2 = 291, F3 = 292, F12 = 301;
constexpr int KP_SUBTRACT = 333, KP_ADD = 334;
constexpr int SHIFT_MOD = 1, CTRL_MOD = 2;
}   // namespace k

// What the user can do with the mouse and the tutorial waits for in some steps
enum class Event { None, OrbitedCamera, Zoom, MouseTurn, NotationExecuted };

// Scene preparations (combined with |). BASE is always applied: panels visible, help closed, automatic orbit
// off and default turn speed.
enum Preparation : unsigned {
    P_NOTHING = 0,
    P_BASE = 1,
    P_CUBE_SOLVED = 2,
    P_CUBE_SCRAMBLED = 4,
    P_SIZE_3 = 8,
    P_FRONT_VIEW = 16,
    P_DEFAULT_LIGHTS = 32,   // lights, shadows, relief and appearance as on first install
};

// Something the program does on behalf of the user during the demonstration
struct Action {
    enum class Type {
        Key,        // presses and releases 'key' (with 'mods') through the same path as the user
        Keep,       // holds the key down for 'sec' (arrows, A/D/U/J/O/P)
        Orbit,      // rotates the camera 'value' degrees over 'sec'
        Zoom,       // zooms in (value > 0) or out (value < 0) for 'sec'
        Notation,   // runs the sequence 'text' as if typed into the notation box
    };
    Type type = Type::Key;
    int key = 0;
    int mods = 0;
    float delay = 0.0f;   // seconds since the demonstration starts
    float sec = 0.0f;
    int value = 0;
    const char* text = "";
};

enum class Condition { Button, Key, Event };

struct Step {
    int chapter = 0;
    const char* title = "";
    const char* text = "";
    std::vector<const char*> keys;   // keys drawn as buttons ("Ctrl", "Z")
    Condition cond = Condition::Button;
    int key = 0, key2 = 0;   // expected key (and an alternative)
    int keyUntil = 0;        // if > 0: any key between 'key' and 'keyUntil' is valid (views 4..7)
    int mods = 0;            // modifiers that must be held
    Event event = Event::None;
    unsigned prepare = P_NOTHING;            // before the demonstration
    unsigned prepareAfterDemo = P_NOTHING;   // after the demonstration and before the user practices
    std::vector<Action> demo;
    float durationDemo = 0.3f;   // computed from the actions
};

// Registry of the chapter names and of the step catalog (built once, defined in tutorial.cpp)
const std::vector<const char*>& chapters();
const std::vector<Step>& steps();

// ------------------------------------------------------------------------------------------------ state machine
class Tutorial {
public:
    enum class Phase { Inactive, Preparing, Demonstrating, Practicing, Done, End };

    static constexpr float WAIT_PREPARE = 0.5f;   // pause before and after preparing the scene
    static constexpr float WAIT_DONE = 1.4f;      // congratulation time before automatically moving to the next step

    // chapter >= 0: only that chapter; -1: all
    void start(int chapter);
    void quit() {
        phase_ = Phase::Inactive;
        list_.clear();
        actions_.clear();
        prep_ = 0;
    }

    bool active() const { return phase_ != Phase::Inactive; }
    Phase phase() const { return phase_; }
    int chapter() const { return chapter_; }
    std::size_t index() const { return idx_; }
    std::size_t total() const { return list_.size(); }
    bool finished() const { return phase_ == Phase::End; }
    const Step* step() const;
    float timePhase() const { return t_; }
    float progress() const {
        return list_.empty()
                   ? 0.0f
                   : static_cast<float>(phase_ == Phase::End ? list_.size() : idx_) / static_cast<float>(list_.size());
    }

    // What main must run (cleared when read)
    std::vector<Action> takeActions() {
        std::vector<Action> a;
        a.swap(actions_);
        return a;
    }
    unsigned takePreparation() {
        const unsigned p = prep_;
        prep_ = 0;
        return p;
    }

    // Advances time. 'sceneIdle': the cube is at rest (no turns, queue or computations).
    void advance(float dt, bool sceneIdle);

    // Key pressed BY THE USER (not the ones from demonstrations). Returns true if it completes the step.
    bool key(int key, int mods);
    // Mouse or HUD event performed by the user
    bool event(Event e);

    // Manual navigation (buttons and Enter / Backspace keys)
    void next();
    void previous();
    void repeatDemo() {
        if (step()) enter();
    }

private:
    void enter();
    void complete() {
        phase_ = Phase::Done;
        t_ = 0.0f;
    }

    std::vector<std::size_t> list_;
    std::size_t idx_ = 0;
    int chapter_ = -1;
    Phase phase_ = Phase::Inactive;
    float t_ = 0.0f;
    bool prepEmitted_ = false, afterEmitted_ = false;
    std::size_t emitted_ = 0;
    std::vector<Action> actions_;
    unsigned prep_ = 0;
};

// ------------------------------------------------------------------------------------------------ screens
enum class Screen { Menu, Game, Keys, Tutorial };

struct Guide {
    Screen screen = Screen::Menu;
    bool choosingChapter = false;   // tutorial submenu
    bool gameInProgress = false;    // the game has been entered at least once: the menu offers "Continue"
    bool quitRequest = false;
    char filter[64] = "";
    Tutorial tutorial;
};

}   // namespace guide
