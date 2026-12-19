# Development guide

Build, development flags, sanitizers, packaging and the test list. For the design, see [ARCHITECTURE.md](ARCHITECTURE.md);
for measurements, see [PERFORMANCE.md](PERFORMANCE.md).

## Requirements

* CMake 3.20 or later (3.25 or later to use `CMakePresets.json`) and a C++17 compiler. The only operating-system-specific
  code is in `src/platform/` (Win32 and POSIX implementations). Toolchains and their verification status:

  | Toolchain | Status |
  | --- | --- |
  | Windows, TDM-GCC 10.3 / MinGW Makefiles | built and tested locally, including window tests |
  | Windows, MSVC 19.44 (Visual Studio 2022) | built and tested locally, including window tests |
  | Windows, MSYS2 MinGW64 | written in CI, **not executed** |
  | Linux GCC / Clang (X11, Wayland) | written in CI, **not executed** (no Linux machine was available) |
  | macOS | not supported / not tested; not in CI |

* Linux: the X11 and/or Wayland development packages that GLFW needs plus OpenGL headers. On Debian/Ubuntu:
  `sudo apt install build-essential cmake git pkg-config xorg-dev libgl1-mesa-dev libwayland-dev libxkbcommon-dev
  wayland-protocols extra-cmake-modules`. If the Wayland packages are missing, CMake builds X11 only
  (`-DGLFW_BUILD_WAYLAND=ON|OFF` overrides).
* An OpenGL 3.3 capable GPU/driver.
* [GLFW](https://www.glfw.org/), [GLM](https://github.com/g-truc/glm) and [Dear ImGui](https://github.com/ocornut/imgui)
  are downloaded by CMake (`FetchContent`, pinned to exact commits; the first configure needs internet). The tests also
  fetch doctest. [GLAD 2](https://github.com/Dav1dde/glad) and [stb](https://github.com/nothings/stb) are bundled in
  `third_party/` (see its README). Versions and provenance: [DEPENDENCIES.md](DEPENDENCIES.md).
* Runtime dependencies of the executable: Windows builds link the C/C++ runtime statically (`CUBE_STATIC_RUNTIME=ON`, the
  default; MSVC `/MT`, MinGW `-static`), so only Windows system DLLs are needed; the `installed_package` test checks the
  import table. On Linux the usual shared system libraries are used. OpenGL is loaded by GLFW from the driver.

## Build and run

Single-configuration generators (MinGW Makefiles, Unix Makefiles, Ninja) take the build type at configure time;
`Release` is the default. Multi-configuration generators (Visual Studio, Xcode, Ninja Multi-Config) take it at build and
test time. The executable and its `image/` folder always end up together in the directory of the selected configuration.

```
# MinGW (gcc and mingw32-make in PATH)
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
build\RubikCube.exe

# Visual Studio 2022 (run from any shell; no vcvars needed)
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\RubikCube.exe
ctest --test-dir build -C Release --output-on-failure

# Linux
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
build/RubikCube
```

Presets (`CMakePresets.json`, no absolute paths; `cmake --list-presets=all` must succeed and CI checks it, and runs a configure/build/test flow with `core-only`): `cmake --preset mingw-release` (or `msvc`, `linux-release`,
`core-only`), then `cmake --build --preset <name>` and `ctest --preset <name>`. Build directories go to `build/<preset>`.

`Release` uses each compiler's own optimisation flags (GCC/Clang `-O3`, MSVC `/O2`). The executable finds `image/` and the
solver `cache/` next to itself, so it can be launched from any folder. Minimal configurations stay supported:
`-DCUBE_BUILD_APP=OFF` (core and its tests, no GLFW/OpenGL/ImGui), `-DBUILD_TESTING=OFF` (no tests, no doctest),
`-DCUBE_BUILD_TOOLS=OFF` (no benchmark tool, no GLM when combined with the two above).

## Command line

`RubikCube --help` prints this table. Parsing is strict: unknown options, missing values, partial numbers (`3x`),
overflow, NaN/infinity, out-of-range values and incompatible combinations are errors.

| Flag | What it does |
| --- | --- |
| `-h`, `--help`, `--version` | Usage text / version, exit code 0 |
| `--play` | Start directly in free play (no menu) |
| `--screen menu\|chapters\|keys\|tutorial` and `--step N` | Start on that screen (`--step` needs `--screen tutorial`) |
| `--size N` | Start with an NxN cube (2 to 5) |
| `--msaa N` | Multisampling 0 to 16 |
| `--capture [--frames N] [--with-hud]` | Draw N frames, save a PNG in `captures/` and exit |
| `--bench [--soft 0\|1] [--no-shadows] [--no-sky] [--bloom V]` | Measure the GPU time of one frame and print a `BENCH` line |
| `--verify` | Real-renderer self test (see the test list); exit code 0 = ok |
| `--probe-gl` | Create the OpenGL 3.3 context, print the driver strings and exit |
| `--profile` | Print a line for every frame slower than 40 ms, with the time split by stage |
| `--animation snake,breathing,expansion` | Start selected 3x3 animations (comma-separated) |
| `--window WxH` | Set the initial window size (200 to 8192 pixels per dimension) |
| `--trace-work` | (tests) Print `WORK ...` lines when the solver warm-up or a solve starts/ends and what is still active when the window closes; used by `smoke_close` |
| `--solve-hold-ms N` | (tests, needs `--trace-work`) The solve worker waits N ms (cancellably) before searching, so a test can close the window with a solve that is provably active |

`--bench`, `--verify`, `--capture` and `--probe-gl` are mutually exclusive and never touch your `settings.ini`.

**Exit codes** (`src/app/exit_codes.h`): `0` ok, `1` runtime failure (GLFW/OpenGL/renderer start-up, failed self test,
uncaught exception), `2` invalid command line, `77` skipped. `77` is produced **only** by `--verify` and `--probe-gl`, and
only when GLFW's own error code says that there is no display, no platform or no OpenGL 3.3 context. CTest maps 77 to
"skipped"; the PowerShell smoke tests call `--probe-gl` first and skip only on 77, so a crash, a missing DLL or any other
start-up failure **fails** them (`smoke_harness_selftest` proves it with stand-in executables).

## First run and troubleshooting

* **First run:** the solver tables are loaded in the background at start-up. The first time they are computed (about half
  a second on the measuring machine) and stored in `cache/` next to the executable. Each file carries a checksum; a
  missing, truncated or corrupt file is regenerated automatically.
* **Solving never freezes the window:** the solution is computed in a separate thread (5 s limit). If it fails, the cube
  keeps its state and the console says why (invalid configuration, timeout or internal error).
* **Idle CPU:** when nothing is moving the application sleeps until the next event instead of redrawing 60 times per
  second.
* **Texture not found:** if `image/colors.jpg` is missing the cube is drawn with a white texture. Re-run the build so
  CMake copies `image/` next to the executable.
* **`dubious ownership` when CMake downloads GLFW/GLM** (the repository is on a drive that does not record owners, for
  example a USB stick): trust only the paths Git complains about with `git config --global --add safe.directory <path>`,
  build in a folder on a drive that records owners, or point CMake to existing sources with
  `-DFETCHCONTENT_SOURCE_DIR_GLFW=<dir> -DFETCHCONTENT_SOURCE_DIR_GLM=<dir>`.

## Packaging

```
cmake --build build --config Release            # --config only with multi-config generators
cpack --config build/CPackConfig.cmake -C Release -B package      # -C only with multi-config generators
```

This produces `package/RubikCube-<version>-<system>-<arch>.zip` (Windows) or `.tar.gz` with: the executable, `image/`,
`LICENSE`, `COPYRIGHT.md`, `THIRD_PARTY_NOTICES.md`, `CHANGELOG.md`, `README.txt` (usage) and `licenses/` (texts of GLFW, GLM and Dear ImGui,
copied from the sources that were built). `cmake --install build --prefix <dir>` installs the same layout. `cache/` is not
included: the program generates it next to the executable (or keeps the tables in memory if that folder is not writable).
The procedure and contents are reproducible; the archive is not guaranteed to be byte-identical between runs
(file timestamps). The `installed_package` test checks the contents, that `image/colors.jpg` is identical, that there is no
`cache/`, and the executable's runtime dependencies; `smoke_package` runs the installed package from an unrelated folder.

## Sanitizers and coverage

`-DCUBE_SANITIZERS=ON` instruments the core, its tests, the graphics tests and the application (GCC/Clang: address +
undefined; MSVC: address). TDM-GCC cannot do it; use Visual Studio 2022 with `Release`/`RelWithDebInfo` and
`ASAN_OPTIONS=detect_leaks=0` (the tests inject failures into `operator new`, which MSVC's Debug STL turns into
`std::terminate`).

`-DCUBE_COVERAGE=ON` adds a `coverage` target (needs gcovr or lcov; GCC/Clang).

## Formatting and static analysis

* **clang-format 23.1.5** (the version `.clang-format` was written with; it exists on PyPI: `pip install clang-format==23.1.5`)
  formats every first-party file. Check or fix:
  `git ls-files 'src/**/*.cpp' 'src/**/*.h' 'core_api/*.h' 'tests/*.cpp' 'tools/*.cpp' | xargs clang-format --dry-run --Werror`
  (`-i` instead of `--dry-run --Werror` to fix). `third_party/` is excluded. CI runs the same command.
* **clang-tidy 23.1.6** (`pip install clang-tidy==23.1.6`) with the checks and the documented exceptions in `.clang-tidy`:
  `cmake -S . -B build -DCUBE_CLANG_TIDY=ON -DCUBE_CLANG_TIDY_EXE=clang-tidy` and build; every diagnostic is an error
  (`--warnings-as-errors=*`) and only first-party targets are analysed. CI runs it on Linux.

## Benchmarks

* **GPU / renderer:** `RubikCube --bench ...` (GPU time of the scene with a timer query).
* **Solver / CPU:** `cmake --build build --target solver_bench`, then (from the build directory; `Release\solver_bench.exe`
  with Visual Studio):

```
solver_bench info                                          # compiler, build type, threads
solver_bench warmup --runs 5                               # cold table generation vs. load from a valid cache
solver_bench solve --count 1000 --moves 60 --seed 12345    # 1000 scrambles of 60 moves, 5 s limit each
solver_bench solve --count 1000 --moves 25 --seed 777 --dump corpus.txt   # also write the scrambles
solver_bench 2x2 --runs 5                                  # 2x2 optimal solver BFS table build
```

Initialisation (`warm_up_solver`) is always outside the timed search; wall time and the CPU time of the calling thread are
reported separately; GPU time is only in `--bench`. The benchmark uses a private temporary cache directory (removed at
exit), never your `cache/`. Each `solve` run prints a **corpus id** (hash of all scrambles): compare two runs only if the id is
equal. Results and methodology: [PERFORMANCE.md](PERFORMANCE.md). Exit code 0 only if every scramble was solved and the
solution was verified by applying it.

## Tests

```
ctest --test-dir build --output-on-failure            # add -C Release with multi-config generators
```

| Test | What it covers |
| --- | --- |
| `cubecore_tests_seed_1111/2222/3333` | Core suite (`tests/test_core_basics.cpp`, `test_core_solver.cpp`, `test_core_app_logic.cpp`, with shared helpers, the failure-injecting `operator new` and `main()` in `test_support.*`; run one case with `cubecore_tests -tc="solver*"`), once per random seed: solver, cache, cancellation, move model, scramble generator, strict command-line parser, light/shadow maths, picking, settings, NxN model, 2x2 solver (BFS reproduces the published depth distribution), tutorial logic, floor height, and a key-table drift test that fails if a key handled in the input code is not documented in `key_help.h` |
| `graphics_ownership_and_transactions` | Pieces, cubes and controllers against a fake OpenGL: ownership, transactions, exact animation, undo/redo, step-by-step, timer, NxN flow |
| `header_linking`, `repo_hygiene`, `resources_restore`, `installed_package` | Header link test, repository hygiene guard, resources restored next to the executable of the selected configuration, installed package contents and runtime dependencies |
| `cli_exit_codes` | `--help`, `--version` and the exit code of every kind of invalid command line (no window) |
| `smoke_harness_selftest` | The smoke scripts themselves: a crash / missing DLL / start-up failure fails, only an explicit "no OpenGL" (77) skips |
| `smoke_ui`, `smoke_menu` | Real-window smoke tests (Windows only, PowerShell): keys, turns, solve, every cube size, menu, key list, tutorial |
| `smoke_capture` | `--capture` with a real context: exit 0 and a valid PNG when the destination is writable, exit 1 when it is not |
| `smoke_close` | WM_CLOSE while background work is active, synchronised on the `WORK` trace lines (no fixed sleeps): warm-up (at least 1 of up to 5 attempts must find it active) and a held solve (must be active); both must be cancelled, joined and exit 0. Scope: proves close/cancel/join of an active worker; cancellation inside the search is covered by the unit tests |
| `bench_unicode_temp` | `solver_bench` with TEMP/TMP in a folder with `ñ` and characters outside the ANSI code page (cache path as UTF-8), and with an unusable TEMP (exit 1, no crash). Effective on MSVC (verified by reverting the fix); with MinGW the narrow `getenv` makes the path lossy, so it only checks that the tool works |
| `verify_render` | `RubikCube --verify` (about 80 to 90 s): many renderer configurations with no OpenGL errors, the whole tutorial walked with the real key callbacks, floor vs animations, camera keys |
| `smoke_package_*` | The same smoke test on the installed package, launched from an unrelated folder |

A display-dependent test is **skipped** only for the identified environment condition described under *Exit codes*; it is
never skipped because the program crashed. CI (`.github/workflows/ci.yml`, written but not yet executed) runs: clang-format,
clang-tidy, Windows MinGW and MSVC, Linux GCC and Clang, ASan + UBSan on the core tests, the two minimal configurations, and
a Linux job that runs `--verify` under Xvfb with Mesa llvmpipe (informative until it has run green; it requires `--probe-gl`
to succeed first, so it cannot skip silently).

## Known limitations

* The solver cache path is UTF-8 end to end (wide Win32 APIs in `src/platform`), so install folders with accents or
  non-Latin characters work; this is covered by a regression test. Paths that Windows itself rejects (reserved names,
  over-long paths without long-path support) simply make the cache unavailable and the tables stay in memory.
* `Session` exposes its collaborators publicly because the development modes (`--verify`, `--bench`, the loop) are free
  functions working on it; it was reviewed and left as is because wrapping it would add accessors without protecting an
  invariant.

## Dear ImGui policy

The `imgui` target is compiled with `IMGUI_DISABLE_OBSOLETE_FUNCTIONS`: the project may not use ImGui's compatibility shims. When
updating ImGui, read the "Breaking Changes" of the changelog and build; renamed APIs then fail to compile instead of working by
accident (as `SetWindowFontScale` and the old `AddRect` argument order did). Version pins are recorded in
[DEPENDENCIES.md](DEPENDENCIES.md).
