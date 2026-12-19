#pragma once
// Logical model of an NxN cube (2..5): rigid pieces with INTEGER position and orientation, without OpenGL or GLM. Used
// for the sizes other than 3x3 (the 3x3 keeps its own model and solver: cubestate.h and the Kociemba solver).
//
// Scene axes (the same as cube_geometry.h): F = +X, B = -X, R = +Y, L = -Y, U = +Z, D = -Z.
// Positions use DOUBLED coordinates to avoid halves: layer i (0..n-1, from the negative side) is at 2*i-(n-1).
// All rotations are around the cube center, so position = orientation * initial_position always holds.
#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace cube_n {

constexpr int MIN_SIZE = 2;
constexpr int MAX_SIZE = 5;

using Vec = std::array<int, 3>;
using Mat = std::array<std::array<int, 3>, 3>;   // Mat[row][column]

inline Vec apply_matrix(const Mat& m, const Vec& v) {
    Vec r{0, 0, 0};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r[i] += m[i][j] * v[j];
    return r;
}
inline Mat product(const Mat& a, const Mat& b) {
    Mat r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            int s = 0;
            for (int k = 0; k < 3; ++k) s += a[i][k] * b[k][j];
            r[i][j] = s;
        }
    return r;
}
inline Mat identity() {
    Mat m{};
    for (int i = 0; i < 3; ++i) m[i][i] = 1;
    return m;
}
inline Mat transposed(const Mat& m) {
    Mat r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r[i][j] = m[j][i];
    return r;
}
// +90 degrees (counterclockwise seen from +axis, right-hand rule) around X (0), Y (1) or Z (2)
inline Mat turn90(int axis) {
    switch (axis) {
    case 0:
        return {{{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}};
    case 1:
        return {{{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}};
    default:
        return {{{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
    }
}
// 'quarters' counterclockwise quarter turns around +axis
inline Mat turn_matrix(int axis, int quarters) {
    Mat m = identity();
    for (int i = 0, n = ((quarters % 4) + 4) % 4; i < n; ++i) m = product(turn90(axis), m);
    return m;
}

// A layer turn: layer 'layer' (0..n-1 from the negative side) of axis 'axis', 'quarters' (1..3) quarter turns
// COUNTERCLOCKWISE around +axis.
struct Turn {
    int axis = 0;
    int layer = 0;
    int quarters = 1;
    Turn inverse() const { return Turn{axis, layer, (4 - quarters % 4) % 4}; }
    bool operator==(const Turn& o) const { return axis == o.axis && layer == o.layer && quarters == o.quarters; }
    bool operator!=(const Turn& o) const { return !(*this == o); }
};

// Outward normal of each sticker of a piece: -Z, +Z, -Y, +Y, -X, +X (the Cubie order). Sticker i has color i
// when the piece is in place: the color is that of the face it comes from.
inline const Vec& normal_of_slot(int i) {
    static const Vec n[6] = {{0, 0, -1}, {0, 0, 1}, {0, -1, 0}, {0, 1, 0}, {-1, 0, 0}, {1, 0, 0}};
    return n[i];
}
inline int slot_of_normal(const Vec& v) {
    for (int i = 0; i < 6; ++i)
        if (normal_of_slot(i) == v) return i;
    return -1;
}

struct Piece {
    Vec pos0{0, 0, 0};      // initial position (doubled coordinates)
    Vec pos{0, 0, 0};       // current position
    Mat rot = identity();   // current orientation (rotates the initial directions to the current ones)
    std::array<int, 6> color{{-1, -1, -1, -1, -1, -1}};   // sticker color of each initial slot; -1 = no sticker
    bool visible() const {
        for (int c : color)
            if (c >= 0) return true;
        return false;
    }
};

class Cube {
public:
    explicit Cube(int n = 3) { reset(n); }

    int n() const { return n_; }
    const std::vector<Piece>& pieces() const { return pieces_; }
    std::uint64_t version() const { return version_; }

    static int coordinate(int n, int layer) { return 2 * layer - (n - 1); }

    // Solved cube of size n (clamped to MIN_SIZE..MAX_SIZE)
    void reset(int n);

    bool valid(const Turn& g) const {
        return g.axis >= 0 && g.axis < 3 && g.layer >= 0 && g.layer < n_ && g.quarters >= 1 && g.quarters <= 3;
    }

    // Indices of the pieces of a layer
    std::vector<int> layerPieces(int axis, int layer) const;

    // Applies the turn (false if it is invalid)
    bool turn(const Turn& g);

    // Solved = each of the 6 faces has a single color (with any orientation of the whole cube)
    bool solved() const;

    bool operator==(const Cube& o) const;

private:
    int n_ = 3;
    std::vector<Piece> pieces_;
    std::uint64_t version_ = 0;
};

// ---------------------------------------------------------------------------------------------- notation
// Face letters -> axis and side: F = +X, B = -X, R = +Y, L = -Y, U = +Z, D = -Z.
bool face_of_letter(char c, int& axis, int& sign);

// A token such as "R", "U'", "F2", "2R" (the 2nd layer from R) or "3U'". A clockwise face turn is -90 degrees around
// its outward normal. nullopt if it is not valid for size n.
std::optional<Turn> turn_of_token(int n, const std::string& t);

// "R U R' U2": all or nothing. nullopt if there is an invalid token or no tokens.
std::optional<std::vector<Turn>> parse_notation(int n, const std::string& text);

// Inverse of turn_of_token (to display a turn): outer layer = letter of its face; inner layers = prefix counted from
// the positive face
std::string to_notation(int n, const Turn& g);

// Random scramble of 'amount' turns that do not cancel each other (never the same axis and layer twice in a row)
std::vector<Turn> random_scramble(int n, int amount, std::mt19937& gen);

// How many scramble turns are needed to leave the cube well mixed
inline int scramble_turns(int n) { return n <= 2 ? 12 : (n == 3 ? 25 : (n == 4 ? 40 : 60)); }

}   // namespace cube_n
