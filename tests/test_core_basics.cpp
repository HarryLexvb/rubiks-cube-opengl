// Basic core tests: isolation, move model, scramble generator, command line.
// Shared helpers and main(): test_support.h / test_support.cpp. Run one case: cubecore_tests -tc="solver*"
#include "test_support.h"

TEST_CASE("isolation: temporary directory, cache path and solved cube string") {
    // Only to check isolation: with CUBECORE_TEST_FORCE_EXCEPTION defined an exception is thrown halfway through
    // the run and it is verified (from outside) that the own directory is cleaned up anyway.
    // Only to check isolation: with CUBECORE_TEST_FORCE_EXCEPTION defined an exception is thrown halfway through
    {
        std::string v;
        if (read_env("CUBECORE_TEST_FORCE_EXCEPTION", v))
            throw std::runtime_error("exception forced to test the cleanup");
    }
    context = "seed=" + std::to_string(g_seed);
    const fs::path& work = g_work;
    // EXPLICIT paths: the solver uses the cache of the run's own temporary directory; the process's current directory
    // is not touched (the last test case checks that no "cache" appeared in the current directory).
    CHECK_MSG(set_cache_directory((work / "cache").string()), "the cache is configured with an explicit path");
    CHECK_MSG(!set_cache_directory(""), "an empty path is rejected");
    const std::string R = solved_cube();
    CHECK_MSG(R == "UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB", "the solved cube is the standard string");
}

TEST_CASE("move model: identities, inverses and encode") {
    const std::string R = solved_cube();
    begin_case();
    SUBCASE("identities and strict parser") {
        for (int i = 0; i < 6; ++i) {
            std::string c(1, FACES[i]);
            CHECK_MSG(to_cube_not({c, c, c, c}) == R, "four equal turns give the identity");
            CHECK_MSG(to_cube_not({c, c + "2"}) == to_cube_not({c + "'"}), "X X2 is equivalent to X'");
            CHECK_MSG(to_cube_not({c, c + "'"}) == R, "a move plus its inverse gives the identity");
            CHECK_MSG(to_cube_not({c + "2", c + "2"}) == R, "two double turns give the identity");
            CHECK_MSG(to_cube_not({c}) != R, "a turn changes the cube");
        }
        CHECK_MSG(to_cube_not({"R3", "X", "", "RR", "R'2"}) == R, "the strict parser ignores invalid moves");
    }
    SUBCASE("encode is read-only") {
        // encode() must be read-only: two calls on the SAME array, and the array does not change
        {
            char cube[6][3][3];
            cube::detail::solved_facelets(cube);
            cube::detail::moving(cube, {"R", "U", "F'", "D2", "L", "B"});
            char copy[6][3][3];
            std::memcpy(copy, cube, sizeof(cube));
            std::string first = cube::detail::encode(cube);
            CHECK_MSG(std::memcmp(copy, cube, sizeof(cube)) == 0, "encode does not modify the received array");
            std::string second = cube::detail::encode(cube);
            CHECK_MSG(first == second, "encode twice on the same array gives the same result");
            CHECK_MSG(first == to_cube_not({"R", "U", "F'", "D2", "L", "B"}), "encode matches to_cube_not");
        }
    }
}

TEST_CASE("scramble: reproducible, valid and without repeating a face") {
    const unsigned seed = g_seed;
    begin_case();
    SUBCASE("reproducible with a seed") {
        {
            scramble_seed(42);
            auto a = scramble(20);
            scramble_seed(42);
            auto b = scramble(20);
            CHECK_MSG(a == b, "the same seed produces the same scramble");
            CHECK_MSG(a.size() == 20, "scramble returns the requested amount");
            scramble_seed(seed);   // back to the run's seed
        }
    }
    SUBCASE("fixed sequences: the generator is platform independent") {
        // Golden values: the algorithm (xoshiro256** + splitmix64 + rejection sampling) is pure 64/32-bit integer code,
        // so these sequences must be identical on every platform and compiler. A change here is a change of the corpus.
        cube::ScrambleGenerator g(42);
        CHECK_MSG(text(g.scramble(10)) == "U2 F2 L U' R' L2 F2 U' F' L", "seed 42 gives the documented sequence");
        cube::ScrambleGenerator h(12345);
        CHECK_MSG(text(h.scramble(10)) == "D' B R' L B' U' R' F' U2 D2", "seed 12345 gives the documented sequence");
        cube::ScrambleGenerator k(42);
        CHECK_MSG(k.below(1000) == 718 && k.below(1000) == 782 && k.below(1000) == 210, "below() is reproducible");
    }
    SUBCASE("independent instances and bounded values") {
        cube::ScrambleGenerator a(7), b(7), c(8);
        const auto sa = a.scramble(30);
        CHECK_MSG(sa == b.scramble(30), "two instances with the same seed do not share state");
        CHECK_MSG(sa != c.scramble(30), "different seeds give different scrambles");
        cube::ScrambleGenerator d(9);
        int counts[3] = {0, 0, 0};
        bool inRange = true;
        for (int i = 0; i < 30000; ++i) {
            const std::uint32_t v = d.below(3);
            if (v > 2)
                inRange = false;
            else
                ++counts[v];
        }
        CHECK_MSG(inRange && d.below(0) == 0 && d.below(1) == 0, "below(n) stays in [0, n)");
        for (int n : counts) CHECK_MSG(n > 9500 && n < 10500, "below(3) is uniform within 5%");
        CHECK_MSG(a.scramble(-5).empty(), "a negative count gives an empty scramble");
    }
    SUBCASE("valid moves without repeating a face") {
        bool badScramble = false;
        for (int k = 0; k < 50; ++k) {
            auto s = scramble(25);
            context = "seed=" + std::to_string(seed) + " scramble=" + text(s);
            for (size_t i = 1; i < s.size(); ++i)
                if (s[i][0] == s[i - 1][0]) badScramble = true;
            for (auto& m : s)
                if (m.empty() || m.size() > 2 || std::string(FACES).find(m[0]) == std::string::npos) badScramble = true;
            if (badScramble) break;
        }
        CHECK_MSG(!badScramble, "scramble does not repeat the same face consecutively and only produces valid moves");
        CHECK_MSG(scramble(0).empty(), "scramble(0) is empty");
        context = "seed=" + std::to_string(seed);
    }
}

// Command line: strict parser. Each case is a defect of the previous atoi/strtol parser (silent acceptance of garbage).
static ParseResult parse(std::initializer_list<const char*> args) {
    std::vector<const char*> argv{"RubikCube"};
    argv.insert(argv.end(), args.begin(), args.end());
    return parse_options(static_cast<int>(argv.size()), argv.data());
}

TEST_CASE("options: strict command line") {
    begin_case();
    SUBCASE("valid combinations") {
        CHECK_MSG(parse({}).error.empty(), "no arguments is valid");
        auto r = parse({"--bench", "--msaa", "8", "--soft", "0", "--no-shadows", "--no-sky", "--bloom", "0.5"});
        CHECK_MSG(r.error.empty() && r.options.bench && r.options.samples == 8 && !r.options.benchSoft &&
                      !r.options.benchShadows && !r.options.benchSky && r.options.benchBloom == doctest::Approx(0.5f),
                  "bench with all its options");
        r = parse({"--capture", "--frames", "3", "--with-hud", "--screen", "keys", "--msaa", "0"});
        CHECK_MSG(r.error.empty() && r.options.capture && r.options.framesTarget == 3 && r.options.captureWithHud &&
                      r.options.screenInitial == "keys" && r.options.samples == 0,
                  "capture with a screen and the HUD");
        r = parse({"--screen", "tutorial", "--step", "4", "--size", "5", "--play"});
        CHECK_MSG(r.error.empty() && r.options.stepInitial == 4 && r.options.sizeInitial == 5,
                  "tutorial step and size");
        CHECK_MSG(parse({"--probe-gl"}).options.probeGl, "--probe-gl");
        r = parse({"--play", "--trace-work", "--solve-hold-ms", "15000"});
        CHECK_MSG(r.error.empty() && r.options.traceWork && r.options.solveHoldMs == 15000,
                  "test hooks of smoke_close");
    }
    SUBCASE("help wins and is not an error") {
        CHECK_MSG(parse({"--help"}).help && parse({"-h"}).help, "--help and -h");
        auto r = parse({"--bogus", "--help"});
        CHECK_MSG(r.help && r.error.empty(), "--help is honoured even next to an invalid option");
        CHECK_MSG(usage_text().find("Exit codes") != std::string::npos, "the usage text documents the exit codes");
    }
    SUBCASE("rejected input") {
        const std::vector<std::vector<const char*>> bad = {
            {"--solve-hold-ms", "100"},                     // needs --trace-work
            {"--trace-work", "--solve-hold-ms", "60001"},   // out of range
            {"--trace-work", "--solve-hold-ms", "-1"},
            {"--trace-work", "--bench"},   // interactive runs only
            {"--trace-work", "--capture"},
            {"--nope"},             // unknown option
            {"positional"},         // stray argument
            {"--size"},             // missing value
            {"--size", "--play"},   // the value is another option
            {"--size", "3x"},       // partial number
            {"--size", ""},         // empty
            {"--size", "1"},
            {"--size", "6"},
            {"--size", "-3"},                     // out of range
            {"--size", "99999999999999999999"},   // overflow
            {"--size", "3.5"},
            {"--msaa", "17"},
            {"--msaa", "abc"},
            {"--soft", "2"},
            {"--soft", "yes"},
            {"--bench", "--bloom", "nan"},
            {"--bench", "--bloom", "inf"},
            {"--bench", "--bloom", "-inf"},
            {"--bench", "--bloom", "1e999"},
            {"--bench", "--bloom", "2"},
            {"--bench", "--bloom", "-0.1"},
            {"--bench", "--bloom", "0.3abc"},
            {"--capture", "--frames", "0"},
            {"--capture", "--frames", "-1"},
            {"--screen", "nowhere"},
            {"--screen", "tutorial", "--step", "-1"},
            {"--bench", "--verify"},
            {"--capture", "--bench"},
            {"--verify", "--probe-gl"},   // exclusive modes
            {"--soft", "1"},
            {"--no-sky"},
            {"--bloom", "0.2"},   // bench-only options
            {"--frames", "3"},
            {"--with-hud"},   // capture-only options
            {"--step", "2"},
            {"--screen", "keys", "--step", "2"},   // step needs the tutorial
            {"--verify", "--play"},
            {"--bench", "--screen", "keys"},
        };
        for (const auto& args : bad) {
            std::vector<const char*> argv{"RubikCube"};
            argv.insert(argv.end(), args.begin(), args.end());
            const ParseResult r = parse_options(static_cast<int>(argv.size()), argv.data());
            std::string joined;
            for (const char* a : args) joined += std::string(a) + " ";
            CHECK_MESSAGE(!r.error.empty(), "must be rejected: " << joined);
        }
    }
}
