#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "move.h"

// Explicit result of solving a cube: the caller always knows why there are no moves.
enum class SolutionStatus {
    Solved,         // the cube was already solved: nothing to move
    Success,        // there is a solution in 'moves'
    InvalidCube,    // the configuration does not correspond to a legal cube (user error)
    TimedOut,       // no solution was found within the deadline
    DepthLimit,     // no solution exists within the maximum allowed depth (the deadline did not run out)
    Cancelled,      // cancellation was requested (neither a failure nor an expired deadline)
    InternalError   // internal failure (memory, solver tables unavailable...). Does NOT imply an invalid cube
};

// Cooperative cancellation request (C++17, no std::stop_token). It is shared by pointer: whoever creates it must
// keep it alive while there are threads that query it. cancel() is safe from any thread and is irreversible.
class CancelRequest {
public:
    CancelRequest() = default;
    CancelRequest(const CancelRequest&) = delete;
    CancelRequest& operator=(const CancelRequest&) = delete;
    void cancel() noexcept { flag_.store(1); }
    bool cancelled() const noexcept { return flag_.load() != 0; }
    const std::atomic<int>* flag() const noexcept { return &flag_; }

private:
    std::atomic<int> flag_{0};
};

struct SolveResult {
    SolutionStatus status = SolutionStatus::InvalidCube;
    std::vector<std::string> moves;   // text notation ("R", "R'", "R2"): kept for compatibility
    // The same moves, already typed. solve_cube() fills them in, validating them with the strict parser at the solver
    // boundary (if the solver returned invalid text the status would be InternalError, never a partial solution).
    // Whoever builds a result by hand (e.g. a solver injected in tests) may leave it empty and fill only
    // 'moves': the consumer uses 'typed_moves' if it is not empty and otherwise parses 'moves'.
    std::vector<cube::Move> typed_moves;
};

// ---------------------------------------------------------------------------------------------
// Concurrency policy (a readers/writer lock protects the solver tables)
//
//  * The tables are the only mutable global state. They are loaded/reloaded under the EXCLUSIVE lock.
//  * solve_cube() holds the SHARED lock during the whole search, not only at the start.
//  * Therefore: several searches run in parallel when the tables are already loaded, and a load
//    or reload waits for the active searches to finish and blocks new ones until it is done. A table
//    is never written while another thread reads it.
//  * This only holds for the functions of this file. Those of search.h/coordcube.h (solution_ex,
//    initPruning...) do NOT take the lock: using them directly requires that nobody loads the tables.
// ---------------------------------------------------------------------------------------------

// Directory of the table cache (OPTIONAL data: if it cannot be read or written, the tables are computed in memory).
// It is set explicitly: the solver does not depend on the process's current directory. By default "cache" relative to
// the current directory (meant only for simple use); the application passes an absolute path next to the executable.
// Takes the exclusive lock: the change applies to the next load/reload. Returns false (no change) if the path
// is empty. The path is UTF-8 (on Windows it is converted to UTF-16, so any Unicode folder name works).
bool set_cache_directory(const std::string& path);

// Loads (or computes) the tables if needed. Safe from any thread. Returns false if it fails
// (for example a memory allocation): the tables remain unloaded and it can be retried.
// 'cancellation' (optional) is queried between tables and in long computations: if cancelled it returns false and
// the tables remain unloaded (no incomplete table is written).
bool warm_up_solver(const CancelRequest* cancellation = nullptr);

// Discards the tables and loads them again from the cache (meant for tests). Waits for the
// active searches to finish. Returns false if the reload fails.
bool reload_solver_tables();

// Solves the cube described by 54 characters (order U R F D L B). Thread-safe according to the policy
// above. The time limit is checked inside the search (it is not an exact hard limit: the clock
// is queried once every 1024 iterations) and does not include loading the tables or waiting for another
// load/reload. It throws no exceptions: any internal failure is returned as InternalError.
// Deadline (timeoutSeconds): covers ONLY the search, checked once every 1024 iterations; it does not include loading
// the tables or waiting for another thread that loads or reloads them, and therefore it is not an exact hard limit.
// 'cancellation' (optional): queried in both search phases and during table preparation; the result
// is SolutionStatus::Cancelled (distinct from TimedOut).
SolveResult solve_cube(const std::string& cube, long timeoutSeconds = 5, const CancelRequest* cancellation = nullptr);

// Simple version: list of moves (empty if already solved or if it fails; use solve_cube to tell them apart).
std::string solver(const std::string& cube);
std::vector<std::string> get_solution(const std::string& Cube);

#ifdef CUBECORE_TESTING
// ---------------------------------------------------------------------------------------------
// Instrumentation ONLY in the test variant (cubecore_testing). It is not part of the production API.
// ---------------------------------------------------------------------------------------------
struct SolverStats {
    int active_searches = 0;                // right now
    int max_simultaneous_searches = 0;      // maximum observed since the last reset
    int reloads_with_active_searches = 0;   // times a reload found an active search (must be 0)
    int initializations = 0;                // times the table load was executed (cumulative; not reset)
};
SolverStats solver_stats();
void reset_solver_stats();

// Function run INSIDE the shared lock, right before each search. It must be set when there are no
// searches in progress. Empty = no effect.
void solver_set_test_hook(std::function<void()> hook);
#endif
