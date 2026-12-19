#pragma once
// SINGLE description of how each face moves in the scene: turn axis, direction, index of the center cubie and
// ring of the 8 cubies surrounding that center. No OpenGL. It is the only table of faces/axes/directions for the
// animation.
//
// Scene axis convention: U and D turn around Z, R and L around Y, F and B around X.
// The 27 cubies are numbered by "slot" (0..26); the number is fixed and pieces are reassigned between slots when
// a turn finishes (Rubik::UpdateIndex).
#include <array>
#include "move.h"

namespace cube_geo {

struct Layer {
    int axis;                  // 0 = X, 1 = Y, 2 = Z
    float sign;                // direction of a clockwise quarter turn of the face (counterclockwise inverts it)
    int center;                // slot of the face's center
    std::array<int, 8> ring;   // slots of the 8 pieces around the center, in the order used by the index rotation
};

inline const Layer& layer(cube::Face c) {
    static const Layer table[6] = {
        /* U */ {2, -1.0f, 13, {11, 14, 17, 16, 15, 12, 9, 10}},
        /* R */ {1, -1.0f, 7, {15, 16, 17, 8, 26, 25, 24, 6}},
        /* F */ {0, -1.0f, 0, {9, 12, 15, 6, 24, 21, 18, 3}},
        /* D */ {2, 1.0f, 22, {18, 21, 24, 25, 26, 23, 20, 19}},
        /* L */ {1, 1.0f, 4, {11, 10, 9, 3, 18, 19, 20, 5}},
        /* B */ {0, 1.0f, 2, {17, 14, 11, 5, 20, 23, 26, 8}},
    };
    return table[static_cast<int>(c)];
}

// Slot occupied by each position of the solver's logical model:
//   corners  URF UFL ULB UBR DFR DLF DBL DRB      edges  UR UF UL UB DR DF DL DB FR FL BL BR
constexpr std::array<int, 8> CORNER_SLOT = {15, 9, 11, 17, 24, 18, 20, 26};
constexpr std::array<int, 12> EDGE_SLOT = {16, 12, 10, 14, 25, 21, 19, 23, 6, 3, 5, 8};

// Logic steps a move lasts: a half turn lasts twice as long
constexpr int steps_of_turn(const cube::Move& m, int stepsPerQuarter) {
    return m.quarters == 2 ? 2 * stepsPerQuarter : stepsPerQuarter;
}

}   // namespace cube_geo
