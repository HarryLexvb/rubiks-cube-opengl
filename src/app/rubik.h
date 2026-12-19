#pragma once
// Rubik: a cube of 27 pieces with its logical state (cube::CubeState) and the transactional operations on it.
// The definitions live in rubik.cpp.
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <queue>
#include <string>
#include <vector>
#include <glm/glm.hpp>
#include "cubie.h"
#include "cube_geometry.h"
#include "cube_math.h"
#include "cubestate.h"

class Rubik {
public:
    // Logic steps (60 per second) that a quarter turn lasts. Fewer = faster turns.
    static const int STEPS_PER_TURN = 15;

    Rubik(const Rubik&) = delete;
    Rubik& operator=(const Rubik&) = delete;

    ///------------------------Constructors------------------------///
    // The object is born complete: 27 valid pieces (needs the current OpenGL context).
    Rubik(glm::vec3 mid_, GLfloat edge_, GLfloat offset_, GLuint shaderProgram_, unsigned int textureId);

    ///------------------------Queries (read only)------------------------///
    // Logical state: source of truth. It only changes when a turn FINISHES (once) or on reset.
    const cube::CubeState& state() const { return state_; }
    // Counter that only grows: it changes with each finished turn and each reset. Used to tell whether a
    // state snapshot is still current.
    std::uint64_t version() const { return version_; }
    // Current separation between pieces
    GLfloat separation() const { return offset; }
    // Current cube center in scene coordinates: given by the center piece, which neither turns nor expands.
    glm::vec3 centerCurrent() const { return cubies[1]->center_cube; }
    // Radius of a sphere centered at centerCurrent() that contains all the pieces (even if separated or turning).
    float radiusCurrent() const;
    // Height of the lowest point of the cube: the lowest piece minus the half diagonal of a piece (corners stick out
    // when a layer turns). Lets the ground drop when animations move cube copies away.
    float minY() const;
    // Piece i (0..26) without transferring ownership; nullptr if the index is invalid or it does not exist yet.
    const Cubie* piece(std::size_t i) const { return i < cubies.size() ? cubies[i].get() : nullptr; }

    ///------------------------Functions------------------------///
    // Pieces prepared but NOT yet incorporated into a cube. Exclusive ownership (not copyable): if discarded without
    // confirming, it frees the pieces (the OpenGL context must still be current). Confirming them is a noexcept
    // operation.
    class PreparedPieces {
    public:
        PreparedPieces() = default;
        PreparedPieces(const PreparedPieces&) = delete;
        PreparedPieces& operator=(const PreparedPieces&) = delete;
        PreparedPieces(PreparedPieces&&) noexcept = default;
        PreparedPieces& operator=(PreparedPieces&&) = delete;

    private:
        friend class Rubik;
        std::vector<std::unique_ptr<Cubie>> pieces;
        cube::CubeState state;   // logical state these pieces represent
        GLfloat offset = 0.0f;
    };

private:
    // Builds 27 pieces showing the logical state 'cubeState' with separation 'off', without modifying this cube.
    // The colors come from the state (not from an independent string): the view always derives from the model.
    PreparedPieces build(const cube::CubeState& cubeState, GLfloat off);
    // Incorporates the prepared pieces (does not allocate or throw). What the cube had is left in 'p' and freed.
    void confirm(PreparedPieces& p, bool discardMoves) noexcept;

public:
    // Regenerates the pieces with the current color state and separation (strong guarantee).
    void regenerate();

    // --- Two-phase reset (to reset several cubes atomically) ---
    // 1) prepareReset: solved cube with separation 'freshOffset'; may throw, modifies nothing.
    PreparedPieces prepareReset(GLfloat freshOffset) { return build(cube::CubeState(), freshOffset); }
    // 2) confirmReset: noexcept; discards queues and the running animation.
    void confirmReset(PreparedPieces& p) noexcept { confirm(p, true); }

    // Resets cubes[from..] atomically: either all are reset or none changes.
    // If 'freshOffsetPtr' is not nullptr, that separation is applied too; if it is nullptr each cube keeps its own.
    static void resetAll(const std::vector<Rubik*>& cubes, std::size_t from, const GLfloat* freshOffsetPtr);

    void Draw() const;
    void Moves();

    // A valid move is U,R,F,D,L,B optionally followed by ' or 2
    static bool moveValid(const std::string& m) { return cube::Move::parse(m).has_value(); }

    // true only while a layer is turning
    bool turning() const { return Animation; }

    // true while a turn is in progress or moves are pending in the queue
    bool busy() const { return Animation || !ScrambleQueue.empty() || !SolutionQueue.empty(); }

    // Returns the cube to the solved state and discards pending animations/queues
    void Reset();

    // Enqueues a complete scramble. Returns false (changing nothing) if any move is invalid.
    // Strong guarantee: everything is validated and a copy of the queue is prepared; it is only committed with a swap.
    bool enqueueScramble(const std::vector<std::string>& moves) { return enqueueText(ScrambleQueue, moves); }
    bool enqueueScramble(const std::vector<cube::Move>& moves) { return enqueue(ScrambleQueue, moves); }

    void Expand(float distance_);

    // Translates the whole cube and remembers the accumulated displacement (so it can be undone)
    void move(glm::vec3 t);
    // Returns the cube to its original position (without touching the turn state)
    void restoreOffset();

    void move_north(float distance_) { move(glm::vec3(0.0f, distance_, 0.0f)); }
    void move_south(float distance_) { move(glm::vec3(0.0f, -distance_, 0.0f)); }
    void move_east(float distance_) { move(glm::vec3(distance_, 0.0f, 0.0f)); }
    void move_west(float distance_) { move(glm::vec3(-distance_, 0.0f, 0.0f)); }

    void setOffset(GLfloat offset_) { this->offset = offset_; }

    bool setAnimation(cube::Move m);

    // Turn speed: logic steps per quarter turn (fewer = faster). Applies to turns that start afterwards.
    static constexpr int MIN_STEPS = 4, MAX_STEPS = 45;
    int stepsPerTurn() const { return stepsPerTurn_; }
    void setStepsPerTurn(int steps) {
        stepsPerTurn_ = steps < MIN_STEPS ? MIN_STEPS : (steps > MAX_STEPS ? MAX_STEPS : steps);
    }
    // Turn smoothing (acceleration and braking): smoothstep. The sum of the increments is exactly the total angle.
    static float smooth(float t) { return t * t * (3.0f - 2.0f * t); }

    // Enqueues a complete solution with the same guarantee as enqueueScramble().
    bool Solve(const std::vector<std::string>& solution) { return enqueueText(SolutionQueue, solution); }
    bool Solve(const std::vector<cube::Move>& solution) { return enqueue(SolutionQueue, solution); }

    std::size_t movesInQueue() const { return ScrambleQueue.size() + SolutionQueue.size(); }

private:
    // Text boundary: EVERYTHING is parsed before touching the queue (an invalid move rejects the whole sequence)
    static bool enqueueText(std::queue<cube::Move>& queue, const std::vector<std::string>& texts);
    static bool enqueue(std::queue<cube::Move>& queue, const std::vector<cube::Move>& moves);

public:
    // One animation step: WITHOUT dynamic allocations (static table, local arrays). The common transformation of
    // the layer is computed once and applied to the 9 pieces (8 of the ring + center).
    void Move();
    // Reassigns the ring pieces to their new slots (no dynamic allocations)
    void UpdateIndex();
    // End of a turn: here, and only here, the logical state is updated (exactly once per turn) and the
    // orientation of the 9 pieces that turned is normalized.
    void FinishTurn();

    void getCenters(glm::vec3 cube[3][3][3], GLfloat off) const;
    // All pieces have the same size on the three axes
    void getSizes(glm::vec3 cube[3][3][3]) const;
    static unsigned int getFaceletIndex(const std::string& facelet_);
    static std::vector<glm::vec2> getTextureCoords(const std::vector<glm::vec3>& colors_,
                                                   const std::vector<int>& position_);
    static glm::vec3 getVarColor(char c);
    static void UpdateColors(std::vector<glm::vec3>& colors_, const std::vector<glm::vec3>& newColors_);
    static GLfloat getOffsetColors(glm::vec3 color_);
    static glm::vec2 getOffsetPosition(int position_);

    ///------------------------Variables------------------------///
    std::vector<std::unique_ptr<Cubie>> cubies;
    glm::vec3 displacement = glm::vec3(0.0f);   // displacement accumulated by the animations
    GLfloat midX;
    GLfloat midY;
    GLfloat midZ;
    GLfloat edge;
    GLfloat offset;
    GLuint shaderProgram;
    cube::CubeState state_;   // logical source of truth
    std::uint64_t version_ = 0;
    unsigned int texture;
    bool Animation;
    cube::Move currentMove_;   // turn in progress
    int AnimationCounter;
    int AnimationTime;
    int stepsPerTurn_ = STEPS_PER_TURN;   // current speed (steps per quarter turn)
    std::queue<cube::Move> ScrambleQueue;
    std::queue<cube::Move> SolutionQueue;
};
