#include <cstdlib>
#include "core_memory.h"

#ifdef CUBECORE_TESTING
// Test variant: counts the allocations and allows provoking a deterministic failure. The production library
// (cubecore) is compiled WITHOUT this macro and contains none of this.
#include <atomic>

static std::atomic<long> attempts(0);
static std::atomic<long> failAt(0);
static std::atomic<long> live(0);

void* cc_calloc(size_t n, size_t size) {
    long k = ++attempts;
    long target = failAt.load();
    if (target != 0 && k == target) return nullptr;   // injected failure
    void* p = calloc(n, size);
    if (p != nullptr) ++live;
    return p;
}

void cc_free(void* p) {
    if (p == nullptr) return;
    --live;
    free(p);
}

void cc_inject_failure(long n) {
    attempts = 0;
    failAt = n;
}

long cc_allocation_attempts() { return attempts.load(); }
long cc_live_allocations() { return live.load(); }
#else
void* cc_calloc(size_t n, size_t size) { return calloc(n, size); }
void cc_free(void* p) { free(p); }
#endif
