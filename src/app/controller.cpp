// Cube controller (3x3 and the animation copies): see controller.h for the contract.
#include "controller.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>
#include "reserve.h"

CubeController::CubeController(std::vector<std::unique_ptr<Rubik>> cubes, Report report, Solve solve)
    : cubes_(std::move(cubes)),
      report_(report ? std::move(report) : Report([](const std::string& m) { std::cout << m << std::endl; })),
      solve_(solve ? std::move(solve)
                   : Solve([](const std::string& f, const CancelRequest& c) { return solve_cube(f, 5, &c); })) {
    if (cubes_.empty()) throw std::invalid_argument("CubeController: at least one cube is required");
    for (auto& c : cubes_) view_.push_back(c.get());
    offset_ = cubes_[0]->separation();
}

CubeController::~CubeController() { close(); }

bool CubeController::workPending() const {
    return choreo_.anyActive() || solverActive_ || stopwatchActive_ || primary().busy() || !pending_.empty() ||
           lighting_.animated();
}

// ---------------------------------------------------------------- commands
void CubeController::manualTurn(cube::Move m) {
    if (solverActive_) return;   // the cube must not change while the solution is being computed
    if (pending_.size() >= MAX_PENDING) {
        report_("Turn queue full (50): wait for the animation to catch up");
        return;
    }
    pending_.push_back({m, Origin::Manual});
}

bool CubeController::runNotation(const std::string& text) {
    if (solverActive_) {
        report_("Wait for the solution computation to finish");
        return false;
    }
    std::vector<std::string> chunks;
    std::istringstream in(text);
    for (std::string t; in >> t;) chunks.push_back(t);
    if (chunks.empty()) return false;
    auto moves = cube::parse_sequence(chunks);
    if (!moves) {
        report_("Invalid notation: use U R F D L B with ' or 2 (for example: R U R' U2)");
        return false;
    }
    if (pending_.size() + moves->size() > MAX_PENDING) {
        report_("The sequence does not fit in the turn queue (50)");
        return false;
    }
    const std::size_t before = pending_.size();   // all or nothing, also on out-of-memory
    try {
        for (const cube::Move& m : *moves) pending_.push_back({m, Origin::Manual});
    } catch (...) {
        while (pending_.size() > before) pending_.pop_back();
        throw;
    }
    return true;
}

void CubeController::nextStep() {
    if (solverActive_ || !pending_.empty() || primary().busy())
        return;   // one step at a time: wait for the turn in progress
    if (planIsCurrent()) {
        const cube::Move m = plan_[planIdx_];
        pending_.push_back({m, Origin::Step});   // may throw: the plan has not advanced yet
        planState_.apply(m);
        ++planIdx_;
        stopwatchActive_ = false;   // assisted solving is not scored (same as in NxN)
        waitStopwatch_ = false;
        if (planIdx_ >= plan_.size()) {
            plan_.clear();
            planIdx_ = 0;
            report_("Last step: " + m.notation());
        } else
            report_("Step " + m.notation() + " (next: " + plan_[planIdx_].notation() +
                    ", remaining: " + std::to_string(plan_.size() - planIdx_) + ")");
        return;
    }
    plan_.clear();
    planIdx_ = 0;
    if (primary().state().solved()) {
        report_("The cube is already solved");
        return;
    }
    stepMode_ = true;
    solve();
    if (!solverActive_) stepMode_ = false;
}

bool CubeController::scramble(const std::vector<cube::Move>& moves) {
    if (!idle()) return false;
    history_.reserve(history_.size() + moves.size());   // what can fail goes first
    if (!primary().enqueueScramble(moves)) return false;
    history_.insert(history_.end(), moves.begin(), moves.end());
    redo_.clear();
    discardPlan();
    movesMade_ = 0;
    timeStopwatch_ = 0.0f;
    stopwatchActive_ = false;
    waitStopwatch_ = true;   // the stopwatch starts with the player's first turn
    return true;
}

void CubeController::expand() {
    if (level_ < 13 && !primary().turning()) {
        expandAll(0.1f);
        ++level_;
    }
}
void CubeController::collapse() {
    if (level_ > 1 && !primary().turning()) {
        expandAll(-0.1f);
        --level_;
    }
}

// What can fail goes first (resetCopies); the flags change only on success.
void CubeController::toggleSnake() {
    if (choreo_.snake()) {
        choreo_.setSnake(false);
        primary().restoreOffset();
    } else {
        resetCopies();
        choreo_.setExpansion(false);
        choreo_.setSnake(true);
    }
}

void CubeController::toggleExpansion() {
    if (choreo_.expansion()) {
        choreo_.setExpansion(false);
        primary().restoreOffset();
    } else {
        resetCopies();
        choreo_.setSnake(false);
        choreo_.setExpansion(true);
    }
}

void CubeController::moveLight(const glm::vec3& direction, float dt, const glm::vec3& camera) {
    if (direction == glm::vec3(0.0f)) return;
    lighting_.selected().move(direction * (Light::MANUAL_SPEED * dt), glm::vec3(0.0f), camera);
}

bool CubeController::toggleSeparation() {
    if (!idle()) return false;
    resetAll((offset_ < 0.1f) ? 0.2f : 0.05f);
    return true;
}

void CubeController::resetAll(float newOffset) {
    Rubik::resetAll(view_, 0, &newOffset);   // may throw; no effects if it does
    offset_ = newOffset;
    history_.clear();
    redo_.clear();
    discardPlan();
    movesMade_ = 0;
    timeStopwatch_ = 0.0f;
    stopwatchActive_ = false;
    waitStopwatch_ = false;
    pending_.clear();
    expNet_ = 0.0f;
    level_ = INITIAL_LEVEL;
    choreo_.resetAll();
}

// ---------------------------------------------------------------- solver
void CubeController::trace(const char* line) const {
    if (!traceWork_) return;
    std::printf("WORK %s\n", line);
    std::fflush(stdout);
}

void CubeController::warmUpSolver() {
    try {
        solverWarmup_ = std::async(std::launch::async, [this] {
            trace("warmup-begin");
            try {
                if (!warm_up_solver(&cancellation_) && !cancellation_.cancelled())
                    report_("Warning: could not load the solver tables (will retry when solving)");
            } catch (const std::exception& e) {
                report_(std::string("Warning: failed to warm up the solver: ") + e.what());
            } catch (...) { report_("Warning: unknown failure while warming up the solver"); }
            trace(cancellation_.cancelled() ? "warmup-end cancelled" : "warmup-end completed");
        });
    } catch (const std::exception& e) {
        report_(std::string("Warning: could not create the warm-up thread (") + e.what() + ")");
    }
}

void CubeController::solve() {
    if (solverActive_) {
        report_("A solution is already being computed...");
        return;
    }
    if (primary().busy() || !pending_.empty()) {   // wait for the current turn/queue to finish
        report_("Wait for the turns in progress to finish before solving");
        return;
    }
    if (primary().state().solved()) {
        report_("The cube is already solved");
        return;
    }
    // Consistent snapshot: the logical state (not a reconstruction from the history)
    const cube::CubeState snapshot = primary().state();
    const std::string facelets = snapshot.facelets();
    try {
        solverTask_ = std::async(std::launch::async, [this, facelets]() {
            trace("solve-begin");
            // Test hook: hold the worker (cancellably) so that the task is provably running when the window is closed
            for (int waited = 0; waited < solveHoldMs_ && !cancellation_.cancelled(); waited += 5)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            SolveResult result = solve_(facelets, cancellation_);
            trace(cancellation_.cancelled() ? "solve-end cancelled" : "solve-end completed");
            return result;
        });
    } catch (const std::exception& e) {
        report_(std::string("Could not start the solution computation (") + e.what() + "); the state is kept");
        return;
    }
    solverSnapshot_ = snapshot;
    solverVersion_ = primary().version();
    solverActive_ = true;
    report_("Computing solution...");
}

void CubeController::probe() {
    if (solverActive_ && solverTask_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) handleResult();
}

// ---------------------------------------------------------------- time
void CubeController::advanceCopies() {
    if (!choreo_.usesCopies()) return;
    const std::size_t n = choreo_.visibleCubes(cubes_.size());
    for (std::size_t i = 1; i < n; ++i) cubes_[i]->Moves();
}

std::vector<framing::Sphere> CubeController::sceneSpheres() const {
    std::vector<framing::Sphere> spheres;
    forEachVisible([&spheres](const Rubik& c) { spheres.push_back({c.centerCurrent(), c.radiusCurrent()}); });
    return spheres;
}

std::vector<framing::Sphere> CubeController::animationSpheres() const {
    if (!choreo_.anyActive()) return sceneSpheres();
    const std::size_t n = choreo_.visibleCubes(cubes_.size());
    const std::vector<Choreographies::SweptBox> boxes =
        Choreographies::sweptBoxes(choreo_.snake(), choreo_.expansion(), cubes_.size());
    // Breathing moves every piece away from its center by up to BREATHING_STEPS * STEP on each axis (diagonal for
    // corners)
    const float breathing =
        choreo_.breathing() ? Choreographies::BREATHING_STEPS * Choreographies::STEP * 1.7320508f : 0.0f;
    std::vector<framing::Sphere> spheres;
    for (std::size_t i = 0; i < n; ++i) {
        const Rubik& c = *cubes_[i];
        const glm::vec3 home = c.centerCurrent() - c.displacement;   // where the cube is when the animation starts
        const float radius = c.radiusCurrent() + breathing;
        const glm::vec3 lo = home + boxes[i].low, hi = home + boxes[i].high;
        // The convex hull of the 8 corner spheres is the whole swept volume; flat boxes repeat corners: skip those
        for (int k = 0; k < 8; ++k) {
            if (((k & 1) && lo.x == hi.x) || ((k & 2) && lo.y == hi.y) || ((k & 4) && lo.z == hi.z)) continue;
            spheres.push_back({glm::vec3((k & 1) ? hi.x : lo.x, (k & 2) ? hi.y : lo.y, (k & 4) ? hi.z : lo.z), radius});
        }
    }
    return spheres;
}

void CubeController::advance() {
    lighting_.advance(LOGIC_STEP);
    if (stopwatchActive_) {
        timeStopwatch_ += LOGIC_STEP;
        if (!primary().busy() && pending_.empty() && primary().state().solved()) {
            stopwatchActive_ = false;
            report_("Solved in " + std::to_string(movesMade_) + (movesMade_ == 1 ? " move and " : " moves and ") +
                    std::to_string(timeStopwatch_) + " s");
        }
    }
    Rubik& p = primary();
    // Waiting manual turns: they run one by one when the cube is idle
    if (!p.busy() && !pending_.empty()) {
        // Room in the history is reserved BEFORE taking the turn off the queue: if it fails, nothing has been touched
        try {
            reserveOneMore(history_);   // geometric growth: reserve(size()+1) would reallocate on every turn
            reserveOneMore(redo_);
            const Pending pending = pending_.front();
            pending_.pop_front();
            runPending(p, pending);   // no new reserves: does not throw
        } catch (const std::exception& e) {
            report_(std::string("Out of memory while recording the turn (") + e.what() + "); will retry");
        }
    }
    p.Moves();
    advanceCopies();
    if (cubes_.size() >= 20)   // the choreographies are written for the scene's 20 cubes
        choreo_.advance(cubes_, p.turning(), [this](float d) { expandAll(d); });
}

void CubeController::close() {
    if (traceWork_) {   // what is really still running at this moment (observed, not assumed)
        const bool warmup =
            solverWarmup_.valid() && solverWarmup_.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
        const bool solve = solverActive_ && solverTask_.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
        std::printf("WORK close warmup-active=%d solve-active=%d\n", warmup ? 1 : 0, solve ? 1 : 0);
        std::fflush(stdout);
    }
    cancellation_.cancel();
    if (solverActive_) {
        solverTask_.wait();
        solverActive_ = false;
    }
    if (solverWarmup_.valid()) solverWarmup_.wait();
    trace("close-complete");
}

// ---------------------------------------------------------------- private
void CubeController::enqueueHistory(Origin o) {
    if (solverActive_) return;
    if (pending_.size() >= MAX_PENDING) {
        report_("Turn queue full (50): wait for the animation to catch up");
        return;
    }
    pending_.push_back({cube::Move(), o});
}

void CubeController::runPending(Rubik& p, const Pending& pending) {
    switch (pending.origin) {
    case Origin::Manual:
        if (p.setAnimation(pending.move)) {
            history_.push_back(pending.move);
            redo_.clear();
            ++movesMade_;
            if (waitStopwatch_) {
                stopwatchActive_ = true;
                waitStopwatch_ = false;
            }
        }
        break;
    case Origin::Step:
        if (p.setAnimation(pending.move)) {
            history_.push_back(pending.move);
            redo_.clear();
        }
        break;
    case Origin::Undo: {
        if (history_.empty()) {
            report_("Nothing to undo");
            break;
        }
        const cube::Move last = history_.back();
        if (p.setAnimation(last.inverse())) {
            history_.pop_back();
            redo_.push_back(last);
        }
        break;
    }
    case Origin::Redo: {
        if (redo_.empty()) {
            report_("Nothing to redo");
            break;
        }
        const cube::Move next = redo_.back();
        if (p.setAnimation(next)) {
            redo_.pop_back();
            history_.push_back(next);
        }
        break;
    }
    }
}

void CubeController::expandAll(float d) {
    for (auto& c : cubes_) c->Expand(d);
    expNet_ += d;
}

// Returns the animation cubes (1..19) to their initial position, keeping the current expansion.
// Atomic: if the copies cannot be prepared, none changes (may throw before modifying anything).
void CubeController::resetCopies() {
    Rubik::resetAll(view_, 1, nullptr);
    primary().restoreOffset();   // animation 3 also moves the primary cube
    if (expNet_ != 0.0f)
        for (std::size_t i = 1; i < cubes_.size(); ++i) cubes_[i]->Expand(expNet_);
    choreo_.resetCounters();
}

// The solution is validated COMPLETELY before being adopted: it is parsed, checked to match the current state, and
// checked to solve the cube when applied to the snapshot that was sent. If anything fails, nothing is touched.
void CubeController::adoptSolution(const SolveResult& r) {
    // 'typed_moves' arrives already validated by the solver; a result built with text only is parsed here
    std::optional<std::vector<cube::Move>> moves =
        !r.typed_moves.empty() ? std::optional<std::vector<cube::Move>>(r.typed_moves) : cube::parse_sequence(r.moves);
    if (!moves) {
        report_("The solution contains invalid moves; it is discarded and the state is kept");
        return;
    }
    if (primary().version() != solverVersion_) {
        report_("The cube changed during the computation; the solution is stale and is discarded");
        return;
    }
    cube::CubeState check = solverSnapshot_;
    check.apply(*moves);
    if (!check.solved()) {
        report_("The solution does not solve the state that was sent; it is discarded");
        return;
    }
    if (stepMode_) {
        stepMode_ = false;
        plan_ = *moves;
        planIdx_ = 0;
        planState_ = solverSnapshot_;
        report_("Solution of " + std::to_string(moves->size()) +
                " steps. Press S for each step (next: " + plan_[0].notation() + ")");
        return;
    }
    report_("Solution of " + std::to_string(moves->size()) + (moves->size() == 1 ? " move" : " moves"));
    if (primary().Solve(*moves)) {   // strong guarantee: queued whole or not at all
        history_.clear();
        redo_.clear();
        stopwatchActive_ = false;   // assisted solving is not scored
        waitStopwatch_ = false;
    }
}

void CubeController::handleResult() {
    SolveResult r;
    solverActive_ = false;
    try {
        r = solverTask_.get();   // get() rethrows any exception raised in the thread
    } catch (const std::exception& e) {
        stepMode_ = false;
        report_(std::string("Error computing the solution (") + e.what() + "); the cube state is kept");
        return;
    } catch (...) {
        stepMode_ = false;
        report_("Unknown error computing the solution; the cube state is kept");
        return;
    }
    switch (r.status) {
    case SolutionStatus::Success:
        adoptSolution(r);
        break;
    case SolutionStatus::Solved:
        report_("The cube is already solved");
        history_.clear();
        break;
    case SolutionStatus::TimedOut:
        report_("The solver found no solution in time; the cube state is kept, try again");
        break;
    case SolutionStatus::DepthLimit:
        report_("No solution within the maximum depth; the cube state is kept");
        break;
    case SolutionStatus::Cancelled:
        report_("Computation cancelled; the cube state is kept");
        break;
    case SolutionStatus::InvalidCube:
        report_("The solver rejected the cube configuration; the state is kept");
        break;
    case SolutionStatus::InternalError:
        report_("Internal solver error (memory or tables unavailable); the cube state is kept, try again");
        break;
    }
    stepMode_ = false;   // if a plan could not be stored, do not stay waiting for one
}
