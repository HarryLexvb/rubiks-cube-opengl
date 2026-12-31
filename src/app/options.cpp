#include "options.h"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string>

namespace {

bool parseInt(const std::string& text, int low, int high, int& out) {
    int value = 0;
    const char* begin = text.c_str();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value, 10);   // whole text or nothing; reports overflow
    if (text.empty() || result.ec != std::errc() || result.ptr != end) return false;
    if (value < low || value > high) return false;
    out = value;
    return true;
}

bool parseFinite(const std::string& text, double low, double high, double& out) {
    if (text.empty()) return false;
    char* end = nullptr;
    errno = 0;
    const double value = std::strtod(text.c_str(), &end);
    if (end != text.c_str() + text.size() || errno == ERANGE) return false;
    if (!std::isfinite(value) || value < low || value > high) return false;   // NaN and infinity are rejected here
    out = value;
    return true;
}

bool isScreen(const std::string& s) { return s == "menu" || s == "chapters" || s == "keys" || s == "tutorial"; }

}   // namespace

std::string usage_text() {
    return "Usage: RubikCube [options]\n"
           "\n"
           "Interactive:\n"
           "  --play                  start in free play (no start menu)\n"
           "  --size N                start with an NxN cube, N = 2..5\n"
           "  --screen NAME           start on menu | chapters | keys | tutorial\n"
           "  --step N                tutorial step to start on (needs --screen tutorial), N >= 0\n"
           "  --msaa N                multisampling, N = 0..16 (default 4)\n"
           "  --animation LIST        start the 3x3 animations: snake, breathing, expansion (comma separated)\n"
           "  --window WxH            window size in screen coordinates, 200..8192 each\n"
           "  --profile               report frames slower than 40 ms\n"
           "  --trace-work            (tests) print WORK lines when the solver warm-up / a solve starts, ends or is "
           "cancelled\n"
           "  --solve-hold-ms N       (tests, needs --trace-work) the solve worker waits N ms (cancellable) before "
           "searching\n"
           "  -h, --help              show this text and exit\n"
           "  --version               print the version and exit\n"
           "\n"
           "Development (never touch settings.ini; at most one of --bench, --verify, --capture, --probe-gl):\n"
           "  --capture [--frames N] [--with-hud]   draw N frames (N >= 1), save a PNG in captures/ and exit\n"
           "  --bench [--soft 0|1] [--no-shadows] [--no-sky] [--bloom V]   GPU time per frame; V = 0..1.5\n"
           "  --verify                renderer self test; exit 0 = ok\n"
           "  --probe-gl              create the OpenGL 3.3 context, print it and exit\n"
           "\n"
           "Exit codes: 0 ok, 1 runtime failure, 2 invalid command line,\n"
           "            77 skipped (--verify/--probe-gl only: no display or no OpenGL 3.3 context).\n";
}

ParseResult parse_options(int argc, const char* const argv[]) {
    ParseResult r;
    Options& o = r.options;
    bool softGiven = false, shadowsGiven = false, skyGiven = false, bloomGiven = false;
    bool framesGiven = false, hudGiven = false, stepGiven = false, holdGiven = false;

    auto fail = [&](const std::string& message) {
        r.error = message;
        return r;
    };
    for (int i = 1; i < argc; ++i) {   // --help wins over any other problem on the command line
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            r.help = true;
            return r;
        }
        if (a == "--version") r.version = true;
    }
    if (r.version) return r;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        // Value of an option that needs one: the next argument (which must not look like another option)
        auto value = [&](std::string& out) {
            if (i + 1 >= argc) return false;
            const std::string next = argv[i + 1];
            if (next.size() >= 2 && next[0] == '-' && next[1] == '-') return false;
            out = next;
            ++i;
            return true;
        };
        std::string v;
        if (a == "--bench") {
            o.bench = true;
        } else if (a == "--verify") {
            o.verify = true;
        } else if (a == "--probe-gl") {
            o.probeGl = true;
        } else if (a == "--capture") {
            o.capture = true;
        } else if (a == "--play") {
            o.startInGame = true;
        } else if (a == "--profile") {
            o.profile = true;
        } else if (a == "--trace-work") {
            o.traceWork = true;
        } else if (a == "--no-shadows") {
            o.benchShadows = false;
            shadowsGiven = true;
        } else if (a == "--no-sky") {
            o.benchSky = false;
            skyGiven = true;
        } else if (a == "--with-hud") {
            o.captureWithHud = true;
            hudGiven = true;
        } else if (a == "--animation" || a == "--window") {
            if (!value(v)) return fail("option " + a + " needs a value");
            if (a == "--animation") {
                std::size_t from = 0;
                while (from <= v.size()) {
                    const std::size_t to = std::min(v.find(',', from), v.size());
                    const std::string name = v.substr(from, to - from);
                    if (name == "snake")
                        o.animSnake = true;
                    else if (name == "breathing")
                        o.animBreathing = true;
                    else if (name == "expansion")
                        o.animExpansion = true;
                    else
                        return fail("--animation expects snake, breathing or expansion (comma separated), got '" + v +
                                    "'");
                    from = to + 1;
                }
            } else {
                const std::size_t x = v.find('x');
                int w = 0, h = 0;
                if (x == std::string::npos || !parseInt(v.substr(0, x), 200, 8192, w) ||
                    !parseInt(v.substr(x + 1), 200, 8192, h))
                    return fail("--window expects WIDTHxHEIGHT (200..8192 each), got '" + v + "'");
                o.windowWidth = w;
                o.windowHeight = h;
            }
        } else if (a == "--msaa" || a == "--soft" || a == "--size" || a == "--step" || a == "--frames" ||
                   a == "--bloom" || a == "--screen" || a == "--solve-hold-ms") {
            if (!value(v)) return fail("option " + a + " needs a value");
            int n = 0;
            double d = 0.0;
            if (a == "--msaa") {
                if (!parseInt(v, 0, 16, n)) return fail("--msaa expects an integer 0..16, got '" + v + "'");
                o.samples = n;
            } else if (a == "--soft") {
                if (!parseInt(v, 0, 1, n)) return fail("--soft expects 0 or 1, got '" + v + "'");
                o.benchSoft = n != 0;
                softGiven = true;
            } else if (a == "--size") {
                if (!parseInt(v, 2, 5, n)) return fail("--size expects an integer 2..5, got '" + v + "'");
                o.sizeInitial = n;
            } else if (a == "--step") {
                if (!parseInt(v, 0, 1000000, n)) return fail("--step expects an integer >= 0, got '" + v + "'");
                o.stepInitial = n;
                stepGiven = true;
            } else if (a == "--frames") {
                if (!parseInt(v, 1, 100000, n)) return fail("--frames expects an integer 1..100000, got '" + v + "'");
                o.framesTarget = n;
                framesGiven = true;
            } else if (a == "--bloom") {
                if (!parseFinite(v, 0.0, 1.5, d)) return fail("--bloom expects a number 0..1.5, got '" + v + "'");
                o.benchBloom = static_cast<float>(d);
                bloomGiven = true;
            } else if (a == "--solve-hold-ms") {
                if (!parseInt(v, 0, 60000, n))
                    return fail("--solve-hold-ms expects an integer 0..60000, got '" + v + "'");
                o.solveHoldMs = n;
                holdGiven = true;
            } else {   // --screen
                if (!isScreen(v)) return fail("--screen expects menu, chapters, keys or tutorial, got '" + v + "'");
                o.screenInitial = v;
            }
        } else {
            return fail("unknown option '" + a + "'");
        }
    }
    const int modes = (o.bench ? 1 : 0) + (o.verify ? 1 : 0) + (o.capture ? 1 : 0) + (o.probeGl ? 1 : 0);
    if (modes > 1) return fail("--bench, --verify, --capture and --probe-gl are mutually exclusive");
    if (!o.bench && (softGiven || shadowsGiven || skyGiven || bloomGiven))
        return fail("--soft, --no-shadows, --no-sky and --bloom need --bench");
    if (!o.capture && (framesGiven || hudGiven)) return fail("--frames and --with-hud need --capture");
    if (holdGiven && !o.traceWork) return fail("--solve-hold-ms needs --trace-work");
    if ((o.traceWork || holdGiven) && (o.bench || o.verify || o.capture || o.probeGl))
        return fail("--trace-work and --solve-hold-ms are for interactive runs only");
    if ((o.bench || o.verify || o.probeGl) && (o.animSnake || o.animBreathing || o.animExpansion))
        return fail("--animation cannot be combined with --bench, --verify or --probe-gl");
    if (stepGiven && o.screenInitial != "tutorial") return fail("--step needs --screen tutorial");
    if ((o.bench || o.verify || o.probeGl) && (o.startInGame || !o.screenInitial.empty()))
        return fail("--play and --screen cannot be combined with --bench, --verify or --probe-gl");
    return r;
}
