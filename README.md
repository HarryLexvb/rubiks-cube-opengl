<div align="center">

# Rubik's Cube OpenGL

**An interactive Rubik's Cube simulator and real-time graphics showcase in modern C++17 and OpenGL 3.3.**

Play 2x2 to 5x5 cubes, solve 2x2 and 3x3, and inspect soft shadows, bloom and HDR live.

[![CI](https://github.com/HarryLexvb/rubiks-cube-opengl/actions/workflows/ci.yml/badge.svg)](https://github.com/HarryLexvb/rubiks-cube-opengl/actions/workflows/ci.yml)
[![License: GPL-2.0](https://img.shields.io/badge/license-GPL--2.0-blue.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![OpenGL 3.3](https://img.shields.io/badge/OpenGL-3.3-5586A4?logo=opengl&logoColor=white)
![Platforms](https://img.shields.io/badge/platforms-Windows%20%7C%20Linux-lightgrey)

[Quick start](#quick-start) · [Features](#features) · [Controls](docs/CONTROLS.md) · [Architecture](docs/ARCHITECTURE.md) · [Showcase](docs/SHOWCASE.md) · [Changelog](CHANGELOG.md)

<img src="https://github.com/user-attachments/assets/ad19dfb9-f8bc-472d-a72b-df1e26944f77" alt="Rubik's Cube OpenGL: scramble, solve and animated choreographies" width="720">

</div>

## Features

| Area | What it includes |
| --- | --- |
| **Play** | 2x2, 3x3, 4x4 and 5x5 cubes; sticker dragging; move notation; scramble; undo and redo; timer |
| **Solving** | Optimal 2x2 solver and asynchronous two-phase 3x3 solver, with full or step-by-step playback |
| **Animation** | Snake, breathing and expansion choreographies for 3x3, with automatic camera framing and manual camera controls |
| **Graphics** | Perspective camera, textured geometry, two lights, soft omnidirectional shadows, procedural sky, HDR, bloom, tone mapping, multisample antialiasing |
| **Presentation** | Start menu, searchable key guide, 48-step guided tutorial, persistent settings, PNG capture |
| **Engineering** | Cube state separated from rendering, fixed-step animation, cancellable solver worker, validated solver cache, windowless core tests, renderer tests, CI |

**Solver scope:** 2x2 and 3x3 can be solved automatically. 4x4 and 5x5 support free play and notation but have no automatic solver.

![Start menu](https://github.com/user-attachments/assets/7e266dce-e851-4399-a4f5-e5f9a5296308)

More captures are in the [showcase](docs/SHOWCASE.md).

## Quick start

**Requirements:** CMake 3.20+ (3.25+ for presets), a C++17 compiler, a graphics driver with OpenGL 3.3, and internet access on the first configure so CMake can fetch the pinned dependencies.

```text
git clone https://github.com/HarryLexvb/rubiks-cube-opengl.git
cd rubiks-cube-opengl
```

<details open>
<summary><b>Windows: Visual Studio 2022</b></summary>

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\RubikCube.exe
```

</details>

<details>
<summary><b>Windows: MinGW-w64</b></summary>

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
.\build\RubikCube.exe
```

</details>

<details>
<summary><b>Linux: GCC or Clang</b></summary>

Install the OpenGL, X11 and/or Wayland development packages that GLFW needs. On Debian or Ubuntu:

```bash
sudo apt install build-essential cmake git pkg-config xorg-dev libgl1-mesa-dev libwayland-dev libxkbcommon-dev wayland-protocols extra-cmake-modules
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
./build/RubikCube
```

</details>

Presets (`mingw-release`, `msvc`, `linux-release`, `core-only`), packaging and troubleshooting are covered in the [development guide](docs/DEVELOPMENT.md).

## Usage

The program opens at the start menu. Select **Play**, **Keys and shortcuts** or **View tutorial**.

1. Select **Play**, or press `1` at the menu.
2. Choose a size in the **Cube** panel. Drag a sticker to turn a layer, or press `Q W E R T Y` for the six face turns.
3. Press `X` to scramble. On 2x2 or 3x3, press `Z` to solve, or `S` to play a solution one move at a time.
4. On 3x3, use **Snake**, **Breathing** or **Expansion** in the **Animations** panel. Press `Home` to fit the scene again.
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

The [controls reference](docs/CONTROLS.md) covers notation, camera presets, lights, visual effects and menu/tutorial behavior.

### Command line

```text
RubikCube --play --size 4 --window 1280x720
RubikCube --animation snake,breathing --msaa 8
RubikCube --capture --frames 30        # save a PNG in captures/ and exit
RubikCube --bench                      # GPU time per frame
RubikCube --help                       # every option
```

Exit codes: `0` ok, `1` runtime failure, `2` invalid command line, `77` skipped (`--verify` / `--probe-gl` without a display or an OpenGL 3.3 context).

## Architecture

```mermaid
flowchart LR
    subgraph Interaction
        I["Keyboard, mouse, and HUD"]
    end
    subgraph Simulation["Simulation (fixed 60 Hz)"]
        C["Cube controllers"] --> A["Queued turns and animation"]
        A -->|commit completed turn| S["Discrete cube state"]
    end
    subgraph Solving
        S2["Optimal 2x2 solver"]
        S3["Async two-phase 3x3 solver"]
    end
    subgraph Graphics
        P["Animated cubies"] --> R["OpenGL renderer: shadows, HDR, bloom"]
        V["Camera and automatic framing"] --> R
        R --> O["Window and HUD"]
    end

    I --> C
    A --> P
    S -->|2x2 state| S2
    S -->|3x3 snapshot| S3
    S2 -->|solution moves| C
    S3 -->|verified solution moves| C
```

- The **logical cube state is discrete** and independent of the render meshes. Input becomes controller commands, turns advance at a fixed 60 Hz step, and the state changes once when a turn finishes.
- The **solver runs on a worker** that receives a snapshot. Its result is accepted only if it is still valid for the current cube.
- The **renderer** covers model transforms, view and projection matrices, vertex and fragment shaders, depth testing, texture sampling, lighting, shadow maps and post-processing. A dynamic near plane and HUD-aware camera framing keep animated choreographies visible.

See [architecture](docs/ARCHITECTURE.md) for module boundaries, data flow, cache format and test seams, and [graphics pipeline](docs/GRAPHICS.md) for the rendering details and their limits.

**Stack:** C++17, CMake, OpenGL 3.3, GLFW, GLAD 2, GLM, Dear ImGui, stb, doctest, CTest and CPack. External revisions are pinned; see [dependencies](docs/DEPENDENCIES.md).

## Project layout

| Path | Contents |
| --- | --- |
| `src/app/` | Application, controller, camera, framing, HUD, renderer, input, settings |
| `src/solver/` | 3x3 two-phase solver (adapted third-party code, see [provenance](docs/SOLVER_PROVENANCE.md)) |
| `src/platform/` | Windows and POSIX platform code |
| `core_api/` | Windowless public core: cube state, moves, notation, solve |
| `tests/` | Core, controller, renderer, smoke and package tests |
| `tools/` | Solver benchmark, demo recording, UX capture and drag checks, input diagnostics |
| `cmake/`, `packaging/` | Build helpers and CPack packaging |
| `docs/` | Architecture, controls, graphics, performance and development guides |

## Testing and performance

```bash
ctest --test-dir build -C Release --output-on-failure
```

`-C Release` selects the configuration for Visual Studio and is ignored by single-configuration generators. The suite includes core tests, fake-OpenGL ownership and controller tests, package checks, and real-window smoke and renderer tests when a suitable display is present. A missing display skips only the applicable graphics tests; startup failures and crashes fail them.

Solver and GPU measurements, hardware and exact commands are in [performance](docs/PERFORMANCE.md). They are machine-specific, not guarantees. The [development guide](docs/DEVELOPMENT.md) explains the test matrix and sanitizers.

## Documentation

| Guide | Topic |
| --- | --- |
| [Controls](docs/CONTROLS.md) | Keys, mouse, notation, camera and lights |
| [Architecture](docs/ARCHITECTURE.md) | Modules, data flow, solver cache, test seams |
| [Graphics](docs/GRAPHICS.md) | Rendering pipeline and its limits |
| [Development](docs/DEVELOPMENT.md) | Build, presets, packaging, test matrix |
| [Performance](docs/PERFORMANCE.md) | Measured results and methodology |
| [Dependencies](docs/DEPENDENCIES.md) | Pinned versions and licenses |
| [Showcase](docs/SHOWCASE.md) | Annotated screenshots |

## Project status

Version `1.0.0` is the initial public release. CI covers Windows (MinGW and MSVC) and Linux (GCC and Clang) builds, formatting, clang-tidy, core sanitizers, package checks, and Linux software rendering under Xvfb and Mesa. macOS has not been tested. There is no automatic solver for 4x4 or 5x5. See the [changelog](CHANGELOG.md).

## Credits and license

**Author:** Harold Alejandro Villanueva Borda ([contact](mailto:Harrylex8@gmail.com)). See [copyright and attribution](COPYRIGHT.md).

This independent portfolio project grew from ideas explored in the [computer graphics course project](https://github.com/HarryLexvb/COMPUTER-GRAPHICS), credited to Harold Alejandro Villanueva Borda, Cledy Becerra Sipiran and Massiel Oviedo Sivincha. That repository remains separately credited.

The 3x3 solver in `src/solver/` is adapted from the GPL-2.0 C implementation in [muodov/kociemba](https://github.com/muodov/kociemba), based on Herbert Kociemba's two-phase algorithm. The combined source is therefore distributed under **GPL-2.0**; see [LICENSE](LICENSE), [solver provenance](docs/SOLVER_PROVENANCE.md) and [third-party notices](THIRD_PARTY_NOTICES.md). GLFW, GLM, Dear ImGui, GLAD and stb retain their own licenses.
