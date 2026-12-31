// Command-line options. Everything except --size is for development and tests only.
#pragma once

#include <string>

struct Options {
    // Benchmark mode: --bench [--msaa N] [--soft 0|1] [--no-shadows] [--no-sky] [--bloom V]
    bool bench = false, benchSoft = true, benchShadows = true, benchSky = true;
    float benchBloom = -1.0f;
    int samples = 4;        // MSAA 4x by default: smooths sticker edges
    bool verify = false;    // --verify: real renderer test (all combinations, no GL errors)
    bool probeGl = false;   // --probe-gl: create the window and the OpenGL 3.3 context, print the GL strings and exit
    bool capture = false;   // --capture: draw a few frames, save a PNG and exit (without touching settings.ini)
    bool captureWithHud = false;   // --with-hud: the capture includes the panels
    int framesTarget = 8;          // --frames N (with --capture)
    bool profile = false;          // --profile: reports slow frames and where the time went
    bool traceWork =
        false;   // --trace-work: print "WORK ..." lines when background work starts, ends or is cancelled (tests)
    int solveHoldMs = 0;   // --solve-hold-ms N: the solve worker waits (cancellably) N ms before searching (tests only)
    bool startInGame = false;    // --play: skip the menu
    std::string screenInitial;   // --screen menu|chapters|keys|tutorial
    int stepInitial = 0;         // --step N: tutorial step
    int sizeInitial = -1;        // --size N: start with an NxN cube
    // --animation LIST: start the 3x3 animations (snake, breathing, expansion; comma separated) in the game
    bool animSnake = false, animBreathing = false, animExpansion = false;
    // --window WxH (development): window size in screen coordinates; 0 = the default size
    int windowWidth = 0, windowHeight = 0;
    // --capture with --animation: every frame advances exactly one logic step, so the picture of frame N is
    // reproducible
    bool deterministicFrames() const { return capture && (animSnake || animBreathing || animExpansion); }
};

// Result of parsing the command line. `error` is non-empty for an invalid command line (exit code exit_code::Usage);
// `help` is set by -h/--help (print usage_text() and exit with exit_code::Ok).
struct ParseResult {
    Options options;
    bool help = false;
    bool version = false;   // --version: print "RubikCube <version>" and exit with exit_code::Ok
    std::string error;
};

// Strict parser: unknown options, missing values, partial numbers ("3x"), overflow, NaN/infinity, out-of-range values
// and incompatible combinations are errors. Never throws except std::bad_alloc.
ParseResult parse_options(int argc, const char* const argv[]);

// Usage text for --help and for error messages
std::string usage_text();

// Prints the key instructions to the console
void print_instructions();
