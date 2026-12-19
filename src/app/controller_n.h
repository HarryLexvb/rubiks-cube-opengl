#pragma once
// NxN mode controller (2x2, 4x4, 5x5; the 3x3 uses CubeController): turn queue, history with undo/redo, scramble,
// notation, stopwatch, solution (2x2 only) and step-by-step solution. It knows nothing about any window: it is tested
// with a fake OpenGL.
//
// Source of truth: cube_n::Cube (it changes exactly once when each turn finishes). Undo and redo are resolved when they
// RUN, not when pressed, as in the 3x3: they can be pressed repeatedly. Only the 2x2 has a solver (optimal search, see
// solver_2x2.h): for the 4x4 and 5x5 the mode is manual only (scramble, manual turns, undo, notation and stopwatch).
#include <algorithm>
#include <deque>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>
#include "cube_n.h"
#include "light.h"
#include "rubik.h"
#include "rubik_n.h"
#include "solver_2x2.h"

class ControllerN {
public:
    using Report = std::function<void(const std::string&)>;
    static constexpr std::size_t MAX_PENDING = 50;      // manual turns waiting
    static constexpr float LOGIC_STEP = 1.0f / 60.0f;   // duration of one logic step
    static constexpr int SCRAMBLE_STEPS = 3;   // scrambles are fast: 60 turns of a 5x5 at 15 steps would take 15 s

    ControllerN(int n, GLuint program, unsigned int texture, Report report = nullptr,
                int stepsPerTurn = Rubik::STEPS_PER_TURN);
    ControllerN(const ControllerN&) = delete;
    ControllerN& operator=(const ControllerN&) = delete;
    ~ControllerN();

    // ---------------------------------------------------------------- query
    int size() const { return cube_.n(); }
    const RubikN& cube() const { return cube_; }
    const std::vector<cube_n::Turn>& history() const { return history_; }
    std::size_t pending() const { return pending_.size(); }
    std::size_t redoable() const { return redo_.size(); }
    int movesMade() const { return movesMade_; }
    bool stopwatchActive() const { return stopwatchActive_; }
    float timeStopwatch() const { return timeStopwatch_; }
    int speed() const { return stepsPerTurn_; }
    bool hasSolver() const { return cube_.n() == 2; }
    bool solverReady() const { return !hasSolver() || solver2x2::is_ready(); }
    bool solved() const { return cube_.model().solved(); }
    bool idle() const { return !cube_.busy() && pending_.empty(); }
    bool workPending() const { return cube_.busy() || !pending_.empty() || stopwatchActive_; }
    template <class F> void forEachVisible(F&& f) const { f(cube_); }

    // Step-by-step solution: the next turn of the plan (if it is still valid for the current state) and how many remain
    std::optional<cube_n::Turn> hint() const {
        if (!planIsCurrent()) return std::nullopt;
        return plan_[planIdx_];
    }
    std::size_t stepsRemaining() const { return planIsCurrent() ? plan_.size() - planIdx_ : 0; }

    // ---------------------------------------------------------------- commands
    void setSpeed(int steps) { stepsPerTurn_ = std::max(Rubik::MIN_STEPS, std::min(Rubik::MAX_STEPS, steps)); }

    // Solved cube of another size (or the same). Discards queue, history, plan and counters. May throw (no changes if
    // it does).
    void reset(int n);

    // Queues a manual turn (the history records it when it actually runs)
    void manualTurn(const cube_n::Turn& g);

    // "R U R' U2", "2R" (2nd layer from R)... All or nothing.
    bool runNotation(const std::string& text);

    void undo() { enqueueHistory(Origin::Undo); }
    void redo() { enqueueHistory(Origin::Redo); }

    // Queues a scramble (only when the cube is idle); the stopwatch starts with the player's first turn
    bool scramble(const std::vector<cube_n::Turn>& moves);
    bool scrambleRandom();

    // Solves all at once (2x2 only)
    void solve();

    // Key S: the first press computes the plan WITHOUT running it; each press runs one turn. If the cube changes some
    // other way, the plan is discarded and recomputed.
    void nextStep();
    void discardPlan() {
        plan_.clear();
        planIdx_ = 0;
    }

    // One logic step (60 per second): advances the turn in progress and starts the next one in the queue
    void advance();

    // Real time the logic could not simulate (slow frames, pauses): the stopwatch measures wall-clock time, not
    // simulated steps
    void addLostTime(float seconds) {
        if (stopwatchActive_ && seconds > 0.0f) timeStopwatch_ += seconds;
    }

private:
    // Step: a turn of the guided solution (S). It is recorded in the history (so undo stays coherent) but does NOT
    // count as a player move or start the stopwatch; Solution: full solve, does not touch the history.
    enum class Origin { Manual, Scramble, Undo, Redo, Solution, Step };
    struct Pending {
        cube_n::Turn turn;
        Origin origin;
    };

    // Queues a whole sequence or none of its turns (undoes what was queued if an insertion fails)
    void enqueueAll(const std::vector<cube_n::Turn>& moves, Origin o);

    bool planIsCurrent() const { return planIdx_ < plan_.size() && planState_ == cube_.model(); }

    void enqueueHistory(Origin o);
    void run(const Pending& p);
    void onTurnFinished();
    std::optional<std::vector<cube_n::Turn>> computeSolution();
    void warm();
    void collectWarmup();

    RubikN cube_;
    Report report_;
    std::deque<Pending> pending_;
    std::vector<cube_n::Turn> history_, redo_;
    std::vector<cube_n::Turn> plan_;
    std::size_t planIdx_ = 0;
    cube_n::Cube planState_{2};
    int stepsPerTurn_ = Rubik::STEPS_PER_TURN;
    int movesMade_ = 0;
    bool stopwatchActive_ = false, waitStopwatch_ = false;
    float timeStopwatch_ = 0.0f;
    std::future<void> warmup_;
};

// What the Renderer needs to draw NxN mode: the lighting (which lives in the 3x3 controller) and the visible cube
struct SceneN {
    const Lighting& il;
    const RubikN& cube;
    const Lighting& lighting() const { return il; }
    template <class F> void forEachVisible(F&& f) const { f(cube); }
};
