#include <iostream>

#include "options.h"

namespace {

// One console line per entry
const char* const INSTRUCTIONS[] = {
    "\n\nAuthor: ",
    "Harold Alejandro Villanueva Borda",
    "Project: Rubik's Cube",
    "\nInstructions for solving and scrambling the cube: ",
    "Press 'Q' for the R move, clockwise",
    "Press 'W' for the L move, clockwise",
    "Press 'E' for the U move, clockwise",
    "Press 'R' for the D move, clockwise",
    "Press 'T' for the F move, clockwise",
    "Press 'Y' for the B move, clockwise",
    "Press 'X' to scramble the cube randomly",
    "Press 'Z' or 'C' to solve the cube (however it was scrambled)",
    "Press Ctrl+Z to undo the last turn and Ctrl+Y (or Ctrl+Shift+Z) to redo it",
    "Press 'S' for the step-by-step solution (the first press computes it; then one move per press)",
    "Drag the mouse over a sticker to turn that layer; drag on empty space to orbit the camera",
    "'+' / '-' keys: turn speed. '4'..'7': camera views. 'F': auto orbit. 'I': HDR + gamma",
    "F1: on-screen help. F2: hide/show the HUD. F12: screenshot",
    // NOLINTNEXTLINE(bugprone-suspicious-missing-comma): adjacent literals are one string on purpose
    "A menu appears on start: Play (free play), Keys and shortcuts (list with descriptions) and View tutorial (the "
    "program teaches each key). Esc opens the menu",
    "F3: changes the cube size (3x3 -> 4x4 -> 5x5 -> 2x2); only the 2x2 and 3x3 can be solved. The HUD 'Size' selector "
    "does the same",
    "Keys '8': cube colors, '9': sky, '0': bloom",
    "Press the space bar to change the separation between pieces (resets the cube)",
    "\nInstructions for the cube animation: ",
    "Up / Down keys: move the camera closer / farther; Left / Right: orbit around the cube",
    "Shift + Left / Right: move the camera sideways; Shift + Up / Down: raise and lower it (keys 4..7 recenter it)",
    "The mouse wheel zooms",
    "Press 'M' to expand the cube (spread the pieces apart)",
    "Press 'N' to contract the cube",
    "\nInstructions for the lighting: ",
    "There are two lights; TAB chooses which one K, L, V and manual movement apply to (the second starts off)",
    "Press 'K' to turn the selected light on / off (no lights: original flat look)",
    "Press 'L' to change the light mode: fixed -> flashlight (follows the camera) -> orbit -> manual",
    "Press 'V' to change the light color",
    "Hold 'A'/'D' (X axis), 'U'/'J' (up/down) or 'O'/'P' (depth) to move the light by hand",
    "Press 'B' to toggle the shadows (and the floor they are cast on)",
    "Press 'H' to toggle the sticker relief (bevel)",
    "Press 'G' to toggle light attenuation with distance",
    "Press '1' to start (or stop) the cube's 'Snake' animation",
    "Press '2' to toggle the breathing animation (it can run at the same time as the other two)",
    "Press '3' to start (or stop) the cube's 'Expansion' animation",
    "The animations also have buttons in the 'Animations' panel; the camera frames them by itself (orbit freely, or "
    "press Home to frame again)",
    "Press ESC to open the menu (from there: resume, or quit with key 4)",
};

}   // namespace

void print_instructions() {
    for (const char* line : INSTRUCTIONS) std::cout << line << std::endl;
}
