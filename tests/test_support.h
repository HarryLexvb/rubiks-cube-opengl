// Shared support of the core test executables (cubecore_tests_*): failure injection hooks, run-wide state, helpers.
// Definitions live in test_support.cpp, which also holds main() and the replacement operator new.
#pragma once
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <new>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
#include <doctest/doctest.h>
#include "platform.h"
#include "random.h"
#include "notation.h"
#include "facelet_model.h"
#include "solve.h"
#include "search.h"
#include "coordcube.h"
#include "core_memory.h"
#include "prunetable_helpers.h"
#include "cubiecube.h"
#include "cubestate.h"
#include "cube_math.h"
#include "light.h"
#include "framing.h"
#include "picking.h"
#include "settings_io.h"
#include "options.h"
#include "cube_n.h"
#include "key_help.h"
#include "tutorial.h"
#include "ground.h"
#include "solver_2x2.h"

namespace fs = std::filesystem;

// operator new with failure injection (see test_support.cpp)
extern std::atomic<long> newCounter, newFailAt, newLive;
void new_arm(long k);

// State shared by the test cases; filled in by main() before doctest runs them.
extern std::string context;   // text printed together with a failure (seed / scramble)
extern unsigned int g_seed;
// Scramble generator of the run (single-threaded use: the tests that need scrambles in worker threads generate them
// beforehand). Reseeded in main() with the run's seed.
extern cube::ScrambleGenerator g_scrambles;
inline std::vector<std::string> scramble(int count) { return g_scrambles.scramble(count); }
inline void scramble_seed(unsigned int seed) { g_scrambles = cube::ScrambleGenerator(seed); }
using cube::to_cube_not;
extern std::mt19937 g_gen;
extern fs::path g_work;   // working directory owned by this run
extern fs::path g_cwdAtStart;
extern bool g_hadCacheInCwd;

// Assertion with a message and, when set, the failure context (seed / scramble). Counted by doctest as any other CHECK.
#define CHECK_MSG(cond, msg) CHECK_MESSAGE((cond), msg << (context.empty() ? "" : "  context: ") << context)

// Every test case starts from the same context: the run's seed.
bool read_env(const char* name, std::string& value);
inline void begin_case() { context = "seed=" + std::to_string(g_seed); }

inline const char* const FACES = "URFDLB";

inline std::string solved_cube() { return to_cube_not({}); }

inline std::vector<std::string> concatenate(std::vector<std::string> a, const std::vector<std::string>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

inline std::string text(const std::vector<std::string>& v) {
    std::string t;
    for (const auto& m : v) {
        if (!t.empty()) t += ' ';
        t += m;
    }
    return t;
}

inline std::string read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

inline bool has_temporaries(const fs::path& dir) {
    for (auto& e : fs::directory_iterator(dir))
        if (e.path().filename().string().find(".tmp") != std::string::npos) return true;
    return false;
}

inline bool close_to(const glm::vec3& a, const glm::vec3& b, float eps = 1e-4f) { return glm::length(a - b) < eps; }

// Checks the invariant model * (initial center, 1) == (center, 1)
inline bool is_consistent(const glm::mat4& model, const glm::vec3& center, const glm::vec3& initial) {
    return close_to(glm::vec3(model * glm::vec4(initial, 1.0f)), center, 1e-3f);
}

// Same set of positions up to ordering
inline bool same_set(const std::vector<glm::vec3>& a, const std::vector<glm::vec3>& b) {
    if (a.size() != b.size()) return false;
    for (const auto& p : a) {
        bool found = false;
        for (const auto& q : b)
            if (close_to(p, q, 1e-3f)) {
                found = true;
                break;
            }
        if (!found) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Working directory owned by this run
// ---------------------------------------------------------------------------------------------
class TempDirectory {
public:
    TempDirectory() : base_(fs::temp_directory_path()) {
        std::random_device rd;
        std::mt19937_64 gen(((std::uint64_t)rd() << 32) ^ rd() ^
                            (std::uint64_t)std::chrono::steady_clock::now().time_since_epoch().count());
        for (int attempt = 0; attempt < 200; ++attempt) {
            char name[64];
            std::snprintf(name, sizeof(name), "cubecore_tests_%016llx", (unsigned long long)gen());
            fs::path candidate = base_ / name;
            // create_directory returns false if it already existed: a foreign directory is never reused
            if (fs::create_directory(candidate)) {
                path_ = std::move(candidate);
                break;
            }
        }
        if (path_.empty()) throw std::runtime_error("could not create a unique temporary directory");
    }
    ~TempDirectory() {
        try {
            // Only what we created is deleted: a direct child of the temp directory with our prefix
            // (equivalent() and not ==: temp_directory_path() may end in a separator, in which case
            //  parent_path() of a child is not textually equal)
            std::error_code ec;
            if (!path_.empty() && fs::equivalent(path_.parent_path(), base_, ec) && !ec &&
                path_.filename().string().rfind("cubecore_tests_", 0) == 0) {
                fs::remove_all(path_, ec);
                if (ec)
                    std::fprintf(stderr, "warning: could not delete %s (%s)\n", path_.string().c_str(),
                                 ec.message().c_str());
            }
        } catch (...) {}
    }
    const fs::path& path() const { return path_; }
    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;

private:
    fs::path previous_, base_, path_;
};
