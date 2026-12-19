// Process exit codes of the application. Test scripts and CTest rely on them.
#pragma once

namespace exit_code {
constexpr int Ok = 0;
constexpr int Failure =
    1;                     // runtime failure: GLFW/OpenGL/renderer start-up error, failed self test, uncaught exception
constexpr int Usage = 2;   // invalid command line (nothing was started)
// "Skipped" (CTest SKIP_RETURN_CODE and the smoke scripts): ONLY when --verify or --probe-gl runs on a machine with no
// display or no OpenGL 3.3 context, identified from the GLFW error code. Any other start-up failure is
// exit_code::Failure.
constexpr int Skipped = 77;
}   // namespace exit_code
