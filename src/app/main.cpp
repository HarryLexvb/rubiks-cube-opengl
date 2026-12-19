// Composition root: command line, window and OpenGL context, renderer, game session.
// The logic lives in controller.h (windowless), the choreographies in choreographies.h, the drawing in renderer.h and
// the model in core_api/ (logical state and solver). Input, screens, loop and development modes: see session.h.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>

#include <exception>
#include <iostream>

#include "app_paths.h"
#include "application.h"
#include "exit_codes.h"
#include "input.h"
#include "options.h"
#include "renderer.h"
#include "session.h"
#include "window.h"

/*
Author:
Harold Alejandro Villanueva Borda

Project: Rubik's Cube
*/

namespace {

int run(int argc, char* argv[]) {
    const ParseResult parsed = parse_options(argc, argv);
    if (parsed.help) {
        std::cout << usage_text();
        return exit_code::Ok;
    }
    if (parsed.version) {
        std::cout << "RubikCube " << CUBE_VERSION << std::endl;
        return exit_code::Ok;
    }
    if (!parsed.error.empty()) {
        std::cerr << "RubikCube: " << parsed.error << "\n\n" << usage_text();
        return exit_code::Usage;
    }
    const Options& options = parsed.options;
    const AppPaths paths = resolve_app_paths(argc, argv);
    print_instructions();

    GlfwWindow window(options);
    if (!window.ok()) return window.failureExitCode();
    if (options.probeGl) {
        std::cout << "PROBE-GL OK " << window.contextDescription() << std::endl;
        return exit_code::Ok;
    }

    Application application;
    configure_application(application, window.get(), options);
    install_callbacks(window.get(), application);
    glfwSwapInterval(options.bench || options.deterministicFrames()
                         ? 0
                         : 1);   // sync with the monitor: without this the loop draws unbounded and uses max CPU/GPU

    // Everything that owns OpenGL resources lives in this scope: released BEFORE the window (glfwTerminate)
    Renderer renderer;
    if (!renderer.create(paths.image)) return exit_code::Failure;
    renderer.setSamples(
        options.samples);   // --msaa also drives the HDR framebuffer (with bloom active the window alone is not enough)
    Session session(window.get(), application, options, paths, renderer);
    return session.run();
}

}   // namespace

int main(int argc, char* argv[]) {
    // Nothing may escape main as an unhandled exception: report it and fail with a defined exit code
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "RubikCube: unexpected error: " << e.what() << std::endl;
    } catch (...) { std::cerr << "RubikCube: unexpected error" << std::endl; }
    return exit_code::Failure;
}
