<div align="center">
  <h1>Rubik's Cube OpenGL</h1>
  <p>An interactive Rubik's Cube simulator and real-time graphics showcase built with modern C++17 and OpenGL 3.3.</p>
  <p>Play 2x2 to 5x5 cubes, solve 2x2 and 3x3 configurations, and explore real-time shadows, bloom, HDR, and animated choreographies.</p>
  <p>
    <a href="https://github.com/HarryLexvb/rubiks-cube-opengl/actions/workflows/ci.yml">
      <img src="https://github.com/HarryLexvb/rubiks-cube-opengl/actions/workflows/ci.yml/badge.svg" alt="Continuous Integration">
    </a>
    <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&amp;logoColor=white" alt="C++17">
    <img src="https://img.shields.io/badge/OpenGL-3.3-5586A4?logo=opengl&amp;logoColor=white" alt="OpenGL 3.3">
    <img src="https://img.shields.io/badge/CMake-build_system-064F8C?logo=cmake&amp;logoColor=white" alt="CMake">
    <img src="https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux-lightgrey" alt="Windows and Linux">
    <a href="LICENSE">
      <img src="https://img.shields.io/badge/License-GPL--2.0-blue" alt="GPL-2.0 License">
    </a>
  </p>
  <p>
    <a href="#features">Features</a> ·
    <a href="#screenshots-and-showcase">Showcase</a> ·
    <a href="#quick-start">Quick start</a> ·
    <a href="#usage">Usage</a> ·
    <a href="#architecture">Architecture</a> ·
    <a href="#testing-and-performance">Testing</a> ·
    <a href="#documentation">Documentation</a>
  </p>
  <p>
    <img src="https://github.com/user-attachments/assets/66eeab47-7101-43c0-a818-897d9fbe4191" alt="Rubik's Cube OpenGL: scramble, solve and animated choreographies" width="720">
  </p>
</div>

## Overview

Rubik's Cube OpenGL is an interactive three-dimensional cube simulator and computer graphics showcase developed in C++17 using OpenGL 3.3.

The application combines interactive cube manipulation, mathematical solving algorithms, real-time rendering, procedural visual effects, animation, and a graphical user interface.

It supports multiple cube sizes, automatic solving for supported configurations, animated choreographies, camera controls, and configurable graphics settings.

The project demonstrates the separation of logical cube state, animation, application controls, solving algorithms, and rendering within a modular C++ architecture.

## Features

### Cube interaction

| Feature | Description |
| --- | --- |
| Multiple cube sizes | Play with 2x2, 3x3, 4x4, and 5x5 cubes. |
| Interactive controls | Rotate cube layers by dragging stickers. |
| Move notation | Execute cube moves using standard notation. |
| Scrambling | Generate scrambled cube configurations. |
| Undo and redo | Navigate through previous and reversed moves. |
| Timer | Track solving time during play. |

### Automatic solving

| Feature | Description |
| --- | --- |
| Optimal 2x2 solver | Automatically solve supported 2x2 configurations. |
| Two-phase 3x3 solver | Solve 3x3 configurations using an asynchronous two-phase algorithm. |
| Complete playback | Automatically reproduce the calculated solution. |
| Step-by-step playback | Execute solution moves individually. |
| Solver cancellation | Cancel supported background solving operations. |

> [!NOTE]
> Automatic solving is available for 2x2 and 3x3 cubes. The 4x4 and 5x5 configurations support free play and move notation but do not include an automatic solver.

### Animation and camera

| Feature | Description |
| --- | --- |
| Snake choreography | Animated cube transformation for 3x3 configurations. |
| Breathing choreography | Animated expansion and contraction behavior. |
| Expansion choreography | Animated separation and movement of cube components. |
| Automatic framing | Adjust camera framing to keep animated geometry visible. |
| Manual camera controls | Orbit, zoom, and adjust the scene manually. |

### Real-time graphics

| Feature | Description |
| --- | --- |
| Perspective camera | Three-dimensional perspective projection. |
| Textured geometry | Textured cube geometry and surface rendering. |
| Lighting | Two configurable lights. |
| Shadows | Soft omnidirectional shadows. |
| Procedural sky | Procedurally generated sky rendering. |
| HDR | High dynamic range rendering. |
| Bloom | Post-processing bloom effects. |
| Tone mapping | Convert HDR rendering into display-ready output. |
| Multisample antialiasing | Configurable MSAA for smoother edges. |

### User interface and engineering

- Interactive start menu.
- Searchable keyboard and mouse control guide.
- 48-step guided tutorial.
- Persistent application settings.
- PNG screenshot capture.
- Logical cube state separated from rendering.
- Fixed-step animation.
- Cancellable solver worker.
- Validated solver cache.
- Windowless core tests.
- Renderer tests.
- Continuous integration through GitHub Actions.

## Screenshots and showcase

### Start menu

![Rubik's Cube OpenGL start menu](https://github.com/user-attachments/assets/6e82951d-2163-4765-a9ec-39516ac0b5a6)

Additional screenshots and visual demonstrations are available in the dedicated [Showcase](docs/SHOWCASE.md).

## Quick start

### Requirements

- CMake 3.20 or newer.
- CMake 3.25 or newer when using the available presets.
- A compiler supporting C++17.
- A graphics driver supporting OpenGL 3.3.
- Git.
- Internet access during the initial CMake configuration to fetch pinned external dependencies.

Supported development environments include:

| Platform | Compiler |
| --- | --- |
| Windows | Microsoft Visual C++ / Visual Studio 2022 |
| Windows | MinGW-w64 |
| Linux | GCC |
| Linux | Clang |

macOS is not part of the tested platform matrix.

### 1. Clone the repository

```bash
git clone https://github.com/HarryLexvb/rubiks-cube-opengl.git
cd rubiks-cube-opengl
```

### 2. Configure, build, and launch

Select the instructions corresponding to your operating system and compiler.

> [!IMPORTANT]
> The following examples use `build/` as the CMake build directory. If you switch between Visual Studio, MinGW, or another CMake generator, use a separate build directory or reconfigure a clean one to avoid generator conflicts.

<details open>
  <summary><strong>Windows — Visual Studio 2022 (MSVC)</strong></summary>

Configure the project:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
```

Build the Release configuration:

```powershell
cmake --build build --config Release
```

Launch the application:

```powershell
.\build\Release\RubikCube.exe
```

</details>

<details>
  <summary><strong>Windows — MinGW-w64</strong></summary>

Configure the project:

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
```

Build the application:

```powershell
cmake --build build -j8
```

Launch the application:

```powershell
.\build\RubikCube.exe
```

</details>

<details>
  <summary><strong>Linux — GCC or Clang</strong></summary>

Install the OpenGL, X11, and/or Wayland development packages required by GLFW.

On Debian or Ubuntu:

```bash
sudo apt install build-essential cmake git pkg-config xorg-dev libgl1-mesa-dev libwayland-dev libxkbcommon-dev wayland-protocols extra-cmake-modules
```

Configure the project:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

Build the application:

```bash
cmake --build build -j8
```

Launch the application:

```bash
./build/RubikCube
```

</details>

### CMake presets

The project provides the following documented presets:

| Preset | Purpose |
| --- | --- |
| `mingw-release` | MinGW Release configuration. |
| `msvc` | Microsoft Visual C++ configuration. |
| `linux-release` | Linux Release configuration. |
| `core-only` | Windowless core configuration. |

See [Development](docs/DEVELOPMENT.md) for preset usage, packaging, troubleshooting, and additional build configurations.

## Usage

The application opens at the start menu, where the following options are available:

- Play.
- Keys and shortcuts.
- View tutorial.

### 1. Play

Select **Play**, or press `1` at the start menu.

### 2. Select and manipulate a cube

Choose a cube size in the **Cube** panel.

Drag a sticker to turn a layer or use the `Q`, `W`, `E`, `R`, `T`, and `Y` keys to execute the six face turns.

### 3. Scramble and solve

Press `X` to scramble the cube.

For 2x2 and 3x3 configurations:

- Press `Z` to solve the cube automatically.
- Press `S` to play the calculated solution one move at a time.

### 4. Play animations

For 3x3 configurations, use the **Animations** panel to select:

- Snake.
- Breathing.
- Expansion.

Press `Home` to fit the scene again when needed.

### 5. Control the camera

- Drag the background to orbit around the cube.
- Use the mouse wheel to zoom.
- Press `F1` to open the complete controls guide.

### Keyboard shortcuts

| Action | Shortcut |
| --- | --- |
| Face turns: R, L, U, D, F, B | `Q`, `W`, `E`, `R`, `T`, `Y` |
| Scramble | `X` |
| Solve | `Z` |
| Step through solution | `S` |
| Undo | `Ctrl+Z` |
| Redo | `Ctrl+Y` |
| Cycle cube sizes | `F3` |
| Snake animation | `1` during play |
| Breathing animation | `2` during play |
| Expansion animation | `3` during play |
| Fit camera view | `Home` |
| Open controls guide | `F1` |
| Hide interface panels | `F2` |
| Save screenshot | `F12` |
| Return to start menu | `Esc` |

The complete [Controls reference](docs/CONTROLS.md) documents move notation, camera presets, lights, visual effects, and menu and tutorial behavior.

## Command-line interface

The application also supports command-line options for starting predefined configurations, recording visual output, running benchmarks, and inspecting available arguments.

The following examples use `RubikCube` as the executable name. Use the executable path corresponding to your build configuration:

| Build environment | Executable |
| --- | --- |
| Windows — Visual Studio | `.\build\Release\RubikCube.exe` |
| Windows — MinGW | `.\build\RubikCube.exe` |
| Linux | `./build/RubikCube` |

### Start with a predefined cube size

```text
RubikCube --play --size 4 --window 1280x720
```

### Play animated choreographies

```text
RubikCube --animation snake,breathing --msaa 8
```

### Capture a screenshot

```text
RubikCube --capture --frames 30
```

This saves a PNG image in `captures/` and exits.

### Run a graphics benchmark

```text
RubikCube --bench
```

This reports GPU time per frame.

### Display command-line help

```text
RubikCube --help
```

### Exit codes

| Code | Meaning |
| --- | --- |
| `0` | Successful execution. |
| `1` | Runtime failure. |
| `2` | Invalid command-line arguments. |
| `77` | Graphics verification or probing skipped because a suitable display or OpenGL 3.3 context is unavailable. |

The skip code applies to `--verify` and `--probe-gl` when their graphics requirements cannot be met.

## Technology stack

| Component | Technology |
| --- | --- |
| Programming language | C++17 |
| Build system | CMake |
| Graphics API | OpenGL 3.3 |
| Window and input management | GLFW |
| OpenGL function loading | GLAD 2 |
| Mathematics | GLM |
| Graphical user interface | Dear ImGui |
| Image utilities | stb |
| Unit testing | doctest |
| Test execution | CTest |
| Application packaging | CPack |
| Continuous integration | GitHub Actions |

External dependency revisions are pinned.

See [Dependencies](docs/DEPENDENCIES.md) for the dependency versions, provenance, and applicable licenses.

## Architecture

The application separates user interaction, logical cube simulation, solving algorithms, animation, and the real-time graphics pipeline.

### System architecture

```mermaid
flowchart LR
    subgraph Interaction["User interaction"]
        I["Keyboard, mouse, and HUD"]
    end

    subgraph Simulation["Simulation — fixed 60 Hz"]
        C["Cube controllers"]
        A["Queued turns and animation"]
        S["Discrete cube state"]

        C --> A
        A -->|"Commit completed turn"| S
    end

    subgraph Solving["Solving algorithms"]
        S2["Optimal 2x2 solver"]
        S3["Async two-phase 3x3 solver"]
    end

    subgraph Graphics["Real-time graphics"]
        P["Animated cubies"]
        V["Camera and automatic framing"]
        R["OpenGL renderer: shadows, HDR, bloom"]
        O["Window and HUD"]

        P --> R
        V --> R
        R --> O
    end

    I --> C
    A --> P

    S -->|"2x2 state"| S2
    S -->|"3x3 snapshot"| S3

    S2 -->|"Solution moves"| C
    S3 -->|"Verified solution moves"| C
```

### Logical cube state

The logical cube state is discrete and independent of the render meshes.

User input is converted into controller commands. Turns advance using a fixed 60 Hz simulation step, and the logical state changes once when a turn finishes.

This separation keeps the mathematical representation of the cube independent from its visual animation.

### Solver architecture

The solver runs on a background worker that receives a snapshot of the cube state.

A returned solution is accepted only if it remains valid for the current cube.

The application supports cancellable solver operations and a validated solver cache.

### Rendering architecture

The graphics renderer covers:

- Model transformations.
- View matrices.
- Projection matrices.
- Vertex shaders.
- Fragment shaders.
- Depth testing.
- Texture sampling.
- Lighting.
- Shadow maps.
- HDR rendering.
- Bloom.
- Tone mapping.
- Post-processing.

A dynamic near plane and HUD-aware automatic camera framing keep animated choreographies visible.

See [Architecture](docs/ARCHITECTURE.md) for component boundaries, data flow, cache formats, and test seams.

See the [Graphics pipeline](docs/GRAPHICS.md) for rendering implementation details and known limitations.

## Project layout

```text
rubiks-cube-opengl/
│
├── src/
│   ├── app/
│   ├── solver/
│   └── platform/
│
├── core_api/
├── tests/
├── tools/
├── cmake/
├── packaging/
├── docs/
├── CHANGELOG.md
├── COPYRIGHT.md
├── THIRD_PARTY_NOTICES.md
└── LICENSE
```

| Path | Contents |
| --- | --- |
| `src/app/` | Application, controller, camera, framing, HUD, renderer, input, and settings. |
| `src/solver/` | Adapted third-party 3x3 two-phase solver implementation. |
| `src/platform/` | Windows and POSIX platform-specific code. |
| `core_api/` | Windowless public core containing cube state, moves, notation, and solving functionality. |
| `tests/` | Core, controller, renderer, smoke, and package tests. |
| `tools/` | Solver benchmarks, demo recording, UX captures, drag checks, and input diagnostics. |
| `cmake/` | CMake build helpers. |
| `packaging/` | CPack packaging configuration. |
| `docs/` | Architecture, controls, graphics, performance, and development guides. |

The third-party solver adaptation and its attribution are documented in [Solver provenance](docs/SOLVER_PROVENANCE.md).

## Testing and performance

### Run automated tests

After building the project:

```bash
ctest --test-dir build -C Release --output-on-failure
```

The `-C Release` argument selects the configuration for Visual Studio and is ignored by single-configuration generators.

### Testing scope

The automated test suite includes:

| Test category | Scope |
| --- | --- |
| Core tests | Windowless logical cube behavior. |
| Controller tests | Input, state, and controller behavior. |
| Fake-OpenGL tests | Resource ownership and graphics-related behavior without a real OpenGL context. |
| Package checks | Validation of generated application packages. |
| Smoke tests | Application startup and execution when a suitable display is available. |
| Renderer tests | Real-window graphics behavior when a suitable display is available. |

A missing display skips only the applicable graphics tests.

Unexpected startup failures and crashes cause the corresponding tests to fail.

### Continuous integration

The GitHub Actions workflow includes the documented verification matrix for:

- Windows with MinGW.
- Windows with Microsoft Visual C++.
- Linux with GCC.
- Linux with Clang.
- Code formatting.
- clang-tidy static analysis.
- Core sanitizer checks.
- Package verification.
- Linux software rendering using Xvfb and Mesa.

The current workflow results are available in [GitHub Actions](https://github.com/HarryLexvb/rubiks-cube-opengl/actions/workflows/ci.yml).

### Performance

The project includes solver and GPU benchmarks.

Performance documentation records measured values, hardware information, execution conditions, and exact benchmark commands.

These results are machine-specific and should not be interpreted as universal performance guarantees.

See [Performance](docs/PERFORMANCE.md) for benchmark results and methodology.

The [Development guide](docs/DEVELOPMENT.md) describes the complete test matrix, supported build configurations, packaging, and sanitizer usage.

## Project status

Version `1.0.0` is the initial public release.

| Component | Documented status |
| --- | --- |
| 2x2 free play | Supported |
| 3x3 free play | Supported |
| 4x4 free play | Supported |
| 5x5 free play | Supported |
| Automatic 2x2 solving | Supported |
| Automatic 3x3 solving | Supported |
| Automatic 4x4 solving | Not implemented |
| Automatic 5x5 solving | Not implemented |
| Animated 3x3 choreographies | Supported |
| Windows builds | Included in the documented CI matrix |
| Linux builds | Included in the documented CI matrix |
| macOS | Not tested |
| Packaging | Covered by the documented build and test configuration |

See [CHANGELOG.md](CHANGELOG.md) for version history and project changes.

## Documentation

| Document | Description |
| --- | --- |
| [Controls](docs/CONTROLS.md) | Keyboard, mouse, move notation, camera, lighting, and visual controls. |
| [Architecture](docs/ARCHITECTURE.md) | Modules, data flow, solver cache, and test seams. |
| [Graphics](docs/GRAPHICS.md) | Rendering pipeline and graphics limitations. |
| [Development](docs/DEVELOPMENT.md) | Builds, presets, packaging, testing, and troubleshooting. |
| [Performance](docs/PERFORMANCE.md) | Measured performance and benchmark methodology. |
| [Dependencies](docs/DEPENDENCIES.md) | Pinned external dependencies and their licenses. |
| [Showcase](docs/SHOWCASE.md) | Annotated screenshots and visual demonstrations. |
| [Solver provenance](docs/SOLVER_PROVENANCE.md) | Third-party solver implementation and attribution. |
| [Changelog](CHANGELOG.md) | Release history and project changes. |
| [Copyright and attribution](COPYRIGHT.md) | Project authorship and copyright information. |
| [Third-party notices](THIRD_PARTY_NOTICES.md) | Third-party software and applicable licensing notices. |

## Credits

### Academic project

This independent portfolio project grew from ideas explored in the original computer graphics course project:

[HarryLexvb/COMPUTER-GRAPHICS](https://github.com/HarryLexvb/COMPUTER-GRAPHICS)

The original academic project is credited to:

- Harold Alejandro Villanueva Borda.
- Cledy Becerra Sipiran.
- Massiel Oviedo Sivincha.

That repository remains separately credited.

### Third-party solver

The 3x3 solver located in `src/solver/` is adapted from the GPL-2.0 C implementation available in:

[muodov/kociemba](https://github.com/muodov/kociemba)

The implementation is based on Herbert Kociemba's two-phase solving algorithm.

See [Solver provenance](docs/SOLVER_PROVENANCE.md) for additional information about the original implementation, modifications, and attribution.

### Third-party libraries

GLFW, GLM, Dear ImGui, GLAD, and stb retain their respective licenses.

See [Dependencies](docs/DEPENDENCIES.md) and [Third-party notices](THIRD_PARTY_NOTICES.md) for their documented licensing information.

## License

The combined source is distributed under the [GNU General Public License v2.0 (GPL-2.0)](LICENSE), including the adapted GPL-2.0 solver implementation.

See:

- [LICENSE](LICENSE)
- [COPYRIGHT.md](COPYRIGHT.md)
- [Solver provenance](docs/SOLVER_PROVENANCE.md)
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)

Third-party components retain their respective licenses.

## Author

**Harold Alejandro Villanueva Borda**

[GitHub](https://github.com/HarryLexvb) · [Email](mailto:Harrylex8@gmail.com)
