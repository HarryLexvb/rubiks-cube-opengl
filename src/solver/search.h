#ifndef SEARCH_H
#define SEARCH_H

#include <atomic>

typedef struct {
    int ax[31];     // The axis of the move
    int po[31];     // The power of the move
    int flip[31];   // phase1 coordinates
    int twist[31];
    int slice[31];
    int parity[31];   // phase2 coordinates
    int URFtoDLF[31];
    int FRtoBR[31];
    int URtoUL[31];
    int UBtoDF[31];
    int URtoDF[31];
    int minDistPhase1[31];   // IDA* distance to goal estimations
    int minDistPhase2[31];
    long long deadline_ms;            // time limit (monotonic clock, ms); the state lives here, not in globals
    int timed_out;                    // 1 when the limit was exceeded
    unsigned int ticks;               // counter to query the clock only from time to time
    const std::atomic<int>* cancel;   // cooperative cancellation flag (may be NULL)
    int cancelled;   // 1 if the search ended because cancellation was requested (distinct from an expired deadline)
    int phase;       // phase of the search in progress (1 or 2); informational only
} search_t;

// Reason why solution_ex() returned NULL (delivered through a parameter: there is no global state).
enum {
    SOLUTION_OK = 0,
    SOLUTION_INVALID = 1,     // the cube is not a legal configuration (user error)
    SOLUTION_TIMEOUT = 2,     // no solution within the time or depth limit
    SOLUTION_MEMORY = 3,      // internal memory allocation failure (NOT an invalid cube)
    SOLUTION_NOT_READY = 4,   // the tables are not loaded (call warm_up_solver() first)
    SOLUTION_CANCELLED = 5,   // cancellation of the search was requested (not an expired deadline)
    SOLUTION_DEPTH = 6        // no solution within maxDepth (the deadline did not run out)
};

#ifdef CUBECORE_TESTING
// Seams ONLY in the test variant (they do not exist in production): they allow checking deterministically that a
// cancellation is detected with phase 2 in progress, without sleeps or public hooks.
extern std::atomic<int> search_test_phase2_entries;               // times a search entered phase 2
extern std::atomic<int> search_test_phase2_cancellations;         // cancellations detected while in phase 2
extern std::atomic<int>* search_test_cancel_on_entering_phase2;   // if not NULL it is raised (=1) on entering phase 2
#endif

search_t* get_search();

// generate the solution string from the array data including a separator between phase1 and phase2 moves
char* solutionToString(search_t* search, int length, int depthPhase1);
/**
 * Computes the solver string for a given cube.
 *
 * @param facelets
 *          is the cube definition string, see {@link Facelet} for the format.
 *
 * @param maxDepth
 *          defines the maximal allowed maneuver length. For random cubes, a maxDepth of 21 usually will return a
 *          solution in less than 0.5 seconds. With a maxDepth of 20 it takes a few seconds on average to find a
 *          solution, but it may take much longer for specific cubes.
 *
 *@param timeOut
 *          defines the maximum computing time of the method in seconds. If it does not return with a solution, it
 * returns with an error code.
 *
 * @param useSeparator
 *          determines if a " . " separates the phase1 and phase2 parts of the solver string like in F' R B R L2 F .
 *          U2 U D for example.<br>
 * @return The solution string (caller must free() it), or NULL on failure. When NULL is returned,
 *         *status (solution_ex) tells why:<br>
 *         SOLUTION_INVALID: invalid cube (wrong color counts, edges/corners missing, flip, twist or
 *                           parity error) or invalid arguments<br>
 *         SOLUTION_TIMEOUT: no solution within timeOut seconds<br>
 *         SOLUTION_DEPTH: no solution within maxDepth (capped to 28)<br>
 *         SOLUTION_CANCELLED: the cancel signal was raised<br>
 *         SOLUTION_MEMORY: a memory allocation failed (internal error; the cube may be perfectly valid)<br>
 *         SOLUTION_NOT_READY: the pruning tables are not loaded<br>
 *
 *         Validation: besides the usual cubie checks, the cube is converted back to facelets and must
 *         reproduce the input exactly (this rejects impossible configurations the cubie checks cannot see,
 *         e.g. swapped centers or an U facelet swapped with a D facelet).
 *         'facelets' must point to at least 54 characters.
 *         The time spent loading/computing the pruning tables is NOT counted in timeOut. The deadline is
 *         checked inside both search phases, so the call returns shortly after timeOut seconds.
 *         Concurrency precondition: solution_ex() never loads or modifies the tables (it reports
 *         SOLUTION_NOT_READY instead) and keeps no global mutable state, so several searches may run in
 *         parallel ONLY while nobody loads or reloads the tables. Nothing here enforces that: use
 *         solve_cube() from solve.h, which holds a shared lock for the whole search.
 */
// cancel: optional flag; if it becomes != 0 the search ends in both phases (it is queried once every 1024 iterations)
char* solution_ex(char* facelets, int maxDepth, long timeOut, int useSeparator, const char* cache_dir, int* status,
                  const std::atomic<int>* cancel = nullptr);

// Same as solution_ex() without the status code. Unlike solution_ex() it loads the tables on first use,
// which makes it NOT thread-safe (single-threaded convenience wrapper).
char* solution(char* facelets, int maxDepth, long timeOut, int useSeparator, const char* cache_dir);

// Apply phase2 of algorithm and return the combined phase1 and phase2 depth. In phase2, only the moves
// U,D,R2,F2,L2 and B2 are allowed.
int totalDepth(search_t* search, int depthPhase1, int maxDepth);

// Add a pattern to the state of a cube, so that the solution for new_facelets
// applied to facelets will result into the given pattern
void patternize(char* facelets, char* pattern, char* patternized);

#endif
