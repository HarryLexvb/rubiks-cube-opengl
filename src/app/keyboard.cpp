// Keyboard handling: each key is translated into ONE command for the controller. The set of GLFW_KEY_* names used by
// the input code (this file and camera_keys.cpp) must match the table in key_help.h: tests/test_core_app_logic.cpp
// checks it.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <iostream>
#include <string>

#include "application.h"
#include "cube_n.h"
#include "input.h"
#include "move.h"

namespace {

// tutorial.h uses the GLFW key codes without including GLFW: check here that they match
static_assert(guide::k::SPACE == GLFW_KEY_SPACE && guide::k::EQUAL == GLFW_KEY_EQUAL &&
                  guide::k::MINUS == GLFW_KEY_MINUS,
              "tutorial keys");
static_assert(guide::k::N0 == GLFW_KEY_0 && guide::k::N1 == GLFW_KEY_1 && guide::k::N2 == GLFW_KEY_2 &&
                  guide::k::N3 == GLFW_KEY_3 && guide::k::N4 == GLFW_KEY_4 && guide::k::N5 == GLFW_KEY_5 &&
                  guide::k::N6 == GLFW_KEY_6 && guide::k::N7 == GLFW_KEY_7 && guide::k::N8 == GLFW_KEY_8 &&
                  guide::k::N9 == GLFW_KEY_9,
              "tutorial keys");
static_assert(guide::k::A == GLFW_KEY_A && guide::k::B == GLFW_KEY_B && guide::k::C == GLFW_KEY_C &&
                  guide::k::D == GLFW_KEY_D && guide::k::E == GLFW_KEY_E && guide::k::F == GLFW_KEY_F &&
                  guide::k::G == GLFW_KEY_G && guide::k::H == GLFW_KEY_H && guide::k::I == GLFW_KEY_I &&
                  guide::k::J == GLFW_KEY_J && guide::k::K == GLFW_KEY_K && guide::k::L == GLFW_KEY_L &&
                  guide::k::M == GLFW_KEY_M && guide::k::N == GLFW_KEY_N && guide::k::O == GLFW_KEY_O &&
                  guide::k::P == GLFW_KEY_P && guide::k::Q == GLFW_KEY_Q && guide::k::R == GLFW_KEY_R &&
                  guide::k::S == GLFW_KEY_S && guide::k::T == GLFW_KEY_T && guide::k::U == GLFW_KEY_U &&
                  guide::k::V == GLFW_KEY_V && guide::k::W == GLFW_KEY_W && guide::k::X == GLFW_KEY_X &&
                  guide::k::Y == GLFW_KEY_Y && guide::k::Z == GLFW_KEY_Z,
              "tutorial keys");
static_assert(guide::k::ESC == GLFW_KEY_ESCAPE && guide::k::ENTER == GLFW_KEY_ENTER && guide::k::TAB == GLFW_KEY_TAB &&
                  guide::k::BACKSPACE == GLFW_KEY_BACKSPACE && guide::k::RIGHT == GLFW_KEY_RIGHT &&
                  guide::k::LEFT == GLFW_KEY_LEFT && guide::k::DOWN == GLFW_KEY_DOWN && guide::k::UP == GLFW_KEY_UP &&
                  guide::k::SHIFT_LEFT == GLFW_KEY_LEFT_SHIFT && guide::k::SHIFT_RIGHT == GLFW_KEY_RIGHT_SHIFT,
              "tutorial keys");
static_assert(guide::k::F1 == GLFW_KEY_F1 && guide::k::F2 == GLFW_KEY_F2 && guide::k::F3 == GLFW_KEY_F3 &&
                  guide::k::F12 == GLFW_KEY_F12 && guide::k::KP_SUBTRACT == GLFW_KEY_KP_SUBTRACT &&
                  guide::k::KP_ADD == GLFW_KEY_KP_ADD && guide::k::SHIFT_MOD == GLFW_MOD_SHIFT &&
                  guide::k::CTRL_MOD == GLFW_MOD_CONTROL,
              "tutorial keys");

// Menu: 1 play, 2 key list, 3 tutorial chapters, 4 quit, Esc resumes the game in progress
void menuKey(guide::Guide& gu, int key) {
    if (gu.choosingChapter) {   // tutorial submenu: 0 = full, 1..7 = chapter
        if (key == GLFW_KEY_ESCAPE)
            gu.choosingChapter = false;
        else if (key == GLFW_KEY_0 ||
                 (key >= GLFW_KEY_1 && key < GLFW_KEY_1 + static_cast<int>(guide::chapters().size()))) {
            gu.tutorial.start(key == GLFW_KEY_0 ? -1 : key - GLFW_KEY_1);
            gu.screen = guide::Screen::Tutorial;
            gu.choosingChapter = false;
            gu.gameInProgress = true;
        }
        return;
    }
    switch (key) {
    case GLFW_KEY_1:
        gu.screen = guide::Screen::Game;
        gu.gameInProgress = true;
        break;
    case GLFW_KEY_2:
        gu.screen = guide::Screen::Keys;
        break;
    case GLFW_KEY_3:
        gu.choosingChapter = true;
        break;
    case GLFW_KEY_4:
        gu.quitRequest = true;
        break;
    case GLFW_KEY_ESCAPE:
        if (gu.gameInProgress) gu.screen = guide::Screen::Game;
        break;
    default:
        break;
    }
}

// Tutorial: Esc leaves, Enter/Backspace move between steps, any other key may complete the step.
// Returns true if the key was consumed (it must not also act on the game).
bool tutorialKey(Application& a, int key, int mods) {
    guide::Guide& gu = a.guideState;
    if (key == GLFW_KEY_ESCAPE) {
        gu.screen = guide::Screen::Menu;
        return true;
    }
    if (a.syntheticKey) return false;
    if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) {
        if (gu.tutorial.finished())
            gu.screen = guide::Screen::Menu;
        else
            gu.tutorial.next();
        return true;
    }
    if (key == GLFW_KEY_BACKSPACE) {
        gu.tutorial.previous();
        return true;
    }
    gu.tutorial.key(key,
                    mods);   // if it is the expected key, the step completes (and the key also performs its action)
    return false;
}

// Menu, key list and tutorial screens handle their keys first. Returns true if the key was consumed.
bool screenKey(Application& a, int key, int mods) {
    guide::Guide& gu = a.guideState;
    switch (gu.screen) {
    case guide::Screen::Menu:
        menuKey(gu, key);
        return true;
    case guide::Screen::Keys:
        if (key == GLFW_KEY_ESCAPE) gu.screen = guide::Screen::Menu;
        return true;
    case guide::Screen::Tutorial:
        return tutorialKey(a, key, mods);
    default:
        return false;
    }
}

// Ctrl+Z undoes; Ctrl+Y or Ctrl+Shift+Z redoes
bool undoRedoKey(Application& a, int key, int mods) {
    if ((mods & GLFW_MOD_CONTROL) == 0 || (key != GLFW_KEY_Z && key != GLFW_KEY_Y)) return false;
    const bool undo = key == GLFW_KEY_Z && (mods & GLFW_MOD_SHIFT) == 0;
    if (a.controllerN) {
        if (undo)
            a.controllerN->undo();
        else
            a.controllerN->redo();
    } else if (undo)
        a.controller->undo();
    else
        a.controller->redo();
    return true;
}

// NxN mode: cube commands go to the other controller; the rest (lights, camera, HUD) is shared. Returns true if
// handled.
bool sizedCubeKey(Application& a, int key) {
    ControllerN& n = *a.controllerN;
    auto face = [&n](const char* letter) {
        if (auto g = cube_n::turn_of_token(n.size(), letter)) n.manualTurn(*g);
    };
    auto onlyThree = [&a](const char* what) {
        const std::string m = std::string(what) + ": only available on the 3x3 cube";
        std::cout << m << std::endl;
        if (a.hud) a.hud->record(m);
    };
    switch (key) {
    case GLFW_KEY_Q:
        face("R");
        break;
    case GLFW_KEY_W:
        face("L");
        break;
    case GLFW_KEY_E:
        face("U");
        break;
    case GLFW_KEY_R:
        face("D");
        break;
    case GLFW_KEY_T:
        face("F");
        break;
    case GLFW_KEY_Y:
        face("B");
        break;
    case GLFW_KEY_X:
        n.scrambleRandom();
        break;
    case GLFW_KEY_Z:
    case GLFW_KEY_C:
        n.solve();
        break;
    case GLFW_KEY_S:
        n.nextStep();
        break;
    case GLFW_KEY_EQUAL:
    case GLFW_KEY_KP_ADD:
        n.setSpeed(n.speed() - 2);
        break;
    case GLFW_KEY_MINUS:
    case GLFW_KEY_KP_SUBTRACT:
        n.setSpeed(n.speed() + 2);
        break;
    case GLFW_KEY_M:
    case GLFW_KEY_N:
        onlyThree("Expand/contract");
        break;
    case GLFW_KEY_1:
    case GLFW_KEY_2:
    case GLFW_KEY_3:
        onlyThree("Cube animations");
        break;
    case GLFW_KEY_SPACE:
        onlyThree("Piece separation");
        break;
    default:
        return false;
    }
    return true;
}

// Moves, lights, views and animations of the 3x3 cube
void cubeKey(Application& a, int key) {
    CubeController& c = *a.controller;
    using cube::Face;
    using cube::Move;
    switch (key) {
    case GLFW_KEY_Q:
        c.manualTurn(Move(Face::R, 1));
        break;
    case GLFW_KEY_W:
        c.manualTurn(Move(Face::L, 1));
        break;
    case GLFW_KEY_E:
        c.manualTurn(Move(Face::U, 1));
        break;
    case GLFW_KEY_R:
        c.manualTurn(Move(Face::D, 1));
        break;
    case GLFW_KEY_T:
        c.manualTurn(Move(Face::F, 1));
        break;
    case GLFW_KEY_Y:
        c.manualTurn(Move(Face::B, 1));
        break;

    case GLFW_KEY_M:
        c.expand();
        break;
    case GLFW_KEY_N:
        c.collapse();
        break;

    case GLFW_KEY_K:
        c.toggleLight();
        break;
    case GLFW_KEY_L:
        c.nextModeLight();
        break;
    case GLFW_KEY_V:
        c.nextColorLight();
        break;
    case GLFW_KEY_TAB:
        c.nextLight();
        break;
    case GLFW_KEY_B:
        c.toggleShadows();
        break;
    case GLFW_KEY_H:
        c.toggleBevel();
        break;
    case GLFW_KEY_G:
        c.toggleAttenuation();
        break;
    case GLFW_KEY_I:
        c.lighting().toggleTonemap();
        break;
    case GLFW_KEY_8:
        c.lighting().nextSkin();
        break;
    case GLFW_KEY_9:
        c.lighting().toggleSky();
        break;
    case GLFW_KEY_0:
        c.lighting().toggleBloom();
        break;

    case GLFW_KEY_S:
        c.nextStep();
        break;
    case GLFW_KEY_EQUAL:
    case GLFW_KEY_KP_ADD:
        c.setSpeed(c.speed() - 2);
        break;
    case GLFW_KEY_MINUS:
    case GLFW_KEY_KP_SUBTRACT:
        c.setSpeed(c.speed() + 2);
        break;

    case GLFW_KEY_1:
        c.toggleSnake();
        break;
    case GLFW_KEY_2:
        c.toggleBreathing();
        break;
    case GLFW_KEY_3:
        c.toggleExpansion();
        break;

    case GLFW_KEY_Z:
    case GLFW_KEY_C:
        c.solve();
        break;
    case GLFW_KEY_X:
        scrambleRandom(c, a.scrambles);
        break;
    case GLFW_KEY_SPACE:
        c.toggleSeparation();
        break;
    default:
        break;
    }
}

// Camera views, HUD toggles, screenshot and menu (they do not depend on the cube size)
void viewKey(Application& a, int key) {
    const glm::vec3 center = a.controller->primary().centerCurrent();
    switch (key) {
    case GLFW_KEY_4:
        a.transition.start(a.camera, center, destinationView(0));
        break;
    case GLFW_KEY_5:
        a.transition.start(a.camera, center, destinationView(1));
        break;
    case GLFW_KEY_6:
        a.transition.start(a.camera, center, destinationView(2));
        break;
    case GLFW_KEY_7:
        a.transition.start(a.camera, center, destinationView(3));
        break;
    case GLFW_KEY_HOME:
        a.autoFrame.requestFit();   // frames the cube or the running animation; never touches the puzzle
        break;
    case GLFW_KEY_F:
        a.hudState.autoOrbit = !a.hudState.autoOrbit;
        break;
    case GLFW_KEY_F1:
        a.hudState.help = !a.hudState.help;
        break;
    case GLFW_KEY_F2:
        a.hudState.visible = !a.hudState.visible;
        break;
    case GLFW_KEY_F12:
        a.captureRequested = true;
        break;
    case GLFW_KEY_ESCAPE:
        a.guideState.screen = guide::Screen::Menu;
        break;   // the menu offers resume or quit
    default:
        break;
    }
}

void processKey(GLFWwindow* window, int key, int action, int mods) {
    // Only the initial press counts: neither keyboard repeat nor key release
    Application& a = application_of(window);
    if (action != GLFW_PRESS || a.controller == nullptr) return;
    if (a.hud && a.hud->keyboardCapture() && key != GLFW_KEY_ESCAPE)
        return;   // typing in the HUD: keys are not commands
    if (screenKey(a, key, mods)) return;
    if (undoRedoKey(a, key, mods)) return;
    if (key == GLFW_KEY_F3) {
        a.sizeRequest = a.hudState.size >= 5 ? 2 : a.hudState.size + 1;
        return;
    }
    if (a.controllerN && sizedCubeKey(a, key)) return;
    cubeKey(a, key);
    viewKey(a, key);
}

}   // namespace

void key_callback(GLFWwindow* window, int key, int /*scancode*/, int action, int mods) {
    application_of(window).framesExtra = app_const::EXTRA_FRAMES;
    runGuarded(window, [&] { processKey(window, key, action, mods); });
}
