#pragma once
// Cube controller: turn queue, history, expansion, atomic resets, choreographies and the asynchronous solver flow.
// It knows nothing about any window (not even GLFW): it receives commands ("turn", "scramble", "solve", "advance"...)
// and exposes queries. It can be tested without a window using a fake OpenGL, injecting the solver and the message
// channel.
//
// Source of truth: Rubik::state() of each cube (it changes exactly once when a turn finishes). The history is only a
// record. Solver: a SNAPSHOT of the state is sent; the result is accepted only if the cube has not changed (version)
// and, applied to that snapshot, it solves it.
#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "choreographies.h"
#include "cubestate.h"
#include "framing.h"
#include "light.h"
#include "move.h"
#include "rubik.h"
#include "solve.h"

class CubeController {
public:
    using Report = std::function<void(const std::string&)>;
    using Solve = std::function<SolveResult(const std::string& facelets, const CancelRequest&)>;

    static constexpr std::size_t MAX_PENDING = 50;      // manual turns waiting
    static constexpr float LOGIC_STEP = 1.0f / 60.0f;   // duration of one logic step (60 per second)
    static constexpr int INITIAL_LEVEL = 7;             // expansion level (keys M / N)

    // 'cubes[0]' is the primary cube; the rest are the choreography copies. Default 'solve': solve_cube (5 s).
    explicit CubeController(std::vector<std::unique_ptr<Rubik>> cubes, Report report = nullptr, Solve solve = nullptr);
    CubeController(const CubeController&) = delete;
    CubeController& operator=(const CubeController&) = delete;
    ~CubeController();

    // ---------------------------------------------------------------- query
    Rubik& primary() { return *cubes_[0]; }
    const Rubik& primary() const { return *cubes_[0]; }
    std::size_t cubeCount() const { return cubes_.size(); }
    const Rubik& cube(std::size_t i) const { return *cubes_.at(i); }
    const std::vector<cube::Move>& history() const { return history_; }
    std::size_t pending() const { return pending_.size(); }
    bool solverActive() const { return solverActive_; }
    const Choreographies& choreographies() const { return choreo_; }
    const Light& light() const { return lighting_.selected(); }   // the light controlled by K, L, V and manual movement
    const Lighting& lighting() const { return lighting_; }
    float separation() const { return offset_; }
    int expansionLevel() const { return level_; }
    float netExpansion() const { return expNet_; }
    int movesMade() const { return movesMade_; }   // player turns since the last scramble or reset
    bool stopwatchActive() const { return stopwatchActive_; }
    float timeStopwatch() const { return timeStopwatch_; }   // seconds
    // Step-by-step solution: the next move to make (if there is a plan valid for the current state) and how many remain
    std::optional<cube::Move> hint() const {
        if (!planIsCurrent()) return std::nullopt;
        return plan_[planIdx_];
    }
    std::size_t stepsRemaining() const { return planIsCurrent() ? plan_.size() - planIdx_ : 0; }
    int speed() const { return primary().stepsPerTurn(); }   // logic steps per quarter turn

    // The cube is at rest: no turn in progress, empty queue and no solver computation
    bool idle() const { return !primary().busy() && pending_.empty() && !solverActive_; }

    // true if anything requires the logic to keep advancing at a constant rate (conservative: when in doubt, true)
    bool workPending() const;

    // Cubes that are drawn: the primary and, with snake or expansion, the copies (with expansion, without the last 3)
    template <class F> void forEachVisible(F&& f) const {
        const std::size_t n = choreo_.visibleCubes(cubes_.size());
        for (std::size_t i = 0; i < n; ++i) f(*cubes_[i]);
    }

    // Bounding spheres of the cubes that are drawn right now (the primary first)
    std::vector<framing::Sphere> sceneSpheres() const;
    // Bounding spheres that contain EVERYTHING the running animations will draw from their start to their end (the
    // cubes' swept boxes grown by the cubes' radius, plus the breathing amplitude). Stable while the animation runs,
    // so the camera can frame the whole choreography once instead of chasing it.
    std::vector<framing::Sphere> animationSpheres() const;

    // ---------------------------------------------------------------- commands
    // Queues a manual turn; it is recorded in the history only when it actually runs
    void manualTurn(cube::Move m);

    // Ctrl+Z / Ctrl+Y: queued like one more turn and resolved when they run (so they can be pressed repeatedly).
    // There is something to undo only if the history has turns; a fresh manual turn invalidates the redo stack.
    void undo() { enqueueHistory(Origin::Undo); }
    void redo() { enqueueHistory(Origin::Redo); }
    std::size_t redoable() const { return redo_.size(); }

    // Changes the turn speed (logic steps per quarter turn; fewer = faster) on all cubes
    void setSpeed(int steps) {
        for (auto& c : cubes_) c->setStepsPerTurn(steps);
    }

    // Runs a sequence in notation ("R U R' U2"). All or nothing: returns false (and reports it) if any element is
    // invalid or does not fit in the queue.
    bool runNotation(const std::string& text);

    // Step-by-step solution (key S): the first press computes the solution and keeps it as a plan WITHOUT running it;
    // each later press runs the next move. If the cube changes some other way, the plan is discarded and recomputed.
    void nextStep();
    void discardPlan() {
        plan_.clear();
        planIdx_ = 0;
        stepMode_ = false;
    }

    // Queues a complete scramble (only when the cube is idle). Strong guarantee: it either goes in whole or nothing
    // changes.
    bool scramble(const std::vector<cube::Move>& moves);

    void expand();
    void collapse();

    // Key 1: when turned off, the primary returns to its place; when turned on, it turns off 3 and resets the copies.
    // What can fail goes first (resetCopies); the flags change only on success.
    void toggleSnake();
    // Lighting. K, L, V and manual movement apply to the selected light (TAB switches between the two).
    void toggleLight() { lighting_.selected().toggleOn(); }       // K
    void nextModeLight() { lighting_.selected().nextMode(); }     // L
    void nextColorLight() { lighting_.selected().nextColor(); }   // V
    void nextLight() { lighting_.nextSelection(); }               // TAB
    void toggleShadows() { lighting_.toggleShadows(); }           // B
    void toggleBevel() { lighting_.toggleBevel(); }               // H
    void toggleAttenuation() { lighting_.toggleAttenuation(); }   // G
    Lighting& lighting() { return lighting_; }                    // lighting panel and saved settings
    // Manual movement (held keys): 'direction' with components -1/0/1, 'dt' in seconds. 'camera' is the camera position
    // (needed if the light was in flashlight mode: it becomes manual starting from where it is).
    void moveLight(const glm::vec3& direction, float dt, const glm::vec3& camera);

    void toggleBreathing() { choreo_.setBreathing(!choreo_.breathing()); }
    void toggleExpansion();

    // Space: changes the separation between pieces and resets EVERYTHING (only when the cube is idle)
    bool toggleSeparation();

    // Atomic across cubes: all are prepared and only then committed; if preparation fails nothing changes
    // (not the cubes, separation, history or queues). 'newOffset' is adopted only on commit.
    void resetAll(float newOffset);

    // ---------------------------------------------------------------- solver
    // Loads the tables in the background so the first solve is not noticeable (cancelable on close)
    void warmUpSolver();

    // Requests the solution for the current state on a separate thread (the window does not freeze)
    void solve();

    // Collects the solver result if it is ready (call once per frame)
    void probe();

    // ---------------------------------------------------------------- time
    // Real time the logic could not simulate (slow frames, pauses): the stopwatch measures wall-clock time, not
    // simulated steps
    void addLostTime(float seconds) {
        if (stopwatchActive_ && seconds > 0.0f) timeStopwatch_ += seconds;
    }

    // One logic step (1/60 s)
    void advance();

    // Development/test hook (--trace-work): when enabled, "WORK ..." lines are printed when the warm-up or a solve
    // starts and ends and when close() finds background work still running. 'solveHoldMs' makes the solve worker wait
    // that long (cancellably) before searching, so that tests can close the window while a solve is provably active.
    // Set before warmUpSolver()/solve(); has no effect when disabled (the default).
    void setWorkTrace(bool enabled, int solveHoldMs) {
        traceWork_ = enabled;
        solveHoldMs_ = solveHoldMs;
    }

    // Orderly shutdown: cancellation is REQUESTED first and then awaited. Solver threads are never abandoned.
    void close();

private:
    // Step: a turn of the guided solution. It is recorded in the history but does not count as a player move or start
    // the stopwatch.
    enum class Origin { Manual, Undo, Redo, Step };
    struct Pending {
        cube::Move move;
        Origin origin;
    };

    bool planIsCurrent() const { return planIdx_ < plan_.size() && planState_ == primary().state(); }

    void enqueueHistory(Origin o);
    void runPending(Rubik& p, const Pending& pending);
    void expandAll(float d);

    // Returns the animation cubes (1..19) to their initial position, keeping the current expansion.
    // Atomic: if the copies cannot be prepared, none changes (may throw before modifying anything).
    void resetCopies();
    void handleResult();
    void adoptSolution(const SolveResult& r);
    void advanceCopies();

    std::vector<std::unique_ptr<Rubik>> cubes_;
    std::vector<Rubik*> view_;   // non-owning pointers for whole-set operations
    Report report_;
    Solve solve_;
    bool traceWork_ = false;
    int solveHoldMs_ = 0;
    void trace(const char* line) const;
    Choreographies choreo_;
    Lighting lighting_;

    std::vector<cube::Move> history_;   // LOG of the turns started (not the source of truth)
    std::vector<cube::Move> plan_;      // step-by-step solution
    std::size_t planIdx_ = 0;
    cube::CubeState planState_;   // state in which the plan is valid
    bool stepMode_ = false;       // the next solution received is stored as a plan
    int movesMade_ = 0;
    float timeStopwatch_ = 0.0f;
    bool stopwatchActive_ = false, waitStopwatch_ = false;
    std::vector<cube::Move> redo_;   // undone turns that can be redone (the most recently undone at the end)
    std::deque<Pending> pending_;    // manual turns (and undo/redo) waiting their turn
    int level_ = INITIAL_LEVEL;
    float expNet_ = 0.0f;   // accumulated expansion of all cubes
    float offset_ = 0.0f;   // current separation between pieces

    CancelRequest cancellation_;   // triggered on close
    std::future<void> solverWarmup_;
    std::future<SolveResult> solverTask_;
    bool solverActive_ = false;
    cube::CubeState solverSnapshot_;
    std::uint64_t solverVersion_ = 0;
};
