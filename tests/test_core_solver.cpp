// Solver and cache tests: results, impossible cubes, timeouts, concurrency, cache validation, injected memory failures,
// cancellation. Shared helpers and main(): test_support.h / test_support.cpp. Run one case: cubecore_tests
// -tc="solver*"
#include "test_support.h"

TEST_CASE("solver: explicit results and random scrambles") {
    const unsigned seed = g_seed;
    const std::string R = solved_cube();
    begin_case();
    SUBCASE("explicit statuses and invalid cubes") {
        CHECK_MSG(solve_cube(R).status == SolutionStatus::Solved, "solved cube -> Solved status");
        CHECK_MSG(solve_cube(R).moves.empty(), "solved cube -> no moves");
        CHECK_MSG(get_solution(R).empty(), "get_solution of a solved cube is empty");
        CHECK_MSG(solve_cube("UUUU").status == SolutionStatus::InvalidCube, "short string -> InvalidCube");
        std::string bad = R;
        bad[0] = 'R';   // wrong color count
        CHECK_MSG(solve_cube(bad).status == SolutionStatus::InvalidCube, "miscounted colors -> InvalidCube");
        std::string twisted = to_cube_not({"R"});
        std::swap(twisted[8], twisted[9]);   // impossible configuration
        CHECK_MSG(solve_cube(twisted).status == SolutionStatus::InvalidCube, "twisted corner -> InvalidCube");
    }
    SUBCASE("the 18 basic moves are solved") {
        const char* suffixes[3] = {"", "'", "2"};
        int basicOk = 0;
        for (int i = 0; i < 6; ++i)
            for (auto& suffixe : suffixes) {
                std::vector<std::string> mv = {std::string(1, FACES[i]) + suffixe};
                SolveResult r = solve_cube(to_cube_not(mv));
                if (r.status == SolutionStatus::Success && to_cube_not(concatenate(mv, r.moves)) == R) ++basicOk;
            }
        CHECK_MSG(basicOk == 18, "the 18 basic moves are solved");
    }
    SUBCASE("100 random scrambles are solved") {
        int scramblesOk = 0;
        for (int i = 0; i < 100; ++i) {
            auto scrambleMoves = scramble(25);
            SolveResult r = solve_cube(to_cube_not(scrambleMoves));
            bool good = r.status == SolutionStatus::Success && to_cube_not(concatenate(scrambleMoves, r.moves)) == R;
            if (good)
                ++scramblesOk;
            else
                std::printf("  failing scramble: %s\n", text(scrambleMoves).c_str());
        }
        CHECK_MSG(scramblesOk == 100, "100 scrambles of 25 moves are solved correctly");
    }
    SUBCASE("scrambling after solving and solving again") {
        {
            auto m1 = scramble(15);
            auto s1 = solve_cube(to_cube_not(m1)).moves;
            auto m2 = scramble(15);
            auto h = concatenate(concatenate(m1, s1), m2);
            context = "seed=" + std::to_string(seed) + " history=" + text(h);
            auto s2 = solve_cube(to_cube_not(h)).moves;
            CHECK_MSG(to_cube_not(concatenate(h, s2)) == R, "scrambling after solving and solving again works");
            context = "seed=" + std::to_string(seed);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Impossible configurations that the facelets -> cubie conversion used to miss
// ---------------------------------------------------------------------------------------------
TEST_CASE("solver: impossible configurations are rejected") {
    begin_case();
    const std::string R = solved_cube();
    auto swap_stickers = [&](int i, int j) {
        std::string c = R;
        std::swap(c[i], c[j]);
        return c;
    };

    const std::string A = swap_stickers(4, 13);   // U5 <-> R5 (centers)
    const std::string B = swap_stickers(8, 29);   // U9 <-> D3 (URF corner with the U sticker swapped for D)

    // Low-level contract: SOLUTION_INVALID (with the tables loaded)
    CHECK_MSG(warm_up_solver(), "the tables load");
    auto low_level = [&](const std::string& c) {
        std::vector<char> f(c.begin(), c.end());
        f.push_back(0);
        int status = SOLUTION_OK;
        char* sol = solution_ex(f.data(), 24, 5, 0, "cache", &status);
        bool noSol = (sol == nullptr);
        if (sol) cc_free(sol);
        return noSol ? status : -1;
    };
    CHECK_MSG(low_level(A) == SOLUTION_INVALID, "low level: swapped centers U5/R5 -> SOLUTION_INVALID");
    CHECK_MSG(low_level(B) == SOLUTION_INVALID, "low level: swapped stickers U9/D3 -> SOLUTION_INVALID");

    // High-level API
    SolveResult ra = solve_cube(A), rb = solve_cube(B);
    CHECK_MSG(ra.status == SolutionStatus::InvalidCube && ra.moves.empty(),
              "high level: case A (U5<->R5) -> InvalidCube");
    CHECK_MSG(rb.status == SolutionStatus::InvalidCube && rb.moves.empty(),
              "high level: case B (U9<->D3) -> InvalidCube");

    // Other invalid inputs
    CHECK_MSG(solve_cube(swap_stickers(4, 31)).status == SolutionStatus::InvalidCube, "swapped centers U5<->D5");
    CHECK_MSG(solve_cube(swap_stickers(13, 40)).status == SolutionStatus::InvalidCube, "swapped centers R5<->L5");
    CHECK_MSG(solve_cube(swap_stickers(22, 49)).status == SolutionStatus::InvalidCube, "swapped centers F5<->B5");
    CHECK_MSG(solve_cube(swap_stickers(5, 10)).status == SolutionStatus::InvalidCube, "a flipped edge (U6<->R2)");
    CHECK_MSG(solve_cube(swap_stickers(8, 9)).status == SolutionStatus::InvalidCube,
              "a corner with two stickers swapped (U9<->R1)");
    {
        std::string twisted = R;   // twisted URF corner: U9 -> R1 -> F3 -> U9
        twisted[8] = R[20];
        twisted[9] = R[8];
        twisted[20] = R[9];
        CHECK_MSG(solve_cube(twisted).status == SolutionStatus::InvalidCube, "a twisted corner");
    }
    {
        std::string twoEdges = R;   // swap of two edges (parity)
        std::swap(twoEdges[5], twoEdges[7]);
        std::swap(twoEdges[10], twoEdges[19]);
        CHECK_MSG(solve_cube(twoEdges).status == SolutionStatus::InvalidCube, "two swapped edges (parity)");
    }
    {
        std::string withX = R;
        withX[10] = 'X';
        CHECK_MSG(solve_cube(withX).status == SolutionStatus::InvalidCube, "character outside URFDLB");
        std::string minus = R;
        minus[0] = 'u';
        CHECK_MSG(solve_cube(minus).status == SolutionStatus::InvalidCube, "lowercase instead of URFDLB");
    }
    CHECK_MSG(solve_cube("").status == SolutionStatus::InvalidCube, "empty string");
    CHECK_MSG(solve_cube(R + "U").status == SolutionStatus::InvalidCube, "55 characters");
    // A valid cube with relabeled colors (all stickers permuted by a whole-cube turn) is also
    // impossible under the fixed center convention: it is rejected.
    {
        std::string turned = R;
        for (char& c : turned) c = (c == 'U') ? 'R' : (c == 'R') ? 'U' : c;   // U<->R on the whole cube
        CHECK_MSG(solve_cube(turned).status == SolutionStatus::InvalidCube,
                  "relabeled colors (centers differ from the convention)");
    }

    // No false rejections: every state reachable with legal moves is still accepted
    int accepted = 0, n = 150;
    for (int i = 0; i < n; ++i) {
        auto m = scramble(1 + (i % 30));
        SolutionStatus e = solve_cube(to_cube_not(m)).status;
        if (e == SolutionStatus::Success || e == SolutionStatus::Solved)
            ++accepted;
        else
            context = "scramble=" + text(m);
    }
    CHECK_MSG(accepted == n, "150 reachable states (1 to 30 moves) are accepted");
    context.clear();

    // Tables that are not loaded are reported, not silently loaded inside the search
    PRUNING_INITED = 0;   // only safe because we are on a single thread
    CHECK_MSG(low_level(R) == SOLUTION_NOT_READY || low_level(B) == SOLUTION_NOT_READY,
              "no tables: SOLUTION_NOT_READY");
    CHECK_MSG(warm_up_solver(), "the tables load again");
}

// ---------------------------------------------------------------------------------------------
// Table concurrency policy
// ---------------------------------------------------------------------------------------------
static bool solves_correctly(const std::vector<std::string>& scrambleMoves, const std::string& R) {
    SolveResult r = solve_cube(to_cube_not(scrambleMoves));
    return r.status == SolutionStatus::Success && to_cube_not(concatenate(scrambleMoves, r.moves)) == R;
}

TEST_CASE("solver: a time limit of 0 s aborts immediately with Timeout") {
    begin_case();
    CHECK_MSG(warm_up_solver(), "tables ready for the timeout test");
    // The deadline is only queried every 1024 iterations, so a position that happens to be solved within the first
    // iterations legitimately finishes before the first check. A RANDOM scramble can therefore be that easy for some
    // seeds (seed 2222 with the ScrambleGenerator was): use the superflip, a fixed position whose search needs far more
    // than 1024 iterations.
    const std::vector<std::string> hard = {"U", "R2", "F",  "B",  "R", "B2", "R", "U2", "L",  "B2",
                                           "R", "U'", "D'", "R2", "F", "R'", "L", "B2", "U2", "F2"};
    std::string cube = to_cube_not(hard);
    std::vector<char> f(cube.begin(), cube.end());
    f.push_back(0);
    int status = SOLUTION_OK;
    auto t0 = std::chrono::steady_clock::now();
    char* sol = solution_ex(f.data(), 24, 0, 0, "cache", &status);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    bool noSolution = (sol == nullptr);
    if (sol) cc_free(sol);
    CHECK_MSG(noSolution && status == SOLUTION_TIMEOUT, "timeout 0 -> no solution and status SOLUTION_TIMEOUT");
    CHECK_MSG(ms < 1000.0, "the timeout aborts quickly (it does not wait for the search to finish)");
}

TEST_CASE("solver: concurrency and the readers/writer policy") {
    begin_case();
    const std::string R = solved_cube();
    std::mt19937& gen = g_gen;
    using Clock = std::chrono::steady_clock;
    auto elapsed = [](Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); };

    // (a) Parallelism: N searches must be ACTIVE AT THE SAME TIME inside the shared lock.
    //     If the lock were exclusive, the first would wait alone and the 5 s cap would run out.
    {
        const int N = 4;
        std::vector<std::vector<std::string>> scrambles;
        for (int i = 0; i < N; ++i)
            scrambles.push_back(
                scramble(22));   // a ScrambleGenerator is not thread-safe: they are generated beforehand
        reset_solver_stats();
        std::atomic<int> inside(0);
        std::atomic<int> satisfied(0);   // searches that saw all N active within the deadline
        solver_set_test_hook([&] {
            ++inside;
            auto t0 = Clock::now();
            while (inside.load() < N && elapsed(t0) < 5.0) std::this_thread::yield();
            if (inside.load() >= N && elapsed(t0) < 5.0) ++satisfied;
        });
        std::vector<int> ok(N, 0);
        std::vector<std::thread> workers;
        for (int i = 0; i < N; ++i) workers.emplace_back([&, i] { ok[i] = solves_correctly(scrambles[i], R) ? 1 : 0; });
        for (auto& h : workers) h.join();
        solver_set_test_hook(nullptr);
        CHECK_MSG(satisfied.load() == N,
                  "all 4 searches were active at the same time (the shared lock allows parallelism)");
        CHECK_MSG(solver_stats().max_simultaneous_searches >= N, "the statistics record 4 simultaneous searches");
        int sum = 0;
        for (int v : ok) sum += v;
        CHECK_MSG(sum == N, "the 4 simultaneous searches give correct solutions");
        CHECK_MSG(solver_stats().active_searches == 0, "no search remains active");
    }

    // (b) Exclusion: a reload CANNOT complete while a search is active.
    {
        reset_solver_stats();
        std::atomic<bool> release(false);
        std::atomic<int> inHook(0);
        solver_set_test_hook([&] {
            ++inHook;
            auto t0 = Clock::now();
            while (!release.load() && elapsed(t0) < 10.0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        });
        auto scrambleMoves = scramble(20);
        bool resultA = false;
        std::thread searchThread([&] { resultA = solves_correctly(scrambleMoves, R); });
        auto t0 = Clock::now();
        while (inHook.load() < 1 && elapsed(t0) < 5.0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK_MSG(inHook.load() == 1, "the search reached the wait point inside the lock");
        CHECK_MSG(solver_stats().active_searches == 1, "there is exactly one active search");

        std::atomic<bool> reloadFinished(false);
        std::atomic<bool> reloadOk(false);
        std::thread reloadThread([&] {
            reloadOk = reload_solver_tables();
            reloadFinished = true;
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        CHECK_MSG(!reloadFinished.load(), "the reload waits while a search is active (exclusion)");

        release = true;
        searchThread.join();
        reloadThread.join();
        solver_set_test_hook(nullptr);
        CHECK_MSG(reloadFinished.load() && reloadOk.load(), "the reload finishes as soon as the search ends");
        CHECK_MSG(resultA, "the search that was active during the reload gave a correct solution");
        CHECK_MSG(solver_stats().reloads_with_active_searches == 0, "no reload saw active searches");
        CHECK_MSG(solves_correctly(scramble(20), R), "after the reload it still solves correctly");
    }

    // (c) Stress: interleaved searches and reloads. The invariant (reloads with active searches == 0) is
    //     guaranteed by the lock; here we also check that the results remain correct.
    {
        reset_solver_stats();
        const int THREADS = 4, PER_THREAD = 12;
        std::vector<std::vector<std::vector<std::string>>> scrambles(THREADS);
        for (auto& v : scrambles)
            for (int i = 0; i < PER_THREAD; ++i) v.push_back(scramble(20));
        std::vector<int> good(THREADS, 0);
        std::atomic<int> reloadsOk(0);
        std::atomic<bool> keepGoing(true);
        std::thread reloader([&] {
            while (keepGoing.load()) {
                if (reload_solver_tables()) ++reloadsOk;
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        });
        std::vector<std::thread> workers;
        for (int h = 0; h < THREADS; ++h)
            workers.emplace_back([&, h] {
                for (auto& m : scrambles[h])
                    if (solves_correctly(m, R)) ++good[h];
            });
        for (auto& t : workers) t.join();
        keepGoing = false;
        reloader.join();
        int sum = 0;
        for (int b : good) sum += b;
        CHECK_MSG(sum == THREADS * PER_THREAD, "48 searches with concurrent reloads: all correct");
        CHECK_MSG(reloadsOk.load() >= 1, "at least one reload happened during the searches");
        CHECK_MSG(solver_stats().reloads_with_active_searches == 0,
                  "with concurrent reloads, none saw an active search");
    }

    // (d) Concurrent initial load: several threads request warm-up at the same time
    {
        CHECK_MSG(reload_solver_tables(), "previous reload");
        std::vector<int> ok(6, 0);
        std::vector<std::thread> workers;
        for (int i = 0; i < 6; ++i) workers.emplace_back([&, i] { ok[i] = warm_up_solver() ? 1 : 0; });
        for (auto& h : workers) h.join();
        int sum = 0;
        for (int v : ok) sum += v;
        CHECK_MSG(sum == 6, "warm_up_solver() from 6 threads at once works");
    }
    (void)gen;
}

TEST_CASE("cache: missing, truncated, corrupt and empty tables are regenerated") {
    const unsigned seed = g_seed;
    const fs::path& work = g_work;
    const std::string R = solved_cube();
    begin_case();
    fs::path table = work / "cache" / "twistMove";
    CHECK_MSG(reload_solver_tables(), "reload to leave the cache complete");
    CHECK_MSG(fs::exists(table), "the cache exists");
    std::string original = read_file(table);
    CHECK_MSG(!original.empty(), "the cache is not empty");
    CHECK_MSG(!has_temporaries(work / "cache"), "no temporary files remain");

    auto solveAfterInvalidatingCache = [&](const char* testCase, auto&& damage) {
        damage();
        CHECK_MSG(reload_solver_tables(), "the reload detects the damage and regenerates");
        auto scrambleMoves = scramble(20);
        context = "seed=" + std::to_string(seed) + " scramble=" + text(scrambleMoves);
        SolveResult r = solve_cube(to_cube_not(scrambleMoves));
        bool good = r.status == SolutionStatus::Success && to_cube_not(concatenate(scrambleMoves, r.moves)) == R;
        CHECK_MSG(good, testCase);
        CHECK_MSG(read_file(table) == original, "the damaged cache is regenerated identical to the original");
        context = "seed=" + std::to_string(seed);
    };
    solveAfterInvalidatingCache("missing cache", [&] { fs::remove(table); });
    solveAfterInvalidatingCache("truncated cache", [&] { fs::resize_file(table, fs::file_size(table) / 2); });
    solveAfterInvalidatingCache("corrupt cache of the same size", [&] {
        std::string c = original;
        c[c.size() / 2] ^= 0x5A;
        std::ofstream f(table, std::ios::binary | std::ios::trunc);
        f.write(c.data(), (std::streamsize)c.size());
    });
    solveAfterInvalidatingCache("empty cache", [&] { std::ofstream f(table, std::ios::binary | std::ios::trunc); });
    CHECK_MSG(!has_temporaries(work / "cache"), "after regenerating no temporaries remain");
}

// ---------------------------------------------------------------------------------------------
// Cache: dump_to_file() with an existing destination and replacement failures
// ---------------------------------------------------------------------------------------------
TEST_CASE("cache: dump_to_file replacement and failures") {
    begin_case();
    const fs::path& work = g_work;
    const int N = 4096;
    std::vector<unsigned char> A(N), B(N), readBack(N);
    for (int i = 0; i < N; ++i) {
        A[i] = (unsigned char)(i * 7 + 1);
        B[i] = (unsigned char)(i * 13 + 5);
    }
    fs::path dir = work / "cache_dump";
    std::string d = dir.string();
    fs::path file = dir / "table";

    dump_to_file(A.data(), N, "table", d.c_str());
    CHECK_MSG(fs::exists(file) && fs::file_size(file) == (std::uintmax_t)N + CACHE_HEADER,
              "dump_to_file creates the file (64-byte header + data)");
    CHECK_MSG(check_cached_table("table", readBack.data(), N, d.c_str()) == 0 && readBack == A,
              "the first write reads back exactly");

    // Replacement with the destination ALREADY EXISTING
    CHECK_MSG(fs::exists(file), "the destination exists before replacing it");
    dump_to_file(B.data(), N, "table", d.c_str());
    std::string content = read_file(file);
    CHECK_MSG(content.size() == (std::size_t)N + CACHE_HEADER, "after replacing, the file has header + data");
    CHECK_MSG(std::memcmp(content.data() + CACHE_HEADER, B.data(), N) == 0,
              "after replacing, the file contains the new data");
    std::fill(readBack.begin(), readBack.end(), (unsigned char)0);
    CHECK_MSG(check_cached_table("table", readBack.data(), N, d.c_str()) == 0,
              "the checksum of the replaced file is valid");
    CHECK_MSG(readBack == B && readBack != A, "reading recovers exactly the new data");
    CHECK_MSG(!has_temporaries(dir), "the replacement leaves no temporaries");
    int files = 0;
    for (auto& e : fs::directory_iterator(dir)) {
        (void)e;
        ++files;
    }
    CHECK_MSG(files == 1, "only the final file exists");

    // Deterministic replacement failure: read-only destination (on Windows MoveFileEx rejects it with access denied)
    fs::permissions(file, fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write,
                    fs::perm_options::remove);
    dump_to_file(A.data(), N, "table", d.c_str());   // tries to replace B with A
    std::string after = read_file(file);
    fs::permissions(file, fs::perms::owner_write, fs::perm_options::add);   // restore before cleaning up
#ifdef _WIN32
    CHECK_MSG(after.size() == (std::size_t)N + CACHE_HEADER &&
                  std::memcmp(after.data() + CACHE_HEADER, B.data(), N) == 0,
              "if the replacement fails, the previous destination is kept intact");
#else
    // On POSIX rename() replaces even if the file is read-only (depends on the directory): nothing guaranteed to test
    CHECK_MSG(after.size() == (std::size_t)N + CACHE_HEADER, "after the attempt the file is still valid");
#endif
    std::fill(readBack.begin(), readBack.end(), (unsigned char)0);
    CHECK_MSG(check_cached_table("table", readBack.data(), N, d.c_str()) == 0, "the kept file has a valid checksum");
    CHECK_MSG(!has_temporaries(dir), "a failed replacement leaves no temporaries either");

    // Cache directory impossible to create (a file with that name exists): it does not crash or write elsewhere
    fs::path blocker = work / "not_a_directory";
    {
        std::ofstream f(blocker);
        f << "x";
    }
    dump_to_file(A.data(), N, "table", blocker.string().c_str());
    CHECK_MSG(fs::is_regular_file(blocker) && fs::file_size(blocker) == 1,
              "with an impossible cache directory nothing is modified");
}

// ---------------------------------------------------------------------------------------------
// Injected memory failures (deterministic, without exhausting real memory)
// ---------------------------------------------------------------------------------------------
TEST_CASE("solver: injected memory failures") {
    begin_case();
    const fs::path& work = g_work;
    const std::string R = solved_cube();
    CHECK_MSG(warm_up_solver(), "tables loaded before injecting failures");
    const long base = cc_live_allocations();

    auto cube = to_cube_not(scramble(20));
    cc_inject_failure(0);   // counts the allocations of a normal solve
    SolveResult normal = solve_cube(cube);
    const long allocations = cc_allocation_attempts();
    CHECK_MSG(normal.status == SolutionStatus::Success, "normal solve without injection");
    CHECK_MSG(allocations >= 5,
              "a solve makes several core allocations (search, facecube, cubiecube, coordcube, text)");
    CHECK_MSG(cc_live_allocations() == base, "a normal solve leaves no live allocations");

    bool allInternalError = true, noLeaks = true, noMoves = true;
    for (long k = 1; k <= allocations; ++k) {
        cc_inject_failure(k);
        SolveResult r = solve_cube(cube);
        if (r.status != SolutionStatus::InternalError) {
            allInternalError = false;
            std::printf("  k=%ld status=%d\n", k, (int)r.status);
        }
        if (cc_live_allocations() != base) {
            noLeaks = false;
            std::printf("  k=%ld live=%ld base=%ld\n", k, cc_live_allocations(), base);
        }
        if (!r.moves.empty()) noMoves = false;
    }
    cc_inject_failure(0);
    CHECK_MSG(allInternalError,
              "each allocation failure (1..n) is reported as InternalError, never as an invalid cube");
    CHECK_MSG(noLeaks, "after each injected failure no live allocation remains (no leaks)");
    CHECK_MSG(noMoves, "a memory failure does not return partial moves");

    cc_inject_failure(allocations + 1);   // a failure beyond the last allocation does not happen
    CHECK_MSG(solve_cube(cube).status == SolutionStatus::Success,
              "if the failure falls after the last allocation, the solve finishes fine");
    cc_inject_failure(0);

    // An invalid cube stays invalid (not InternalError) when no allocation fails, and InternalError if one fails
    // earlier
    std::string invalidCube = R;
    std::swap(invalidCube[4], invalidCube[13]);
    cc_inject_failure(0);
    CHECK_MSG(solve_cube(invalidCube).status == SolutionStatus::InvalidCube,
              "invalid cube without failures -> InvalidCube");
    const long invalidAllocations = cc_allocation_attempts();
    bool distinguishes = true;
    for (long k = 1; k <= invalidAllocations; ++k) {
        cc_inject_failure(k);
        if (solve_cube(invalidCube).status != SolutionStatus::InternalError || cc_live_allocations() != base)
            distinguishes = false;
    }
    cc_inject_failure(0);
    CHECK_MSG(distinguishes, "a memory failure when validating an invalid cube is InternalError and leaves no leaks");

    // Failure loading tables: initPruning returns an error, it is not marked as loaded and can be retried
    fs::remove(work / "cache" / "twistMove");   // forces computation (get_cubiecube) on reload
    cc_inject_failure(1);
    CHECK_MSG(!reload_solver_tables(), "reloading with an allocation failure returns false");
    CHECK_MSG(PRUNING_INITED == 0, "after the failure the tables remain marked as not loaded");
    cc_inject_failure(1);
    CHECK_MSG(solve_cube(cube).status == SolutionStatus::InternalError,
              "without tables and with another allocation failure: InternalError");
    cc_inject_failure(0);
    CHECK_MSG(solve_cube(cube).status == SolutionStatus::Success, "after the transient failure it recovers and solves");
    CHECK_MSG(cc_live_allocations() == base, "recovery leaves no live allocations either");

    // std::bad_alloc in C++ allocations (vectors/strings of solve_cube and of the solution conversion)
    {
        new_arm(0);
        SolveResult ok = solve_cube(cube);   // counts the C++ allocations of a normal solve
        const long totalNew = newCounter.load();
        CHECK_MSG(ok.status == SolutionStatus::Success && totalNew >= 3,
                  "there are several C++ allocations in a normal solve");
        bool allOk = true, noLeaksNew = true, noLeaksCC = true;
        for (long k = 1; k <= totalNew; ++k) {
            const long beforeNew = newLive.load();
            {
                new_arm(k);
                SolveResult r;
                bool escaped = false;
                try {
                    r = solve_cube(cube);
                } catch (...) { escaped = true; }
                new_arm(0);
                if (escaped || r.status != SolutionStatus::InternalError || !r.moves.empty()) {
                    allOk = false;
                    std::printf("  new k=%ld status=%d escaped=%d\n", k, (int)r.status, (int)escaped);
                }
            }
            // Other libraries may release allocations made before this trial. A leaked allocation from this trial
            // increases the live balance; a decrease is harmless and becomes the baseline for the next trial.
            if (newLive.load() > beforeNew) {
                noLeaksNew = false;
                std::printf("  new k=%ld balance=%ld before=%ld", k, newLive.load(), beforeNew);
                std::fputc(10, stdout);
            }
            if (cc_live_allocations() != base) noLeaksCC = false;
        }
        new_arm(0);
        CHECK_MSG(allOk, "a bad_alloc in any C++ allocation becomes InternalError (the exception does not escape)");
        CHECK_MSG(noLeaksNew, "after each bad_alloc the new/delete balance does not increase (no C++ leaks)");
        CHECK_MSG(noLeaksCC, "after each bad_alloc no core allocations remain live (the text solution is freed)");
    }
}

// ---------------------------------------------------------------------------------------------
// getURtoDF_standalone() without per-pair allocations, equality with the previous implementation, and cold regeneration
// with memory failures at any point
// ---------------------------------------------------------------------------------------------

// PREVIOUS implementation, as is (two heap cubiecubes per pair), written with the public API: serves as a reference
static int urtodf_reference(short idx1, short idx2) {
    cubiecube_t* a = get_cubiecube();
    cubiecube_t* b = get_cubiecube();
    if (a == nullptr || b == nullptr) {
        cc_free(a);
        cc_free(b);
        return -2;
    }
    setURtoUL(a, idx1);
    setUBtoDF(b, idx2);
    int results = 0;
    bool incompatible = false;
    for (int i = 0; i < 8 && !incompatible; i++) {
        if (a->ep[i] != BR) {
            if (b->ep[i] != BR)
                incompatible = true;
            else
                b->ep[i] = a->ep[i];
        }
    }
    results = incompatible ? -1 : getURtoDF(b);
    cc_free(a);
    cc_free(b);
    return results;
}

static std::vector<fs::path> files_in(const fs::path& dir) {
    std::vector<fs::path> r;
    for (auto& e : fs::directory_iterator(dir))
        if (e.is_regular_file()) r.push_back(e.path());
    std::sort(r.begin(), r.end());
    return r;
}

TEST_CASE("cache: getURtoDF_standalone and regeneration with memory failures") {
    begin_case();
    const fs::path& work = g_work;
    const std::string R = solved_cube();
    // The injection is always reset, even if a check or an exception cuts the test short
    struct Guard {
        ~Guard() {
            cc_inject_failure(0);
            new_arm(0);
        }
    } guard;

    CHECK_MSG(warm_up_solver(), "tables loaded before testing getURtoDF_standalone");
    const long base = cc_live_allocations();

    // --- Equality with the previous implementation over the 336 x 336 pairs, and with the table actually loaded ---
    long different = 0, incompatible = 0, differentFromTable = 0;
    for (int x = 0; x < 336; ++x)
        for (int y = 0; y < 336; ++y) {
            const int fresh = getURtoDF_standalone((short)x, (short)y);
            if (fresh != urtodf_reference((short)x, (short)y)) ++different;
            if (fresh != MergeURtoULandUBtoDF[x][y]) ++differentFromTable;
            if (fresh == URTODF_INCOMPATIBLE) ++incompatible;
        }
    CHECK_MSG(different == 0, "getURtoDF_standalone matches the previous implementation on the 112,896 pairs");
    CHECK_MSG(differentFromTable == 0, "and matches the loaded MergeURtoULandUBtoDF");
    CHECK_MSG(incompatible > 0 && MergeURtoULandUBtoDF[0][114] == 0,
              "there are incompatible combinations (-1) and the reference [0][114] is 0");

    // --- There are no longer per-pair allocations ---
    cc_inject_failure(0);   // resets the attempt counter
    for (int x = 0; x < 336; ++x)
        for (int y = 0; y < 336; ++y) (void)getURtoDF_standalone((short)x, (short)y);
    CHECK_MSG(cc_allocation_attempts() == 0, "the 112,896 calls make no allocation (before: 225,792)");
    CHECK_MSG(cc_live_allocations() == base, "and leave no live allocations");

    // --- Cold regeneration of ALL tables in the run's own temporary cache ---
    const fs::path cacheDir = work / "cache";
    {   // guard: things are only deleted inside this run's temporary directory
        CHECK_MSG(fs::exists(cacheDir) && fs::equivalent(cacheDir.parent_path(), work),
                  "the test cache is inside the run's own temporary directory");
    }
    auto clear_cache = [&]() {
        for (auto& f : files_in(cacheDir)) fs::remove(f);
    };

    clear_cache();
    cc_inject_failure(0);
    CHECK_MSG(reload_solver_tables(), "cold regeneration without injection");
    const long totalAllocations = cc_allocation_attempts();
    const auto referenceFiles = files_in(cacheDir);
    std::map<std::string, std::string> referenceContent;
    for (auto& f : referenceFiles) referenceContent[f.filename().string()] = read_file(f);
    CHECK_MSG(referenceFiles.size() >= 12, "the regeneration writes all the tables (12 files)");
    CHECK_MSG(totalAllocations > 0 && totalAllocations < 5000,
              "the full regeneration makes few allocations (does not scale with the 112,896 pairs)");
    std::printf("  [info] allocations of a cold regeneration: %ld\n", totalAllocations);

    const auto cube = to_cube_not(scramble(20));
    CHECK_MSG(solve_cube(cube).status == SolutionStatus::Success, "reference: the cube is solved with the full tables");

    std::vector<long> points = {1,
                                2,
                                3,
                                totalAllocations / 4,
                                totalAllocations / 2,
                                (3 * totalAllocations) / 4,
                                totalAllocations - 1,
                                totalAllocations};
    for (long k : points) {
        if (k < 1) continue;
        const std::string label =
            " [failure at allocation " + std::to_string(k) + " of " + std::to_string(totalAllocations) + "]";
        auto c = [&](bool cond, const char* text) {
            std::string m = std::string(text) + label;
            CHECK_MSG(cond, m.c_str());
        };

        clear_cache();
        cc_inject_failure(k);
        const bool reloadOk = reload_solver_tables();
        const long liveAfter = cc_live_allocations();
        cc_inject_failure(0);
        c(!reloadOk, "reload_solver_tables() returns false");
        c(PRUNING_INITED == 0, "PRUNING_INITED stays at 0");
        c(!has_temporaries(cacheDir), "no temporaries remain");
        c(liveAfter == base, "no live allocations after the failure");
        // No written file is incomplete: it is either identical to the clean regeneration's or it does not exist
        bool validPrefix = true;
        for (auto& f : files_in(cacheDir)) {
            auto it = referenceContent.find(f.filename().string());
            if (it == referenceContent.end() || read_file(f) != it->second) validPrefix = false;
        }
        c(validPrefix, "the files that exist are identical to those of a clean regeneration (none partial)");

        // With the tables not prepared, no search can use them
        {
            std::vector<char> f(cube.begin(), cube.end());
            f.push_back(0);
            int status = SOLUTION_OK;
            char* sol = solution_ex(f.data(), 24, 5, 0, "cache", &status);
            const bool noSol = (sol == nullptr);
            if (sol) cc_free(sol);
            c(noSol && status == SOLUTION_NOT_READY,
              "low-level searches do not use partial tables (SOLUTION_NOT_READY)");
        }

        // High-level API: the failure while preparing the tables is InternalError, not an invalid cube
        clear_cache();
        cc_inject_failure(k);
        SolveResult r = solve_cube(cube);
        cc_inject_failure(0);
        c(r.status == SolutionStatus::InternalError && r.moves.empty(), "solve_cube() reports InternalError");
        c(PRUNING_INITED == 0, "after the InternalError there are still no tables");
        c(cc_live_allocations() == base, "solve_cube() leaves no live allocations");

        // Retry without injection: regenerates fine and can solve
        clear_cache();
        c(reload_solver_tables(), "the retry without injection succeeds");
        c(PRUNING_INITED == 1, "PRUNING_INITED becomes 1");
        c(!has_temporaries(cacheDir), "there are no temporaries");
        bool identical = true;
        for (auto& entry : referenceContent) {
            const fs::path f = cacheDir / entry.first;
            if (!fs::exists(f) || read_file(f) != entry.second) identical = false;
        }
        c(identical, "after the retry all the tables are identical to those of a clean regeneration");
        auto scrambleMoves = scramble(20);
        SolveResult ok = solve_cube(to_cube_not(scrambleMoves));
        c(ok.status == SolutionStatus::Success && to_cube_not(concatenate(scrambleMoves, ok.moves)) == R,
          "after recovering, cubes are solved correctly");
        c(cc_live_allocations() == base, "no live allocations after recovering");
    }
}

// ---------------------------------------------------------------------------------------------
// COLD concurrent startup: the tables are NOT loaded (and the cache is empty, so they must be computed)
// when several threads request warm-up and solve at the same time. There must be exactly one initialization.
// ---------------------------------------------------------------------------------------------
TEST_CASE("cache: cold start regenerates all tables") {
    begin_case();
    const fs::path& work = g_work;
    const std::string R = solved_cube();
    struct Guard {
        ~Guard() { cc_inject_failure(0); }
    } guard;
    const fs::path cacheDir = work / "cache";
    CHECK_MSG(fs::exists(cacheDir) && fs::equivalent(cacheDir.parent_path(), work),
              "the cache is inside the run's own temporary directory");
    auto clear_files = [&]() {
        for (auto& e : fs::directory_iterator(cacheDir))
            if (e.is_regular_file()) fs::remove(e.path());
    };

    // Sequential reference: how many allocations and which files ONE cold initialization produces
    CHECK_MSG(warm_up_solver(), "tables loaded");
    clear_files();
    cc_inject_failure(0);
    CHECK_MSG(reload_solver_tables(), "reference cold initialization");
    const long allocationsOneInit = cc_allocation_attempts();
    std::map<std::string, std::string> reference;
    for (auto& e : fs::directory_iterator(cacheDir))
        if (e.is_regular_file()) reference[e.path().filename().string()] = read_file(e.path());
    CHECK_MSG(allocationsOneInit > 0, "the cold initialization makes countable allocations");
    // Allocations of ONE warm search with the fixed cube the threads will use (to subtract them later)
    const auto fixedScramble = scramble(20);
    cc_inject_failure(0);
    CHECK_MSG(solve_cube(to_cube_not(fixedScramble)).status == SolutionStatus::Success, "warm reference search");
    const long allocationsPerSearch = cc_allocation_attempts();
    const int THREADS = 8, SEARCHERS = THREADS / 2;

    for (int roundIdx = 0; roundIdx < 3; ++roundIdx) {
        // Real cold state: tables not loaded and cache empty. (No other thread uses them at this moment.)
        clear_files();
        PRUNING_INITED = 0;
        cc_inject_failure(0);
        const int initsBefore = solver_stats().initializations;
        std::string ctx = " [round " + std::to_string(roundIdx) + "]";

        std::atomic<int> ready(0);
        std::atomic<bool> go(false);
        std::vector<int> ok(THREADS, 0);
        std::vector<std::thread> workers;
        for (int i = 0; i < THREADS; ++i)
            workers.emplace_back([&, i] {
                ++ready;
                while (!go.load()) std::this_thread::yield();   // simultaneous release
                if (i % 2 == 0) {
                    ok[i] = warm_up_solver() ? 1 : 0;
                } else {
                    SolveResult r = solve_cube(to_cube_not(fixedScramble));
                    ok[i] =
                        (r.status == SolutionStatus::Success && to_cube_not(concatenate(fixedScramble, r.moves)) == R)
                            ? 1
                            : 0;
                }
            });
        while (ready.load() < THREADS) std::this_thread::yield();
        go = true;
        for (auto& h : workers) h.join();
        const long allocations = cc_allocation_attempts();
        cc_inject_failure(0);

        int sum = 0;
        for (int v : ok) sum += v;
        std::string m = std::string("the 8 concurrent cold calls finish fine") + ctx;
        CHECK_MSG(sum == THREADS, m.c_str());
        m = "the tables end up loaded" + ctx;
        CHECK_MSG(PRUNING_INITED == 1, m.c_str());
        m = "exactly ONE table load with 8 simultaneous cold threads: " +
            std::to_string(solver_stats().initializations - initsBefore) + ctx;
        CHECK_MSG(solver_stats().initializations - initsBefore == 1, m.c_str());
        const long expectedCount = allocationsOneInit + SEARCHERS * allocationsPerSearch;
        m = "initialized exactly once (allocations = 1 initialization + " + std::to_string(SEARCHERS) +
            " searches): " + std::to_string(allocations) + " of " + std::to_string(expectedCount) + ctx;
        CHECK_MSG(allocations == expectedCount, m.c_str());
        bool identical = true;
        for (auto& entry : reference) {
            const fs::path f = cacheDir / entry.first;
            if (!fs::exists(f) || read_file(f) != entry.second) identical = false;
        }
        m = "the cache files are identical to those of the sequential initialization" + ctx;
        CHECK_MSG(identical && !has_temporaries(cacheDir), m.c_str());
    }
}

// ---------------------------------------------------------------------------------------------
// Cooperative cancellation: distinct from the expired deadline, in both search phases, during table
// preparation and on shutdown (several threads). No sleeps: synchronized with counters and with the test hook.
// ---------------------------------------------------------------------------------------------
static_assert(!std::is_copy_constructible<CancelRequest>::value && !std::is_copy_assignable<CancelRequest>::value,
              "CancelRequest is not copyable (the threads share ONE signal)");

TEST_CASE("solver: cancellation, depth limit and shutdown") {
    begin_case();
    const fs::path& work = g_work;
    struct Guard {
        ~Guard() {
            solver_set_test_hook(nullptr);
            cc_inject_failure(0);
        }
    } guard;
    const fs::path cacheDir = work / "cache";
    auto clear_files = [&]() {
        for (auto& e : fs::directory_iterator(cacheDir))
            if (e.is_regular_file()) fs::remove(e.path());
    };

    CancelRequest c0;
    CHECK_MSG(!c0.cancelled() && c0.flag()->load() == 0, "a new request is not cancelled");
    c0.cancel();
    CHECK_MSG(c0.cancelled(), "cancel() activates it");

    CHECK_MSG(warm_up_solver(), "tables loaded");
    const auto scrambleMoves = scramble(20);
    const std::string cube = to_cube_not(scrambleMoves);

    // --- (a) Already cancelled before starting: nothing is loaded and nothing is searched ---
    {
        clear_files();
        PRUNING_INITED = 0;
        const int before = solver_stats().initializations;
        SolveResult r = solve_cube(cube, 5, &c0);
        CHECK_MSG(r.status == SolutionStatus::Cancelled && r.moves.empty(),
                  "solve_cube with the signal already active: Cancelled");
        CHECK_MSG(solver_stats().initializations == before && PRUNING_INITED == 0, "...without loading the tables");
        CHECK_MSG(!warm_up_solver(&c0) && PRUNING_INITED == 0,
                  "warm_up_solver with the signal active: false and no tables");
        bool hasFiles = false;
        for (auto& e : fs::directory_iterator(cacheDir)) hasFiles = hasFiles || e.is_regular_file();
        CHECK_MSG(!hasFiles, "...without writing any table");
        CHECK_MSG(warm_up_solver(), "without the signal, the tables load normally");
    }

    // --- (b) Cancellation inside the search, phase 1: solution_ex() does not check the signal before starting, so an
    //         already-active signal is detected in the search itself (one of every 1024 iterations) ---
    {
        std::atomic<int> flag(1);
        std::vector<char> f(cube.begin(), cube.end());
        f.push_back(0);
        int status = SOLUTION_OK;
        char* sol = solution_ex(f.data(), 24, 60, 0, "cache", &status, &flag);
        const bool isNull = (sol == nullptr);
        if (sol) cc_free(sol);
        CHECK_MSG(isNull && status == SOLUTION_CANCELLED,
                  "signal active during the search: SOLUTION_CANCELLED (not TIMEOUT)");

        // Without the signal the same cube is solved: cancellation does not alter the normal path
        std::atomic<int> neverCancelled(0);
        status = SOLUTION_OK;
        sol = solution_ex(f.data(), 24, 60, 0, "cache", &status, &neverCancelled);
        CHECK_MSG(sol != nullptr && status == SOLUTION_OK, "with the signal at 0 the search ends with a solution");
        if (sol) cc_free(sol);
    }

    // --- (c) ISOLATED cancellation in phase 2, deterministic and without sleeps or production hooks ---
    // The test-variant seam raises the signal right when ENTERING phase 2 (which demonstrates that it was
    // reached) and counts whether the cancellation is detected while in phase 2. Since the clock/signal is checked one
    // of every 1024 iterations, not every cube stays in phase 2 long enough: a fixed list of seeds is scanned
    // (deterministic) until the first one whose cancellation is detected in phase 2 is found.
    {
        const long baseLive = cc_live_allocations();
        int phase2Seed = -1;
        for (int seed = 1; seed <= 300 && phase2Seed < 0; ++seed) {
            scramble_seed((unsigned)seed);
            const std::string cubeS = to_cube_not(scramble(20));
            std::vector<char> f(cubeS.begin(), cubeS.end());
            f.push_back(0);
            std::atomic<int> flag(0);
            search_test_phase2_entries = 0;
            search_test_phase2_cancellations = 0;
            search_test_cancel_on_entering_phase2 = &flag;
            int status = SOLUTION_OK;
            char* sol = solution_ex(f.data(), 24, 60, 0, "cache", &status, &flag);
            search_test_cancel_on_entering_phase2 = nullptr;
            const bool isNull = (sol == nullptr);
            if (sol) cc_free(sol);
            if (search_test_phase2_entries.load() >= 1 && search_test_phase2_cancellations.load() == 1 && isNull &&
                status == SOLUTION_CANCELLED)
                phase2Seed = seed;
            CHECK_MSG(cc_live_allocations() == baseLive,
                      "after each cancelled search no live allocations remain (cleanup)");
        }
        CHECK_MSG(phase2Seed > 0,
                  "there is a cube whose search enters phase 2 and is cancelled WHILE in phase 2 (Cancelled)");
        std::printf("  [info] first seed with cancellation in phase 2: %d\n", phase2Seed);
        if (phase2Seed > 0) {
            // Same cube without cancelling: reaches phase 2 and ends with a solution (cancellation is the only
            // difference)
            scramble_seed((unsigned)phase2Seed);
            const std::string cubeS = to_cube_not(scramble(20));
            std::vector<char> f(cubeS.begin(), cubeS.end());
            f.push_back(0);
            std::atomic<int> neverCancelled(0);
            search_test_phase2_entries = 0;
            int status = SOLUTION_OK;
            char* sol = solution_ex(f.data(), 24, 60, 0, "cache", &status, &neverCancelled);
            CHECK_MSG(sol != nullptr && status == SOLUTION_OK && search_test_phase2_entries.load() >= 1,
                      "without the signal, the same cube enters phase 2 and ends with a solution");
            if (sol) cc_free(sol);
        }
        scramble_seed(12345u);   // the scramble seed must not stay fixed for the following tests
    }

    // --- (d) Depth limit and deadline, distinct from cancellation ---
    {
        std::vector<char> f(cube.begin(), cube.end());
        f.push_back(0);
        int status = SOLUTION_OK;
        char* sol = solution_ex(f.data(), 3, 60, 0, "cache", &status);   // 20 moves do not fit in 3
        const bool isNull = (sol == nullptr);
        if (sol) cc_free(sol);
        CHECK_MSG(isNull && status == SOLUTION_DEPTH, "insufficient maxDepth: SOLUTION_DEPTH");
        SolveResult r = solve_cube(cube, 0);
        CHECK_MSG(r.status == SolutionStatus::TimedOut || r.status == SolutionStatus::Success,
                  "deadline 0: TimedOut (or Success if the search finished before the first check)");
    }

    // --- (e) Cancellation DURING table preparation (empty cache): false, no partial tables, and the retry works ---
    {
        clear_files();
        CHECK_MSG(reload_solver_tables(), "reference: one full preparation");
        std::map<std::string, std::string> ref;
        for (auto& e : fs::directory_iterator(cacheDir))
            if (e.is_regular_file()) ref[e.path().filename().string()] = read_file(e.path());
        clear_files();
        PRUNING_INITED = 0;

        CancelRequest c;
        const int before = solver_stats().initializations;
        std::atomic<int> result(-1);
        std::thread worker([&] { result = warm_up_solver(&c) ? 1 : 0; });
        while (solver_stats().initializations == before)
            std::this_thread::yield();   // the preparation has already started
        c.cancel();
        worker.join();
        CHECK_MSG(result.load() == 0, "cancelling during the preparation: warm_up_solver returns false");
        CHECK_MSG(PRUNING_INITED == 0, "...and the tables are not marked as available");
        CHECK_MSG(!has_temporaries(cacheDir), "...without temporaries");
        bool prefix = true;
        for (auto& e : fs::directory_iterator(cacheDir))
            if (e.is_regular_file()) {
                auto it = ref.find(e.path().filename().string());
                if (it == ref.end() || read_file(e.path()) != it->second) prefix = false;
            }
        CHECK_MSG(prefix, "...the files written are identical to those of a full preparation (none partial)");
        SolveResult r = solve_cube(cube, 5, &c);
        CHECK_MSG(r.status == SolutionStatus::Cancelled, "with the signal active solve_cube still returns Cancelled");
        CHECK_MSG(warm_up_solver(), "retry without the signal: the tables load");
        bool equalFiles = true;
        for (auto& entry : ref) {
            const fs::path f = cacheDir / entry.first;
            if (!fs::exists(f) || read_file(f) != entry.second) equalFiles = false;
        }
        CHECK_MSG(equalFiles && PRUNING_INITED == 1,
                  "after the retry the tables are identical to those of a clean preparation");
    }

    // --- (f) Shutdown: 4 searches in progress, cancellation is requested BEFORE waiting and all of them finish (none
    // is abandoned) ---
    {
        const int THREADS = 4;
        std::atomic<bool> release(false);
        solver_set_test_hook([&] {
            while (!release.load()) std::this_thread::yield();
        });   // holds each search already inside the lock
        reset_solver_stats();
        CancelRequest shutdownRequest;
        std::vector<SolveResult> results(THREADS);
        std::vector<std::thread> workers;
        for (int i = 0; i < THREADS; ++i)
            workers.emplace_back([&, i] { results[i] = solve_cube(cube, 60, &shutdownRequest); });
        while (solver_stats().active_searches < THREADS) std::this_thread::yield();   // all 4 are inside
        shutdownRequest.cancel();                                                     // first cancel...
        release = true;
        for (auto& h : workers) h.join();   // ...then wait: no thread is abandoned
        solver_set_test_hook(nullptr);
        int cancelledCount = 0;
        for (auto& r : results)
            if (r.status == SolutionStatus::Cancelled && r.moves.empty()) ++cancelledCount;
        CHECK_MSG(cancelledCount == THREADS,
                  "the 4 searches in progress end as Cancelled (not TimedOut) after cancelling");
        CHECK_MSG(solver_stats().active_searches == 0, "no search remains active");
        CHECK_MSG(solve_cube(cube).status == SolutionStatus::Success,
                  "after cancelling, a new search without a signal works");
    }
}

// ---------------------------------------------------------------------------------------------
// Versioned cache: previous format, version, identifier, size, header, load, trailing data and OUT-OF-DOMAIN
// VALUES (rejected) versus unusual but legitimate values (accepted). Rejected data is not used.
// ---------------------------------------------------------------------------------------------
namespace {
struct CacheTable {
    const char* name;
    void* data;
    std::size_t bytes;
    int elem;
};
}   // namespace

static std::vector<CacheTable> cache_tables() {
    return {{"twistMove", twistMove, sizeof(twistMove), 2},
            {"flipMove", flipMove, sizeof(flipMove), 2},
            {"FRtoBR_Move", FRtoBR_Move, sizeof(FRtoBR_Move), 2},
            {"URFtoDLF_Move", URFtoDLF_Move, sizeof(URFtoDLF_Move), 2},
            {"URtoDF_Move", URtoDF_Move, sizeof(URtoDF_Move), 2},
            {"URtoUL_Move", URtoUL_Move, sizeof(URtoUL_Move), 2},
            {"UBtoDF_Move", UBtoDF_Move, sizeof(UBtoDF_Move), 2},
            {"MergeURtoULandUBtoDF", MergeURtoULandUBtoDF, sizeof(MergeURtoULandUBtoDF), 2},
            {"Slice_URFtoDLF_Parity_Prun", Slice_URFtoDLF_Parity_Prun, sizeof(Slice_URFtoDLF_Parity_Prun), 1},
            {"Slice_URtoDF_Parity_Prun", Slice_URtoDF_Parity_Prun, sizeof(Slice_URtoDF_Parity_Prun), 1},
            {"Slice_Twist_Prun", Slice_Twist_Prun, sizeof(Slice_Twist_Prun), 1},
            {"Slice_Flip_Prun", Slice_Flip_Prun, sizeof(Slice_Flip_Prun), 1}};
}

static std::uint32_t fnv_test(const std::string& s, std::size_t n) {
    std::uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < n; ++i) {
        h ^= (unsigned char)s[i];
        h *= 16777619u;
    }
    return h;
}
static void put32(std::string& s, std::size_t pos, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) s[pos + i] = (char)(v >> (8 * i));
}
static void write_file(const fs::path& p, const std::string& c) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(c.data(), (std::streamsize)c.size());
}

TEST_CASE("cache: versioned format, header, domains and non-writable directory") {
    begin_case();
    const fs::path& work = g_work;
    const fs::path dir = work / "cache";
    CHECK_MSG(warm_up_solver(), "tables loaded");
    CHECK_MSG(reload_solver_tables(), "complete and valid cache to start from");
    const auto tables = cache_tables();
    std::map<std::string, std::string> original;
    for (const auto& t : tables) original[t.name] = read_file(dir / t.name);
    for (const auto& t : tables) {
        CHECK_MSG(original[t.name].size() == (std::size_t)CACHE_HEADER + t.bytes &&
                      original[t.name].compare(0, 4, "CCTB") == 0,
                  (std::string("format: CCTB header + data in ") + t.name).c_str());
    }
    const auto solves = [&]() {   // the tables must keep giving correct solutions
        auto scrambleMoves = scramble(20);
        SolveResult r = solve_cube(to_cube_not(scrambleMoves));
        return r.status == SolutionStatus::Success && to_cube_not(concatenate(scrambleMoves, r.moves)) == solved_cube();
    };

    // In-memory copy of the valid tables, to check that rejected data is NEVER used
    std::map<std::string, std::string> memoryCopy;
    for (const auto& t : tables) memoryCopy[t.name] = std::string((const char*)t.data, t.bytes);
    const auto memory_equal = [&]() {
        for (const auto& t : tables)
            if (std::memcmp(t.data, memoryCopy[t.name].data(), t.bytes) != 0) return false;
        return true;
    };

    // Base case: rewrites a file with 'fresh' and checks whether it is accepted (stays as is) or rejected (regenerated
    // identically)
    const auto testCase = [&](const char* label, const char* table, const std::string& fresh, bool isAccepted) {
        write_file(dir / table, fresh);
        const bool ok = reload_solver_tables();
        const std::string after = read_file(dir / table);
        const std::string e = std::string(label) + ": ";
        CHECK_MSG(ok && PRUNING_INITED == 1, (e + "the reload finishes fine").c_str());
        if (isAccepted) {
            CHECK_MSG(after == fresh, (e + "is ACCEPTED (legitimate value): the file is not regenerated").c_str());
            // the valid table is restored so no altered data is left behind
            fs::remove(dir / table);
            CHECK_MSG(reload_solver_tables() && read_file(dir / table) == original[table], (e + "restoration").c_str());
        } else {
            CHECK_MSG(after == original[table], (e + "is REJECTED and regenerated identical to the original").c_str());
            CHECK_MSG(memory_equal(),
                      (e + "the rejected data was not used: the in-memory tables are the valid ones").c_str());
        }
        CHECK_MSG(!has_temporaries(dir), (e + "no temporaries").c_str());
    };

    const std::string base = original["twistMove"];
    // --- Header / format ---
    {   // previous format: data + 4-byte checksum, no header
        std::string old = base.substr(CACHE_HEADER);
        std::string ck(4, '\0');
        put32(ck, 0, fnv_test(old, old.size()));
        testCase("previous format (no header)", "twistMove", old + ck, false);
    }
    {
        std::string c = base;
        put32(c, 4, 2);
        put32(c, 64, fnv_test(c, 64));
        testCase("version 2 (consistent header)", "twistMove", c, false);
    }
    {
        std::string c = base;
        put32(c, 4, 99);
        put32(c, 64, fnv_test(c, 64));
        testCase("future version", "twistMove", c, false);
    }
    {
        std::string c = base;
        c[8] = 'X';
        put32(c, 64, fnv_test(c, 64));
        testCase("identifier of another table (consistent header)", "twistMove", c, false);
    }
    { testCase("file of another table copied under this name", "twistMove", original["flipMove"], false); }
    {
        std::string c = base;
        put32(c, 40, 4);
        put32(c, 64, fnv_test(c, 64));
        testCase("different element size", "twistMove", c, false);
    }
    {
        std::string c = base;
        c[44] ^= 1;
        put32(c, 64, fnv_test(c, 64));
        testCase("different number of elements", "twistMove", c, false);
    }
    {
        std::string c = base;
        c[20] ^= 0x01;
        testCase("corrupt header (header checksum)", "twistMove", c, false);
    }
    {
        std::string c = base;
        put32(c, 68, 7);
        put32(c, 64, fnv_test(c, 64));
        testCase("reserved field not 0", "twistMove", c, false);
    }
    { testCase("trailing data at the end", "twistMove", base + "x", false); }
    {
        std::string c = base;
        c[CACHE_HEADER + 100] ^= 0x40;
        testCase("corrupt payload (data checksum)", "twistMove", c, false);
    }
    { testCase("header only", "twistMove", base.substr(0, CACHE_HEADER), false); }
    { testCase("file shorter than the header", "twistMove", base.substr(0, 10), false); }

    // --- Domains: a file is written with VALID header and checksums but an out-of-domain value ---
    const auto with_value = [&](const char* table, std::size_t element, int value, int elem) {
        std::string c = original[table];
        std::vector<unsigned char> data(c.begin() + CACHE_HEADER, c.end());
        if (elem == 2) {
            short v = (short)value;
            std::memcpy(&data[element * 2], &v, 2);
        } else
            data[element] = (unsigned char)value;
        const fs::path d2 = work / "poisoned_cache";
        fs::remove_all(d2);
        dump_to_file(data.data(), (int)data.size(), table, d2.string().c_str(), elem);   // correct header and checksums
        std::string r = read_file(d2 / table);
        fs::remove_all(d2);
        return r;
    };
    testCase("twistMove with a value = N_TWIST", "twistMove", with_value("twistMove", 1234, 2187, 2), false);
    testCase("twistMove with a negative value", "twistMove", with_value("twistMove", 5, -1, 2), false);
    testCase("flipMove with a value = N_FLIP", "flipMove", with_value("flipMove", 77, 2048, 2), false);
    testCase("FRtoBR_Move with a value = N_FRtoBR", "FRtoBR_Move", with_value("FRtoBR_Move", 900, 11880, 2), false);
    testCase("URFtoDLF_Move with a value = 20160", "URFtoDLF_Move", with_value("URFtoDLF_Move", 9999, 20160, 2), false);
    testCase("URtoUL_Move with a value = 1320", "URtoUL_Move", with_value("URtoUL_Move", 100, 1320, 2), false);
    testCase("UBtoDF_Move with a negative value", "UBtoDF_Move", with_value("UBtoDF_Move", 100, -1, 2), false);
    // URtoDF_Move: row 3, column 0 (U, phase 2 move) bounded; row 3, column 3 (R, phase 1) meaningless
    testCase("URtoDF_Move: phase 2 column out of domain", "URtoDF_Move",
             with_value("URtoDF_Move", 3 * 18 + 0, 20160, 2), false);
    testCase("URtoDF_Move: negative phase 2 column", "URtoDF_Move", with_value("URtoDF_Move", 3 * 18 + 0, -1, 2),
             false);
    testCase("URtoDF_Move: phase 1 column (meaningless) with an atypical value", "URtoDF_Move",
             with_value("URtoDF_Move", 3 * 18 + 3, 12345, 2), true);
    testCase("URtoDF_Move: phase 1 column with a negative value (also legitimate)", "URtoDF_Move",
             with_value("URtoDF_Move", 3 * 18 + 3, -777, 2), true);
    // Merge: -1 is a legitimate sentinel; -2 and N_URtoDF are not
    {
        std::size_t not_minus_one = 0;
        for (std::size_t i = 0; i < 336 * 336; ++i)
            if (((short*)MergeURtoULandUBtoDF)[i] != -1) {
                not_minus_one = i;
                break;
            }
        testCase("MergeURtoULandUBtoDF with -1 (legitimate sentinel)", "MergeURtoULandUBtoDF",
                 with_value("MergeURtoULandUBtoDF", not_minus_one, -1, 2), true);
        testCase("MergeURtoULandUBtoDF with -2", "MergeURtoULandUBtoDF",
                 with_value("MergeURtoULandUBtoDF", 4000, -2, 2), false);
        testCase("MergeURtoULandUBtoDF with N_URtoDF", "MergeURtoULandUBtoDF",
                 with_value("MergeURtoULandUBtoDF", 4000, 20160, 2), false);
    }
    // Pruning tables: nibble 15 (unvisited), duplicate zero, missing zero and Slice_Twist_Prun padding
    testCase("Slice_Flip_Prun with a nibble 15 (unvisited)", "Slice_Flip_Prun",
             with_value("Slice_Flip_Prun", 1000, 0xF3, 1), false);
    testCase("Slice_Flip_Prun with a second zero", "Slice_Flip_Prun", with_value("Slice_Flip_Prun", 1000, 0x00, 1),
             false);
    testCase("Slice_Flip_Prun without the solved-state zero", "Slice_Flip_Prun",
             with_value("Slice_Flip_Prun", 0, (original["Slice_Flip_Prun"][CACHE_HEADER] & 0xf0) | 0x01, 1), false);
    testCase("Slice_URtoDF_Parity_Prun with a nibble 15", "Slice_URtoDF_Parity_Prun",
             with_value("Slice_URtoDF_Parity_Prun", 5000, 0xFF, 1), false);
    {
        const std::size_t last = sizeof(Slice_Twist_Prun) - 1;
        testCase("Slice_Twist_Prun with the final padding not 15", "Slice_Twist_Prun",
                 with_value("Slice_Twist_Prun", last, 0x75, 1), false);
        testCase("Slice_Twist_Prun with 15 in the middle of the table", "Slice_Twist_Prun",
                 with_value("Slice_Twist_Prun", 2000, 0xF1, 1), false);
    }

    // --- NON-writable cache: the cache directory hangs off a regular file, so it can be neither created nor written
    // to.
    //     The cache is optional: the tables are computed in memory, the solver works and nothing is written outside.
    //     ---
    {
        const fs::path file = work / "file_not_directory";
        {
            std::ofstream f(file);
            f << "x";
        }
        CHECK_MSG(set_cache_directory((file / "cache").string()), "a cache path is accepted even if it cannot be used");
        const bool ok = reload_solver_tables();
        CHECK_MSG(ok && PRUNING_INITED == 1,
                  "non-writable cache: the tables are computed in memory and become available");
        CHECK_MSG(solves(), "non-writable cache: the solver solves correctly");
        CHECK_MSG(fs::is_regular_file(file) && fs::file_size(file) == 1,
                  "non-writable cache: nothing outside was modified");
        // Regression: the cache used the narrow (ANSI) file API, so on Windows a folder with characters outside the
        // active code page silently disabled the cache. The path is UTF-8 now and the tables must really be written
        // there.
        {
            const fs::path unicode = work / fs::u8path("cach\xC3\xA9 \xC3\xB1"
                                                       "and\xC3\xBA \xE6\x97\xA5\xE6\x9C\xAC");
            CHECK_MSG(set_cache_directory(unicode.u8string()), "a non-ASCII cache path is accepted");
            CHECK_MSG(reload_solver_tables() && solves(), "non-ASCII cache path: the tables load and the solver works");
            std::size_t written = 0;
            std::error_code ec;
            for (const auto& entry : fs::directory_iterator(unicode, ec))
                if (entry.is_regular_file() && entry.path().filename().string().find(".tmp.") == std::string::npos)
                    ++written;
            CHECK_MSG(written == tables.size(),
                      "non-ASCII cache path: every table file was written inside that folder");
            CHECK_MSG(reload_solver_tables() && solves(), "non-ASCII cache path: reload from the cache written there");
        }
        CHECK_MSG(set_cache_directory(dir.string()), "the valid cache is restored");
        CHECK_MSG(reload_solver_tables(), "reload from the valid cache");
        for (const auto& t : tables)
            CHECK_MSG(read_file(dir / t.name) == original[t.name],
                      (std::string("the valid cache is still intact: ") + t.name).c_str());
    }

    CHECK_MSG(solves(), "after all the cases the tables give correct solutions");
    CHECK_MSG(memory_equal(), "and the in-memory tables are exactly the valid ones");
}

// ---------------------------------------------------------------------------------------------
// verify(): ranges of individual permutations and orientations (before, eo[0]=2 and co[0]=3 were accepted and
// out-of-range ep[]/cp[] were used as indices).
TEST_CASE("verify: individual ranges") {
    begin_case();
    cubiecube_t* base = get_cubiecube();
    CHECK_MSG(base != nullptr, "get_cubiecube");
    if (!base) return;
    CHECK_MSG(verify(base) == 0, "the identity cube is valid");

    auto trial = [&](const char* name, auto&& modify, int expected) {
        cubiecube_t c = *base;
        modify(c);
        const int r = verify(&c);
        std::string m =
            std::string(name) + " -> code " + std::to_string(r) + " (expected " + std::to_string(expected) + ")";
        CHECK_MSG(r == expected, m.c_str());
    };
    // Individual orientations: the modular sum is valid but the specific piece is not
    trial("eo[0]=2 and eo[1]=0 (even sum)", [](cubiecube_t& c) { c.eo[0] = 2; }, -3);
    trial(
        "eo[0]=-1 and eo[1]=1 (even sum)",
        [](cubiecube_t& c) {
            c.eo[0] = -1;
            c.eo[1] = 1;
        },
        -3);
    trial("co[0]=3 (sum multiple of 3)", [](cubiecube_t& c) { c.co[0] = 3; }, -5);
    trial(
        "co[0]=-1 and co[1]=1",
        [](cubiecube_t& c) {
            c.co[0] = -1;
            c.co[1] = 1;
        },
        -5);
    // Out-of-range permutations: must never be used as an index
    trial("ep[0]=12", [](cubiecube_t& c) { c.ep[0] = (edge_t)12; }, -2);
    trial("ep[3]=-1", [](cubiecube_t& c) { c.ep[3] = (edge_t)-1; }, -2);
    trial("ep[5]=1000", [](cubiecube_t& c) { c.ep[5] = (edge_t)1000; }, -2);
    trial("cp[0]=8", [](cubiecube_t& c) { c.cp[0] = (corner_t)8; }, -4);
    trial("cp[7]=-5", [](cubiecube_t& c) { c.cp[7] = (corner_t)-5; }, -4);
    trial("cp[2]=1<<20", [](cubiecube_t& c) { c.cp[2] = (corner_t)(1 << 20); }, -4);
    // The previous checks are still in force
    trial("repeated edge", [](cubiecube_t& c) { c.ep[1] = c.ep[0]; }, -2);
    trial("repeated corner", [](cubiecube_t& c) { c.cp[1] = c.cp[0]; }, -4);
    trial("odd edge sum", [](cubiecube_t& c) { c.eo[0] = 1; }, -3);
    trial("twisted corner", [](cubiecube_t& c) { c.co[0] = 1; }, -5);
    trial("parity", [](cubiecube_t& c) { std::swap(c.ep[0], c.ep[1]); }, -6);
    cc_free(base);
}
