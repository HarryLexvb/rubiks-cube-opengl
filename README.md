# Rubik's Cube OpenGL

[![CI](https://github.com/HarryLexvb/rubiks-cube-opengl/actions/workflows/ci.yml/badge.svg)](https://github.com/HarryLexvb/rubiks-cube-opengl/actions/workflows/ci.yml)

An interactive desktop Rubik's Cube simulator and computer graphics showcase, built in C++17 with OpenGL 3.3. Play with 2x2 through 5x5 cubes, explore three animated 3x3 choreographies, and inspect lighting, shadows, camera movement, and post-processing in real time.

Created by **Harold Alejandro Villanueva Borda** as an independent portfolio project, inspired by the [computer graphics course project](https://github.com/HarryLexvb/COMPUTER-GRAPHICS) on which he was a coauthor. This repository is a separate application. The 3x3 solver contains adapted third-party code; its origin and license are documented under [Credits and license](#credits-and-license).

![Rubik's Cube OpenGL start menu](https://github.com/user-attachments/assets/7e266dce-e851-4399-a4f5-e5f9a5296308)

## At a glance

| Area | What it includes |
| --- | --- |
| Play | 2x2, 3x3, 4x4, and 5x5 cubes; sticker dragging; move notation; scramble; undo and redo; timer |
| Solving | Optimal 2x2 solver and asynchronous two-phase 3x3 solver; full or step-by-step playback |
| Presentation | Menu, searchable key guide, 48-step guided tutorial, persistent settings, and PNG capture |
| Animation | Snake, breathing, and expansion for 3x3, with automatic camera framing and manual camera controls |
| Graphics | Perspective camera, textured geometry, two lights, soft omnidirectional shadows, procedural sky, HDR, bloom, tone mapping, and multisample antialiasing |
| Engineering | Discrete cube state separated from rendering, fixed-step animation, cancellable worker, validated solver cache, windowless core tests, renderer tests, and CI configuration |

**Solver scope:** 2x2 and 3x3 can be solved automatically. 4x4 and 5x5 support free play and notation but have no automatic solver.

## Screenshots and demo

See the [showcase](docs/SHOWCASE.md) for annotated captures of the menu, controls, cube sizes, and animations. Images are linked from GitHub-hosted assets rather than stored in the source tree.

## Quick start

Requirements: CMake 3.20+, a C++17 compiler, an OpenGL 3.3 capable graphics driver, and internet access on the first configure so CMake can fetch the pinned dependencies. CMake 3.25+ is needed for presets.

### Windows: Visual Studio 2022

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\RubikCube.exe
```

### Windows: MinGW-w64

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
.\build\RubikCube.exe
```

### Linux: GCC or Clang

Install the OpenGL, X11, and/or Wayland development packages required by GLFW. On Debian or Ubuntu:

```bash
sudo apt install build-essential cmake git pkg-config xorg-dev libgl1-mesa-dev libwayland-dev libxkbcommon-dev wayland-protocols extra-cmake-modules
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
./build/RubikCube
```

Linux GCC and Clang builds run in CI, along with a real renderer check under Xvfb and Mesa. Windows 11 with MinGW and MSVC has been exercised locally; both Windows toolchains also run in CI. See the [development guide](docs/DEVELOPMENT.md) for presets, package creation, troubleshooting, and verification.

The program opens at the start menu. Select **Play**, **Keys and shortcuts**, or **View tutorial**. Run `RubikCube --help` for command-line options.

## First steps

1. Select **Play**, or press `1` at the menu.
2. Choose a size in the **Cube** panel. Drag a sticker to turn a layer, or press `Q W E R T Y` for the six face turns.
3. Press `X` to scramble. On 2x2 or 3x3, press `Z` to solve, or `S` to play a solution one move at a time.
4. On 3x3, use **Snake**, **Breathing**, or **Expansion** in the **Animations** panel. Press `Home` to fit the scene again.
5. Drag the background to orbit, use the mouse wheel to zoom, and press `F1` for the complete key guide.

| Action | Shortcut |
| --- | --- |
| Face turns (R, L, U, D, F, B) | `Q`, `W`, `E`, `R`, `T`, `Y` |
| Scramble / solve / step through solution | `X` / `Z` / `S` |
| Undo / redo | `Ctrl+Z` / `Ctrl+Y` |
| Cycle cube sizes | `F3` |
| Snake / breathing / expansion | `1` / `2` / `3` during play |
| Fit view / help / hide panels / screenshot | `Home` / `F1` / `F2` / `F12` |
| Return to menu | `Esc` |

The [complete controls reference](docs/CONTROLS.md) covers notation, camera presets, lights, visual effects, and menu/tutorial behavior.

## Graphics and architecture

The renderer exercises the core stages of a 3D graphics pipeline: model transforms and animated piece geometry, view and perspective projection matrices, GPU rasterization, vertex and fragment shaders, depth testing, texture sampling, lighting, shadow maps, and post-processing. The scene uses a dynamic near plane while animations spread pieces over a larger area, and camera framing keeps the active choreography visible beside the HUD. See [graphics pipeline](docs/GRAPHICS.md) for the implementation and its limits.

The logical cube state is discrete and independent of the render meshes. Input becomes controller commands, turns are advanced at a fixed 60 Hz logic step, and the logical state changes once when a turn finishes. A solver worker receives a snapshot and its result is accepted only if it is still valid for the current cube. See [architecture](docs/ARCHITECTURE.md) for module boundaries, data flow, cache format, and test seams.

**Stack:** C++17, CMake, OpenGL 3.3, GLFW, GLAD 2, GLM, Dear ImGui, stb, doctest, CTest, and CPack. External revisions are pinned; see [dependencies](docs/DEPENDENCIES.md) and [third-party notices](THIRD_PARTY_NOTICES.md).

## Verification and performance

```bash
ctest --test-dir build -C Release --output-on-failure
```

`-C Release` selects the configuration for Visual Studio and is ignored by single-configuration generators. The suite includes core tests, fake-OpenGL ownership and controller tests, package checks, and real-window smoke/renderer tests when a suitable display is present. A missing display skips only the applicable graphics tests; startup failures and crashes fail them. The [development guide](docs/DEVELOPMENT.md) explains the test matrix and sanitizers.

Measured solver and GPU results, hardware, exact commands, and limitations are in [performance](docs/PERFORMANCE.md). Measurements are machine-specific; they are not performance guarantees.

## Project status

Version `1.0.0` is the initial public release. There is no automatic solver for 4x4 or 5x5. The CI matrix covers Windows and Linux builds, core sanitizers, package checks, and Linux software rendering. macOS has not been tested. See the [changelog](CHANGELOG.md) for the release contents.

## Credits and license

**Application author:** Harold Alejandro Villanueva Borda. Contact: [Harrylex8@gmail.com](mailto:Harrylex8@gmail.com). See [copyright and attribution](COPYRIGHT.md).

This independent project grew from ideas explored in the [academic project](https://github.com/HarryLexvb/COMPUTER-GRAPHICS), which credited Harold Alejandro Villanueva Borda, Cledy Becerra Sipiran, and Massiel Oviedo Sivincha. The current application, architecture, and tests are presented here as Harold's portfolio work; the course repository remains separately credited.

The 3x3 solver in `src/solver/` is adapted from the GPL-2.0 C implementation in [muodov/kociemba](https://github.com/muodov/kociemba), based on Herbert Kociemba's two-phase algorithm. Consequently, the current combined source is distributed under **GPL-2.0**; see [LICENSE](LICENSE), [solver provenance](docs/SOLVER_PROVENANCE.md), and [third-party notices](THIRD_PARTY_NOTICES.md). GLFW, GLM, Dear ImGui, GLAD, and stb retain their respective licenses.
