#include <cstdlib>
#include <atomic>
#include <exception>
#include <mutex>
#include <shared_mutex>
#include "core_memory.h"
#include "search.h"
#include "coordcube.h"
#include "solve.h"

static const char* SOLVED_CUBE = "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB";
static std::string cacheDir = "cache";   // read with some lock held and written only with the exclusive one

// Readers/writer lock of the tables (see the policy in solve.h).
//   writer (unique): initPruning() on load and on reload.
//   readers (shared): each search, from start to finish.
// PRUNING_INITED and the tables are only written with the exclusive lock and only read with one of the two,
// so there are no incompatible simultaneous accesses. No path takes the lock twice (there is no
// recursion): solve_cube() releases the shared one before requesting the exclusive one.
static std::shared_mutex tablesMutex;

#ifdef CUBECORE_TESTING
static std::atomic<int> activeSearches(0);
static std::atomic<int> maxSimultaneous(0);
static std::atomic<int> reloadsWithSearches(0);
static std::atomic<int> initializations(0);   // times initPruning() was executed (always with the exclusive lock)
static std::function<void()> testHook;
#define TEST_ONLY(x) x
#else
#define TEST_ONLY(x)
#endif

bool set_cache_directory(const std::string& path) {
    if (path.empty()) return false;
    std::unique_lock<std::shared_mutex> writer(tablesMutex);
    cacheDir = path;
    return true;
}

bool warm_up_solver(const CancelRequest* cancellation) {
    {
        std::shared_lock<std::shared_mutex> reader(tablesMutex);
        if (PRUNING_INITED != 0) return true;   // fast path: already loaded
    }
    std::unique_lock<std::shared_mutex> writer(tablesMutex);
    if (PRUNING_INITED != 0) return true;   // another thread loaded them while we waited
    TEST_ONLY(++initializations;)
    return initPruning(cacheDir.c_str(), cancellation ? cancellation->flag() : nullptr) == 0;
}

bool reload_solver_tables() {
    std::unique_lock<std::shared_mutex> writer(tablesMutex);   // waits for the active searches and blocks new ones
    TEST_ONLY(
        if (activeSearches.load() != 0)++ reloadsWithSearches;)   // invariant: with the exclusive lock it is always 0
    PRUNING_INITED = 0;
    TEST_ONLY(++initializations;)
    return initPruning(cacheDir.c_str()) == 0;
}

#ifdef CUBECORE_TESTING
SolverStats solver_stats() {
    SolverStats e;
    e.active_searches = activeSearches.load();
    e.max_simultaneous_searches = maxSimultaneous.load();
    e.reloads_with_active_searches = reloadsWithSearches.load();
    e.initializations = initializations.load();
    return e;
}

void reset_solver_stats() {
    maxSimultaneous = activeSearches.load();
    reloadsWithSearches = 0;
}

void solver_set_test_hook(std::function<void()> hook) { testHook = std::move(hook); }
#endif

static std::vector<std::string> split_moves(const std::string& text) {
    std::vector<std::string> moves;
    std::string current;
    for (char c : text) {
        if (c == ' ') {
            if (!current.empty()) moves.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) moves.push_back(current);
    return moves;
}

// Search with the tables already loaded. Called with the shared lock held.
static SolveResult search_with_tables(const std::string& cube, long timeoutSeconds, const CancelRequest* cancellation) {
    SolveResult r;
    r.status = SolutionStatus::InternalError;

#ifdef CUBECORE_TESTING
    int now = ++activeSearches;
    int previous = maxSimultaneous.load();
    while (now > previous && !maxSimultaneous.compare_exchange_weak(previous, now)) {}
    struct Exit {
        ~Exit() { --activeSearches; }
    } onExit;

    if (testHook) testHook();
#endif

    // NUL-terminated copy that the solver can read safely
    std::vector<char> facelets(cube.begin(), cube.end());
    facelets.push_back('\0');
    int status = SOLUTION_OK;
    char* sol = solution_ex(facelets.data(), 24, timeoutSeconds, 0, cacheDir.c_str(), &status,
                            cancellation ? cancellation->flag() : nullptr);
    if (sol == nullptr) {
        switch (status) {
        case SOLUTION_INVALID:
            r.status = SolutionStatus::InvalidCube;
            break;
        case SOLUTION_TIMEOUT:
            r.status = SolutionStatus::TimedOut;
            break;
        case SOLUTION_DEPTH:
            r.status = SolutionStatus::DepthLimit;
            break;
        case SOLUTION_CANCELLED:
            r.status = SolutionStatus::Cancelled;
            break;
        default:
            r.status = SolutionStatus::InternalError;
            break;   // memory, tables not ready...
        }
        return r;
    }
    try {
        r.moves = split_moves(sol);
        auto typed = cube::parse_sequence(r.moves);   // a single, strict conversion, at the boundary
        if (!typed) {
            cc_free(sol);
            r.moves.clear();
            r.status = SolutionStatus::InternalError;   // the solver returned text that is not a move
            return r;
        }
        r.typed_moves = std::move(*typed);
    } catch (...) {
        cc_free(sol);   // no leaks if the conversion to strings fails
        throw;
    }
    cc_free(sol);
    r.status = SolutionStatus::Success;
    return r;
}

SolveResult solve_cube(const std::string& cube, long timeoutSeconds, const CancelRequest* cancellation) {
    SolveResult r;
    r.status = SolutionStatus::InternalError;
    try {
        if (cube.size() != 54) {
            r.status = SolutionStatus::InvalidCube;
            return r;
        }
        // Already solved cube: nothing needs to move (the solver used to return 13 useless moves)
        if (cube == SOLVED_CUBE) {
            r.status = SolutionStatus::Solved;
            return r;
        }
        if (cancellation &&
            cancellation->cancelled()) {   // already cancelled: neither tables are loaded nor a search is done
            r.status = SolutionStatus::Cancelled;
            return r;
        }
        // Loading the tables happens outside the shared lock and outside the time limit. If another thread
        // reloads in between, it is tried again (3 times at most).
        for (int attempt = 0; attempt < 3; ++attempt) {
            {
                std::shared_lock<std::shared_mutex> reader(tablesMutex);
                if (PRUNING_INITED != 0) return search_with_tables(cube, timeoutSeconds, cancellation);
            }
            if (!warm_up_solver(cancellation)) {
                if (cancellation && cancellation->cancelled())
                    r.status = SolutionStatus::Cancelled;   // the preparation was cancelled
                return r;                                   // otherwise: InternalError
            }
        }
    } catch (...) {   // std::bad_alloc or another exception: it must never escape from here
        r.status = SolutionStatus::InternalError;
        r.moves.clear();
    }
    return r;
}

std::string solver(const std::string& cube) {
    SolveResult r = solve_cube(cube);
    std::string text;
    for (const std::string& m : r.moves) {
        if (!text.empty()) text += ' ';
        text += m;
    }
    return text;
}

std::vector<std::string> get_solution(const std::string& Cube) { return solve_cube(Cube).moves; }
