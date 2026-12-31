// Support of the core tests: failure-injecting operator new, run-wide state, main().
#define DOCTEST_CONFIG_IMPLEMENT
#include "test_support.h"

// ---------------------------------------------------------------------------------------------
// operator new with failure injection: lets us test, deterministically, that a std::bad_alloc in C++
// allocations (strings, vectors...) also ends in InternalError and without leaks. Only active when armed.
// ---------------------------------------------------------------------------------------------
std::atomic<long> newCounter(0);   // C++ allocations since it was armed
std::atomic<long> newFailAt(0);    // 0 = no injection; k = the k-th allocation throws bad_alloc
std::atomic<long> newLive(0);      // allocations not yet freed (new/delete balance)

void* operator new(std::size_t n) {
    long k = ++newCounter;
    long target = newFailAt.load();
    if (target != 0 && k == target) throw std::bad_alloc();
    void* p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    ++newLive;
    return p;
}
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete(void* p) noexcept {
    if (p) {
        --newLive;
        std::free(p);
    }
}
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }

void new_arm(long k) {
    newCounter = 0;
    newFailAt = k;
}

std::string context;
unsigned int g_seed = 0;
cube::ScrambleGenerator g_scrambles(0);
std::mt19937 g_gen;
fs::path g_work;
fs::path g_cwdAtStart;
bool g_hadCacheInCwd = false;

// getenv without MSVC's C4996 warning: returns true and fills 'value' if the variable exists.
bool read_env(const char* name, std::string& value) { return platform::get_env(name, value); }

TEST_CASE("isolation: the process's current directory is untouched") {
    CHECK_MSG(fs::current_path() == g_cwdAtStart, "the process's current directory did not change");
    CHECK_MSG(g_hadCacheInCwd || !fs::exists(g_cwdAtStart / "cache"),
              "the solver did not create any cache in the current directory");
}

int main(int argc, char** argv) {
    doctest::Context ctx;
    ctx.applyCommandLine(argc, argv);
    // Reproducible seed
    unsigned int seed = (unsigned int)std::chrono::steady_clock::now().time_since_epoch().count();
    {
        std::string env;
        if (read_env("CUBECORE_SEED", env)) seed = (unsigned int)std::strtoul(env.c_str(), nullptr, 10);
    }
    std::printf("Seed: %u (repeat with CUBECORE_SEED=%u)\n", seed, seed);
    scramble_seed(seed);
    g_seed = seed;
    g_gen.seed(seed);

    int result = 1;
    try {
        // The directory is cleaned when leaving the scope, even on exceptions
        TempDirectory work;
        std::printf("Own working directory: %s\n", work.path().string().c_str());
        std::fflush(stdout);
        g_work = work.path();
        g_cwdAtStart = fs::current_path();
        g_hadCacheInCwd = fs::exists(g_cwdAtStart / "cache");
        set_cache_directory((g_work / "cache").string());
        result = ctx.run();
    } catch (const std::exception& e) { std::printf("UNHANDLED EXCEPTION in the tests: %s\n", e.what()); } catch (...) {
        std::printf("UNKNOWN EXCEPTION in the tests\n");
    }
    return result == 0 ? 0 : 1;
}
