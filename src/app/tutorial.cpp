// Guided tutorial: step catalog and state machine (see tutorial.h). Pure logic, no OpenGL/GLFW/ImGui.
#include "tutorial.h"

#include <algorithm>
#include <utility>

namespace guide {

const std::vector<const char*>& chapters() {
    static const std::vector<const char*> c = {"Cube turns",         "Scramble and solve", "Camera",
                                               "Lights and shadows", "Appearance",         "Animations (3x3 cube)",
                                               "Size and screen"};
    return c;
}

namespace {

using namespace k;

constexpr unsigned CLEAN = P_CUBE_SOLVED | P_SIZE_3 | P_FRONT_VIEW;
constexpr unsigned LIGHTS = CLEAN | P_DEFAULT_LIGHTS;

Action key(int t, float delay, int mods = 0) {
    Action a;
    a.type = Action::Type::Key;
    a.key = t;
    a.mods = mods;
    a.delay = delay;
    return a;
}
Action keep(int t, float delay, float sec) {
    Action a;
    a.type = Action::Type::Keep;
    a.key = t;
    a.delay = delay;
    a.sec = sec;
    return a;
}
Action orbit(int degrees, float delay, float sec) {
    Action a;
    a.type = Action::Type::Orbit;
    a.value = degrees;
    a.delay = delay;
    a.sec = sec;
    return a;
}
Action zoom(int direction, float delay, float sec) {
    Action a;
    a.type = Action::Type::Zoom;
    a.value = direction;
    a.delay = delay;
    a.sec = sec;
    return a;
}
Action notation(const char* t, float delay) {
    Action a;
    a.type = Action::Type::Notation;
    a.text = t;
    a.delay = delay;
    return a;
}

Step info(int cap, const char* title, const char* text, unsigned prep = P_NOTHING) {
    Step p;
    p.chapter = cap;
    p.title = title;
    p.text = text;
    p.prepare = prep;
    return p;
}
// Step in which the user must press a key (or the alternative)
Step forKey(int cap, const char* title, const char* text, std::vector<const char*> caps, int t,
            std::vector<Action> demo, unsigned prep = P_NOTHING, int t2 = 0, int mods = 0, unsigned after = P_NOTHING) {
    Step p;
    p.chapter = cap;
    p.title = title;
    p.text = text;
    p.keys = std::move(caps);
    p.cond = Condition::Key;
    p.key = t;
    p.key2 = t2;
    p.mods = mods;
    p.demo = std::move(demo);
    p.prepare = prep;
    p.prepareAfterDemo = after;
    return p;
}
Step forEvent(int cap, const char* title, const char* text, std::vector<const char*> caps, Event e,
              std::vector<Action> demo, unsigned prep = P_NOTHING) {
    Step p;
    p.chapter = cap;
    p.title = title;
    p.text = text;
    p.keys = std::move(caps);
    p.cond = Condition::Event;
    p.event = e;
    p.demo = std::move(demo);
    p.prepare = prep;
    return p;
}

void add_turns(std::vector<Step>& v) {
    v.push_back(
        info(0, "Welcome to the tutorial",
             "Here you will learn everything you can do, key by key. In each step the program first SHOWS you by "
             "itself and then it is your turn.\n\n"
             "Press Enter (or the Next button) to continue, Backspace to go back and Esc to return to the menu.",
             CLEAN));
    v.push_back(info(0, "The faces of the cube",
                     "The faces have names: R, L, U, D, F and B. Each key turns one of them clockwise, looking at that "
                     "face head-on.\n\n"
                     "A single letter (R) is a clockwise quarter turn; with an apostrophe (R') it is counterclockwise "
                     "and with a 2 (R2) it is a half turn.",
                     CLEAN));
    const struct {
        int t;
        const char* face;
        const char* l;
    } turns[] = {{Q, "R", "Q"}, {W, "L", "W"}, {E, "U", "E"}, {R, "D", "R"}, {T, "F", "T"}, {Y, "B", "Y"}};
    const char* turnTitles[] = {"Key Q: turn the R face", "Key W: turn the L face", "Key E: turn the U face",
                                "Key R: turn the D face", "Key T: turn the F face", "Key Y: turn the B face"};
    const char* turnTexts[] = {
        "Q turns the R face a clockwise quarter turn. Watch how it does it and repeat it yourself.",
        "W turns the L face (opposite R) a clockwise quarter turn.",
        "E turns the U face a clockwise quarter turn.",
        "R turns the D face (opposite U) a clockwise quarter turn.",
        "T turns the F face a clockwise quarter turn.",
        "Y turns the B face (opposite F) a clockwise quarter turn."};
    for (int i = 0; i < 6; ++i)
        v.push_back(forKey(0, turnTitles[i], turnTexts[i], {turns[i].l}, turns[i].t, {key(turns[i].t, 0.4f)},
                           i == 0 ? CLEAN : P_NOTHING));
    v.push_back(forEvent(0, "Turn a layer with the mouse",
                         "You can also turn with the mouse: drag on a sticker and the layer turns in the direction of "
                         "the drag. It works on any layer.\n\n"
                         "Try it: press on a sticker of the cube and drag sideways.",
                         {"Drag"}, Event::MouseTurn, {key(Q, 0.4f)}, CLEAN));
    v.push_back(forKey(0, "Undo: Ctrl + Z",
                       "Ctrl + Z undoes the last turn; you can press it several times in a row to go further back.",
                       {"Ctrl", "Z"}, Z, {key(Q, 0.3f), key(W, 1.2f)}, CLEAN, 0, CTRL_MOD));
    v.push_back(forKey(0, "Redo: Ctrl + Y",
                       "Ctrl + Y redoes what you just undid (Ctrl + Shift + Z also works). Once you make a new turn, "
                       "redo is no longer possible.",
                       {"Ctrl", "Y"}, Y,
                       {key(Q, 0.3f), key(Z, 1.4f, CTRL_MOD), key(Y, 2.6f, CTRL_MOD), key(Z, 3.8f, CTRL_MOD)}, CLEAN, 0,
                       CTRL_MOD));
    v.push_back(forEvent(0, "Type a sequence",
                         "The Cube panel (top left) has a notation box. Type a sequence like R U R' U' and press Enter "
                         "or the Run button: "
                         "it runs completely, or not at all if there is an error.\n\nTry R U R' U'",
                         {"R U R' U'"}, Event::NotationExecuted, {notation("R U R' U'", 0.5f)}, CLEAN));
}

void add_scrambleAndSolve(std::vector<Step>& v) {
    v.push_back(forKey(1, "Scramble: X", "X scrambles the cube randomly. Get ready to watch it get mixed up.", {"X"}, X,
                       {key(X, 0.4f)}, CLEAN, 0, 0, CLEAN));
    v.push_back(forKey(1, "Solve: Z or C", "Z (or C) solves the whole cube in one go, however it is scrambled.", {"Z"},
                       Z, {key(Z, 0.4f)}, CLEAN | P_CUBE_SCRAMBLED, C, 0, CLEAN | P_CUBE_SCRAMBLED));
    v.push_back(forKey(1, "Step by step: S",
                       "S guides you: the first press computes the solution WITHOUT running it, and each following "
                       "press makes a single move. "
                       "Watch the first two moves and then continue yourself.",
                       {"S"}, S, {key(S, 0.4f), key(S, 4.5f)}, CLEAN | P_CUBE_SCRAMBLED));
    v.push_back(
        forKey(1, "Speed: + and -",
               "+ makes turns faster and - makes them slower. You can also use the Speed slider in the Cube panel.",
               {"+", "-"}, EQUAL,
               {key(Q, 0.3f), key(MINUS, 1.4f), key(MINUS, 1.7f), key(Q, 2.2f), key(EQUAL, 4.2f), key(EQUAL, 4.5f),
                key(EQUAL, 4.8f), key(EQUAL, 5.1f), key(Q, 5.6f)},
               CLEAN, MINUS));
}

void add_camera(std::vector<Step>& v) {
    v.push_back(forEvent(2, "Orbit with the mouse",
                         "Drag the mouse over the background (not over the cube) to rotate the camera around the cube.",
                         {"Drag on the background"}, Event::OrbitedCamera,
                         {orbit(70, 0.4f, 2.0f), orbit(-70, 2.8f, 2.0f)}, CLEAN));
    v.push_back(forEvent(2, "Zoom with the wheel", "The mouse wheel zooms the camera in and out.", {"Wheel"},
                         Event::Zoom, {zoom(1, 0.4f, 1.0f), zoom(-1, 1.8f, 1.0f)}, CLEAN));
    v.push_back(forKey(2, "Left and right arrows",
                       "The left and right arrows orbit around the cube while you hold them down.", {"Left", "Right"},
                       k::LEFT, {keep(RIGHT, 0.4f, 1.6f), keep(LEFT, 2.4f, 1.6f)}, CLEAN, k::RIGHT));
    v.push_back(forKey(2, "Up and down arrows",
                       "The up and down arrows move the camera closer and farther while you hold them down.",
                       {"Up", "Down"}, k::UP, {keep(UP, 0.4f, 1.0f), keep(DOWN, 1.8f, 1.0f)}, CLEAN, k::DOWN));
    v.push_back(forKey(
        2, "Move the camera sideways: Shift + arrows",
        "With Shift held, the left and right arrows slide the camera from side to side (without orbiting the cube) and "
        "the up and down arrows "
        "raise and lower it. Keys 4 to 7 bring it back to a centered view.",
        {"Shift", "Left / Right"}, k::LEFT,
        {keep(SHIFT_LEFT, 0.4f, 1.6f), keep(RIGHT, 0.4f, 1.6f), keep(SHIFT_LEFT, 2.4f, 1.6f), keep(LEFT, 2.4f, 1.6f)},
        CLEAN, k::RIGHT, SHIFT_MOD));
    v.push_back(forKey(2, "Preset views: 4 5 6 7",
                       "Keys 4, 5, 6 and 7 smoothly move the camera to a view: front, isometric, top and back.",
                       {"4", "5", "6", "7"}, N5, {key(N5, 0.4f), key(N6, 2.2f), key(N7, 4.0f), key(N4, 5.8f)}, CLEAN));
    v.back().key = N4;
    v.back().keyUntil = N7;
    v.push_back(forKey(2, "Automatic orbit: F", "F makes the camera orbit the cube by itself; press it again to stop.",
                       {"F"}, F, {key(F, 0.4f), key(F, 3.6f)}, CLEAN));
}

void add_lights(std::vector<Step>& v) {
    v.push_back(info(3, "The two lights",
                     "The scene has two lights. Keys K, L, V and the movement keys act on the SELECTED light; use TAB "
                     "to choose which one. "
                     "The second one starts off.",
                     LIGHTS));
    v.push_back(forKey(3, "Choose a light: TAB",
                       "TAB switches between light 1 and light 2 (the selected one looks a little bigger).", {"TAB"},
                       TAB, {key(TAB, 0.4f), key(TAB, 1.6f)}, LIGHTS));
    v.push_back(forKey(
        3, "Turn on and off: K",
        "K turns the selected light on or off. With no light at all the cube looks flat, as it did at the start.",
        {"K"}, K, {key(K, 0.4f), key(K, 1.8f)}, LIGHTS));
    v.push_back(forKey(3, "Light mode: L",
                       "L changes the light mode: fixed, flashlight (follows you wherever you look), orbit (circles "
                       "the cube) or manual.",
                       {"L"}, L, {key(L, 0.4f), key(L, 2.0f), key(L, 3.6f), key(L, 5.2f)}, LIGHTS));
    v.push_back(forKey(3, "Light color: V", "V cycles through the light colors.", {"V"}, V,
                       {key(V, 0.4f), key(V, 1.6f), key(V, 2.8f)}, LIGHTS));
    v.push_back(forKey(3, "Move the light: A and D",
                       "Hold A or D to move the light left or right. Moving it switches to manual mode.", {"A", "D"}, A,
                       {keep(D, 0.4f, 1.0f), keep(A, 1.8f, 1.0f)}, LIGHTS, D));
    v.push_back(forKey(3, "Move the light: U and J", "Hold U to raise the light and J to lower it.", {"U", "J"}, U,
                       {keep(U, 0.4f, 1.0f), keep(J, 1.8f, 1.0f)}, LIGHTS, J));
    v.push_back(forKey(3, "Move the light: O and P", "Hold O or P to move the light closer or farther in depth.",
                       {"O", "P"}, O, {keep(P, 0.4f, 1.0f), keep(O, 1.8f, 1.0f)}, LIGHTS, P));
    v.push_back(forKey(3, "Shadows: B", "B turns shadows on or off (and the floor they are cast on).", {"B"}, B,
                       {key(B, 0.4f), key(B, 2.0f)}, LIGHTS));
    v.push_back(forKey(3, "Relief: H", "H turns the sticker relief on or off: look at their edges.", {"H"}, H,
                       {key(H, 0.4f), key(H, 2.0f)}, LIGHTS));
    v.push_back(forKey(3, "Attenuation: G", "G turns on or off the light losing strength with distance.", {"G"}, G,
                       {key(G, 0.4f), key(G, 2.0f)}, LIGHTS));
    v.push_back(forKey(3, "HDR and gamma: I",
                       "I switches between the more realistic HDR + gamma color treatment and raw, unprocessed color.",
                       {"I"}, I, {key(I, 0.4f), key(I, 2.0f)}, LIGHTS));
}

void add_appearance(std::vector<Step>& v) {
    v.push_back(forKey(4, "Cube colors: 8", "8 cycles through four color sets: Classic, Bright, Pastel and Dark.",
                       {"8"}, N8, {key(N8, 0.4f), key(N8, 1.6f), key(N8, 2.8f), key(N8, 4.0f)}, LIGHTS));
    v.push_back(forKey(4, "Sky: 9", "9 turns the background sky on or off (with it, the cube also reflects the sky).",
                       {"9"}, N9, {key(N9, 0.4f), key(N9, 2.2f)}, LIGHTS));
    v.push_back(forKey(4, "Bloom: 0", "0 turns bloom on or off: the glow around very bright areas.", {"0"}, N0,
                       {key(N0, 0.4f), key(N0, 2.2f)}, LIGHTS));
}

void add_animations(std::vector<Step>& v) {
    v.push_back(forKey(5, "Snake animation: 1", "1 starts or stops the Snake animation: a snake of cubes.", {"1"}, N1,
                       {key(N1, 0.4f), key(N1, 6.0f)}, CLEAN));
    v.back().durationDemo = 7.0f;
    v.push_back(forKey(5, "Breathing: 2", "2 starts or stops the breathing animation: the cube grows and shrinks.",
                       {"2"}, N2, {key(N2, 0.4f), key(N2, 5.0f)}, CLEAN));
    v.push_back(forKey(5, "Expansion: 3", "3 starts or stops the expansion animation: copies of the cube fanning out.",
                       {"3"}, N3, {key(N3, 0.4f), key(N3, 6.0f)}, CLEAN));
    v.push_back(forKey(5, "Expand and contract: M and N",
                       "M moves the cube pieces apart (expands) and N brings them back together.", {"M", "N"}, M,
                       {key(M, 0.4f), key(M, 1.2f), key(M, 2.0f), key(N, 3.4f), key(N, 4.2f), key(N, 5.0f)}, CLEAN, N));
    v.push_back(forKey(5, "Gap: Space", "Space changes the gap between the pieces (resets the cube).", {"Space"}, SPACE,
                       {key(SPACE, 0.4f), key(SPACE, 2.4f)}, CLEAN));
}

void add_sizeAndScreen(std::vector<Step>& v) {
    v.push_back(forKey(6, "Change the size: F3",
                       "F3 cycles through the cube sizes: 3x3, 4x4, 5x5 and 2x2. You can also pick it in the Size "
                       "selector of the Cube panel. "
                       "Only the 3x3 and 2x2 can be solved with Z; the 4x4 and 5x5 are free play.",
                       {"F3"}, F3, {key(F3, 0.4f), key(F3, 2.6f), key(F3, 4.8f), key(F3, 7.0f)}, CLEAN));
    v.push_back(forKey(6, "Key list: F1",
                       "F1 opens and closes the list of all keys and shortcuts, with their descriptions.", {"F1"}, F1,
                       {key(F1, 0.4f), key(F1, 3.4f)}, CLEAN));
    v.push_back(forKey(6, "Hide the panels: F2", "F2 hides or shows the panels so you can see the cube unobstructed.",
                       {"F2"}, F2, {key(F2, 0.4f), key(F2, 2.4f)}, CLEAN));
    v.push_back(forKey(6, "Screenshot: F12",
                       "F12 saves an image of the scene, without the panels, in the captures folder.", {"F12"}, F12,
                       {key(F12, 0.4f)}, CLEAN));
    v.push_back(info(6, "That's all!",
                     "You now know every key. Esc takes you back to the menu, and from there you can press Play to "
                     "play freely or repeat any chapter "
                     "you like. The full list is always under 'Keys and shortcuts' (or press F1 while playing).",
                     CLEAN));
}

std::vector<Step> build() {
    std::vector<Step> v;
    add_turns(v);
    add_scrambleAndSolve(v);
    add_camera(v);
    add_lights(v);
    add_appearance(v);
    add_animations(v);
    add_sizeAndScreen(v);
    // duration of each demonstration = end of its last action + margin so the effect is visible
    for (Step& p : v) {
        float end = 0.0f;
        for (const Action& a : p.demo) end = std::max(end, a.delay + std::max(a.sec, 0.9f));
        p.durationDemo = std::max(p.durationDemo, p.demo.empty() ? 0.3f : end + 0.5f);
    }
    return v;
    return v;
}

}   // namespace

const std::vector<Step>& steps() {
    static const std::vector<Step> p = build();
    return p;
}

// ------------------------------------------------------------------------------------------------ state machine
void Tutorial::start(int chapter) {
    list_.clear();
    const std::vector<Step>& p = steps();
    for (std::size_t i = 0; i < p.size(); ++i)
        if (chapter < 0 || p[i].chapter == chapter) list_.push_back(i);
    chapter_ = chapter;
    idx_ = 0;
    actions_.clear();
    prep_ = 0;
    if (list_.empty()) {
        phase_ = Phase::Inactive;
        return;
    }
    enter();
}

const Step* Tutorial::step() const {
    return (phase_ == Phase::Inactive || phase_ == Phase::End || idx_ >= list_.size()) ? nullptr
                                                                                       : &steps()[list_[idx_]];
}

void Tutorial::advance(float dt, bool sceneIdle) {
    const Step* p = step();
    if (!p) return;
    t_ += dt;
    switch (phase_) {
    case Phase::Preparing:
        if (!prepEmitted_) {
            if (t_ >= WAIT_PREPARE * 0.4f && sceneIdle) {
                prep_ = P_BASE | p->prepare;
                prepEmitted_ = true;
                t_ = 0.0f;
            }
        } else if (t_ >= WAIT_PREPARE && sceneIdle) {
            phase_ = Phase::Demonstrating;
            t_ = 0.0f;
            emitted_ = 0;
        }
        break;
    case Phase::Demonstrating:
        while (emitted_ < p->demo.size() && p->demo[emitted_].delay <= t_) actions_.push_back(p->demo[emitted_++]);
        if (emitted_ >= p->demo.size() && t_ >= p->durationDemo && sceneIdle) {
            if (p->prepareAfterDemo != P_NOTHING && !afterEmitted_) {
                prep_ = p->prepareAfterDemo;
                afterEmitted_ = true;
                t_ = 0.0f;
            } else if (!afterEmitted_ || t_ >= WAIT_PREPARE) {
                phase_ = Phase::Practicing;
                t_ = 0.0f;
            }
        }
        break;
    case Phase::Done:
        if (t_ >= WAIT_DONE) next();
        break;
    default:
        break;
    }
}

// The + and - keys of the numeric keypad count the same as the ones on the letter row.
bool Tutorial::key(int key, int mods) {
    const Step* p = step();
    if (!p || phase_ != Phase::Practicing || p->cond != Condition::Key) return false;
    if (key == k::KP_ADD)
        key = k::EQUAL;
    else if (key == k::KP_SUBTRACT)
        key = k::MINUS;
    const bool valid =
        key == p->key || (p->key2 != 0 && key == p->key2) || (p->keyUntil > 0 && key >= p->key && key <= p->keyUntil);
    if (!valid || (mods & p->mods) != p->mods) return false;
    complete();
    return true;
}

bool Tutorial::event(Event e) {
    const Step* p = step();
    if (!p || phase_ != Phase::Practicing || p->cond != Condition::Event || p->event != e) return false;
    complete();
    return true;
}

void Tutorial::next() {
    if (phase_ == Phase::Inactive || phase_ == Phase::End) return;
    if (idx_ + 1 < list_.size()) {
        ++idx_;
        enter();
    } else {
        phase_ = Phase::End;
        t_ = 0.0f;
    }
}

void Tutorial::previous() {
    if (phase_ == Phase::Inactive) return;
    if (phase_ == Phase::End) {
        idx_ = list_.empty() ? 0 : list_.size() - 1;
        enter();
        return;
    }
    if (idx_ > 0) {
        --idx_;
        enter();
    } else
        enter();   // on the first one, restart the step
}

void Tutorial::enter() {
    phase_ = Phase::Preparing;
    t_ = 0.0f;
    prepEmitted_ = false;
    afterEmitted_ = false;
    emitted_ = 0;
    actions_.clear();
    prep_ = 0;
}

}   // namespace guide
