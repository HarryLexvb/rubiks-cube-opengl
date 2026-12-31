// NxN mode controller: see controller_n.h for the contract.
#include "controller_n.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <random>
#include "reserve.h"

ControllerN::ControllerN(int n, GLuint program, unsigned int texture, Report report, int stepsPerTurn)
    : cube_(n, program, texture),
      report_(report ? std::move(report) : Report([](const std::string& m) { std::cout << m << std::endl; })) {
    setSpeed(stepsPerTurn);
    warm();
}

ControllerN::~ControllerN() {
    if (warmup_.valid()) warmup_.wait();
}

// ---------------------------------------------------------------- commands
void ControllerN::reset(int n) {
    cube_.rebuild(n);
    pending_.clear();
    history_.clear();
    redo_.clear();
    discardPlan();
    movesMade_ = 0;
    timeStopwatch_ = 0.0f;
    stopwatchActive_ = false;
    waitStopwatch_ = false;
    warm();
}

void ControllerN::manualTurn(const cube_n::Turn& g) {
    if (!cube_.model().valid(g)) return;
    if (pending_.size() >= MAX_PENDING) {
        report_("Turn queue full (50): wait for the animation to catch up");
        return;
    }
    pending_.push_back({g, Origin::Manual});
}

bool ControllerN::runNotation(const std::string& text) {
    const std::optional<std::vector<cube_n::Turn>> moves = cube_n::parse_notation(cube_.n(), text);
    if (!moves) {
        report_("Invalid notation: use U R F D L B with ' or 2 and, if needed, the layer number in front (2R, 3U')");
        return false;
    }
    if (pending_.size() + moves->size() > MAX_PENDING) {
        report_("The sequence does not fit in the turn queue (50)");
        return false;
    }
    enqueueAll(*moves, Origin::Manual);   // all or nothing, also on out-of-memory
    return true;
}

bool ControllerN::scramble(const std::vector<cube_n::Turn>& moves) {
    if (!idle()) return false;
    for (const cube_n::Turn& g : moves)
        if (!cube_.model().valid(g)) return false;
    enqueueAll(moves, Origin::Scramble);   // what can fail goes first; if it fails nothing changes
    history_.clear();
    redo_.clear();
    discardPlan();
    movesMade_ = 0;
    timeStopwatch_ = 0.0f;
    stopwatchActive_ = false;
    waitStopwatch_ = true;
    return true;
}

bool ControllerN::scrambleRandom() {
    std::random_device rd;
    std::mt19937 gen(rd());
    return scramble(cube_n::random_scramble(cube_.n(), cube_n::scramble_turns(cube_.n()), gen));
}

void ControllerN::solve() {
    if (!idle()) return;
    const std::optional<std::vector<cube_n::Turn>> sol = computeSolution();
    if (!sol) return;
    if (sol->empty()) {
        report_("The cube is already solved");
        return;
    }
    enqueueAll(*sol, Origin::Solution);   // what can fail goes first
    report_("Solution of " + std::to_string(sol->size()) + (sol->size() == 1 ? " move" : " moves"));
    discardPlan();
    history_.clear();
    redo_.clear();
    stopwatchActive_ = false;   // assisted solving is not scored
    waitStopwatch_ = false;
}

void ControllerN::nextStep() {
    if (!idle()) return;
    if (planIsCurrent()) {
        const cube_n::Turn g = plan_[planIdx_];
        pending_.push_back({g, Origin::Step});   // may throw: the plan has not advanced yet
        planState_.turn(g);
        ++planIdx_;
        stopwatchActive_ = false;
        waitStopwatch_ = false;
        const std::string done = cube_n::to_notation(cube_.n(), g);
        if (planIdx_ >= plan_.size()) {
            discardPlan();
            report_("Last step: " + done);
        } else
            report_("Step " + done + " (next: " + cube_n::to_notation(cube_.n(), plan_[planIdx_]) +
                    ", remaining: " + std::to_string(plan_.size() - planIdx_) + ")");
        return;
    }
    discardPlan();
    const std::optional<std::vector<cube_n::Turn>> sol = computeSolution();
    if (!sol) return;
    if (sol->empty()) {
        report_("The cube is already solved");
        return;
    }
    plan_ = *sol;
    planIdx_ = 0;
    planState_ = cube_.model();
    report_("Solution of " + std::to_string(plan_.size()) +
            " steps. Press S for each step (next: " + cube_n::to_notation(cube_.n(), plan_[0]) + ")");
}

void ControllerN::advance() {
    collectWarmup();
    if (cube_.busy() && cube_.advance()) onTurnFinished();
    if (!cube_.busy() && !pending_.empty()) {
        // Transactional: what can throw (reserves, starting the turn) goes BEFORE removing the turn from the queue;
        // afterwards only non-throwing operations remain (push_back with reserved capacity, pop_front). If anything
        // fails, the turn stays in the queue.
        try {
            reserveOneMore(history_);
            reserveOneMore(redo_);
            const Pending p = pending_.front();
            run(p);
            pending_.pop_front();
        } catch (const std::exception& e) {
            report_(std::string("Out of memory while running the turn (") + e.what() + "); will retry");
        }
    }
    if (stopwatchActive_) timeStopwatch_ += LOGIC_STEP;
}

// ---------------------------------------------------------------- private
// Queues a whole sequence or none of its turns (undoes what was queued if an insertion fails)
void ControllerN::enqueueAll(const std::vector<cube_n::Turn>& moves, Origin o) {
    const std::size_t before = pending_.size();
    try {
        for (const cube_n::Turn& g : moves) pending_.push_back({g, o});
    } catch (...) {
        while (pending_.size() > before) pending_.pop_back();
        throw;
    }
}

void ControllerN::enqueueHistory(Origin o) {
    if (pending_.size() >= MAX_PENDING) {
        report_("Turn queue full (50): wait for the animation to catch up");
        return;
    }
    pending_.push_back({cube_n::Turn(), o});
}

void ControllerN::run(const Pending& p) {
    switch (p.origin) {
    case Origin::Manual:
        if (cube_.startTurn(p.turn, stepsPerTurn_)) {
            history_.push_back(p.turn);
            redo_.clear();
            ++movesMade_;
            if (waitStopwatch_) {
                stopwatchActive_ = true;
                waitStopwatch_ = false;
            }
        }
        break;
    case Origin::Step:
        if (cube_.startTurn(p.turn, stepsPerTurn_)) {
            history_.push_back(p.turn);
            redo_.clear();
        }
        break;
    case Origin::Scramble:
    case Origin::Solution:
        cube_.startTurn(p.turn, p.origin == Origin::Scramble ? std::min(stepsPerTurn_, SCRAMBLE_STEPS) : stepsPerTurn_);
        break;
    case Origin::Undo: {
        if (history_.empty()) {
            report_("Nothing to undo");
            break;
        }
        const cube_n::Turn last = history_.back();
        if (cube_.startTurn(last.inverse(), stepsPerTurn_)) {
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
        const cube_n::Turn next = redo_.back();
        if (cube_.startTurn(next, stepsPerTurn_)) {
            redo_.pop_back();
            history_.push_back(next);
        }
        break;
    }
    }
}

void ControllerN::onTurnFinished() {
    if (stopwatchActive_ && cube_.model().solved()) {
        stopwatchActive_ = false;
        char t[32];
        std::snprintf(t, sizeof(t), "%.1f", static_cast<double>(timeStopwatch_));
        report_("Solved in " + std::to_string(movesMade_) + (movesMade_ == 1 ? " move and " : " moves and ") + t +
                " s");
    }
}

// Optimal 2x2 solution (using the physical faces). nullopt (and a message) if it cannot be done.
std::optional<std::vector<cube_n::Turn>> ControllerN::computeSolution() {
    if (!hasSolver()) {
        report_("This size has no solver: play by hand (the 2x2 and 3x3 can be solved)");
        return std::nullopt;
    }
    if (!solver2x2::is_ready()) {
        warm();   // collects a previous failure and retries
        report_("The 2x2 solver is getting ready; try again in a few seconds");
        return std::nullopt;
    }
    std::optional<std::vector<cube_n::Turn>> sol = solver2x2::solve(cube_.model());
    if (!sol) {
        report_("Could not compute the solution for this 2x2");
        return std::nullopt;
    }
    // It is checked on a copy before being accepted
    cube_n::Cube copy = cube_.model();
    for (const cube_n::Turn& g : *sol) copy.turn(g);
    if (!copy.solved()) {
        report_("The computed solution does not solve the cube; it is discarded");
        return std::nullopt;
    }
    return sol;
}

// Builds the 2x2 solver table in the background (a few hundred ms) so the first solution is not noticeable
void ControllerN::warm() {
    collectWarmup();
    if (cube_.n() != 2 || solver2x2::is_ready() || warmup_.valid()) return;
    try {
        warmup_ = std::async(std::launch::async, [] { solver2x2::table(); });
    } catch (const std::exception& e) {
        report_(std::string("Warning: could not start the 2x2 solver warm-up (") + e.what() + ")");
    }
}

// If the warm-up has finished (successfully or with an error) it is collected: get() rethrows its exception and leaves
// the future invalid, so a failure does not leave the solver "getting ready" forever and warm() can retry.
void ControllerN::collectWarmup() {
    if (!warmup_.valid() || warmup_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    try {
        warmup_.get();
    } catch (const std::exception& e) {
        report_(std::string("Warning: failed to prepare the 2x2 solver (") + e.what() + "); will retry");
    } catch (...) { report_("Warning: unknown failure while preparing the 2x2 solver; will retry"); }
}
