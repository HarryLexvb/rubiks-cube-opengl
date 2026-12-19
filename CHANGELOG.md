# Changelog

Changes are documented using the [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) format. Version numbers follow [Semantic Versioning](https://semver.org/).

## [1.0.0] - Unreleased

Initial public version of the standalone Rubik's Cube OpenGL application.

### Added

- Interactive 2x2, 3x3, 4x4, and 5x5 cubes with mouse layer turns, keyboard moves, notation, scramble, undo, redo, a timer, and configurable turn speed.
- Optimal 2x2 solving and asynchronous two-phase 3x3 solving, with full or step-by-step playback. 4x4 and 5x5 are free-play sizes.
- Snake, breathing, and expansion choreographies for 3x3; automatic framing beside the HUD and a Fit view action.
- A start menu, searchable shortcut guide, 48-step tutorial, persistent settings, PNG screenshots, and four cube color skins.
- OpenGL 3.3 rendering with perspective projection, textured stickers, two configurable lights, soft omnidirectional shadows, a procedural sky, HDR, bloom, tone mapping, and multisample antialiasing.
- CMake presets, pinned dependencies, source package notices, CPack archives, a benchmark tool, and automated core, graphics, renderer, smoke, and package tests.
- Cancellable solver work, a validated on-disk table cache, strict command-line parsing, Unicode-safe Windows paths, and explicit exit codes.

### Fixed

- The cube and animation camera framing respects the HUD and window size, including the first frames of breathing and after resize.
- Depth precision at distant camera positions, so stickers remain visible during wide animations.
- Windows GLFW event handling when another process attaches input queues and makes a foreign window active.
- Screenshot errors now return a failure code; display-dependent tests skip only when a display or OpenGL 3.3 context is unavailable.

### Known limitations

- 4x4 and 5x5 do not have an automatic solver.
- Linux graphical behavior awaits a successful hosted CI run; macOS is not part of the current CI matrix.
