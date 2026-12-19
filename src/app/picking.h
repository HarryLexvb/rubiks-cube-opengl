#pragma once
// Mouse selection (picking) and translation of a drag into a layer turn. GLM and move.h only: no OpenGL and no
// window, so it can be tested automatically.
//
// Scene axes (see cube_geometry.h): F = +X, B = -X, R = +Y, L = -Y, U = +Z, D = -Z.
//   1) ray_from_screen: from a mouse pixel to a ray in scene coordinates.
//   2) hit: first piece the ray hits (axis-aligned boxes: the cube is at rest) and the face that was touched.
//   3) turn_from_drag: the touched sticker moves in the drag direction; the layer that turns is the one that contains
//      the piece and whose axis is perpendicular to the face normal and to the drag direction.
//      Only the 6 outer faces can turn: touching a piece of the middle layer (on that axis) gives no turn.
#include <optional>
#include <vector>
#include <glm/glm.hpp>
#include "cube_n.h"
#include "move.h"

namespace picking {

struct Ray {
    glm::vec3 origin{0.0f};
    glm::vec3 dir{0.0f, 0.0f, -1.0f};
};

struct Hit {
    bool has = false;
    int piece = -1;           // index into 'centers'
    glm::vec3 normal{0.0f};   // touched face: unit +-axis
    glm::vec3 point{0.0f};
    float t = 0.0f;
};

// (px, py) in window pixels with the origin at the top left.
Ray ray_from_screen(const glm::mat4& view, const glm::mat4& proj, float px, float py, int width, int height);

// Boxes of side 2*half centered at 'centers'. Returns the nearest one hit by the ray.
Hit hit(const Ray& r, const std::vector<glm::vec3>& centers, float half);

glm::vec2 to_screen(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& p, int width, int height);

// Outer face of an axis (0 = X, 1 = Y, 2 = Z) on the 'sign' side (+1 / -1)
cube::Face face_of_axis(int axis, float sign);

// Turn axis suggested by a drag on a sticker: the axis (0 = X, 1 = Y, 2 = Z), the direction (+1: +90 degrees around
// +axis; -1: the opposite) and the coordinate of the touched piece along that axis (relative to the cube center).
struct TurnAxis {
    int axis = 0;
    float sign = 1.0f;
    float coordinate = 0.0f;
};

// 'drag' in pixels (y pointing down). nullopt if the drag is too short or has no clear direction.
std::optional<TurnAxis> axis_from_drag(const Hit& g, const glm::vec3& centerCube, const glm::vec2& drag,
                                       const std::vector<glm::vec3>& centers, const glm::mat4& view,
                                       const glm::mat4& proj, int width, int height);

// 3x3 cube: 'step' = distance between the centers of neighboring pieces. nullopt if the drag is too short, has no clear
// direction or the piece is in the middle layer of the turn axis (only the 6 outer faces can turn).
std::optional<cube::Move> turn_from_drag(const Hit& g, const glm::vec3& centerCube, float step, const glm::vec2& drag,
                                         const std::vector<glm::vec3>& centers, const glm::mat4& view,
                                         const glm::mat4& proj, int width, int height);

// NxN cube (2, 4, 5): ANY layer is valid, including the inner ones. The layer is the one containing the touched piece.
std::optional<cube_n::Turn> any_layer_turn_from_drag(const Hit& g, const glm::vec3& centerCube, float step, int n,
                                                     const glm::vec2& drag, const std::vector<glm::vec3>& centers,
                                                     const glm::mat4& view, const glm::mat4& proj, int width,
                                                     int height);

}   // namespace picking
