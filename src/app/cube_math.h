#pragma once
// Cube piece math, without OpenGL, so it can be tested automatically.
//
// Each piece has a 'model' matrix (what is drawn) and a 'center' (where the piece is).
// Invariant: model * (initial_center, 1) == (center, 1). Every operation updates both.
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace cube_math {

// Axis 0 = X, 1 = Y, any other value = Z
inline glm::vec3 unit_axis(int axis) {
    switch (axis) {
    case 0:
        return glm::vec3(1.0f, 0.0f, 0.0f);
    case 1:
        return glm::vec3(0.0f, 1.0f, 0.0f);
    default:
        return glm::vec3(0.0f, 0.0f, 1.0f);
    }
}

// Turn transformation by 'angle' radians around the axis through 'pivot' (the pivot must be the cube
// center, not the global origin). It is computed ONCE per step and applied to all the pieces of the layer.
inline glm::mat4 pivot_rotation(float angle, int axis, glm::vec3 pivot) {
    return glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), angle, unit_axis(axis)) *
           glm::translate(glm::mat4(1.0f), -pivot);
}

inline void apply_turn(glm::mat4& model, glm::vec3& center, const glm::mat4& turn) {
    model = turn * model;
    center = glm::vec3(turn * glm::vec4(center, 1.0f));   // homogeneous point: includes the translation
}

inline void rotate(glm::mat4& model, glm::vec3& center, float angle, int axis, glm::vec3 pivot) {
    apply_turn(model, center, pivot_rotation(angle, axis, pivot));
}

// When a turn finishes the piece orientation is an exact multiple of 90 degrees: its nine rotation coefficients
// must be -1, 0 or 1. They are normalized so the floating-point error of the intermediate steps does not
// accumulate indefinitely across turns. It only fixes small deviations (it does not mask a matrix that is not a proper
// right-angle rotation).
inline void snap_rotation(glm::mat4& model, float tolerance = 0.01f) {
    for (int c = 0; c < 3; ++c)
        for (int f = 0; f < 3; ++f) {
            const float v = model[c][f];
            const float r = (v > 0.5f) ? 1.0f : (v < -0.5f ? -1.0f : 0.0f);
            if (glm::abs(v - r) <= tolerance) model[c][f] = r;
        }
}

inline void translate(glm::mat4& model, glm::vec3& center, glm::vec3 t) {
    model = glm::translate(glm::mat4(1.0f), t) * model;
    center += t;
}

// Direction in which a piece moves away from the cube center: -1, 0 or +1 on each axis
// (0 if the piece is aligned with the center on that axis).
inline glm::vec3 zoom_out_direction(glm::vec3 center_piece, glm::vec3 center_cube) {
    const float eps = 0.01f;
    glm::vec3 d = center_piece - center_cube;
    d.x = (d.x > eps) ? 1.0f : (d.x < -eps ? -1.0f : 0.0f);
    d.y = (d.y > eps) ? 1.0f : (d.y < -eps ? -1.0f : 0.0f);
    d.z = (d.z > eps) ? 1.0f : (d.z < -eps ? -1.0f : 0.0f);
    return d;
}

inline void zoomOut(glm::mat4& model, glm::vec3& center, glm::vec3 center_cube, float distance) {
    translate(model, center, zoom_out_direction(center, center_cube) * distance);
}

}   // namespace cube_math
