#pragma once
// Memory allocations of the core (cubiecube, facecube, coordcube, search).
//
// Policy: every allocation can fail and returns NULL; each function that allocates checks the
// result, frees what it had half built and propagates the failure to the caller. In the public API a
// memory failure is reported as SOLUTION_MEMORY / SolutionStatus::InternalError, never as
// "invalid cube" (which is a user error, not a system error).
//
// Allocations go through cc_calloc/cc_free so they can be counted and so a deterministic
// failure can be provoked in tests, without really exhausting the machine's memory.
#include <stddef.h>

void* cc_calloc(size_t n, size_t size);
void cc_free(void* p);

#ifdef CUBECORE_TESTING
// ---- Only in the test variant (cubecore_testing, macro CUBECORE_TESTING); it does not exist in production ----
// Resets the attempt counter and makes attempt number 'n' (1 = the next one) return NULL.
// n = 0 disables the injection. Not thread-safe while failures are being injected.
void cc_inject_failure(long n);
long cc_allocation_attempts();   // attempts since the last cc_inject_failure()
long cc_live_allocations();      // successful allocations not yet freed
#endif
