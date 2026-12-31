# Architecture

This document describes how the program is organized and why. File names refer to the current source tree.

## Module overview

```
core_api/        public API of the core, no OpenGL: solve.h, move.h, cubestate.h, notation.h, random.h
                 (random.h = cube::ScrambleGenerator: explicit owner of the generator state, platform-independent
                 sequences, one instance per thread)
src/solver/      solver internals (adapted third-party two-phase solver, see THIRD_PARTY_NOTICES.md): search,
                 coordinate cube, cubie cube, facelet cube, table cache helpers, facelet_model (move notation -> facelets)
src/platform/    the only OS-specific code (Win32 or POSIX implementation, chosen in CMake)
src/app/         the application (see the groups below)
image/           runtime resources (colors.jpg), copied next to the executable
third_party/     bundled glad loader and stb headers
tests/           automated tests (doctest suites, CMake/PowerShell script tests)
tools/           solver_bench: reproducible CPU-side solver benchmark
```

`src/app/` by concern:

| Group | Files | Role |
| --- | --- | --- |
| Entry and lifecycle | `main.cpp`, `options.*`, `app_paths.*`, `window.*`, `session.*`, `application.*` | Composition root, strict command-line parser and exit codes (`options.*`, `exit_codes.h`), paths next to the executable, RAII window and GL context, the `Session` that owns HUD, controllers and cubes |
| Input | `input.*`, `keyboard.cpp`, `mouse_input.cpp`, `camera_keys.cpp`, `picking.*` | GLFW callbacks; each key or mouse event becomes ONE controller command; drag-to-layer picking |
| Loop and modes | `main_loop.cpp`, `screens.cpp`, `verify.cpp`, `bench.cpp`, `capture.*` | Fixed-step loop with idle sleeping; menu/tutorial/demo execution; `--verify`, `--bench`, `--capture` |
| Logical model | `solver_2x2.*`, `cube_n.*`, plus `cubestate.h` and `move.h` from `core_api/` | 3x3 state (permutations and orientations), NxN rigid-piece model, optimal 2x2 solver |
| Controllers | `controller.*` (3x3), `controller_n.*` (2x2, 4x4, 5x5), `choreographies.*` | Turn queues, undo/redo, step plan, timer, solver flow, the three animations; no window |
| Render pieces | `cubie.*`, `rubik.*`, `rubik_n.*`, `cube_geometry.h`, `cube_math.h` | One piece owns its VAO/VBOs/EBO; `Rubik` = 27 pieces + logical state + transactional operations |
| Rendering | `renderer.*`, `shader.h`, `light.*`, `camera.*`, `ground.h` | Shadow maps, sky, floor, HDR + bloom post-process; lights and camera math (no GL in `light`/`camera`) |
| UI | `hud.*`, `guide_ui.*`, `tutorial.*`, `key_help.h`, `settings_io.*` | Dear ImGui panels, menu, key list, tutorial state machine, `settings.ini` |

CMake targets (see `CMakeLists.txt`):

```mermaid
graph TD
  exe["RubikCube (main.cpp)"] --> applib["rubik_app_lib (GL, GLFW, ImGui code)"]
  applib --> logic["rubik_logic (windowless app logic)"]
  logic --> core["cubecore (solver + move model)"]
  core --> plat["cube_platform (Win32 / POSIX)"]
  tests[cubecore_tests] --> logict[rubik_logic_testing] --> coret["cubecore_testing (same sources + CUBECORE_TESTING)"]
  gtests["graphics_tests (fake OpenGL)"] --> applib
```

The core and the windowless logic build and test without GLFW or OpenGL (`-DCUBE_BUILD_APP=OFF`).

## Data flow: input to pixels

```mermaid
flowchart LR
  A["GLFW callback (key / mouse)"] --> B["Controller command (turn, solve, undo...)"]
  B --> C[Turn queue]
  C --> D["Animation (fixed 60 Hz step)"]
  D -->|turn finished| E["Logical CubeState (updated once)"]
  D --> F["Piece transforms (rendering only)"]
  E --> G[Solver snapshot]
  F --> H["Renderer (shadows, sky, HDR, bloom)"]
  E -.-> I[HUD / timer / tutorial]
```

1. **Input.** `key_callback` and the mouse callbacks do almost no work: each event maps to a single controller command.
   No exception may cross a GLFW callback (a C boundary), so every callback runs inside a guard.
2. **Controller.** `CubeController` (3x3) or the NxN controller in `controller_n.*` (2x2/4x4/5x5) queues turns (up to 50
   pending for the 3x3; moves pressed during an animation are kept, not lost), handles undo/redo, scrambles, the
   step-by-step plan and the stopwatch. It knows nothing about windows and is driven by `advance()` once per logic step.
3. **Logical state.** Each cube owns a `cube::CubeState` (or a `cube_n::Cube`). It changes exactly once when a turn
   finishes, not per frame. The history is only a record; the state is the source of truth.
4. **Animation.** The logic runs at a fixed 60 steps per second (`main_loop.cpp`, at most 5 steps per frame; lost time
   is credited to the stopwatch). Pieces interpolate their transform with easing while a turn is in progress.
5. **Rendering.** `Renderer` draws shadow cube maps for each light, then the scene with Phong lighting, sky and floor
   into a multisampled HDR framebuffer, then bloom and ACES tone mapping. When nothing is moving, the loop sleeps until
   the next event instead of redrawing.

## Solver pipeline and threading

```mermaid
sequenceDiagram
  participant UI as Main thread (controller)
  participant W as Worker (std::async)
  participant S as solve_cube
  UI->>UI: snapshot CubeState + version
  UI->>W: solve(facelets, CancelRequest)
  W->>S: shared lock, phase 1 then phase 2
  loop every logic step
    UI->>UI: probe(): is the future ready?
  end
  S-->>W: SolveResult (status, typed moves)
  W-->>UI: result
  UI->>UI: accept only if version unchanged and moves solve the snapshot
```

* **Snapshot, not live state.** The controller sends a copy of the state plus its version number. The result is
  discarded if the cube changed meanwhile, or if applying it to the snapshot does not solve it. Queueing the solution
  into the cube is all-or-nothing.
* **Worker thread.** Solving and the table warm-up run with `std::async(std::launch::async)`; the main thread polls the
  future once per step (`probe()`), so the window never freezes. Failure to create a thread is reported and leaves the
  cube untouched.
* **Locking.** `solve_cube()` takes a shared lock for the whole search; loading or reloading the tables takes the
  exclusive lock. Several searches can run in parallel, and a table is never written while another thread reads it.
  The lower-level functions in `search.h` and `coordcube.h` take no lock and are not part of the public API.
* **Time limit and cancellation.** The 5 s limit is checked in both search phases once every 1024 iterations, so it is
  not an exact hard limit; it does not include loading the tables. `CancelRequest` is a cooperative atomic flag
  queried in both phases and during table preparation. On shutdown the controller requests cancellation first and then
  waits for the worker: solver threads are never abandoned.
* **Typed results.** `SolutionStatus` distinguishes `Solved`, `Success`, `InvalidCube`, `TimedOut`, `DepthLimit`,
  `Cancelled` and `InternalError`. A failed allocation is `InternalError`, never "invalid cube". The text moves are
  validated by a strict parser at the solver boundary, so the result is never a partial solution.
* **2x2.** The 2x2 uses an optimal breadth-first table (3,674,160 positions, depth at most 11) built on first use
  (about 0.15 s, see [PERFORMANCE.md](PERFORMANCE.md)). 4x4 and 5x5 are free play only.

## Solver cache format

The solver needs 12 precomputed tables (move tables and pruning tables, about 4.4 MB). They are optional data: if
`cache/` next to the executable cannot be read or written, the tables are computed in memory.

* Each file has a 72-byte little-endian header: magic `CCTB`, format version, table id, element size and count,
  payload size, payload checksum and header checksum; the payload follows.
* A file with another format, version or table id, a wrong size or checksum, or values outside the real domain of that
  table is rejected and the table is recomputed.
* Replacement is atomic: write a temporary file, then replace (`MoveFileEx` on Windows, `fsync` + `rename` on POSIX).
  A crash or a full disk never leaves a half-written table in place.
* Measured on one machine: about 0.45 s cold generation versus about 0.11 s loading from cache.

## Test strategy

* **Windowless unit tests** (`cubecore_tests`, run with three fixed seeds): solver, cache, cancellation, move model,
  light/shadow math, picking, settings, NxN model, 2x2 solver, tutorial logic and floor height. A drift test fails if
  a key handled in the input code is not documented in `key_help.h`.
* **Fake OpenGL** (`graphics_tests`): the glad function pointers are replaced by fakes that count object creation and
  release, so `Cubie`, `Rubik` and the controllers are tested without a window or driver: ownership, transactions,
  animation, undo/redo, step-by-step, timer, and the solver flow with an injected (fake) solver.
* **Failure injection** exists only in `cubecore_testing` (same sources compiled with `CUBECORE_TESTING`): allocation
  failures, solver statistics, hooks inside the lock. The production library and the application contain none of it.
* **Real-renderer and smoke tests:** `RubikCube --verify` runs many renderer configurations, checks for OpenGL
  errors and drives the tutorial through the real key callbacks; PowerShell smoke tests drive a real window on Windows.
  These are skipped, not failed, on machines without OpenGL 3.3.
* **Hygiene and packaging:** repository hygiene, resource restore and installed-package tests. See
  [DEVELOPMENT.md](DEVELOPMENT.md) for the list and the sanitizer setup.

## Design decisions and trade-offs

**A logical cube separate from the render pieces.** Gameplay, undo/redo, the solver and the tests need exact discrete
state, which floating-point piece transforms cannot give (they drift and cannot be compared exactly). `CubeState` is
built on the solver's own move tables, so face order and turn direction match with no conversion layer. The cost is
two representations to keep consistent; the animation updates the logical state once per finished turn, and tests
check that each turn changes it exactly once.

**Transactional state changes.** Reset, regenerate and queueing a solution first build the new pieces or queue in a
temporary and then commit with a `noexcept` swap, so an exception (for example `std::bad_alloc`) leaves the previous
cube intact. `Move` validates its arguments and `CubeState::apply` neither allocates nor throws, so the commit step
cannot fail. The cost is some extra copying on rare operations.

**Cooperative cancellation instead of killing threads.** A solver thread cannot be safely killed, and detaching it
would let it touch destroyed state. A shared atomic flag, checked every 1024 search iterations, gives prompt shutdown
with no abandoned threads, at the price of a limit that is approximate rather than exact.

**Validated cache.** Computing the tables is fast, but a stale, truncated or corrupted cache is a correctness risk (the
search would index out of range). Checksums plus domain checks make a bad file a performance event rather than a
correctness one, and atomic replacement prevents torn files.

**Fake-OpenGL testing.** Most application bugs are in ownership and state, not in pixels. Faking the GL function
pointers lets CI test them without a GPU, while `--verify` covers the real driver where one exists. The cost is that
the fake cannot catch rendering errors, hence the separate real-renderer check.

**Platform layer.** All OS-specific code (executable path, atomic file replace, mkdir, local time, environment) lives in
`src/platform/`; everything else is standard C++17, which keeps a port to one more OS to a single file.

**Sleeping when idle.** The loop waits for events when nothing animates, so an idle window uses almost no CPU.

## Known limitations

* 4x4 and 5x5 have no solver. The 3x3 solver is not optimal (solutions of 17-22 moves in the measurements).
* macOS is not part of CI. Linux is tested with GCC, Clang, and a software-rendered OpenGL context under Xvfb; performance and appearance on specific Linux graphics drivers remain hardware-dependent.
