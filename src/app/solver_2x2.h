#pragma once
// Optimal 2x2 cube solver (no OpenGL): breadth-first search from the solved state over the 3,674,160 positions of the
// 2x2 with one fixed corner, using the 9 turns of the +X (F), +Y (R) and +Z (U) faces (quarter, half and three
// quarters). The depth of each position is stored and solve() descends through the map: the solution is OPTIMAL in that
// metric (at most 11 turns). One corner never moves with those turns, so the cube is "normalized" first (a whole-cube
// rotation that puts the piece born at (-,-,-) back in place) and the turns are translated afterwards to the physical
// faces.
//
// Coordinates: positions 0..7 with bit0 = (x>0), bit1 = (y>0), bit2 = (z>0). A position is encoded with
//   - the permutation of pieces 1..7 (piece 0 stays still): Lehmer rank, 7! = 5040 values,
//   - the orientation: for each position 1..7, the axis (0, 1, 2) the reference sticker of the piece there faces
//     (the one born on the +-Z face): 3^7 = 2187 values (only 729 are reachable).
// The move tables are obtained by applying the turns to the geometric model of cube_n.h: nothing is written by hand.
#include <array>
#include <cstdint>
#include <optional>
#include <vector>
#include "cube_n.h"

namespace solver2x2 {

constexpr int PERMS = 5040;
constexpr int ORIS = 2187;
constexpr int MOVES = 9;   // 3 faces x 3 quarters

struct State {
    std::array<std::uint8_t, 8> piece{{0, 1, 2, 3, 4, 5, 6, 7}};   // piece[p] = piece that is at position p
    std::array<std::uint8_t, 8> axis{{2, 2, 2, 2, 2, 2, 2, 2}};    // axis[p] = axis its reference sticker faces
};

inline int index_position(const cube_n::Vec& v) { return (v[0] > 0 ? 1 : 0) | (v[1] > 0 ? 2 : 0) | (v[2] > 0 ? 4 : 0); }
inline cube_n::Vec vector_position(int p) { return {(p & 1) ? 1 : -1, (p & 2) ? 1 : -1, (p & 4) ? 1 : -1}; }
inline int axis_of(const cube_n::Vec& v) { return v[0] != 0 ? 0 : (v[1] != 0 ? 1 : 2); }

// Turn m (0..8): face = m / 3 (0 = +X, 1 = +Y, 2 = +Z), clockwise quarters = m % 3 + 1
State apply_move(const State& s, int m);

int range_permutation(const State& s);
void permutation_of_range(int range, State& s);
int code_orientation(const State& s);
void orientation_of_code(int code, State& s);

struct Table {
    std::vector<std::uint8_t> depth;              // depth of each (perm, orientation); 255 = not reached
    std::vector<std::uint16_t> movPerm, movOri;   // [coordinate * 9 + turn]
    std::array<std::uint32_t, 16> perDepth{};     // how many positions there are at each depth
    int max = 0;
    std::size_t reached = 0;
};

Table build_table();

// The table is built the first time it is requested (a few hundred ms in Release; static initialization is thread-safe)
const Table& table();
// true if the table is already built (does not block): lets it be warmed up on another thread and queried from the UI
bool is_ready();

// Turns (using the cube's PHYSICAL faces) that solve it optimally. Empty if already solved. nullopt if the cube is not
// a 2x2 or the state is invalid.
std::optional<std::vector<cube_n::Turn>> solve(const cube_n::Cube& cube);

}   // namespace solver2x2
