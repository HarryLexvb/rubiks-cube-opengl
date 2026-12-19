Rubik's Cube simulator - release package
========================================

Contents
  RubikCube(.exe)       the application (needs an OpenGL 3.3 capable GPU/driver)
  image/                texture resources: keep this folder next to the executable
  LICENSE               license of this project's source code
  COPYRIGHT.md          original author and third-party attribution
  THIRD_PARTY_NOTICES.md  third-party components, their origin and licenses
  licenses/             license texts of the bundled third-party libraries
  CHANGELOG.md          what changed in each version

Run
  Double-click RubikCube.exe (or run ./RubikCube from a terminal). It can be started from any folder: it finds image/
  next to itself. On first start it computes the solver tables (about half a second) and stores them in cache/ next to the
  executable; if that folder is not writable the tables are kept in memory only.
  Settings are saved next to the executable too (settings.ini) and screenshots (F12) go to captures/.

  RubikCube --help              command-line options and exit codes
  RubikCube --probe-gl          checks that an OpenGL 3.3 context can be created (exit 0 = yes, 77 = no display/OpenGL)

Source code
  The complete corresponding source, build scripts, and this package's license notices are available at
  https://github.com/HarryLexvb/rubiks-cube-opengl . For a release package use its matching version tag; for a CI
  artifact use the commit shown by the workflow run. Retain the GPL-2.0 license and third-party notices when
  redistributing the application.

Requirements
  Windows packages are built with a statically linked C/C++ runtime: no Visual C++ or MinGW redistributable is needed.
  Linux packages need the usual X11/Wayland and OpenGL system libraries of a desktop installation.
