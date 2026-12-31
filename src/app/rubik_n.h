#pragma once
// RubikN: an NxN cube (2..5) on screen. Logical model = cube_n::Cube; each visible piece is a Cubie and its model
// matrix moves with the turns. The total cube size is always that of the 3x3 (3.6): the number of pieces changes, not
// the cube.
//
// A turn is an animation of 'steps' logic steps with smooth acceleration and braking; the sum of the increments is
// EXACTLY the total angle. When it ends the logical model is updated and the matrices of the turned pieces are rebuilt
// from it (exact, without accumulating floating point error). Needs the current OpenGL context (like Cubie).
#include <cstddef>
#include <memory>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "cubie.h"
#include "cube_math.h"
#include "cube_n.h"

class RubikN {
public:
    static constexpr float TOTAL_SIDE = 3.6f;   // side of the whole cube (that of the 3x3: 3 pieces of 1.2)

    RubikN(int n, GLuint program, unsigned int texture) : program_(program), texture_(texture) { rebuild(n); }
    RubikN(const RubikN&) = delete;
    RubikN& operator=(const RubikN&) = delete;

    // Solved cube of size n (clamped to 2..5). Strong guarantee: if anything throws, the previous cube is untouched.
    void rebuild(int n);

    int n() const { return model_.n(); }
    const cube_n::Cube& model() const { return model_; }
    bool busy() const { return animating_; }
    float step() const { return step_; }                          // distance between centers of neighboring pieces
    glm::vec3 centerCurrent() const { return glm::vec3(0.0f); }   // the cube does not shift
    // Height of the lowest point (so the ground does not cut through it): lowest piece minus the half diagonal of a
    // piece
    float minY() const;
    float radiusCurrent() const { return 0.5f * TOTAL_SIDE * 1.7320508f + 0.05f; }

    // Starts a turn animation (false if one is already running or the turn is invalid)
    bool startTurn(const cube_n::Turn& g, int steps);

    // One logic step. true if the turn finished in this step.
    bool advance();

    // Applies a turn at once, without animation (to undo a whole scramble or in tests)
    bool turnInstantly(const cube_n::Turn& g);

    void Draw() const;

    // Centers of the visible pieces in scene coordinates (for picking) and the model index of each one
    std::vector<glm::vec3> centers(std::vector<int>* indices = nullptr) const;
    // Model piece i (nullptr if interior or the index is invalid), without transferring ownership
    const Cubie* cubie(std::size_t i) const { return i < cubies_.size() ? cubies_[i].get() : nullptr; }
    std::size_t visiblePieceCount() const {
        std::size_t c = 0;
        for (const auto& p : cubies_)
            if (p) ++c;
        return c;
    }

    // Color (constant from cubie.h) of the origin face 'c' (0..5 = -Z, +Z, -Y, +Y, -X, +X): the same ones the 3x3 uses
    static glm::vec3 macro_of_color(int c);
    // Cell of the colors.jpg atlas (in the same order as Rubik::getOffsetColors: yellow, orange, blue, white, red,
    // green)
    static int cell_of_color(int c);

private:
    static float smooth(float t) { return t * t * (3.0f - 2.0f * t); }
    static glm::vec3 center_of(const cube_n::Vec& pos, float step) {
        return glm::vec3(static_cast<float>(pos[0]), static_cast<float>(pos[1]), static_cast<float>(pos[2])) *
               (step * 0.5f);
    }
    // Rebuilds piece i's matrix from its exact (integer) orientation and position
    void resync(std::size_t i);

    GLuint program_ = 0;
    unsigned int texture_ = 0;
    cube_n::Cube model_{3};
    std::vector<std::unique_ptr<Cubie>> cubies_;   // one per model piece; nullptr if interior
    float step_ = TOTAL_SIDE / 3.0f;
    bool animating_ = false;
    cube_n::Turn turn_;
    int total_ = 1, current_ = 0;
    std::vector<int> animatedLayer_;
};
