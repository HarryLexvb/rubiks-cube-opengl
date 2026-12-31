// Reproducible solver benchmark (CPU side). Complements `RubikCube --bench`, which measures GPU time of the renderer.
//
//   solver_bench info
//   solver_bench warmup [--runs N]                         cold table generation vs. load from a valid cache
//   solver_bench solve  [--count N] [--moves M] [--seed S] [--timeout SEC] [--dump FILE]
//   solver_bench 2x2    [--runs N]                         BFS table build of the 2x2 optimal solver
//
// What is measured, and how:
//  * Initialisation and search are separate. `warmup` times warm_up_solver() alone (cold = no cache directory, warm =
//  valid
//    cache). `solve` calls warm_up_solver() first, outside the timed region, and times only solve_cube().
//  * Wall time: std::chrono::steady_clock. CPU time: CPU time of the CALLING THREAD (GetThreadTimes /
//  CLOCK_THREAD_CPUTIME_ID).
//    GPU time is not measured here (see `RubikCube --bench`).
//  * Corpus: ScrambleGenerator(seed).scramble(M), N times. The corpus identifier printed with the results is an FNV-1a
//  hash of
//    all scrambles: two runs are comparable only if the identifier is equal. It is NOT the corpus of the historical
//    numbers in docs/PERFORMANCE.md (those used the old rand()-based generator).
//  * The cache used is a private temporary directory created by this tool and removed at exit; your real cache/ is
//  never touched.
// Exit codes: 0 ok, 1 failure (a solve failed or verification failed), 2 invalid command line.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <string>
#include <thread>
#include <vector>

#include "cube_n.h"
#include "notation.h"
#include "random.h"
#include "solve.h"
#include "solver_2x2.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <ctime>
#include <sys/resource.h>
#endif

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

double wallMs(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

// CPU time consumed by the calling thread, in milliseconds
double threadCpuMs() {
#ifdef _WIN32
    FILETIME creation, exited, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &creation, &exited, &kernel, &user)) return -1.0;
    auto toMs = [](const FILETIME& f) {
        return static_cast<double>((static_cast<std::uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime) / 1.0e4;
    };
    return toMs(kernel) +
           toMs(user);   // 100 ns units; Windows updates thread times at timer-tick granularity (~15.6 ms)
#else
    timespec ts{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) return -1.0;
    return static_cast<double>(ts.tv_sec) * 1000.0 + static_cast<double>(ts.tv_nsec) / 1.0e6;
#endif
}

double percentile(std::vector<double> v, double p) {   // nearest rank on a sorted copy
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const std::size_t index = std::min(v.size() - 1, static_cast<std::size_t>(p * static_cast<double>(v.size())));
    return v[index];
}
double mean(const std::vector<double>& v) {
    return v.empty() ? 0.0 : std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
}
// CPU time: on Windows GetThreadTimes only advances in timer ticks (~15.6 ms), so a single short operation reads 0
// or 15.6 ms. Only totals and means over many operations are meaningful; those are what is reported for CPU time.
void cpuSummary(const char* label, const std::vector<double>& v) {
    const double total = std::accumulate(v.begin(), v.end(), 0.0);
    std::printf("%-28s total %.1f  mean %.3f  (per-operation values are tick-limited on Windows)\n", label, total,
                mean(v));
}
void summary(const char* label, const std::vector<double>& v) {
    std::printf("%-28s median %.3f  mean %.3f  p95 %.3f  max %.3f  min %.3f\n", label, percentile(v, 0.5), mean(v),
                percentile(v, 0.95), v.empty() ? 0.0 : *std::max_element(v.begin(), v.end()),
                v.empty() ? 0.0 : *std::min_element(v.begin(), v.end()));
}

struct Args {
    std::string mode;
    long count = 1000, moves = 60, runs = 5, timeout = 5;
    std::uint64_t seed = 12345;
    std::string dump;
};

bool parseLong(const char* text, long low, long high, long& out) {
    char* end = nullptr;
    errno = 0;
    const long v = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE || v < low || v > high) return false;
    out = v;
    return true;
}

int usage(const char* problem) {
    if (problem) std::cerr << "solver_bench: " << problem << "\n\n";
    std::cerr << "Usage: solver_bench info\n"
                 "       solver_bench warmup [--runs N]\n"
                 "       solver_bench solve  [--count N] [--moves M] [--seed S] [--timeout SEC] [--dump FILE]\n"
                 "       solver_bench 2x2    [--runs N]\n"
                 "Defaults: --count 1000 --moves 60 --seed 12345 --timeout 5 --runs 5\n";
    return problem ? 2 : 0;
}

// A private cache directory, removed on destruction
class TempCache {
public:
    TempCache() {
        static int counter = 0;
        // May throw std::filesystem::filesystem_error: main() reports it and exits with 1
        path_ = fs::temp_directory_path() /
                ("cube_solver_bench_" + std::to_string(Clock::now().time_since_epoch().count()) + "_" +
                 std::to_string(counter++));
    }
    ~TempCache() {
        std::error_code ec;
        fs::remove_all(path_, ec);
    }
    TempCache(const TempCache&) = delete;
    TempCache& operator=(const TempCache&) = delete;
    const fs::path& path() const { return path_; }
    // The solver API takes UTF-8 (core_api/solve.h); path().string() would be the ANSI code page on Windows
    std::string utf8() const { return path_.u8string(); }
    void clear() {
        std::error_code ec;
        fs::remove_all(path_, ec);
    }

private:
    fs::path path_;
};

constexpr std::size_t kCacheFiles = 12;   // tables written by the solver (see docs/PERFORMANCE.md)

bool useCache(const TempCache& cache) {
    if (set_cache_directory(cache.utf8())) return true;
    std::cerr << "cannot use the cache directory " << cache.utf8() << "\n";
    return false;
}

std::size_t cacheFiles(const TempCache& cache) {
    std::size_t files = 0;
    std::error_code ec;
    for (fs::directory_iterator it(cache.path(), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (it->is_regular_file(e2)) ++files;
    }
    return files;
}

std::uint64_t fnv1a(std::uint64_t h, const std::string& s) {   // each scramble ends with a separator byte
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    h ^= '\n';
    return h * 1099511628211ULL;
}

int info() {
    std::printf("solver_bench: CPU-side solver benchmark (GPU: RubikCube --bench)\n");
#if defined(__clang__)
    std::printf("compiler: clang %s\n", __clang_version__);
#elif defined(__GNUC__)
    std::printf("compiler: gcc %d.%d.%d\n", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#elif defined(_MSC_VER)
    std::printf("compiler: msvc %d\n", _MSC_VER);
#endif
#ifdef NDEBUG
    std::printf("build: NDEBUG (optimised)\n");
#else
    std::printf("build: assertions enabled (NOT representative: use a Release build)\n");
#endif
    std::printf("hardware threads: %u\n", std::thread::hardware_concurrency());
    return 0;
}

int warmup(const Args& a) {
    TempCache cache;
    std::vector<double> coldWall, coldCpu, warmWall, warmCpu;
    // Each run: empty cache directory => reload_solver_tables() discards the loaded tables and generates them (cold);
    // the second call finds the cache files just written and loads them (warm).
    for (long run = 0; run < a.runs; ++run) {
        cache.clear();
        if (!useCache(cache)) return 1;
        const double c0 = threadCpuMs();
        const auto t0 = Clock::now();
        const bool ok = reload_solver_tables();   // cold: empty cache directory
        const auto t1 = Clock::now();
        const double c1 = threadCpuMs();
        if (!ok) return std::cerr << "cold generation failed\n", 1;
        // A "load from cache" time is only meaningful if the cold run really wrote a complete cache
        if (cacheFiles(cache) != kCacheFiles)
            return std::cerr << "cold generation did not write the " << kCacheFiles << " cache files (found "
                             << cacheFiles(cache) << " in " << cache.utf8()
                             << "): load times would not be cache loads\n",
                   1;
        coldWall.push_back(wallMs(t0, t1));
        coldCpu.push_back(c1 - c0);
        const double c2 = threadCpuMs();
        const auto t2 = Clock::now();
        const bool ok2 = reload_solver_tables();   // warm: cache files from the previous call
        const auto t3 = Clock::now();
        const double c3 = threadCpuMs();
        if (!ok2) return std::cerr << "load from cache failed\n", 1;
        warmWall.push_back(wallMs(t2, t3));
        warmCpu.push_back(c3 - c2);
    }
    std::size_t files = 0, bytes = 0;
    {
        std::error_code ec;
        for (fs::directory_iterator it(cache.path(), ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code e2;
            if (it->is_regular_file(e2)) {
                ++files;
                bytes += static_cast<std::size_t>(it->file_size(e2));
            }
        }
    }
    if (files != kCacheFiles)
        return std::cerr << "expected " << kCacheFiles << " cache files, found " << files << "\n", 1;
    std::printf("runs: %ld (milliseconds)\n", a.runs);
    summary("cold generation, wall", coldWall);
    cpuSummary("cold generation, thread CPU", coldCpu);
    summary("load from cache, wall", warmWall);
    cpuSummary("load from cache, thread CPU", warmCpu);
    std::printf("cache on disk: %zu files, %zu bytes\n", files, bytes);
    return 0;
}

int solveCorpus(const Args& a) {
    TempCache cache;
    if (!useCache(cache)) return 1;
    const auto w0 = Clock::now();
    if (!warm_up_solver())
        return std::cerr << "warm_up_solver failed\n", 1;   // initialisation: NOT part of the search timings
    std::printf("initialisation (cold, outside the timed search): %.1f ms\n", wallMs(w0, Clock::now()));

    cube::ScrambleGenerator gen(a.seed);
    std::vector<std::vector<std::string>> corpus;
    corpus.reserve(static_cast<std::size_t>(a.count));
    std::uint64_t id = 14695981039346656037ULL;
    for (long i = 0; i < a.count; ++i) {
        corpus.push_back(gen.scramble(static_cast<int>(a.moves)));
        std::string joined;
        for (const auto& m : corpus.back()) joined += m + ' ';
        id = fnv1a(id, joined);
    }
    if (!a.dump.empty()) {
        std::ofstream out(a.dump);
        for (const auto& s : corpus) {
            for (const auto& m : s) out << m << ' ';
            out << '\n';
        }
        if (!out) return std::cerr << "could not write " << a.dump << "\n", 1;
    }
    std::printf("corpus: seed=%llu count=%ld moves=%ld id=%016llx (generator: cube::ScrambleGenerator)\n",
                static_cast<unsigned long long>(a.seed), a.count, a.moves, static_cast<unsigned long long>(id));

    std::vector<double> wall, cpu, lengths;
    std::map<int, int> histogram;
    int failures = 0, unverified = 0;
    for (const auto& scrambleMoves : corpus) {
        const std::string facelets = cube::to_cube_not(scrambleMoves);
        const double c0 = threadCpuMs();
        const auto t0 = Clock::now();
        const SolveResult r = solve_cube(facelets, a.timeout);
        const auto t1 = Clock::now();
        const double c1 = threadCpuMs();
        if (r.status != SolutionStatus::Success && r.status != SolutionStatus::Solved) {
            ++failures;
            continue;
        }
        std::vector<std::string> all = scrambleMoves;
        all.insert(all.end(), r.moves.begin(), r.moves.end());
        if (cube::to_cube_not(all) != cube::to_cube_not({})) ++unverified;   // the solution must really solve it
        wall.push_back(wallMs(t0, t1));
        cpu.push_back(c1 - c0);
        lengths.push_back(static_cast<double>(r.moves.size()));
        ++histogram[static_cast<int>(r.moves.size())];
    }
    std::printf("solved: %zu  failed/timed out: %d  not verified as solved: %d\n", wall.size(), failures, unverified);
    summary("solve time, wall (ms)", wall);
    cpuSummary("solve time, thread CPU (ms)", cpu);
    summary("solution length (moves)", lengths);
    std::printf("length histogram:");
    for (const auto& [len, n] : histogram) std::printf("  %d:%d", len, n);
    std::printf("\n");
    return failures == 0 && unverified == 0 ? 0 : 1;
}

int twoByTwo(const Args& a) {
    std::vector<double> wall, cpu;
    solver2x2::Table last;
    for (long run = 0; run < a.runs; ++run) {
        const double c0 = threadCpuMs();
        const auto t0 = Clock::now();
        solver2x2::Table t = solver2x2::build_table();
        const auto t1 = Clock::now();
        const double c1 = threadCpuMs();
        wall.push_back(wallMs(t0, t1));
        cpu.push_back(c1 - c0);
        last = std::move(t);
    }
    std::printf("2x2 optimal solver, BFS table build, runs: %ld (milliseconds)\n", a.runs);
    summary("build, wall", wall);
    cpuSummary("build, thread CPU", cpu);
    std::printf("positions reached: %zu  depth: %d  depth histogram:", last.reached, last.max);
    for (int d = 0; d <= last.max; ++d) std::printf(" %d:%u", d, last.perDepth[static_cast<std::size_t>(d)]);
    std::printf("\n");
    return 0;
}

}   // namespace

static int run(int argc, char** argv) {
    if (argc < 2) return usage("missing mode");
    Args a;
    a.mode = argv[1];
    if (a.mode == "-h" || a.mode == "--help") return usage(nullptr);
    if (a.mode != "info" && a.mode != "warmup" && a.mode != "solve" && a.mode != "2x2") return usage("unknown mode");
    for (int i = 2; i < argc; ++i) {
        const std::string opt = argv[i];
        if (i + 1 >= argc) return usage(("option " + opt + " needs a value").c_str());
        const char* value = argv[++i];
        long n = 0;
        if (opt == "--count" && a.mode == "solve") {
            if (!parseLong(value, 1, 1000000, n)) return usage("--count expects 1..1000000");
            a.count = n;
        } else if (opt == "--moves" && a.mode == "solve") {
            if (!parseLong(value, 1, 1000, n)) return usage("--moves expects 1..1000");
            a.moves = n;
        } else if (opt == "--seed" && a.mode == "solve") {
            if (!parseLong(value, 0, 2147483647L, n)) return usage("--seed expects 0..2147483647");
            a.seed = static_cast<std::uint64_t>(n);
        } else if (opt == "--timeout" && a.mode == "solve") {
            if (!parseLong(value, 1, 3600, n)) return usage("--timeout expects 1..3600");
            a.timeout = n;
        } else if (opt == "--dump" && a.mode == "solve") {
            a.dump = value;
        } else if (opt == "--runs" && (a.mode == "warmup" || a.mode == "2x2")) {
            if (!parseLong(value, 1, 1000, n)) return usage("--runs expects 1..1000");
            a.runs = n;
        } else {
            return usage(("invalid option " + opt + " for mode " + a.mode).c_str());
        }
    }
    if (a.mode == "info") return info();
    if (a.mode == "warmup") return warmup(a);
    if (a.mode == "solve") return solveCorpus(a);
    return twoByTwo(a);
}

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) { std::cerr << "solver_bench: error: " << e.what() << "\n"; } catch (...) {
        std::cerr << "solver_bench: unknown error\n";
    }
    return 1;
}
