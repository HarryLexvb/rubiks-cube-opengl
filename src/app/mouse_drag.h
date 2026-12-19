#pragma once
// Mouse drag logic without GLFW: what a left-button press, a cursor move and a release do. The GLFW callbacks
// (mouse_input.cpp) only read the cursor and the button and call these, so a continuous drag can be reproduced in tests
// exactly as the window would deliver it (press, many small moves, release).
//
//   press on a sticker of a cube at rest  -> layer mode: once the drag passes DRAG_THRESHOLD ONE turn is queued
//   press anywhere else                   -> camera mode: every move orbits the camera around the cube
#include <glm/glm.hpp>

struct Application;

namespace mouse_drag {

struct Cursor {
    glm::vec2 window{0.0f};   // window coordinates (the orbit works with these)
    glm::vec2 pixels{
        0.0f};   // framebuffer pixels (picking works with these; differs from 'window' with display scaling)
};

// 'overHud': the HUD wants the mouse (the press belongs to it, not to the cube or the camera)
void press(Application& application, const Cursor& at, bool overHud);
void release(Application& application);
// The cursor moved; 'leftDown' is the state of the left button right now
void move(Application& application, const Cursor& at, bool leftDown);

}   // namespace mouse_drag
