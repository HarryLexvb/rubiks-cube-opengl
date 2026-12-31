// Tests of Cubie and Rubik WITHOUT a window or driver: the glad function pointers are replaced by a fake OpenGL
// that records every id created and every release. This checks ownership, move semantics, release exactly
// once, transactional construction and the initial position.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <map>
#include <new>
#include <string>
#include <type_traits>
#include "rubik.h"
#include "controller.h"
#include "controller_n.h"
#include "application.h"
#include "mouse_drag.h"
#include <cmath>
#include <random>
#include <thread>

#include <atomic>
#include <cstdlib>
static std::atomic<long> newCounter(0), newFailIn(0);   // 0 = no injection; k = the k-th allocation throws bad_alloc
void* operator new(std::size_t n) {
    long k = ++newCounter;
    if (newFailIn.load() != 0 && k == newFailIn.load()) throw std::bad_alloc();
    void* p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
static void arm_new_failure(long k) {
    newCounter = 0;
    newFailIn = k;
}

#define CHECK_MSG(cond, msg) CHECK_MESSAGE((cond), msg)   // parentheses: doctest does not decompose && / ||

// ---- Fake OpenGL --------------------------------------------------------------------------------
static unsigned int nextId = 1;
static std::map<unsigned int, int> live;   // id -> times released (0 = alive)
static int releasesDouble = 0, releasesForeign = 0, generations = 0;
static int failInGeneration = 0;   // k>0: the k-th generation throws std::bad_alloc

static void fresh(GLsizei n, GLuint* ids) {
    if (failInGeneration != 0 && ++generations == failInGeneration) throw std::bad_alloc();
    for (GLsizei i = 0; i < n; ++i) {
        ids[i] = nextId++;
        live[ids[i]] = 0;
    }
}
static void clear(GLsizei n, const GLuint* ids) {
    for (GLsizei i = 0; i < n; ++i) {
        if (ids[i] == 0) continue;   // OpenGL ignores 0
        auto it = live.find(ids[i]);
        if (it == live.end()) {
            ++releasesForeign;
            continue;
        }
        if (it->second++ > 0) ++releasesDouble;
    }
}
static int liveWithoutRelease() {
    int c = 0;
    for (auto& p : live)
        if (p.second == 0) ++c;
    return c;
}
static void resetGL() {
    live.clear();
    releasesDouble = releasesForeign = 0;
    generations = 0;
    failInGeneration = 0;
}

static void installFakeGL() {
    glad_glGenVertexArrays = [](GLsizei n, GLuint* a) { fresh(n, a); };
    glad_glGenBuffers = [](GLsizei n, GLuint* a) { fresh(n, a); };
    glad_glDeleteVertexArrays = [](GLsizei n, const GLuint* a) { clear(n, a); };
    glad_glDeleteBuffers = [](GLsizei n, const GLuint* a) { clear(n, a); };
    glad_glBindVertexArray = [](GLuint) {};
    glad_glBindBuffer = [](GLenum, GLuint) {};
    glad_glBufferData = [](GLenum, GLsizeiptr, const void*, GLenum) {};
    glad_glEnableVertexAttribArray = [](GLuint) {};
    glad_glVertexAttribPointer = [](GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) {};
    glad_glGetUniformLocation = [](GLuint, const GLchar*) -> GLint { return 0; };
}

// ---- Type contracts ---------------------------------------------------------------------------------
static_assert(!std::is_copy_constructible<Cubie>::value, "Cubie is not copyable");
static_assert(!std::is_copy_assignable<Cubie>::value, "Cubie is not copy-assignable");
static_assert(std::is_nothrow_move_constructible<Cubie>::value, "moving a Cubie does not throw");
static_assert(std::is_nothrow_move_assignable<Cubie>::value, "move-assigning a Cubie does not throw");
static_assert(std::is_nothrow_destructible<Cubie>::value, "the destructor does not throw");
static_assert(!std::is_copy_constructible<Rubik>::value && !std::is_copy_assignable<Rubik>::value,
              "Rubik is not copyable");

static std::vector<std::string> T(std::initializer_list<const char*> l) {
    return std::vector<std::string>(l.begin(), l.end());
}
static std::vector<glm::vec3> colors6() { return std::vector<glm::vec3>(6, glm::vec3(0.5f)); }
static std::vector<glm::vec2> uv24() { return std::vector<glm::vec2>(24, glm::vec2(0.1f)); }
static Cubie create() { return Cubie(glm::vec3(1, 2, 3), glm::vec3(1.0f), colors6(), uv24(), 7, 9); }
static bool isClose(const glm::vec3& a, const glm::vec3& b) { return glm::length(a - b) < 1e-4f; }

// OpenGL ids owned by a Cubie: 1 VAO + 5 VBOs (positions, colors, textures, normals, local uvs) + 1 EBO
static constexpr int IDS_PER_CUBIE = 7;

// The fake OpenGL is installed once, before doctest runs the test cases.
TEST_CASE("Cubie: creates and releases its OpenGL ids exactly once") {
    // A Cubie creates 1 VAO + 5 VBOs (positions, colors, textures, normals, local uvs) + 1 EBO and releases them
    // exactly once
    resetGL();
    {
        Cubie c = create();
        CHECK_MSG(liveWithoutRelease() == 7, "a Cubie owns 7 ids (VAO, 5 VBOs, EBO)");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0 && releasesForeign == 0,
              "destroying releases everything, each id once");
}

TEST_CASE("Cubie: move constructor leaves the source empty") {
    // Move constructor: the source is left empty, the destination is the only owner
    resetGL();
    {
        Cubie a = create();
        Cubie b(std::move(a));
        CHECK_MSG(liveWithoutRelease() == 7, "moving neither creates nor releases resources");
        a.release();   // NOLINT(bugprone-use-after-move): the moved-from source owns nothing, it must not release any
                       // id
        CHECK_MSG(liveWithoutRelease() == 7 && releasesDouble == 0,
                  "the moved-from source does not release what was transferred");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0 && releasesForeign == 0,
              "after moving and destroying both: each id released once");
}

TEST_CASE("Cubie: move assignment releases the previous resources") {
    // Move assignment: releases the destination's previous resources and takes the source's
    resetGL();
    {
        Cubie a = create();
        Cubie b = create();
        CHECK_MSG(liveWithoutRelease() == 14, "two Cubies own 14 ids");
        b = std::move(a);
        CHECK_MSG(liveWithoutRelease() == 7, "move assignment releases the destination's previous resources");
        Cubie& self = b;
        b = std::move(self);   // self-assignment: must not release its own resources
        CHECK_MSG(liveWithoutRelease() == 7 && releasesDouble == 0, "self move-assignment is harmless");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0 && releasesForeign == 0,
              "move assignment: no double releases");
}

TEST_CASE("Cubie: vector reallocation does not double release") {
    // Vector of Cubies (reallocates by moving): no double release
    resetGL();
    {
        std::vector<Cubie> v;
        for (int i = 0; i < 10; ++i) v.push_back(create());
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0 && releasesForeign == 0,
              "std::vector<Cubie> does not duplicate releases on reallocation");
}

TEST_CASE("Cubie: invalid sizes are rejected before creating GPU resources") {
    // Invalid sizes: rejected BEFORE creating any GPU resource
    resetGL();
    {
        bool threw = false;
        try {
            Cubie c(glm::vec3(0), glm::vec3(1), std::vector<glm::vec3>(5, glm::vec3(0)), uv24(), 1, 1);
        } catch (const std::invalid_argument&) { threw = true; }
        CHECK_MSG(threw && live.empty(), "5 colors: invalid_argument and no resource created");
        threw = false;
        try {
            Cubie c(glm::vec3(0), glm::vec3(1), colors6(), std::vector<glm::vec2>(23), 1, 1);
        } catch (const std::invalid_argument&) { threw = true; }
        CHECK_MSG(threw && live.empty(), "23 UVs: invalid_argument and no resource created");
    }
}

TEST_CASE("Rubik: starts valid and respects the initial position") {
    // Rubik: starts valid and respects the initial position
    resetGL();
    {
        const glm::vec3 center(10.0f, 20.0f, 30.0f);
        Rubik r(center, 1.0f, 0.05f, 3, 4);
        CHECK_MSG(liveWithoutRelease() == 27 * IDS_PER_CUBIE, "Rubik creates 27 valid pieces in the constructor");
        for (size_t i = 0; i < 27; ++i) CHECK_MSG(r.piece(i) != nullptr, "all 27 pieces exist");
        CHECK_MSG(isClose(r.centerCurrent(), center), "the initial center (10,20,30) is respected");
        CHECK_MSG(r.piece(27) == nullptr, "piece out of range -> nullptr");

        // With a center different from the origin, move and restore return exactly to the initial position
        r.move(glm::vec3(1, 2, 3));
        CHECK_MSG(isClose(r.centerCurrent(), center + glm::vec3(1, 2, 3)), "move shifts the center");
        r.restoreOffset();
        CHECK_MSG(isClose(r.centerCurrent(), center), "restoreOffset returns to the initial center, not the origin");

        // Regeneration with failure: the previous pieces are kept and nothing leaks
        std::vector<const Cubie*> before;
        for (size_t i = 0; i < 27; ++i) before.push_back(r.piece(i));
        for (int k : {1, 2, 5, 14, 40, 81}) {   // 3 generations per piece: 81 in total
            generations = 0;
            failInGeneration = k;
            bool threw = false;
            try {
                r.regenerate();
            } catch (const std::bad_alloc&) { threw = true; }
            failInGeneration = 0;
            std::string m = "failure in generation " + std::to_string(k) + ": ";
            CHECK_MSG(threw, (m + "the exception propagates").c_str());
            bool equal = true;
            for (size_t i = 0; i < 27; ++i)
                if (r.piece(i) != before[i]) equal = false;
            CHECK_MSG(equal, (m + "the 27 previous pieces are still the same").c_str());
            CHECK_MSG(liveWithoutRelease() == 27 * IDS_PER_CUBIE, (m + "no leaked or over-released resources").c_str());
            CHECK_MSG(isClose(r.centerCurrent(), center), (m + "the center does not change").c_str());
        }
        // Reset with failure: neither the queues nor the cube are lost
        r.enqueueScramble(T({"R"}));
        generations = 0;
        failInGeneration = 3;
        bool threw = false;
        try {
            r.Reset();
        } catch (const std::bad_alloc&) { threw = true; }
        failInGeneration = 0;
        CHECK_MSG(threw && r.busy() && r.piece(0) == before[0], "a failed Reset keeps the pieces and pending moves");

        // Successful regeneration: the 27 pieces are replaced and the old ones are released exactly once
        r.Reset();
        CHECK_MSG(liveWithoutRelease() == 27 * IDS_PER_CUBIE && releasesDouble == 0,
                  "successful regeneration: 27 new pieces and the old ones released");
        CHECK_MSG(isClose(r.centerCurrent(), center), "after resetting it is still at the initial center");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0 && releasesForeign == 0,
              "destroying the Rubik releases everything exactly once");
}

TEST_CASE("Rubik: atomic reset of several cubes") {
    // ---- Atomic reset of several cubes (the real scene has 20) ---------------------------------------
    resetGL();
    {
        std::vector<std::unique_ptr<Rubik>> own;
        std::vector<Rubik*> cubes;
        for (int i = 0; i < 4; ++i) {
            own.emplace_back(new Rubik(glm::vec3(10.f + i, 20.f, 30.f), 1.0f, 0.05f, 3, 4));
            cubes.push_back(own.back().get());
        }
        const int baseLive = liveWithoutRelease();
        CHECK_MSG(baseLive == 4 * 27 * IDS_PER_CUBIE, "4 test cubes");
        for (Rubik* r : cubes) r->enqueueScramble(T({"R", "U"}));

        auto snapshot = [&]() {
            std::vector<const Cubie*> v;
            for (Rubik* r : cubes)
                for (size_t i = 0; i < 27; ++i) v.push_back(r->piece(i));
            return v;
        };
        const auto before = snapshot();
        const GLfloat freshOffset = 0.2f;

        // Failure at different points of the preparation (3 GL generations per piece, 81 per cube): nothing changes
        for (int k : {1, 2, 40, 81, 82, 150, 243, 244}) {
            generations = 0;
            failInGeneration = k;
            bool threw = false;
            try {
                Rubik::resetAll(cubes, 0, &freshOffset);
            } catch (const std::bad_alloc&) { threw = true; }
            failInGeneration = 0;
            std::string m = "reset of 4 cubes, failure in generation " + std::to_string(k) + ": ";
            CHECK_MSG(threw, (m + "it propagates").c_str());
            CHECK_MSG(snapshot() == before, (m + "no piece of any cube changes").c_str());
            bool queues = true;
            for (Rubik* r : cubes)
                if (r->movesInQueue() != 2 || !r->busy()) queues = false;
            CHECK_MSG(queues, (m + "all the queues are kept").c_str());
            CHECK_MSG(liveWithoutRelease() == baseLive, (m + "no leaked resources").c_str());
        }
        // C++ bad_alloc at every allocation of the preparation of a valid reset
        {
            std::vector<Rubik*> one{cubes[0], cubes[1]};   // built BEFORE counting: only the reset's allocations count
            arm_new_failure(0);
            Rubik::resetAll(one, 0, nullptr);   // counts the C++ allocations of a valid reset of 2 cubes
        }
        const long reserves = newCounter.load();
        CHECK_MSG(reserves > 0, "the reset performs C++ allocations (they can be injected)");
        for (long k = 1; k <= reserves; ++k) {
            // scramble again to have an observable state different from reset
            for (Rubik* r : cubes)
                if (r->movesInQueue() == 0) r->enqueueScramble(T({"R", "U"}));
            const auto previous = snapshot();
            const int liveBefore = liveWithoutRelease();
            std::vector<Rubik*> two{cubes[0], cubes[1]};
            arm_new_failure(k);
            bool threw = false;
            try {
                Rubik::resetAll(two, 0, nullptr);
            } catch (const std::bad_alloc&) { threw = true; }
            arm_new_failure(0);
            std::string m = "reset of 2 cubes, bad_alloc at C++ allocation " + std::to_string(k) + ": ";
            CHECK_MSG(threw, (m + "it propagates").c_str());
            CHECK_MSG(snapshot() == previous, (m + "no piece changes").c_str());
            CHECK_MSG(cubes[0]->movesInQueue() == 2 && cubes[1]->movesInQueue() == 2, (m + "keeps the queues").c_str());
            CHECK_MSG(liveWithoutRelease() == liveBefore, (m + "no leaks").c_str());
        }

        // Confirmation: does not allocate C++ memory (noexcept checked with an operator new count)
        std::vector<Rubik::PreparedPieces> prep;
        prep.reserve(4);
        for (Rubik* r : cubes) prep.push_back(r->prepareReset(freshOffset));
        arm_new_failure(0);
        for (size_t i = 0; i < cubes.size(); ++i) cubes[i]->confirmReset(prep[i]);
        CHECK_MSG(newCounter.load() == 0, "confirming the reset performs no memory allocation");
        bool clean = true;
        for (Rubik* r : cubes)
            if (r->busy() || r->movesInQueue() != 0) clean = false;
        CHECK_MSG(clean, "after confirming, the queues and animations are discarded");
        prep.clear();   // releases the old pieces exactly once
        CHECK_MSG(liveWithoutRelease() == baseLive && releasesDouble == 0,
                  "after confirming only the new pieces remain, with no double releases");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "destroying the 4 cubes leaves nothing behind");
}

TEST_CASE("Rubik: Solve and enqueueScramble are transactional") {
    // ---- Solve / enqueueScramble: transactional with respect to invalid moves and bad_alloc ----------------
    resetGL();
    {
        Rubik r(glm::vec3(0), 1.0f, 0.05f, 3, 4);
        CHECK_MSG(r.Solve(T({"R", "U'", "F2"})) && r.movesInQueue() == 3, "a valid solution is queued completely");
        CHECK_MSG(!r.Solve(T({"R", "Q", "U"})) && r.movesInQueue() == 3,
                  "with an invalid move the WHOLE solution is rejected (the valid part is not applied)");
        CHECK_MSG(!r.enqueueScramble(T({"X9"})) && r.movesInQueue() == 3, "invalid scramble: nothing changes");
        std::vector<std::string> longSeq;
        for (int i = 0; i < 20; ++i) longSeq.emplace_back("R");
        arm_new_failure(0);
        CHECK_MSG(r.Solve(longSeq), "long solution");
        const long totalNew = newCounter.load();
        CHECK_MSG(totalNew > 0, "Solve performs C++ allocations");
        const size_t base = r.movesInQueue();
        bool all = true;
        for (long k = 1; k <= totalNew; ++k) {
            arm_new_failure(k);
            bool threw = false;
            try {
                r.Solve(longSeq);
            } catch (const std::bad_alloc&) { threw = true; }
            arm_new_failure(0);
            if (!threw || r.movesInQueue() != base) all = false;   // must throw and leave no partial solution
        }
        CHECK_MSG(all, "bad_alloc at any allocation in Solve: the queue stays as before (no partial solution)");
    }
}

TEST_CASE("Rubik: logical state matches the visual pieces") {
    // ---- Logical state <-> visual pieces correspondence, with shifted center and expanded cube ----------
    for (unsigned seed : {1u, 2u, 3u}) {
        for (int variant = 0; variant < 2; ++variant) {   // 0 = compact, 1 = expanded
            resetGL();
            const glm::vec3 center(10.0f, 20.0f, 30.0f);
            Rubik r(center, 1.0f, 0.05f, 3, 4);
            if (variant == 1) r.Expand(0.3f);
            std::string ctx = "seed " + std::to_string(seed) + (variant ? " expanded: " : " compact: ");

            const Cubie* origin[27];
            glm::vec3 posSlot[27];
            for (int i = 0; i < 27; ++i) {
                origin[i] = r.piece(i);
                posSlot[i] = r.piece(i)->center_cube;
            }

            std::mt19937 gen(seed);
            std::uniform_int_distribution<int> dc(0, 5), dq(1, 3);
            std::vector<cube::Move> moves;
            for (int i = 0; i < 25; ++i) moves.emplace_back(static_cast<cube::Face>(dc(gen)), dq(gen));
            CHECK_MSG(r.enqueueScramble(moves), (ctx + "the sequence is queued").c_str());

            cube::CubeState expected;
            std::uint64_t finished = 0;
            bool advancesByOne = true, idleState = true, noMidTurnChange = true;
            std::uint64_t initialVersion = r.version();
            int steps = 0;
            while (r.busy() && steps++ < 100000) {
                const std::uint64_t generationBefore = r.state().generation();
                const bool turningBefore = r.turning();
                r.Moves();
                const std::uint64_t generationAfter = r.state().generation();
                if (generationAfter == generationBefore + 1) {
                    expected.apply(moves[finished]);
                    ++finished;
                } else if (generationAfter != generationBefore)
                    advancesByOne = false;
                // while turning (not finished) the logical state does not change: the visual interpolation does not
                // touch it
                if (turningBefore && r.turning() && generationAfter != generationBefore) noMidTurnChange = false;
                if (!(r.state() == expected)) idleState = false;
            }
            CHECK_MSG(steps < 100000, (ctx + "the animation finishes").c_str());
            CHECK_MSG(finished == moves.size() && r.state().generation() == moves.size(),
                      (ctx + "each turn modifies the state exactly once").c_str());
            CHECK_MSG(advancesByOne && noMidTurnChange,
                      (ctx + "the state does not change in the middle of a turn nor more than once per turn").c_str());
            CHECK_MSG(idleState && r.state() == expected,
                      (ctx + "the state matches applying the sequence to the logical model").c_str());
            CHECK_MSG(r.version() == initialVersion + moves.size(),
                      (ctx + "the version advances once per turn").c_str());
            CHECK_MSG(r.state().legal(), (ctx + "the state is legal").c_str());

            // Positions: each slot contains a piece centered on that slot
            bool positions = true;
            for (int i = 0; i < 27; ++i)
                if (glm::length(r.piece(i)->center_cube - posSlot[i]) > 1e-3f) positions = false;
            CHECK_MSG(positions, (ctx + "each slot contains a piece located in it (shifted center included)").c_str());

            // Permutations: the visual piece at each position is the one the logical model says
            const auto& cp = r.state().corners();
            const auto& ep = r.state().edges();
            bool perm = true, orient = true, whole = true;
            for (int c = 0; c < 8; ++c) {
                const Cubie* p = r.piece(cube_geo::CORNER_SLOT[c]);
                if (p != origin[cube_geo::CORNER_SLOT[cp[c]]]) perm = false;
                // twist 0 <=> the U/D sticker of the piece is on a U/D face (its image of the Z axis is +-Z)
                const bool inZ = glm::abs(glm::abs(p->model[2][2]) - 1.0f) < 1e-6f;
                if ((r.state().corner_twist()[c] == 0) != inZ) orient = false;
            }
            for (int e = 0; e < 12; ++e)
                if (r.piece(cube_geo::EDGE_SLOT[e]) != origin[cube_geo::EDGE_SLOT[ep[e]]]) perm = false;
            for (int i = 0; i < 27; ++i) {
                const glm::mat4& m = r.piece(i)->model;
                for (int c = 0; c < 3; ++c)
                    for (int f = 0; f < 3; ++f)
                        if (m[c][f] != 0.0f && m[c][f] != 1.0f && m[c][f] != -1.0f)
                            whole = false;   // exactly, not approximately
                if (glm::abs(glm::determinant(glm::mat3(m)) - 1.0f) > 1e-6f) whole = false;
            }
            CHECK_MSG(perm, (ctx + "visual corners and edges match the permutations of the logical state").c_str());
            CHECK_MSG(
                orient,
                (ctx + "the orientation of each visual corner matches its logical twist (0 <=> U/D sticker on U/D)")
                    .c_str());
            CHECK_MSG(whole, (ctx + "the final orientations are exact (coefficients -1, 0, 1; determinant 1)").c_str());

            // Reset: solved state and increasing version
            const std::uint64_t vBefore = r.version();
            r.Reset();
            CHECK_MSG(r.state().solved() && r.version() > vBefore,
                      (ctx + "reset leaves the state solved and the version grows").c_str());
            CHECK_MSG(glm::length(r.centerCurrent() - center) < 1e-4f,
                      (ctx + "after resetting it is still at the initial center").c_str());
        }
    }
}

TEST_CASE("Rubik: a snapshot becomes stale when the cube changes") {
    // A snapshot becomes stale if the cube changes after it is taken
    resetGL();
    {
        Rubik r(glm::vec3(0), 1.0f, 0.05f, 3, 4);
        const std::uint64_t v = r.version();
        r.enqueueScramble(T({"R"}));
        while (r.busy()) r.Moves();
        CHECK_MSG(r.version() != v, "the version identifies a stale snapshot");
    }
}

TEST_CASE("Rubik: advancing a prepared turn does not allocate") {
    // Advancing an already prepared turn does not allocate dynamic memory (operator new count)
    resetGL();
    {
        Rubik r(glm::vec3(0), 1.0f, 0.05f, 3, 4);
        r.enqueueScramble(T({"R", "U'", "F2"}));
        r.Moves();   // starts the first turn (takes the move from the queue)
        arm_new_failure(0);
        int steps = 0;
        while (r.turning() && steps++ < 1000) r.Moves();   // advances until the first turn finishes
        CHECK_MSG(r.state().generation() == 1, "the first turn finished");
        CHECK_MSG(newCounter.load() == 0, "advancing and finishing a prepared turn does not allocate dynamic memory");
    }
}

TEST_CASE("CubeController without a window: queues, history, transactions, choreographies and solver flow") {
    struct Messages {
        std::vector<std::string> v;
        CubeController::Report channel() {
            return [this](const std::string& m) { v.push_back(m); };
        }
        bool contains(const char* t) const {
            for (auto& m : v)
                if (m.find(t) != std::string::npos) return true;
            return false;
        }
        void clear() { v.clear(); }
    };
    auto create_cubes = [](int n) {
        std::vector<std::unique_ptr<Rubik>> c;
        for (int i = 0; i < n; ++i) c.push_back(std::make_unique<Rubik>(glm::vec3(0), 1.0f, 0.0f, 3, 4));
        return c;
    };
    const auto until_rest = [](CubeController& c, int limit = 20000) {
        int n = 0;
        while (c.workPending() && !c.solverActive() && n++ < limit) c.advance();
        return n < limit;
    };
    // inverse of a sequence: it is a valid solution for a state obtained by applying that sequence
    const auto inverse = [](const std::vector<cube::Move>& m) {
        std::vector<std::string> r;
        for (size_t i = m.size(); i-- > 0;) r.push_back(m[i].inverse().notation());
        return r;
    };

    // ---- Construction and rest ----
    SUBCASE("Construction and rest") {
        resetGL();
        bool threw = false;
        try {
            CubeController c(std::vector<std::unique_ptr<Rubik>>{});
        } catch (const std::invalid_argument&) { threw = true; }
        CHECK_MSG(threw, "controller: without cubes it is rejected");
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        CHECK_MSG(c.idle() && !c.workPending() && c.cubeCount() == 20 && c.history().empty(),
                  "controller: starts at rest");
        CHECK_MSG(c.expansionLevel() == CubeController::INITIAL_LEVEL && c.netExpansion() == 0.0f,
                  "controller: initial expansion level");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0,
              "controller: destroying it releases everything exactly once");

    // ---- Manual turns: queue, history and logical state ----
    SUBCASE("Manual turns: queue, history and logical state") {
        resetGL();
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        c.manualTurn(cube::Move(cube::Face::R, 1));
        c.manualTurn(cube::Move(cube::Face::U, 3));
        CHECK_MSG(c.pending() == 2 && c.workPending() && c.history().empty(),
                  "manual turns: they stay queued and NOT in the history until executed");
        CHECK_MSG(c.primary().state().solved(), "manual turns: the logical state does not change when queuing");
        c.advance();
        CHECK_MSG(c.history().size() == 1 && c.pending() == 1 && c.primary().turning(),
                  "manual turns: the first starts and is recorded in the history");
        CHECK_MSG(c.primary().state().generation() == 0,
                  "manual turns: the logical state does not change while the turn is in progress");
        CHECK_MSG(until_rest(c), "manual turns: the queue empties");
        CHECK_MSG(c.history().size() == 2 && c.primary().state().generation() == 2 && !c.primary().state().solved(),
                  "manual turns: 2 turns, 2 state updates");
        cube::CubeState expected;
        expected.apply(cube::Move(cube::Face::R, 1));
        expected.apply(cube::Move(cube::Face::U, 3));
        CHECK_MSG(c.primary().state() == expected, "manual turns: the state matches the logical model");
        // full queue
        for (int i = 0; i < 60; ++i) c.manualTurn(cube::Move(cube::Face::F, 1));
        CHECK_MSG(c.pending() == CubeController::MAX_PENDING && msg.contains("Turn queue full"),
                  "manual turns: the queue is limited to 50 and the user is told");
    }

    // ---- Undo / redo ----
    SUBCASE("Undo / redo") {
        resetGL();
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        c.manualTurn(cube::Move(cube::Face::R, 1));
        c.manualTurn(cube::Move(cube::Face::U, 3));
        CHECK_MSG(until_rest(c) && c.history().size() == 2, "undo: setup with 2 turns");
        c.undo();
        CHECK_MSG(until_rest(c) && c.history().size() == 1 && c.redoable() == 1,
                  "undo: removes the last turn from the history and leaves it redoable");
        cube::CubeState expected;
        expected.apply(cube::Move(cube::Face::R, 1));
        CHECK_MSG(c.primary().state() == expected, "undo: the state returns to the previous one");
        c.redo();
        CHECK_MSG(until_rest(c) && c.history().size() == 2 && c.redoable() == 0, "redo: restores the turn");
        expected.apply(cube::Move(cube::Face::U, 3));
        CHECK_MSG(c.primary().state() == expected, "redo: the state matches the logical model");
        c.undo();
        c.undo();
        c.undo();   // consecutive; the third has nothing to undo
        CHECK_MSG(until_rest(c) && c.history().empty() && c.primary().state().solved() &&
                      msg.contains("Nothing to undo"),
                  "undo: several consecutive presses; with no history the user is told");
        c.redo();
        until_rest(c);
        c.manualTurn(cube::Move(cube::Face::F, 1));   // a new turn invalidates what is redoable
        CHECK_MSG(until_rest(c) && c.redoable() == 0, "redo: a new turn invalidates the redo stack");
        c.redo();
        CHECK_MSG(until_rest(c) && msg.contains("Nothing to redo"), "redo: with nothing redoable the user is told");
    }

    // ---- Notation, speed, stopwatch and step-by-step solution ----
    SUBCASE("Notation, speed, stopwatch and step-by-step solution") {
        resetGL();
        Messages msg;
        const std::vector<cube::Move> scramble = {cube::Move(cube::Face::R, 1), cube::Move(cube::Face::U, 1),
                                                  cube::Move(cube::Face::F, 2)};
        std::vector<cube::Move> inverseScramble;
        for (auto it = scramble.rbegin(); it != scramble.rend(); ++it) inverseScramble.push_back(it->inverse());
        auto solve = [inverseScramble](const std::string&, const CancelRequest&) {
            SolveResult r;
            r.status = SolutionStatus::Success;
            r.typed_moves = inverseScramble;
            return r;
        };
        CubeController c(create_cubes(20), msg.channel(), solve);

        // notation: all or nothing
        CHECK_MSG(!c.runNotation("R Q U") && c.pending() == 0 && msg.contains("Invalid notation"),
                  "notation: an invalid element rejects the whole sequence");
        CHECK_MSG(!c.runNotation("   ") && c.pending() == 0, "notation: empty text does nothing");
        CHECK_MSG(c.runNotation("R U F2") && c.pending() == 3, "notation: a valid sequence is accepted completely");
        CHECK_MSG(until_rest(c) && c.movesMade() == 3, "notation: each turn is executed and counted");
        cube::CubeState expected;
        for (const cube::Move& m : scramble) expected.apply(m);
        CHECK_MSG(c.primary().state() == expected, "notation: the state matches the logical model");
        std::string longSeq;
        for (int i = 0; i < 60; ++i) longSeq += "R ";
        CHECK_MSG(!c.runNotation(longSeq) && c.pending() == 0, "notation: it does not fit in the queue");

        // speed: fewer steps = faster turns; it is clamped
        c.setSpeed(8);
        CHECK_MSG(c.speed() == 8, "speed: it is applied");
        c.setSpeed(1);
        CHECK_MSG(c.speed() == Rubik::MIN_STEPS, "speed: it has a minimum");
        c.setSpeed(1000);
        CHECK_MSG(c.speed() == Rubik::MAX_STEPS, "speed: it has a maximum");
        c.setSpeed(6);
        c.manualTurn(cube::Move(cube::Face::L, 1));
        int steps = 0;
        while ((c.primary().busy() || c.pending() > 0 || steps == 0) && steps < 100) {
            c.advance();
            ++steps;
        }
        CHECK_MSG(steps <= 9, "speed: a turn at 6 steps finishes quickly");
        c.manualTurn(cube::Move(cube::Face::L, 3));
        until_rest(c);
        CHECK_MSG(c.primary().state() == expected,
                  "speed: smoothing does not alter the final state (L and L' cancel out)");

        // step by step: the first press computes, the following ones execute one move each
        c.setSpeed(15);
        CHECK_MSG(c.stepsRemaining() == 0 && !c.hint(), "step by step: no plan at the start");
        c.nextStep();
        int n = 0;
        while (c.solverActive() && n++ < 2000000) {
            c.probe();
            std::this_thread::yield();
        }
        CHECK_MSG(c.stepsRemaining() == 3 && c.hint() && *c.hint() == inverseScramble[0] && c.pending() == 0 &&
                      !c.primary().busy(),
                  "step by step: the first press leaves a 3-step plan WITHOUT executing it");
        CHECK_MSG(msg.contains("Press S"), "step by step: it says how to continue");
        c.nextStep();
        c.nextStep();   // ignored while turning (one step at a time)
        CHECK_MSG(c.pending() == 1, "step by step: one press = one move");
        until_rest(c);
        CHECK_MSG(c.stepsRemaining() == 2 && c.hint() && *c.hint() == inverseScramble[1],
                  "step by step: the plan advances after the turn finishes");
        c.manualTurn(cube::Move(cube::Face::D, 1));   // the player leaves the plan
        until_rest(c);
        CHECK_MSG(c.stepsRemaining() == 0 && !c.hint(),
                  "step by step: if the cube changes some other way, the plan is no longer valid");
        c.manualTurn(cube::Move(cube::Face::D, 3));
        until_rest(c);
        for (int i = 0; i < 40 && !c.primary().state().solved(); ++i) {
            c.nextStep();
            int w = 0;
            while (c.solverActive() && w++ < 2000000) {
                c.probe();
                std::this_thread::yield();
            }
            until_rest(c);
        }
        CHECK_MSG(c.primary().state().solved(), "step by step: pressing S until the end solves the cube");
        CHECK_MSG(c.stepsRemaining() == 0, "step by step: no plan is left at the end");
    }

    SUBCASE("stopwatch and move counter") {
        resetGL();
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        const std::vector<cube::Move> scramble = {cube::Move(cube::Face::R, 1), cube::Move(cube::Face::U, 1)};
        CHECK_MSG(!c.stopwatchActive() && c.movesMade() == 0 && c.timeStopwatch() == 0.0f,
                  "stopwatch: stopped at the start");
        c.scramble(scramble);
        until_rest(c);
        CHECK_MSG(!c.stopwatchActive() && c.movesMade() == 0,
                  "stopwatch: the scramble neither starts the stopwatch nor counts as a player move");
        c.manualTurn(cube::Move(cube::Face::U, 3));
        c.advance();
        CHECK_MSG(c.stopwatchActive() && c.workPending(),
                  "stopwatch: starts with the player's first turn and keeps the logic running");
        until_rest(c);
        c.manualTurn(cube::Move(cube::Face::R, 3));
        for (int i = 0; i < 400 && (c.stopwatchActive() || i == 0); ++i) c.advance();
        CHECK_MSG(!c.stopwatchActive() && c.primary().state().solved() && c.movesMade() == 2 &&
                      c.timeStopwatch() > 0.0f,
                  "stopwatch: stops on solving and counts 2 moves");
        CHECK_MSG(msg.contains("Solved in 2 moves"), "stopwatch: reports the result");
    }

    // ---- Lowest point of the cubes (so the ground does not cut through them) ----
    SUBCASE("Lowest point of the cubes (so the ground does not cut through them)") {
        resetGL();
        Rubik r(glm::vec3(0), 1.0f, 0.0f, 3, 4);
        float lowestCenter = 1e30f;
        for (std::size_t i = 0; i < 27; ++i) lowestCenter = std::min(lowestCenter, r.piece(i)->center_cube.y);
        CHECK_MSG(r.minY() < lowestCenter - 1.0f && r.minY() > lowestCenter - 1.5f,
                  "Rubik::minY: the lowest piece minus the half-diagonal of a piece (1.3 x edge)");
        const float before = r.minY();
        r.Expand(0.5f);
        CHECK_MSG(r.minY() < before - 0.4f, "Rubik::minY: expanding the pieces lowers the lowest point");
        const float after = r.minY();
        r.move(glm::vec3(0.0f, -3.0f, 0.0f));
        CHECK_MSG(std::fabs(r.minY() - (after - 3.0f)) < 1e-4f,
                  "Rubik::minY: moving the cube down, the lowest point follows it exactly");
        RubikN n2(2, 3, 4);
        RubikN n5(5, 3, 4);
        CHECK_MSG(std::fabs(n2.minY() - (-0.9f - 0.87f * 1.8f)) < 1e-4f &&
                      std::fabs(n5.minY() - (-1.44f - 0.87f * 0.72f)) < 1e-4f,
                  "RubikN::minY: lowest piece minus the half-diagonal, for 2x2 and 5x5");
    }

    // ---- NxN cubes (2x2, 4x4, 5x5): resources, exact animation, controller and 2x2 solver ----
    SUBCASE("NxN cubes (2x2, 4x4, 5x5): resources, exact animation, controller and 2x2 solver") {
        const int visibleN[] = {0, 0, 8, 26, 56, 98};
        for (int n : {2, 3, 4, 5}) {
            resetGL();
            {
                RubikN r(n, 3, 4);
                CHECK_MSG(static_cast<int>(r.visiblePieceCount()) == visibleN[n] &&
                              liveWithoutRelease() == visibleN[n] * IDS_PER_CUBIE,
                          "RubikN: one piece per visible sticker, with 7 OpenGL ids each");
            }
            CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0 && releasesForeign == 0,
                      "RubikN: destroying it releases everything exactly once");
        }
        // rebuild is transactional: if it fails midway the previous cube is untouched and no resources are left over
        resetGL();
        {
            RubikN r(2, 3, 4);
            const int base = liveWithoutRelease();
            generations = 0;
            failInGeneration = 5;
            bool threw = false;
            try {
                r.rebuild(4);
            } catch (const std::bad_alloc&) { threw = true; }
            failInGeneration = 0;
            CHECK_MSG(
                threw && r.n() == 2 && liveWithoutRelease() == base && r.visiblePieceCount() == 8,
                "RubikN: rebuilding with a failure midway keeps the previous cube and leaves no resources behind");
            r.rebuild(5);
            CHECK_MSG(r.n() == 5 && r.visiblePieceCount() == 98 && liveWithoutRelease() == 98 * IDS_PER_CUBIE,
                      "RubikN: rebuilding changes the size and releases the previous cube");
        }
        CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0,
                  "RubikN: after rebuilding and destroying nothing is left");

        // Animation: rigid piece during the turn and EXACT matrices at the end (no drift), also after many turns
        resetGL();
        {
            RubikN r(4, 3, 4);
            const float step = r.step();
            auto exact = [&](const RubikN& rr) {
                bool ok = true;
                for (std::size_t i = 0; i < rr.model().pieces().size(); ++i) {
                    const Cubie* c = rr.cubie(i);
                    const cube_n::Piece& p = rr.model().pieces()[i];
                    if (!c) continue;
                    const glm::vec3 expected = glm::vec3(static_cast<float>(p.pos[0]), static_cast<float>(p.pos[1]),
                                                         static_cast<float>(p.pos[2])) *
                                               (step * 0.5f);
                    const glm::vec3 c0 = glm::vec3(static_cast<float>(p.pos0[0]), static_cast<float>(p.pos0[1]),
                                                   static_cast<float>(p.pos0[2])) *
                                         (step * 0.5f);
                    if (glm::length(c->center_cube - expected) > 1e-5f) ok = false;
                    if (glm::length(glm::vec3(c->model * glm::vec4(c0, 1.0f)) - expected) > 1e-5f) ok = false;
                    for (int col = 0; col < 3; ++col)
                        for (int f = 0; f < 3; ++f) {
                            const float v = c->model[col][f];
                            if (v != 0.0f && v != 1.0f && v != -1.0f) ok = false;   // exact rotation: only -1, 0 or 1
                        }
                }
                return ok;
            };
            CHECK_MSG(exact(r), "RubikN: a newly created cube has exact matrices");
            const cube_n::Turn g{1, 2, 3};
            CHECK_MSG(r.startTurn(g, 15) && r.busy() && !r.startTurn(cube_n::Turn{0, 0, 1}, 15),
                      "RubikN: a turn in progress prevents starting another");
            for (int i = 0; i < 7; ++i) r.advance();
            bool rigid = true;
            const std::vector<int> layer = r.model().layerPieces(g.axis, g.layer);
            for (int i : layer) {   // at half a turn each piece of the layer follows its distance from the axis
                const cube_n::Piece& p = r.model().pieces()[static_cast<std::size_t>(i)];
                const Cubie* cb = r.cubie(static_cast<std::size_t>(i));
                if (!cb) continue;   // interior piece: not drawn
                const glm::vec3 c = cb->center_cube;
                const glm::vec3 c0 =
                    glm::vec3(static_cast<float>(p.pos[0]), 0.0f, static_cast<float>(p.pos[2])) * (step * 0.5f);
                if (std::fabs(std::sqrt(c.x * c.x + c.z * c.z) - glm::length(c0)) > 1e-4f ||
                    std::fabs(c.y - static_cast<float>(p.pos[1]) * step * 0.5f) > 1e-4f)
                    rigid = false;
            }
            CHECK_MSG(rigid, "RubikN: during the turn the pieces of the layer keep their distance from the axis");
            int steps = 7;
            bool finished = false;
            while (r.busy() && steps < 100) {
                finished = r.advance();
                ++steps;
            }
            CHECK_MSG(finished && steps == 15 && exact(r),
                      "RubikN: the turn lasts exactly the requested steps and ends with exact matrices");
            std::mt19937 gen(5);
            const std::vector<cube_n::Turn> scramble = cube_n::random_scramble(4, 60, gen);
            for (const cube_n::Turn& m : scramble) {
                r.startTurn(m, 6);
                while (r.busy()) r.advance();
            }
            CHECK_MSG(exact(r), "RubikN: after 60 animated turns the matrices are still exact (no drift)");
            for (std::size_t i = scramble.size(); i-- > 0;) r.turnInstantly(scramble[i].inverse());
            r.turnInstantly(g.inverse());
            CHECK_MSG(exact(r) && r.model() == cube_n::Cube(4),
                      "RubikN: turnInstantly with the inverses returns the solved cube with exact matrices");
        }

        // NxN mode controller
        auto restN = [](ControllerN& c, int limit = 20000) {
            int n = 0;
            while (!c.idle() && n++ < limit) c.advance();
            return n < limit;
        };
        auto waitSolver = []() {
            int n = 0;
            while (!solver2x2::is_ready() && n++ < 600000) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            return solver2x2::is_ready();
        };
        resetGL();
        {
            Messages msg;
            ControllerN c(2, 3, 4, msg.channel());
            CHECK_MSG(c.size() == 2 && c.idle() && c.solved() && c.movesMade() == 0 && !c.stopwatchActive(),
                      "ControllerN: starts solved, free and with the counters at zero");
            CHECK_MSG(!c.runNotation("R Q") && c.pending() == 0 && msg.contains("Invalid notation"),
                      "ControllerN: an invalid element rejects the whole sequence");
            CHECK_MSG(!c.runNotation("3R") && !c.runNotation("   ") && c.pending() == 0,
                      "ControllerN: a layer that does not exist or empty text do nothing");
            CHECK_MSG(c.runNotation("R U F2") && c.pending() == 3,
                      "ControllerN: a valid sequence is accepted completely");
            CHECK_MSG(restN(c) && c.movesMade() == 3 && c.history().size() == 3,
                      "ControllerN: it is executed, counted and recorded in the history");
            cube_n::Cube expected(2);
            const std::optional<std::vector<cube_n::Turn>> sequence =
                cube_n::parse_notation(2, "R U F2");   // (do not iterate over a temporary)
            for (const cube_n::Turn& g : *sequence) expected.turn(g);
            CHECK_MSG(c.cube().model() == expected, "ControllerN: the state matches the logical model");
            c.undo();
            c.undo();
            CHECK_MSG(restN(c) && c.history().size() == 1 && c.redoable() == 2,
                      "ControllerN: undo twice in a row (resolved as it executes)");
            c.redo();
            CHECK_MSG(restN(c) && c.history().size() == 2 && c.redoable() == 1, "ControllerN: redo");
            c.manualTurn(cube_n::Turn{0, 0, 1});
            restN(c);
            CHECK_MSG(c.redoable() == 0, "ControllerN: a new turn invalidates what is redoable");
            for (int i = 0; i < 4; ++i) { c.undo(); }
            restN(c);
            msg.clear();
            c.undo();
            restN(c);
            CHECK_MSG(c.solved() && msg.contains("Nothing to undo"),
                      "ControllerN: undoing everything returns the cube to solved and warns when nothing is left");
            msg.clear();
            for (int i = 0; i < 60; ++i) c.manualTurn(cube_n::Turn{1, 1, 1});
            CHECK_MSG(c.pending() == ControllerN::MAX_PENDING && msg.contains("Turn queue full"),
                      "ControllerN: the manual turn queue fills up at 50");
            restN(c);
            c.setSpeed(1);
            CHECK_MSG(c.speed() == Rubik::MIN_STEPS, "ControllerN: speed has a minimum");
            c.setSpeed(1000);
            CHECK_MSG(c.speed() == Rubik::MAX_STEPS, "ControllerN: speed has a maximum");
            c.setSpeed(6);
            c.manualTurn(cube_n::Turn{2, 0, 1});
            int steps = 0;
            while (!c.idle() || steps == 0) {
                c.advance();
                if (++steps > 100) break;
            }
            CHECK_MSG(steps <= 8, "ControllerN: a turn at 6 steps finishes quickly");
        }
        resetGL();
        {   // stopwatch: starts with the player's first turn after a scramble and stops on solving
            Messages msg;
            ControllerN c(2, 3, 4, msg.channel());
            const cube_n::Turn scramble{1, 1, 3}, turn{1, 1, 1};
            CHECK_MSG(c.scramble({scramble}) && !c.stopwatchActive() && c.pending() == 1,
                      "ControllerN: scrambling queues the scramble without starting the stopwatch");
            restN(c);
            CHECK_MSG(!c.scramble({cube_n::Turn{9, 0, 1}}) && c.pending() == 0,
                      "ControllerN: an invalid scramble is rejected (with the cube free) without queuing anything");
            CHECK_MSG(!c.stopwatchActive() && c.movesMade() == 0 && !c.solved() && c.history().empty(),
                      "ControllerN: the scramble neither counts as a move nor can be undone");
            c.manualTurn(turn);
            c.advance();
            CHECK_MSG(c.stopwatchActive() && c.workPending(),
                      "ControllerN: the player's first turn starts the stopwatch and keeps the logic running");
            restN(c);
            CHECK_MSG(!c.stopwatchActive() && c.solved() && c.movesMade() == 1 && c.timeStopwatch() > 0.0f &&
                          msg.contains("Solved in 1 move and"),
                      "ControllerN: stops on solving and reports it");
            CHECK_MSG(!c.scramble({cube_n::Turn{9, 0, 1}}),
                      "ControllerN: a scramble with an invalid turn is rejected entirely");
        }
        resetGL();
        {   // 2x2 solver: all at once and step by step
            Messages msg;
            ControllerN c(2, 3, 4, msg.channel());
            CHECK_MSG(waitSolver(), "ControllerN: the 2x2 solver table finishes preparing");
            std::mt19937 gen(11);
            CHECK_MSG(c.hasSolver() && c.solverReady() && c.scramble(cube_n::random_scramble(2, 12, gen)),
                      "ControllerN: 2x2 with solver and scramble accepted");
            restN(c);
            CHECK_MSG(!c.solved(), "ControllerN: after the scramble the 2x2 is not solved");
            c.solve();
            CHECK_MSG(restN(c) && c.solved() && c.history().empty(),
                      "ControllerN: solving solves it and empties the history");
            for (int round = 0; round < 5; ++round) {
                c.scramble(cube_n::random_scramble(2, 10 + round, gen));
                restN(c);
                c.solve();
                restN(c);
                if (!c.solved()) {
                    CHECK_MSG(false, "ControllerN: 5 rounds of scrambling and solving");
                    break;
                }
            }
            // step by step
            c.scramble(cube_n::random_scramble(2, 14, gen));
            restN(c);
            CHECK_MSG(c.stepsRemaining() == 0 && !c.hint(), "ControllerN: no plan at the start");
            msg.clear();
            c.nextStep();
            const std::size_t planSteps = c.stepsRemaining();
            CHECK_MSG(planSteps >= 1 && c.hint() && c.pending() == 0 && !c.cube().busy() && msg.contains("Press S"),
                      "ControllerN: the first press leaves the plan WITHOUT executing it");
            c.nextStep();
            CHECK_MSG(c.pending() == 1, "ControllerN: one press = one turn");
            restN(c);
            CHECK_MSG(c.stepsRemaining() == planSteps - 1, "ControllerN: the plan advances one step");
            c.manualTurn(cube_n::Turn{0, 0, 1});   // the player leaves the plan
            restN(c);
            CHECK_MSG(c.stepsRemaining() == 0 && !c.hint(),
                      "ControllerN: if the cube changes some other way the plan is no longer valid");
            for (int i = 0; i < 30 && !c.solved(); ++i) {
                c.nextStep();
                restN(c);
            }
            CHECK_MSG(c.solved() && c.stepsRemaining() == 0, "ControllerN: pressing S until the end solves the cube");
            msg.clear();
            c.nextStep();
            CHECK_MSG(msg.contains("already solved"),
                      "ControllerN: with the cube solved it warns instead of computing");
        }
        resetGL();
        {   // 4x4 and 5x5: free mode, no solver
            Messages msg;
            ControllerN c(4, 3, 4, msg.channel());
            CHECK_MSG(c.size() == 4 && !c.hasSolver() && c.solverReady(), "ControllerN: the 4x4 has no solver");
            CHECK_MSG(c.runNotation("2R 3U' F") && !c.runNotation("5R"),
                      "ControllerN: 4x4 notation accepts inner layers and rejects the ones that do not exist");
            restN(c);
            msg.clear();
            c.solve();
            CHECK_MSG(c.pending() == 0 && msg.contains("has no solver"),
                      "ControllerN: solving a 4x4 does nothing and says so");
            c.nextStep();
            CHECK_MSG(c.stepsRemaining() == 0 && c.pending() == 0,
                      "ControllerN: step by step does not exist on the 4x4 either");
            CHECK_MSG(c.scrambleRandom() && c.pending() == static_cast<std::size_t>(cube_n::scramble_turns(4)),
                      "ControllerN: the 4x4 scramble has 40 turns");
            CHECK_MSG(restN(c) && !c.solved() && c.history().empty() && c.movesMade() == 0,
                      "ControllerN: after scrambling the 4x4 it is not solved and the scramble cannot be undone");
            c.reset(5);
            CHECK_MSG(c.size() == 5 && c.solved() && c.pending() == 0 && c.cube().visiblePieceCount() == 98,
                      "ControllerN: reset switches to the solved 5x5");
            for (int i = 0; i < 3; ++i) c.manualTurn(cube_n::Turn{0, 2, 1});   // the middle layer of the 5x5 also turns
            restN(c);
            CHECK_MSG(c.movesMade() == 3 && c.history().size() == 3, "ControllerN: the middle layer of the 5x5 turns");
            c.reset(2);
            CHECK_MSG(c.size() == 2 && c.movesMade() == 0 && c.history().empty() && !c.stopwatchActive(),
                      "ControllerN: reset discards the history and counters");
        }
        CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0 && releasesForeign == 0,
                  "ControllerN: at the end no OpenGL resource is left alive");
    }

    // ---- Scramble ----
    SUBCASE("Scramble") {
        resetGL();
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        const std::vector<cube::Move> scramble = {cube::Move(cube::Face::R, 1), cube::Move(cube::Face::U, 2),
                                                  cube::Move(cube::Face::F, 3)};
        CHECK_MSG(c.scramble(scramble) && c.history().size() == 3 && c.primary().busy(),
                  "scramble: accepted completely with the cube free");
        CHECK_MSG(!c.scramble(scramble) && c.history().size() == 3,
                  "scramble: with the cube busy it is rejected and nothing changes");
        CHECK_MSG(until_rest(c) && c.primary().state().generation() == 3, "scramble: it is executed entirely");
    }

    // ---- Atomic reset of the 20 cubes and of the scene ----
    SUBCASE("Atomic reset of the 20 cubes and of the scene") {
        resetGL();
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        c.scramble({cube::Move(cube::Face::R, 1), cube::Move(cube::Face::U, 1)});
        until_rest(c);
        c.manualTurn(cube::Move(cube::Face::B, 1));
        const int base = liveWithoutRelease();
        const size_t hist = c.history().size();
        const std::uint64_t ver = c.primary().version();
        for (int k : {1, 100, 800, 1620}) {   // 81 GL generations per cube: 1620 in total
            generations = 0;
            failInGeneration = k;
            bool threw = false;
            try {
                c.resetAll(0.2f);
            } catch (const std::bad_alloc&) { threw = true; }
            failInGeneration = 0;
            std::string m = "scene reset with failure in generation " + std::to_string(k) + ": ";
            CHECK_MSG(threw, (m + "it propagates").c_str());
            CHECK_MSG(c.history().size() == hist && c.pending() == 1 && c.separation() == 0.0f &&
                          c.primary().version() == ver,
                      (m + "history, queue, separation and cube intact").c_str());
            CHECK_MSG(liveWithoutRelease() == base, (m + "no leaks").c_str());
        }
        c.resetAll(0.2f);
        CHECK_MSG(c.history().empty() && c.pending() == 0 && c.separation() == 0.2f && c.primary().state().solved() &&
                      c.expansionLevel() == CubeController::INITIAL_LEVEL,
                  "successful scene reset: everything restored");
        CHECK_MSG(liveWithoutRelease() == base && releasesDouble == 0,
                  "successful reset: same pieces alive and none released twice");
        c.collapse();
        c.expand();
        c.expand();
        CHECK_MSG(c.expansionLevel() == CubeController::INITIAL_LEVEL + 1 && std::fabs(c.netExpansion() - 0.1f) < 1e-5f,
                  "expand/collapse: the level and the net expansion accumulate");
        CHECK_MSG(c.toggleSeparation() && c.separation() == 0.05f,
                  "space: with the cube free it toggles the separation and resets (0.2 -> 0.05)");
        c.manualTurn(cube::Move(cube::Face::R, 1));
        CHECK_MSG(!c.toggleSeparation() && c.separation() == 0.05f, "space: with pending turns it does nothing");
    }

    // ---- Choreographies: exclusive flags, visible cubes, atomic failure when resetting copies ----
    SUBCASE("Choreographies: exclusive flags, visible cubes, atomic failure when resetting copies") {
        resetGL();
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        const auto visible = [&]() {
            int n = 0;
            c.forEachVisible([&](const Rubik&) { ++n; });
            return n;
        };
        CHECK_MSG(visible() == 1 && !c.choreographies().anyActive(),
                  "choreographies: at rest only the main cube is drawn");
        c.toggleSnake();
        CHECK_MSG(c.choreographies().snake() && !c.choreographies().expansion() && visible() == 20 && c.workPending(),
                  "key 1: activates snake (20 visible cubes)");
        c.toggleExpansion();
        CHECK_MSG(c.choreographies().expansion() && !c.choreographies().snake() && visible() == 17,
                  "key 3: replaces 1 (17 visible cubes)");
        c.toggleBreathing();
        CHECK_MSG(c.choreographies().breathing() && c.choreographies().expansion(), "key 2: combines with the others");
        for (int i = 0; i < 30; ++i) c.advance();
        const glm::vec3 center0 = c.cube(0).centerCurrent();
        CHECK_MSG(glm::length(center0) > 0.0f || glm::length(c.cube(5).centerCurrent()) > 0.0f,
                  "the choreographies move the cubes");
        c.toggleExpansion();
        CHECK_MSG(!c.choreographies().expansion() && glm::length(c.primary().centerCurrent()) < 1e-4f,
                  "turning off 3 returns the main cube to its place");
        c.toggleBreathing();
        // failure when resetting copies: the flags do not change
        const int base = liveWithoutRelease();
        generations = 0;
        failInGeneration = 300;
        bool threw = false;
        try {
            c.toggleSnake();
        } catch (const std::bad_alloc&) { threw = true; }
        failInGeneration = 0;
        CHECK_MSG(threw && !c.choreographies().snake() && !c.choreographies().expansion() &&
                      liveWithoutRelease() == base,
                  "key 1 with a failure while preparing the copies: no flag changes and nothing leaks");
    }

    // ---- Solver (injected): success, stale or wrong results and each error state ----
    SUBCASE("Solver (injected): success, stale or wrong results and each error state") {
        resetGL();
        Messages msg;
        std::atomic<int> mode(0);   // what the fake solver returns
        std::vector<std::string> correctSolution;
        std::vector<cube::Move> correctTypedSolution;
        std::atomic<bool> hold(false);
        auto solve = [&](const std::string&, const CancelRequest& cancel) {
            while (hold.load() && !cancel.cancelled()) std::this_thread::yield();
            SolveResult r;
            switch (mode.load()) {
            case 0:
                r.status = SolutionStatus::Success;
                r.moves = correctSolution;
                break;
            case 1:
                r.status = SolutionStatus::Success;
                r.moves = {"R", "Q"};
                break;   // invalid move
            case 2:
                r.status = SolutionStatus::Success;
                r.moves = {"U", "U"};
                break;   // does not solve
            case 3:
                r.status = SolutionStatus::TimedOut;
                break;
            case 4:
                r.status = SolutionStatus::DepthLimit;
                break;
            case 5:
                r.status = SolutionStatus::InvalidCube;
                break;
            case 6:
                r.status = SolutionStatus::InternalError;
                break;
            case 7:
                r.status = SolutionStatus::Cancelled;
                break;
            case 8:
                r.status = SolutionStatus::Solved;
                break;
            case 9:
                throw std::runtime_error("solver thread failure");
            case 10:
                r.status = SolutionStatus::Success;
                r.typed_moves = correctTypedSolution;
                break;   // only 'typed_moves', no text
            }
            return r;
        };
        CubeController c(create_cubes(20), msg.channel(), solve);
        const std::vector<cube::Move> scramble = {cube::Move(cube::Face::R, 1), cube::Move(cube::Face::U, 1),
                                                  cube::Move(cube::Face::F, 2), cube::Move(cube::Face::L, 3)};
        const auto prepare = [&]() {   // scrambled cube at rest
            c.scramble(scramble);
            until_rest(c);
            correctSolution = inverse(scramble);
            correctTypedSolution = cube::parse_sequence(correctSolution).value();
        };
        const auto wait_result = [&]() {
            int n = 0;
            while (c.solverActive() && n++ < 2000000) {
                c.probe();
                std::this_thread::yield();
            }
            return n < 2000000;
        };

        c.solve();
        CHECK_MSG(msg.contains("already solved") && !c.solverActive(),
                  "solver: with the cube solved no computation is started");
        msg.clear();

        prepare();
        const cube::CubeState scrambled = c.primary().state();
        const size_t hist = c.history().size();
        // states that must NOT touch anything
        const int cases[] = {1, 2, 3, 4, 5, 6, 7, 9};
        const char* expectedMsg[] = {"invalid",  "does not solve",        "in time",   "depth",
                                     "rejected", "Internal solver error", "cancelled", "Error computing"};
        for (int i = 0; i < 8; ++i) {
            mode = cases[i];
            msg.clear();
            c.solve();
            CHECK_MSG(c.solverActive(), "solver: the computation starts in the background");
            CHECK_MSG(wait_result(), "solver: the result arrives");
            CHECK_MSG(msg.contains(expectedMsg[i]),
                      (std::string("solver: message for case ") + expectedMsg[i]).c_str());
            CHECK_MSG(c.primary().state() == scrambled && c.history().size() == hist && !c.primary().busy(),
                      (std::string("solver: the state, history and queues are kept: ") + expectedMsg[i]).c_str());
        }
        // stale result: the cube changes while computing
        {
            mode = 0;
            hold = true;
            msg.clear();
            c.solve();
            CHECK_MSG(c.solverActive(), "solver: computation held");
            c.manualTurn(cube::Move(cube::Face::B, 1));   // ignored while computing
            CHECK_MSG(c.pending() == 0, "solver: manual turns are ignored while computing");
            c.primary().enqueueScramble(T({"D"}));   // the cube changes some other way (new version)
            while (c.primary().busy()) c.primary().Moves();
            hold = false;
            CHECK_MSG(wait_result(), "solver: the stale result arrives");
            CHECK_MSG(msg.contains("stale") && c.primary().movesInQueue() == 0,
                      "solver: a stale result is discarded and nothing is queued");
            // undo the "external" change to keep testing
            c.primary().enqueueScramble(T({"D'"}));
            while (c.primary().busy()) c.primary().Moves();
        }
        // success: the solution is queued, executed and the cube ends up solved; the history is cleared
        {
            mode = 0;
            hold = false;
            msg.clear();
            c.solve();
            CHECK_MSG(wait_result(), "solver: the solution arrives");
            CHECK_MSG(msg.contains("Solution of 4 moves") && c.primary().busy(),
                      "solver: a valid solution is accepted and queued");
            CHECK_MSG(c.history().empty(), "solver: the history is cleared only when the solution is accepted");
            CHECK_MSG(until_rest(c) && c.primary().state().solved(),
                      "solver: executing the solution leaves the logical state solved");
        }
        // result with ONLY 'typed_moves' (no text): the controller uses the typed ones and the cube ends up solved just
        // the same
        {
            prepare();
            mode = 10;
            hold = false;
            msg.clear();
            c.solve();
            CHECK_MSG(wait_result(), "solver (typed): the solution arrives");
            CHECK_MSG(msg.contains("Solution of 4 moves") && c.primary().busy(),
                      "solver (typed): a solution that only carries typed moves is accepted");
            CHECK_MSG(until_rest(c) && c.primary().state().solved(),
                      "solver (typed): the logical state ends up solved");
            mode = 0;
        }
        // Solved returned by the solver on an unsolved cube: the history is cleared (the solver asserts it is solved)
        // shutdown during computation: it is cancelled BEFORE waiting and does not hang
        {
            prepare();
            hold = true;
            mode = 0;
            c.solve();
            CHECK_MSG(c.solverActive(), "shutdown: computation in progress");
            c.close();   // cancels and waits: the fake solver ends when it sees the cancellation
            CHECK_MSG(!c.solverActive(), "shutdown: close() cancels and waits for the thread without abandoning it");
        }
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0,
              "controller with solver: nothing is left alive at the end");
    // ---- Lighting in the controller: the commands take effect and the orbit keeps the loop awake ----
    SUBCASE("Lighting in the controller: the commands take effect and the orbit keeps the loop awake") {
        resetGL();
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        CHECK_MSG(
            c.light().on() && c.light().mode() == Light::Mode::Fix && !c.workPending(),
            "light: on and fixed by default; at rest the controller does not ask to keep advancing (the app sleeps)");
        c.nextModeLight();   // Flashlight
        CHECK_MSG(c.light().mode() == Light::Mode::Flashlight && !c.workPending(),
                  "light: the flashlight does not require animating");
        c.nextModeLight();   // Orbit
        CHECK_MSG(c.light().mode() == Light::Mode::Orbit && c.workPending(),
                  "light: the orbit DOES require continuing to advance at 60 steps per second");
        const float a0 = c.light().angle();
        for (int i = 0; i < 30; ++i) c.advance();
        CHECK_MSG(c.light().angle() > a0, "light: advance() moves the orbit");
        const float expected = Light::SPEED * 30.0f / 60.0f;
        CHECK_MSG(std::fabs((c.light().angle() - a0) - expected) < 1e-3f,
                  "light: 30 steps of 1/60 s advance exactly SPEED * 0.5 s");
        c.toggleLight();
        CHECK_MSG(!c.light().on() && !c.workPending(), "light off: it stops requiring animation");
        const float frozen = c.light().angle();
        for (int i = 0; i < 30; ++i) c.advance();
        CHECK_MSG(c.light().angle() == frozen, "light off: the orbit does not advance");
        c.toggleLight();
        c.nextColorLight();
        CHECK_MSG(c.light().on() && c.light().colorIndex() == 1, "light: V changes the color");
        // the light does not interfere with the cube: a turn follows its normal course with the orbit active
        c.manualTurn(cube::Move(cube::Face::R, 1));
        for (int i = 0; i < 600 && (c.primary().busy() || c.pending() > 0 || i == 0); ++i) c.advance();
        CHECK_MSG(!c.primary().busy() && c.pending() == 0,
                  "light: with the orbit active the turns finish just the same");
    }
    // Two lights, selection with TAB, manual movement and options B / H / G in the controller
    SUBCASE("Two lights, selection with TAB, manual movement and options B / H / G in the controller") {
        Messages msg;
        CubeController c(create_cubes(20), msg.channel());
        const glm::vec3 camera(0.0f, 0.0f, 8.0f);
        CHECK_MSG(c.lighting().active() == 1 && c.lighting().selection() == 0,
                  "lights: starts with one active light and the first one selected");
        // K / L / V act on the SELECTED light
        c.nextLight();
        CHECK_MSG(c.lighting().selection() == 1 && &c.light() == &c.lighting().light(1),
                  "lights: TAB selects the second");
        c.toggleLight();
        CHECK_MSG(c.lighting().active() == 2 && c.lighting().light(0).on() && c.lighting().light(1).on(),
                  "lights: K turns on the second without touching the first");
        c.nextColorLight();
        CHECK_MSG(c.lighting().light(1).colorIndex() == 3 && c.lighting().light(0).colorIndex() == 0,
                  "lights: V changes only the color of the selected one");
        CHECK_MSG(c.workPending(), "lights: the second is in orbit and on, so animation must continue");
        // manual movement: only moves the selected one and switches it to manual
        const glm::vec3 p0 = c.lighting().light(0).position(glm::vec3(0.0f), camera);
        c.moveLight(glm::vec3(1.0f, 0.0f, 0.0f), 0.1f, camera);
        CHECK_MSG(c.lighting().light(1).mode() == Light::Mode::Manual,
                  "lights: moving switches the selected one to manual");
        CHECK_MSG(c.lighting().light(0).position(glm::vec3(0.0f), camera) == p0,
                  "lights: moving does not touch the other light");
        CHECK_MSG(!c.lighting().animated(),
                  "lights: with one manual and the other fixed there is no animation (the app can sleep)");
        CHECK_MSG(!c.workPending(),
                  "lights: with no animation or turns, the controller does not ask to keep advancing");
        const glm::vec3 before = c.lighting().light(1).position(glm::vec3(0.0f), camera);
        c.moveLight(glm::vec3(1.0f, 0.0f, 0.0f), 0.2f, camera);
        const glm::vec3 after = c.lighting().light(1).position(glm::vec3(0.0f), camera);
        CHECK_MSG(std::fabs((after.x - before.x) - Light::MANUAL_SPEED * 0.2f) < 1e-4f && after.y == before.y &&
                      after.z == before.z,
                  "lights: 0.2 s with the key held moves MANUAL_SPEED * 0.2 only on that axis");
        c.moveLight(glm::vec3(0.0f), 1.0f, camera);
        CHECK_MSG(c.lighting().light(1).position(glm::vec3(0.0f), camera) == after,
                  "lights: with no direction it does not move");
        // global options
        c.toggleShadows();
        c.toggleBevel();
        c.toggleAttenuation();
        CHECK_MSG(!c.lighting().shadows() && !c.lighting().bevel() && !c.lighting().attenuation(),
                  "lights: B, H and G toggle shadows, bevel and attenuation");
        // the lighting does not get in the way of the rest: a turn finishes just the same
        c.manualTurn(cube::Move(cube::Face::U, 1));
        for (int i = 0; i < 600 && (c.primary().busy() || c.pending() > 0 || i == 0); ++i) c.advance();
        CHECK_MSG(!c.primary().busy() && c.pending() == 0, "lights: with two lights the turns finish just the same");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "lighting: nothing is left alive");
}

// ---------------------------------------------------------------------------------------------
// Camera framing with the REAL choreographies (fake OpenGL, no window): the projected bounds of what is drawn must stay
// inside the view in every phase of snake, breathing and expansion, from a clean state and in sequences, for several
// window shapes, HUD insets and directions; and the user's view must come back. Visibility is measured with the
// camera's own projection (framing.h), not inferred from "no GL error" or "the process answers".
namespace {

struct FramingRig {
    std::vector<std::unique_ptr<Rubik>> make() {
        std::vector<std::unique_ptr<Rubik>> c;
        for (int i = 0; i < 20; ++i) c.push_back(std::make_unique<Rubik>(glm::vec3(0), 0.8f, 0.0f, 3, 4));
        return c;
    }
    CubeController controller{make()};
    Camera camera{glm::vec3(0.0f, 0.0f, 8.0f)};
    framing::AutoFrame autoFrame;
    float aspect = 1100.0f / 720.0f, insetLeft = 0.4f;
    int tick = 0, ticksSinceChange = 0, hiddenCubes = 0, outsideView = 0, outsideMargin = 0, primaryLost = 0,
        underHud = 0;
    float worstJump = 0.0f;

    glm::vec3 start{0.0f, 0.0f, 8.0f};
    float travel = 0.0f;   // the farthest the camera got from where the user had it
    void
    look(const glm::vec3& from) {   // a user view: looking at the cube from there (a preset, as the application does)
        camera.LookAt(glm::vec3(0.0f), from);
        start = from;
    }
    // One frame of the application: logic step, then the same inputs Session::updateFraming gives AutoFrame
    void frame() {
        controller.advance();
        framing::SceneView v;
        v.animating = controller.choreographies().anyActive();
        v.aspect = aspect;
        v.primary = {controller.primary().centerCurrent(), controller.primary().radiusCurrent()};
        v.now = controller.sceneSpheres();
        v.insetLeft = insetLeft;   // the HUD columns are on screen at rest too (Session::updateFraming)
        if (v.animating) v.envelope = controller.animationSpheres();
        const glm::vec3 before = camera.Position;
        autoFrame.update(camera, v, 1.0f / 60.0f);
        worstJump = std::max(worstJump, glm::length(camera.Position - before));
        travel = std::max(travel, glm::length(camera.Position - start));
        ++tick;
        ++ticksSinceChange;
        // every drawn cube must be fully inside the view, in this very frame
        for (const framing::Sphere& s : v.now) {
            if (!framing::inside(camera, aspect, s, framing::make_window(0.0f), 0.0f)) ++outsideView;
            // ...and, once the glide had time to arrive, inside the margin and clear of the HUD
            if (v.animating && ticksSinceChange > 150 &&
                !framing::inside(camera, aspect, s, framing::make_window(framing::AutoFrame::MARGIN * 0.5f, insetLeft),
                                 -0.15f))
                ++outsideMargin;
        }
        if (!framing::inside(camera, aspect, v.primary, framing::make_window(0.0f), 0.0f)) ++primaryLost;
        // "Inside the screen" is not "clear of the interface": count the frames in which a drawn cube is under the HUD
        for (const framing::Sphere& s : v.now)
            if (!framing::inside(camera, aspect, s, framing::make_window(0.0f, insetLeft), 0.0f)) {
                ++underHud;
                break;
            }
    }
    void run(int ticks) {
        for (int i = 0; i < ticks; ++i) frame();
    }
    void changed() { ticksSinceChange = 0; }   // an animation was toggled: the framing glides to the new goal
};

}   // namespace

TEST_CASE("camera framing follows the real animations") {
    struct View {
        const char* name;
        glm::vec3 from;
    };
    // The preset views of the application (keys 4..7): front, isometric, top, back
    const View views[] = {{"front", glm::vec3(0.0f, 0.0f, 8.0f)},
                          {"isometric", glm::vec3(5.2f, 4.6f, 5.2f)},
                          {"top", glm::vec3(0.0f, 7.9f, 1.0f)},
                          {"back", glm::vec3(0.0f, 0.0f, -8.0f)}};
    struct Window {
        const char* name;
        float aspect, inset;
    };
    const Window windows[] = {{"initial 1100x720 with HUD", 1100.0f / 720.0f, 0.40f},
                              {"maximized 1920x1040 with HUD", 1920.0f / 1040.0f, 0.24f},
                              {"initial, HUD hidden", 1100.0f / 720.0f, 0.0f},
                              {"ultrawide", 2560.0f / 1080.0f, 0.2f}};

    // --- The dry run the framing relies on matches what the cubes really do ---
    SUBCASE("swept boxes contain every real position and are reached exactly") {
        resetGL();
        for (int combo = 0; combo < 2; ++combo) {   // 0 snake, 1 expansion
            FramingRig r;
            if (combo == 0)
                r.controller.toggleSnake();
            else
                r.controller.toggleExpansion();
            const auto boxes = Choreographies::sweptBoxes(combo == 0, combo == 1, 20);
            std::vector<glm::vec3> low(20, glm::vec3(0.0f)), high(20, glm::vec3(0.0f));
            bool contained = true;
            for (int t = 0; t < 2200; ++t) {
                r.controller.advance();
                for (std::size_t i = 0; i < r.controller.choreographies().visibleCubes(20); ++i) {
                    const glm::vec3 c = r.controller.cube(i).centerCurrent();
                    low[i] = glm::min(low[i], c);
                    high[i] = glm::max(high[i], c);
                    if (glm::any(glm::lessThan(c, boxes[i].low - 1e-3f)) ||
                        glm::any(glm::greaterThan(c, boxes[i].high + 1e-3f)))
                        contained = false;
                }
            }
            bool exact = true;
            for (std::size_t i = 0; i < r.controller.choreographies().visibleCubes(20); ++i)
                if (glm::length(low[i] - boxes[i].low) > 0.05f || glm::length(high[i] - boxes[i].high) > 0.05f)
                    exact = false;
            CHECK_MSG(contained, "swept boxes: no cube ever leaves its box (full run)");
            CHECK_MSG(exact, "swept boxes: every cube reaches the box faces (the box is not larger than needed)");
        }
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "framing: nothing is left alive");

    // --- Each animation alone and in combination, from a clean state, in every window and direction ---
    SUBCASE("each animation from a clean state: windows x directions") {
        struct Case {
            const char* name;
            bool snake, breathing, expansion;
            int ticks;
        };
        const Case cases[] = {{"snake", true, false, false, 1800},
                              {"breathing", false, true, false, 400},
                              {"expansion", false, false, true, 500},
                              {"snake+breathing", true, true, false, 1800},
                              {"expansion+breathing", false, true, true, 500}};
        for (const Window& w : windows)
            for (const View& v : views)
                for (const Case& c : cases) {
                    resetGL();
                    FramingRig r;
                    r.aspect = w.aspect;
                    r.insetLeft = w.inset;
                    r.look(v.from);
                    r.run(240);   // at rest: the layout check moves the cube clear of the HUD column (once)
                    r.start = r.camera.Position;
                    r.worstJump =
                        0.0f;   // the one-time placement clear of the HUD at start is not the animation's glide
                    r.travel = 0.0f;
                    r.changed();
                    const Camera user = r.camera;   // used below to know the direction
                    const int underAtRest = r.underHud;
                    if (c.snake) r.controller.toggleSnake();
                    if (c.expansion) r.controller.toggleExpansion();
                    if (c.breathing) r.controller.toggleBreathing();
                    r.run(c.ticks);
                    const std::string label = std::string(c.name) + " / " + v.name + " / " + w.name;
                    CHECK_MESSAGE(r.outsideView == 0,
                                  label << ": a drawn cube was cut by the view (frames: " << r.outsideView << ")");
                    CHECK_MESSAGE(r.outsideMargin == 0,
                                  label << ": the scene left the margin or went under the HUD (frames: "
                                        << r.outsideMargin << ")");
                    CHECK_MESSAGE(r.primaryLost == 0, label << ": the main cube left the view");
                    // "inside the screen" is not "clear of the interface": no drawn cube is ever under the HUD column
                    // while the animation runs (the layout check at rest had already moved the cube clear)
                    CHECK_MESSAGE(r.underHud == underAtRest,
                                  label << ": a cube went under the HUD during the animation (frames: "
                                        << r.underHud - underAtRest << ")");
                    CHECK_MESSAGE(r.autoFrame.corrections() == 0,
                                  label << ": the safety net had to correct the camera");
                    CHECK_MESSAGE(r.worstJump < 0.05f * r.travel + 0.05f, label << ": the camera jumped " << r.worstJump
                                                                                << " units in one frame (whole way "
                                                                                << r.travel << ")");
                    // stop everything: the user's view comes back and the cube is intact
                    if (r.controller.choreographies().snake()) r.controller.toggleSnake();
                    if (r.controller.choreographies().expansion()) r.controller.toggleExpansion();
                    if (r.controller.choreographies().breathing()) r.controller.toggleBreathing();
                    r.run(400);
                    // The user's view comes back exactly when the cube fits in it. Breathing stopped half way leaves
                    // the pieces apart (a bigger cube): then the cube is framed from the same direction instead.
                    const glm::vec3 center = r.controller.primary().centerCurrent();
                    framing::Sphere cube{center, r.controller.primary().radiusCurrent()};
                    CHECK_MESSAGE(!r.autoFrame.busy(), label << ": the framing did not finish");
                    CHECK_MESSAGE(std::fabs(r.camera.Yaw - user.Yaw) < 1e-3f, label << ": the direction changed");
                    if (framing::inside(user, r.aspect, cube, framing::make_window(0.0f, r.insetLeft), 0.0f)) {
                        CHECK_MESSAGE((glm::length(r.camera.Position - user.Position) < 5e-3f &&
                                       std::fabs(r.camera.Zoom - user.Zoom) < 5e-3f),
                                      label << ": the user's view did not come back exactly");
                    } else {
                        CHECK_MESSAGE(
                            framing::inside(r.camera, r.aspect, cube, framing::make_window(0.0f, r.insetLeft), 0.0f),
                            label << ": the cube is not clear of the HUD in the restored view");
                    }
                    CHECK_MESSAGE(r.camera.Near == NEAR_PLANE,
                                  label << ": the near plane did not return to the default");
                    CHECK_MESSAGE(r.primaryLost == 0, label << ": the main cube left the view while restoring");
                }
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "framing: nothing is left alive");

    // --- Sequences: switching, combining, stopping and restarting, with orbits in between ---
    SUBCASE("sequences of start, switch, combine, stop and restart") {
        for (const Window& w : windows) {
            resetGL();
            FramingRig r;
            r.aspect = w.aspect;
            r.insetLeft = w.inset;
            const std::string label = std::string("sequence / ") + w.name;
            r.controller.toggleSnake();   // 1
            r.run(200);
            r.controller.toggleExpansion();   // 3 replaces 1
            r.changed();
            r.run(60);
            r.controller.toggleBreathing();   // 2 on top
            r.changed();
            r.run(300);
            for (int i = 0; i < 120; ++i) {   // the user orbits while it runs (arrows / drag)
                r.camera.SetAngles(r.camera.Yaw + 0.8f, r.camera.Pitch + 0.15f);
                r.changed();   // the goal moves with the orbit: the margin is only expected once it has settled
                r.frame();
            }
            r.changed();
            r.run(200);
            r.controller.toggleExpansion();   // stop 3 (breathing continues, only the main cube is drawn)
            r.changed();
            r.run(120);
            r.controller.toggleSnake();   // 1 again (clean copies)
            r.changed();
            r.run(500);
            r.controller.toggleSnake();
            r.controller.toggleBreathing();
            r.run(500);
            CHECK_MESSAGE(r.outsideView == 0,
                          label << ": a drawn cube was cut by the view (" << r.outsideView << " frames)");
            CHECK_MESSAGE(r.outsideMargin == 0,
                          label << ": the scene left the margin (" << r.outsideMargin << " frames)");
            CHECK_MESSAGE(r.primaryLost == 0, label << ": the main cube left the view");
            CHECK_MESSAGE(r.autoFrame.corrections() == 0, label << ": the safety net had to correct the camera");
            CHECK_MESSAGE(!r.autoFrame.busy(), label << ": the framing finished");
            // at the end the cube is clear of the HUD column and the camera is at rest, on the user's orbit
            const framing::Sphere cube{r.controller.primary().centerCurrent(), r.controller.primary().radiusCurrent()};
            CHECK_MESSAGE(framing::inside(r.camera, r.aspect, cube, framing::make_window(0.0f, r.insetLeft), 0.0f),
                          label << ": the cube is clear of the HUD after the sequence");
        }
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "framing: nothing is left alive");

    // --- The framing never changes the puzzle ---
    SUBCASE("framing does not touch the cube state or history") {
        resetGL();
        FramingRig r;
        r.controller.manualTurn(cube::Move(cube::Face::R, 1));
        r.controller.manualTurn(cube::Move(cube::Face::U, 3));
        r.run(60);
        const cube::CubeState state = r.controller.primary().state();
        const auto history = r.controller.history().size();
        r.controller.toggleSnake();
        r.run(300);
        r.autoFrame.requestFit();
        r.run(300);
        r.controller.toggleSnake();
        r.run(300);
        r.autoFrame.requestFit();
        r.run(300);
        CHECK_MSG(r.controller.primary().state() == state && r.controller.history().size() == history,
                  "framing: Fit view and the glides leave the state and history of the cube alone");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "framing: nothing is left alive");
}

// ---------------------------------------------------------------------------------------------
// Mouse drag, reproduced as a CONTINUOUS stream exactly as the window delivers it (press, many small cursor moves,
// release) through the same functions the GLFW callbacks call. It checks what a drag does, not only that nothing
// crashes.
TEST_CASE("mouse drag: continuous drag turns one layer or orbits the camera") {
    struct Scene {
        std::vector<std::unique_ptr<Rubik>> make() {
            std::vector<std::unique_ptr<Rubik>> c;
            for (int i = 0; i < 20; ++i) c.push_back(std::make_unique<Rubik>(glm::vec3(0), 0.8f, 0.0f, 3, 4));
            return c;
        }
        CubeController controller{make()};
        Application app;
        Scene() {
            app.controller = &controller;
            app.guideState.screen = guide::Screen::Game;
            app.width = 1100;
            app.height = 720;
        }
        // Where a world point is on the screen (framebuffer pixels, y downwards, as the cursor reports it)
        glm::vec2 pixel(const glm::vec3& world) const {
            const glm::mat4 proj =
                glm::perspective(glm::radians(app.camera.Zoom), static_cast<float>(app.width) / app.height,
                                 app.camera.Near, app.camera.Far);
            const glm::vec3 p =
                glm::project(world, app.camera.GetViewMatrix(), proj, glm::vec4(0, 0, app.width, app.height));
            return glm::vec2(p.x, app.height - p.y);
        }
        static mouse_drag::Cursor at(const glm::vec2& p) { return {p, p}; }
        void restUntilIdle() {
            for (int i = 0; i < 3000 && (controller.workPending() || !controller.idle()); ++i) controller.advance();
        }
    };
    // Scene axes: F=+X, R=+Y, U=+Z. The default camera (on +Z) looks down on the U face, so screen x is the F-B axis.
    // A sticker of the U face on the R side (y = +1.2, pieces 1.2 apart), dragged along x, turns the R layer.
    const glm::vec3 stickerOnUFaceRSide(0.0f, 1.2f, 1.8f);

    SUBCASE("a continuous drag on a sticker queues exactly one turn of the right layer, and the opposite drag the "
            "inverse") {
        resetGL();
        std::vector<cube::Move> turns;
        for (int direction : {+1, -1}) {
            Scene sc;
            const glm::vec2 start = sc.pixel(stickerOnUFaceRSide);
            mouse_drag::press(sc.app, Scene::at(start), false);
            CHECK_MSG(sc.app.mouseMode == Application::MouseMode::Layer && sc.app.hit.has,
                      "drag: pressing on a sticker of a cube at rest starts a layer drag");
            int queuedAfter = -1;
            for (int i = 1; i <= 40; ++i) {   // 4 px per move: a slow human drag, well over the threshold
                mouse_drag::move(sc.app, Scene::at(start + glm::vec2(4.0f * i * direction, 0.0f)), true);
                if (queuedAfter < 0 && sc.controller.pending() > 0) queuedAfter = i;
            }
            CHECK_MSG(queuedAfter > 0 && queuedAfter * 4.0f >= app_const::DRAG_THRESHOLD &&
                          queuedAfter * 4.0f <= app_const::DRAG_THRESHOLD + 8.0f,
                      "drag: the turn is decided as soon as the drag passes the threshold");
            CHECK_MSG(sc.controller.pending() == 1 && sc.app.mouseMode == Application::MouseMode::Nothing,
                      "drag: one drag = one turn (the rest of the movement queues nothing)");
            mouse_drag::release(sc.app);
            sc.restUntilIdle();
            REQUIRE_MESSAGE(sc.controller.history().size() == 1, "drag: the turn was executed");
            turns.push_back(sc.controller.history()[0]);
            CHECK_MSG(!sc.controller.primary().state().solved(), "drag: the cube really turned");
        }
        CHECK_MSG(turns[0].face == cube::Face::R && turns[1].face == cube::Face::R,
                  "drag: dragging a U-face sticker of the R side along the F-B axis turns the R layer");
        CHECK_MSG(turns[0].inverse() == turns[1], "drag: dragging the other way turns the layer the other way");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "drag: nothing is left alive");

    SUBCASE("a continuous drag on the background orbits the camera around the cube") {
        resetGL();
        Scene sc;
        sc.app.camera.Position = glm::vec3(0.0f, 0.0f, 8.0f);
        const float yaw0 = sc.app.camera.Yaw, pitch0 = sc.app.camera.Pitch;
        const glm::vec2 corner(40.0f, 40.0f);   // empty space
        mouse_drag::press(sc.app, Scene::at(corner), false);
        CHECK_MSG(sc.app.mouseMode == Application::MouseMode::Camera, "drag: pressing on empty space starts an orbit");
        glm::vec2 p = corner;
        float worstDistanceError = 0.0f, worstAim = 1.0f;
        for (int i = 0; i < 60; ++i) {   // 3 px right and 1 px down per move
            p += glm::vec2(3.0f, 1.0f);
            const float yawBefore = sc.app.camera.Yaw;
            mouse_drag::move(sc.app, Scene::at(p), true);
            if (i > 0)
                CHECK_MESSAGE(std::fabs((sc.app.camera.Yaw - yawBefore) - 3.0f * sc.app.camera.MouseSensitivity) <
                                  1e-3f,
                              "drag: each move turns the camera by the cursor movement times the sensitivity");
            worstDistanceError = std::max(worstDistanceError, std::fabs(glm::length(sc.app.camera.Position) - 8.0f));
            worstAim = std::min(worstAim, glm::dot(sc.app.camera.Front, glm::normalize(-sc.app.camera.Position)));
        }
        CHECK_MSG(std::fabs((sc.app.camera.Yaw - yaw0) - 59.0f * 3.0f * 0.1f) < 0.01f,
                  "drag: 59 moves of 3 px turn the camera 17.7 degrees (the first move only anchors the drag)");
        CHECK_MSG(std::fabs((sc.app.camera.Pitch - pitch0) - (-59.0f * 1.0f * 0.1f)) < 0.01f,
                  "drag: the vertical movement tilts the camera (cursor down = look down)");
        CHECK_MSG(worstDistanceError < 1e-3f && worstAim > 0.9999f,
                  "drag: the camera keeps its distance and keeps looking at the cube throughout the drag");
        // releasing ends it: moving without the button changes nothing
        mouse_drag::release(sc.app);
        const float yawAfter = sc.app.camera.Yaw;
        mouse_drag::move(sc.app, Scene::at(p + glm::vec2(200.0f, 0.0f)), false);
        CHECK_MSG(sc.app.camera.Yaw == yawAfter, "drag: after the release the cursor no longer orbits");
        // a press over the HUD belongs to the HUD
        mouse_drag::press(sc.app, Scene::at(corner), true);
        mouse_drag::move(sc.app, Scene::at(corner + glm::vec2(50.0f, 0.0f)), true);
        CHECK_MSG(sc.app.camera.Yaw == yawAfter && sc.app.mouseMode == Application::MouseMode::Nothing,
                  "drag: a drag that starts on the HUD does not move the camera");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "drag: nothing is left alive");

    SUBCASE("while an animation runs a drag on the cube orbits, and the animation stays framed throughout") {
        resetGL();
        Scene sc;
        FramingRig rig;   // the same logic Session::updateFraming runs each frame
        rig.controller.toggleExpansion();
        sc.controller.toggleExpansion();
        // one shared camera: what the user drags is what the framing follows
        for (int i = 0; i < 240; ++i) {
            sc.controller.advance();
            rig.camera = sc.app.camera;
            rig.frame();
            sc.app.camera = rig.camera;
        }
        const glm::vec2 onCube = sc.pixel(glm::vec3(0.0f, 0.0f, 0.0f));
        mouse_drag::press(sc.app, Scene::at(onCube), false);
        CHECK_MSG(sc.app.mouseMode == Application::MouseMode::Camera,
                  "drag: with an animation running the cube cannot be turned: the drag orbits");
        const float yaw0 = sc.app.camera.Yaw;
        glm::vec2 p = onCube;
        for (int i = 0; i < 300; ++i) {   // 5 s of continuous drag at 4 px per frame
            p += glm::vec2(4.0f, 0.0f);
            mouse_drag::move(sc.app, Scene::at(p), true);
            sc.controller.advance();
            rig.camera = sc.app.camera;
            rig.frame();
            sc.app.camera = rig.camera;
        }
        mouse_drag::release(sc.app);
        CHECK_MSG(sc.app.camera.Yaw - yaw0 > 100.0f, "drag: the camera really orbited (over 100 degrees)");
        CHECK_MSG(rig.outsideView == 0 && rig.primaryLost == 0,
                  "drag: no cube was ever cut by the view while the user orbited the running animation");
        CHECK_MSG(rig.autoFrame.engaged(), "drag: orbiting did not release the framing");
        CHECK_MSG(rig.autoFrame.corrections() == 0, "drag: the safety net had to do nothing");
    }
    CHECK_MSG(liveWithoutRelease() == 0 && releasesDouble == 0, "drag: nothing is left alive");
}

int main(int argc, char** argv) {
    installFakeGL();
    doctest::Context ctx;
    ctx.applyCommandLine(argc, argv);
    return ctx.run() == 0 ? 0 : 1;
}
