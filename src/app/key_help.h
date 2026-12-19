#pragma once
// SINGLE table of keys and combinations with their description. It is used by the "Keys and shortcuts" screen of the
// menu and by the F1 help inside the game, so they can never get out of sync. No OpenGL, GLFW or ImGui (it can be
// tested on its own).
//
// 'codes' are the GLFW_KEY_* suffixes that the input code (keyboard.cpp, camera_keys.cpp...) handles for that row
// (comma separated). The documented-keys test requires EVERY key handled by the input code to appear here: adding a new
// key without documenting it fails.
#include <cstddef>

namespace guide {

struct Shortcut {
    const char* category;
    const char* codes;   // GLFW_KEY_* suffixes: "Q", "EQUAL,KP_ADD"... (empty if it is not a key: mouse, HUD)
    const char* key;     // as it is shown: "Q", "Ctrl + Z", "Drag"
    const char* text;    // what it does
};

inline constexpr Shortcut SHORTCUTS[] = {
    // ------------------------------------------------------------------------------------------ turns
    {"Cube turns", "Q", "Q", "Turns the R face clockwise (seen from outside that face)."},
    {"Cube turns", "W", "W", "Turns the L face clockwise."},
    {"Cube turns", "E", "E", "Turns the U face clockwise."},
    {"Cube turns", "R", "R", "Turns the D face clockwise."},
    {"Cube turns", "T", "T", "Turns the F face clockwise."},
    {"Cube turns", "Y", "Y", "Turns the B face clockwise."},
    {"Cube turns", "", "Drag on a sticker",
     "Turns that layer in the direction of the drag (on the 4x4 and 5x5 any layer works, inner ones too)."},
    {"Cube turns", "Z,Y", "Ctrl + Z / Ctrl + Y",
     "Undoes / redoes the last turn (Ctrl + Shift + Z also redoes). You can press them repeatedly."},
    {"Cube turns", "", "Notation box (Cube panel)",
     "Type a sequence like R U R' U2 and press Enter: it runs completely or not at all. On 4x4/5x5: 2R, 3U'..."},
    // ------------------------------------------------------------------------------------------ scramble and solve
    {"Scramble and solve", "X", "X", "Scrambles the cube randomly."},
    {"Scramble and solve", "Z,C", "Z or C", "Solves the cube in one go (3x3 and 2x2; the 4x4 and 5x5 have no solver)."},
    {"Scramble and solve", "S", "S",
     "Step-by-step solution: the first press computes the plan without running it; each press makes one move."},
    {"Scramble and solve", "EQUAL,KP_ADD,MINUS,KP_SUBTRACT", "+ / -",
     "Turns faster / slower (the Speed slider does the same)."},
    // ------------------------------------------------------------------------------------------ camera
    {"Camera", "", "Drag on the background", "Orbits the camera around the cube."},
    {"Camera", "", "Mouse wheel", "Zooms in or out."},
    {"Camera", "LEFT,RIGHT", "Left / right arrows", "Orbit around the cube while held."},
    {"Camera", "UP,DOWN", "Up / down arrows", "Move the camera closer / farther while held."},
    {"Camera", "LEFT,RIGHT,LEFT_SHIFT,RIGHT_SHIFT", "Shift + left / right arrows",
     "Move the camera sideways, without orbiting the cube (hold)."},
    {"Camera", "UP,DOWN", "Shift + up / down arrows",
     "Raise / lower the camera. Keys 4 to 7 bring it back to a centered view."},
    {"Camera", "4,5,6,7", "4  5  6  7", "Preset views with a smooth transition: front, isometric, top and back."},
    {"Camera", "F", "F", "Turns the automatic orbit on / off."},
    {"Camera", "HOME", "Home",
     "Fits the view: frames the cube, or the running animation if you moved the camera by hand. The cube is not "
     "reset."},
    // ------------------------------------------------------------------------------------------ lights
    {"Lights and shadows", "TAB", "TAB", "Chooses which light (of the two) K, L, V and manual movement apply to."},
    {"Lights and shadows", "K", "K", "Turns the selected light on / off (with no lights the cube looks flat)."},
    {"Lights and shadows", "L", "L",
     "Changes the light mode: fixed, flashlight (follows the camera), orbit or manual."},
    {"Lights and shadows", "V", "V", "Changes the light color."},
    {"Lights and shadows", "A,D", "A / D", "Move the light along the X axis (hold); switches to manual mode."},
    {"Lights and shadows", "U,J", "U / J", "Raise / lower the light (hold)."},
    {"Lights and shadows", "O,P", "O / P", "Move the light closer / farther in depth (hold)."},
    {"Lights and shadows", "B", "B", "Turns shadows on / off (and the floor they are cast on)."},
    {"Lights and shadows", "H", "H", "Turns the sticker relief (bevel) on / off."},
    {"Lights and shadows", "G", "G", "Turns light attenuation with distance on / off."},
    {"Lights and shadows", "I", "I", "Turns HDR + gamma on / off (more realistic color tone)."},
    // ------------------------------------------------------------------------------------------ appearance
    {"Appearance", "8", "8", "Changes the cube colors: Classic, Bright, Pastel, Dark."},
    {"Appearance", "9", "9", "Turns the background sky on / off."},
    {"Appearance", "0", "0", "Turns bloom (glow around very bright areas) on / off."},
    // ------------------------------------------------------------------------------------------ animations
    {"Animations (3x3 cube)", "1", "1", "Starts / stops the Snake animation."},
    {"Animations (3x3 cube)", "2", "2", "Starts / stops the breathing animation."},
    {"Animations (3x3 cube)", "3", "3", "Starts / stops the expansion animation."},
    {"Animations (3x3 cube)", "M", "M", "Expands the cube (moves the pieces apart)."},
    {"Animations (3x3 cube)", "N", "N", "Contracts the cube."},
    {"Animations (3x3 cube)", "SPACE", "Space", "Changes the gap between pieces (resets the cube)."},
    // ------------------------------------------------------------------------------------------ screen
    {"Size and screen", "F3", "F3",
     "Changes the cube size: 3x3, 4x4, 5x5 and 2x2 (the Size selector in the Cube panel does the same)."},
    {"Size and screen", "F1", "F1", "Shows / hides this key list."},
    {"Size and screen", "F2", "F2", "Shows / hides the panels."},
    {"Size and screen", "F12", "F12", "Saves a screenshot of the scene (without panels) in the captures folder."},
    {"Size and screen", "ESCAPE", "Esc", "Opens the menu (from there you can return to the game or quit)."},
    // ------------------------------------------------------------------------------------------ menu and tutorial
    {"Menu and tutorial", "", "1  2  3  4 (in the menu)",
     "Play (or Continue), Keys and shortcuts, View tutorial and Quit."},
    {"Menu and tutorial", "ENTER,KP_ENTER", "Enter (in the tutorial)",
     "Goes to the next step (the Next button does the same)."},
    {"Menu and tutorial", "BACKSPACE", "Backspace (in the tutorial)", "Goes back to the previous step."},
};
inline constexpr std::size_t NUM_SHORTCUTS = sizeof(SHORTCUTS) / sizeof(SHORTCUTS[0]);

}   // namespace guide
