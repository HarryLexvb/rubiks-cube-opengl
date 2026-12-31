cmake_minimum_required(VERSION 3.20)
project(RubikCube VERSION 1.0.0 LANGUAGES CXX C)

option(CUBE_BUILD_APP "Build the graphical application (needs GLFW and OpenGL)" ON)
option(BUILD_TESTING "Build the core tests" ON)
option(CUBE_BUILD_TOOLS "Build the solver benchmark tool (tools/solver_bench.cpp)" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
# Single-config generators (Makefiles, Ninja): default to Release. Multi-config generators (Visual Studio, Xcode, Ninja
# Multi-Config) choose the configuration at build time (--config) and ignore CMAKE_BUILD_TYPE.
get_property(CUBE_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT CUBE_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Windows: link the C/C++ runtime statically so that the packaged executable needs no redistributable DLLs
# (MSVC: /MT; MinGW: -static on the executable). Turn it off with -DCUBE_STATIC_RUNTIME=OFF.
option(CUBE_STATIC_RUNTIME "Windows: link the C/C++ runtime statically (self-contained package)" ON)
if(CUBE_STATIC_RUNTIME AND MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

find_package(Threads REQUIRED)

# Warnings ONLY for our own targets and depending on the compiler (never global nor for dependencies).
function(cube_warnings target)
  target_compile_options(${target} PRIVATE
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU,Clang,AppleClang>>:-Wall -Wextra -Wpedantic>
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:MSVC>>:/W4>)
  cube_tidy(${target})
  cube_coverage(${target})
endfunction()

# Sanitizers (optional): the core, its tests, the graphics tests and the application are instrumented (GLFW and glad
# are not: they are third-party C). For the core only: -DCUBE_BUILD_APP=OFF.
#   cmake -S . -B <dir> -DCUBE_SANITIZERS=ON
# GCC/Clang: AddressSanitizer + UndefinedBehaviorSanitizer. MSVC (VS 2019 16.9+): AddressSanitizer. Not all
# toolchains include them (e.g. TDM-GCC does not): see the README.
option(CUBE_SANITIZERS "Build the core and the tests with sanitizers" OFF)
function(cube_sanitizers target)
  if(NOT CUBE_SANITIZERS)
    return()
  endif()
  if(MSVC)
    target_compile_options(${target} PRIVATE /fsanitize=address /Zi)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif()
endfunction()

# Static analysis (optional): runs clang-tidy (configuration in .clang-tidy) on our own targets while building.
#   cmake -S . -B <dir> -DCUBE_CLANG_TIDY=ON      (needs clang-tidy in PATH; -DCUBE_CLANG_TIDY_EXE=<path> to choose one)
# Only first-party targets get it (cube_tidy), never GLFW/ImGui/glad/stb, and it is off by default.
option(CUBE_CLANG_TIDY "Run clang-tidy on the first-party targets while building" OFF)
set(CUBE_CLANG_TIDY_EXE "clang-tidy" CACHE STRING "clang-tidy executable used when CUBE_CLANG_TIDY=ON")
if(CUBE_CLANG_TIDY)
  find_program(CUBE_CLANG_TIDY_PATH NAMES ${CUBE_CLANG_TIDY_EXE} REQUIRED)
endif()
function(cube_tidy target)
  if(CUBE_CLANG_TIDY)
    set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY
      "${CUBE_CLANG_TIDY_PATH};--config-file=${CMAKE_CURRENT_SOURCE_DIR}/.clang-tidy;--warnings-as-errors=*")
  endif()
endfunction()

# Coverage (optional, GCC/Clang): the core, the logic library and the tests are built with --coverage.
#   cmake -S . -B <dir> -DCUBE_COVERAGE=ON -DCUBE_BUILD_APP=OFF && cmake --build <dir> --target coverage
option(CUBE_COVERAGE "Build the core and the tests with coverage instrumentation (GCC/Clang)" OFF)
function(cube_coverage target)
  if(CUBE_COVERAGE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE --coverage -O0 -g)
    target_link_options(${target} PRIVATE --coverage)
  endif()
endfunction()

# ---------------------------------------------------------------------------
# Core: Kociemba solver + move model. It does not depend on OpenGL,
# so it can be tested automatically (see tests/).
# ---------------------------------------------------------------------------
# Solver sources in src/solver/ (internal); the public API is in core_api/
set(CUBE_SOLVER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/solver)
set(CUBE_APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/app)
set(CUBE_CORE_SOURCES
  ${CUBE_SOLVER_DIR}/core_memory.cpp
  ${CUBE_SOLVER_DIR}/random.cpp
  ${CUBE_SOLVER_DIR}/facelet_model.cpp
  ${CUBE_SOLVER_DIR}/solve.cpp
  ${CUBE_SOLVER_DIR}/search.cpp
  ${CUBE_SOLVER_DIR}/coordcube.cpp
  ${CUBE_SOLVER_DIR}/cubiecube.cpp
  ${CUBE_SOLVER_DIR}/cubestate.cpp
  ${CUBE_SOLVER_DIR}/facecube.cpp
  ${CUBE_SOLVER_DIR}/prunetable_helpers.cpp)

# Platform layer: the only operating system specific code (executable path, atomic file replacement, mkdir, localtime, env).
# One implementation per OS family, selected here; everything else is standard C++17.
if(WIN32)
  set(CUBE_PLATFORM_SOURCE src/platform/platform_win32.cpp)
else()
  set(CUBE_PLATFORM_SOURCE src/platform/platform_posix.cpp)   # Linux, macOS, BSD
endif()
add_library(cube_platform STATIC ${CUBE_PLATFORM_SOURCE})
target_include_directories(cube_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/platform)
cube_warnings(cube_platform)
cube_sanitizers(cube_platform)

# PRODUCTION library: no failure injection, no counters or test hooks.
# Public API = core_api/ (solve.h, move.h, cubestate.h, random.h). The solver headers (search.h, coordcube.h,
# cubiecube.h, ...) and the global tables are internal: they are only visible inside the library.
add_library(cubecore STATIC ${CUBE_CORE_SOURCES})
target_include_directories(cubecore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core_api PRIVATE ${CUBE_SOLVER_DIR})
target_link_libraries(cubecore PUBLIC Threads::Threads cube_platform)
cube_warnings(cubecore)
cube_sanitizers(cubecore)

if(BUILD_TESTING)   # with the tests disabled a second copy of the core is not built
  # TEST variant: same sources + CUBECORE_TESTING (failure injection, statistics, phase 2 seams).
  # Only the test executables link it; the application uses cubecore.
  add_library(cubecore_testing STATIC ${CUBE_CORE_SOURCES})
  target_compile_definitions(cubecore_testing PUBLIC CUBECORE_TESTING)
  # The core tests DO see the internal headers (they test tables, cache and low-level search)
  target_include_directories(cubecore_testing PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core_api ${CUBE_SOLVER_DIR})
  target_link_libraries(cubecore_testing PUBLIC Threads::Threads cube_platform)
  cube_warnings(cubecore_testing)
  cube_sanitizers(cubecore_testing)
endif()

# ---------------------------------------------------------------------------
# Dependencies: GLM (header-only) is used by the math tests and the app; GLFW only by the app.
# With -DCUBE_BUILD_APP=OFF neither GLFW is downloaded or configured nor OpenGL is searched for.
# ---------------------------------------------------------------------------
include(FetchContent)
# Dependencies are pinned to exact commits (the tag each one corresponds to is in the comment; see docs/DEPENDENCIES.md).
FetchContent_Declare(glm GIT_REPOSITORY https://github.com/g-truc/glm.git
                     GIT_TAG 8d1fd52e5ab5590e2c81768ace50c72bae28f2ed)   # 1.0.3
if(CUBE_BUILD_APP)
  set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
  if(UNIX AND NOT APPLE)
    # Linux/BSD: GLFW needs the X11 and/or Wayland development packages (see the README for the apt packages). Wayland is only
    # enabled when its headers are present (wayland-client, xkbcommon, wayland-protocols, wayland-scanner), so a machine with
    # only the X11 packages still builds; -DGLFW_BUILD_WAYLAND=ON/OFF / -DGLFW_BUILD_X11=ON/OFF override this.
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND AND NOT DEFINED GLFW_BUILD_WAYLAND)
      pkg_check_modules(CUBE_WAYLAND QUIET wayland-client wayland-cursor wayland-egl xkbcommon wayland-protocols)
      find_program(CUBE_WAYLAND_SCANNER wayland-scanner)
      if(CUBE_WAYLAND_FOUND AND CUBE_WAYLAND_SCANNER)
        set(GLFW_BUILD_WAYLAND ON CACHE BOOL "" FORCE)
      else()
        set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
      endif()
    elseif(NOT DEFINED GLFW_BUILD_WAYLAND)
      set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
    endif()
    message(STATUS "GLFW_BUILD_WAYLAND=${GLFW_BUILD_WAYLAND}")
  endif()
  FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git
                       GIT_TAG d9d6f0f1f967807ffade6598ea9a631ebaf37a56)   # 3.5.1
  FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git
                         GIT_TAG 1ddd7ee13d12cf2663ca175141e38398fab39711)   # v1.93.1
  FetchContent_MakeAvailable(glfw glm imgui)
  include(cmake/PatchGlfwForeignActiveWindow.cmake)   # Guard glfwPollEvents against another process' active window.
  cube_patch_glfw_foreign_active_window("${glfw_SOURCE_DIR}")
  find_package(OpenGL REQUIRED)
  FetchContent_GetProperties(imgui)   # imgui ships no CMakeLists: it is only downloaded; here its folder is obtained
  # Dear ImGui (HUD): own library with the GLFW and OpenGL3 backends (imgui ships no CMake)
  add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
  target_include_directories(imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
  # The project must not depend on ImGui's compatibility shims: a call to an obsoleted API is a compile error (see docs/DEVELOPMENT.md)
  target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
  target_link_libraries(imgui PUBLIC glfw)
elseif(BUILD_TESTING OR CUBE_BUILD_TOOLS)
  FetchContent_MakeAvailable(glm)
endif()

# doctest (single header, tests only). SOURCE_SUBDIR points to a folder without CMakeLists.txt on purpose: only the sources are
# downloaded, doctest's own CMake project (tests, examples, old cmake_minimum_required) is not configured.
if(BUILD_TESTING)
  FetchContent_Declare(doctest GIT_REPOSITORY https://github.com/doctest/doctest.git
                       GIT_TAG 2d0a9359a60c51affe2a9bebb1be1dca47868151   # v2.5.3
                       SOURCE_SUBDIR cube_no_cmake)
  FetchContent_MakeAvailable(doctest)
  add_library(cube_doctest INTERFACE)
  target_include_directories(cube_doctest SYSTEM INTERFACE ${doctest_SOURCE_DIR})   # #include <doctest/doctest.h>
endif()

# ---------------------------------------------------------------------------
# Application libraries
#   rubik_logic*   windowless logic (lights, picking, camera, tutorial, settings, NxN model): no OpenGL, no GLFW.
#                  rubik_logic_testing is linked to cubecore_testing and used by the core tests.
#   rubik_app_lib  everything that needs OpenGL/GLFW/ImGui: cubies, controllers, renderer, HUD, input, session, modes.
#                  The executable is only src/app/main.cpp on top of it; graphics_tests link it too (fake OpenGL).
# ---------------------------------------------------------------------------
set(CUBE_LOGIC_SOURCES
  ${CUBE_APP_DIR}/camera.cpp
  ${CUBE_APP_DIR}/cube_n.cpp
  ${CUBE_APP_DIR}/framing.cpp
  ${CUBE_APP_DIR}/light.cpp
  ${CUBE_APP_DIR}/options.cpp
  ${CUBE_APP_DIR}/picking.cpp
  ${CUBE_APP_DIR}/settings_io.cpp
  ${CUBE_APP_DIR}/solver_2x2.cpp
  ${CUBE_APP_DIR}/tutorial.cpp)
function(cube_logic_library name core)
  add_library(${name} STATIC ${CUBE_LOGIC_SOURCES})
  target_include_directories(${name} PUBLIC ${CUBE_APP_DIR})
  target_link_libraries(${name} PUBLIC ${core} glm::glm)
  cube_warnings(${name})
  cube_sanitizers(${name})
endfunction()
if(BUILD_TESTING)
  cube_logic_library(rubik_logic_testing cubecore_testing)
endif()

if(CUBE_BUILD_APP OR CUBE_BUILD_TOOLS)
  cube_logic_library(rubik_logic cubecore)
endif()

# Solver benchmark (CPU side): cmake --build <dir> --target solver_bench ; see docs/PERFORMANCE.md
if(CUBE_BUILD_TOOLS)
  add_executable(solver_bench tools/solver_bench.cpp)
  target_link_libraries(solver_bench PRIVATE rubik_logic cubecore)
  cube_warnings(solver_bench)
  cube_sanitizers(solver_bench)
endif()

if(CUBE_BUILD_APP)
  add_library(rubik_app_lib STATIC
    # model and rendering
    ${CUBE_APP_DIR}/choreographies.cpp ${CUBE_APP_DIR}/controller.cpp ${CUBE_APP_DIR}/controller_n.cpp
    ${CUBE_APP_DIR}/cubie.cpp ${CUBE_APP_DIR}/rubik.cpp ${CUBE_APP_DIR}/rubik_n.cpp
    ${CUBE_APP_DIR}/renderer.cpp ${CUBE_APP_DIR}/hud.cpp ${CUBE_APP_DIR}/guide_ui.cpp
    # application: options, window, input, screens, loop, development modes
    ${CUBE_APP_DIR}/app_paths.cpp ${CUBE_APP_DIR}/application.cpp ${CUBE_APP_DIR}/instructions.cpp
    ${CUBE_APP_DIR}/window.cpp ${CUBE_APP_DIR}/input.cpp ${CUBE_APP_DIR}/keyboard.cpp ${CUBE_APP_DIR}/mouse_input.cpp
    ${CUBE_APP_DIR}/camera_keys.cpp ${CUBE_APP_DIR}/screens.cpp ${CUBE_APP_DIR}/session.cpp ${CUBE_APP_DIR}/main_loop.cpp
    ${CUBE_APP_DIR}/capture.cpp ${CUBE_APP_DIR}/verify.cpp ${CUBE_APP_DIR}/bench.cpp
    # third party implementations: stb_impl.cpp is the only unit that defines the stb_image implementation; gl.c is the glad loader
    ${CUBE_APP_DIR}/stb_impl.cpp third_party/glad_gen/src/gl.c)
  # SYSTEM: warnings from third-party headers are not mixed with those of our own code
  target_include_directories(rubik_app_lib SYSTEM PUBLIC third_party/glad_gen/include third_party/stb_inc)
  target_link_libraries(rubik_app_lib PUBLIC rubik_logic glfw imgui glm::glm OpenGL::GL ${CMAKE_DL_LIBS})   # glad/GLFW load GL with dlopen
  cube_warnings(rubik_app_lib)
  cube_sanitizers(rubik_app_lib)
endif()

# ---------------------------------------------------------------------------
# Graphical application
# ---------------------------------------------------------------------------
if(CUBE_BUILD_APP)
  add_executable(${PROJECT_NAME} ${CUBE_APP_DIR}/main.cpp)
  cube_warnings(${PROJECT_NAME})
  cube_sanitizers(${PROJECT_NAME})
  target_compile_definitions(${PROJECT_NAME} PRIVATE CUBE_VERSION="${PROJECT_VERSION}")
  target_link_libraries(${PROJECT_NAME} PRIVATE rubik_app_lib)
  if(CUBE_STATIC_RUNTIME AND MINGW)
    target_link_options(${PROJECT_NAME} PRIVATE -static)   # libstdc++, libgcc and winpthread inside the executable
  endif()

  # Resources: image/ is copied next to the executable of the SELECTED configuration ($<TARGET_FILE_DIR:...>, so it also works
  # with Visual Studio / Ninja Multi-Config: <build>/Release/image, <build>/Debug/image). The target runs on every build and
  # uses copy_if_different: a deleted copy is restored and a changed original is updated, without recompiling or relinking.
  file(GLOB CUBE_IMAGES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/image/*)
  set(CUBE_COPY_COMMANDS COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${PROJECT_NAME}>/image)
  foreach(source ${CUBE_IMAGES})
    get_filename_component(name ${source} NAME)
    list(APPEND CUBE_COPY_COMMANDS COMMAND ${CMAKE_COMMAND} -E copy_if_different ${source} $<TARGET_FILE_DIR:${PROJECT_NAME}>/image/${name})
  endforeach()
  add_custom_target(cube_resources ALL ${CUBE_COPY_COMMANDS} COMMENT "Copying resources next to the executable" VERBATIM)
  add_dependencies(${PROJECT_NAME} cube_resources)

  # Release package:  cmake --install <build> [--config Release] --prefix <destination>   or   cpack (see the end of this file)
  # Contents: executable, image/, LICENSE, COPYRIGHT.md, THIRD_PARTY_NOTICES.md, CHANGELOG.md, usage notes and license texts of the
  # downloaded libraries (taken from the exact sources that were built). Runtime dependencies are checked by the
  # installed_package test: only system libraries. OpenGL is loaded by GLFW from the driver at run time.
  # The cache/ folder is NOT included: it is optional data that the program generates next to the executable.
  install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION .)
  install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/image DESTINATION .)
  install(FILES LICENSE COPYRIGHT.md THIRD_PARTY_NOTICES.md CHANGELOG.md DESTINATION .)
  install(FILES packaging/README.txt DESTINATION . )
  install(FILES ${glfw_SOURCE_DIR}/LICENSE.md DESTINATION licenses RENAME glfw-LICENSE.md)
  install(FILES ${glm_SOURCE_DIR}/copying.txt DESTINATION licenses RENAME glm-copying.txt)
  install(FILES ${imgui_SOURCE_DIR}/LICENSE.txt DESTINATION licenses RENAME imgui-LICENSE.txt)
  # Texts for the vendored code compiled into the executable (stb, glad loader, Khronos header); sources in third_party/README.md
  install(FILES
      ${CMAKE_CURRENT_SOURCE_DIR}/third_party/licenses/stb-LICENSE.txt
      ${CMAKE_CURRENT_SOURCE_DIR}/third_party/licenses/glad-LICENSE.txt
      ${CMAKE_CURRENT_SOURCE_DIR}/third_party/licenses/Apache-2.0.txt
      ${CMAKE_CURRENT_SOURCE_DIR}/third_party/licenses/khronos-khrplatform-NOTICE.txt
    DESTINATION licenses)
endif()

# ---------------------------------------------------------------------------
# Automated tests:  ctest --test-dir build --output-on-failure
# Explicit seeds (CUBECORE_SEED) so that any failure can be reproduced.
# ---------------------------------------------------------------------------
if(BUILD_TESTING)
  enable_testing()
  if(CUBE_BUILD_TOOLS AND WIN32)
    # Check benchmark cache paths in a Unicode folder and failure handling for an unusable temporary directory.
    find_program(CUBE_BENCH_POWERSHELL NAMES powershell pwsh)
    if(CUBE_BENCH_POWERSHELL)
      add_test(NAME bench_unicode_temp
        COMMAND ${CUBE_BENCH_POWERSHELL} -NoProfile -ExecutionPolicy Bypass
          -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_bench_unicode.ps1 -Exe $<TARGET_FILE:solver_bench>)
      set_tests_properties(bench_unicode_temp PROPERTIES TIMEOUT 300)
    endif()
  endif()
  add_executable(cubecore_tests tests/test_core_basics.cpp tests/test_core_solver.cpp tests/test_core_app_logic.cpp tests/test_core_framing.cpp tests/test_support.cpp)
  target_include_directories(cubecore_tests PRIVATE tests)
  target_compile_definitions(cubecore_tests PRIVATE CUBE_APP_DIR_STR="${CUBE_APP_DIR}")   # to read the input sources (documented keys test)
  target_link_libraries(cubecore_tests PRIVATE rubik_logic_testing cubecore_testing glm::glm cube_doctest)
  cube_warnings(cubecore_tests)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 11)
    # The test intentionally replaces global new/delete with malloc/free for deterministic failure injection.
    target_compile_options(cubecore_tests PRIVATE -Wno-mismatched-new-delete)
  endif()
  cube_sanitizers(cubecore_tests)
  foreach(seed 1111 2222 3333)
    add_test(NAME cubecore_tests_seed_${seed} COMMAND cubecore_tests)
    set_tests_properties(cubecore_tests_seed_${seed} PROPERTIES
      ENVIRONMENT "CUBECORE_SEED=${seed}" TIMEOUT 300)
  endforeach()

  # Coverage report:  cmake --build <dir> --target coverage   (needs -DCUBE_COVERAGE=ON and gcovr or lcov; GCC/Clang)
  # It runs only the seed 1111 core suite (the other seeds exercise the same code) and summarizes the solver, the platform
  # layer and the windowless logic of the application.
  if(CUBE_COVERAGE)
    find_program(CUBE_GCOVR gcovr)
    find_program(CUBE_LCOV lcov)
    find_program(CUBE_GENHTML genhtml)
    set(CUBE_COV_RUN COMMAND ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_CURRENT_BINARY_DIR} -R cubecore_tests_seed_1111 --output-on-failure)
    if(CUBE_GCOVR)
      # gcovr wants --root relative to the working directory (it rejects absolute paths on other Windows drives)
      file(RELATIVE_PATH CUBE_COV_ROOT ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
      add_custom_target(coverage ${CUBE_COV_RUN}
        COMMAND ${CUBE_GCOVR} --root ${CUBE_COV_ROOT} --object-directory .
                --filter ${CMAKE_CURRENT_SOURCE_DIR}/src --filter ${CMAKE_CURRENT_SOURCE_DIR}/core_api
                --exclude-unreachable-branches --print-summary --txt coverage.txt --xml coverage.xml
        DEPENDS cubecore_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Running the core tests and summarizing coverage with gcovr")
    elseif(CUBE_LCOV AND CUBE_GENHTML)
      add_custom_target(coverage ${CUBE_COV_RUN}
        COMMAND ${CUBE_LCOV} --capture --directory ${CMAKE_CURRENT_BINARY_DIR} --output-file coverage.info
        COMMAND ${CUBE_LCOV} --extract coverage.info "${CMAKE_CURRENT_SOURCE_DIR}/src/*" "${CMAKE_CURRENT_SOURCE_DIR}/core_api/*" --output-file coverage_src.info
        COMMAND ${CUBE_GENHTML} coverage_src.info --output-directory coverage_html
        DEPENDS cubecore_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Running the core tests and summarizing coverage with lcov")
    else()
      message(WARNING "CUBE_COVERAGE=ON but neither gcovr nor lcov+genhtml was found: the coverage target is not available")
    endif()
  endif()

  # shader.h included from two units: it must link (before: multiple definition)
  add_executable(header_linking tests/link_a.cpp tests/link_b.cpp)
  target_include_directories(header_linking PRIVATE ${CUBE_APP_DIR})
  cube_warnings(header_linking)
  add_test(NAME header_linking COMMAND header_linking)
  set_tests_properties(header_linking PROPERTIES TIMEOUT 30)

  # Repository hygiene: no editor tasks that run by themselves and no disguised binary files.
  add_test(NAME repo_hygiene
    COMMAND ${CMAKE_COMMAND} -DREPO_DIR=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_hygiene.cmake)
  set_tests_properties(repo_hygiene PROPERTIES TIMEOUT 60)

  # Cubie/Rubik without a window or driver: fake OpenGL that counts creations and releases (only with the application,
  # because the application headers include GLFW/glad)
  if(CUBE_BUILD_APP)
    add_executable(graphics_tests tests/test_graphics.cpp)
    target_link_libraries(graphics_tests PRIVATE rubik_app_lib cube_doctest)
    cube_warnings(graphics_tests)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 11)
      target_compile_options(graphics_tests PRIVATE -Wno-mismatched-new-delete)
    endif()
    cube_sanitizers(graphics_tests)
    add_test(NAME graphics_ownership_and_transactions COMMAND graphics_tests)
    set_tests_properties(graphics_ownership_and_transactions PROPERTIES TIMEOUT 60)
  endif()

  # Build resources (only with the application): restore a deleted copy from the build
  if(CUBE_BUILD_APP)
    add_test(NAME resources_restore
      COMMAND ${CMAKE_COMMAND}
        -DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DCMAKE_BIN=${CMAKE_COMMAND} -DCONFIG=$<CONFIG> -DEXE_DIR=$<TARGET_FILE_DIR:${PROJECT_NAME}>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_resources.cmake)
    set_tests_properties(resources_restore PROPERTIES TIMEOUT 120)

    # Installed package (cmake --install into a temporary build directory); it does not open the application
    find_program(CUBE_OBJDUMP objdump)
    add_test(NAME installed_package
      COMMAND ${CMAKE_COMMAND}
        -DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DCONFIG=$<CONFIG>
        -DCMAKE_BIN=${CMAKE_COMMAND} -DEXE_NAME=${PROJECT_NAME}${CMAKE_EXECUTABLE_SUFFIX}
        -DOBJDUMP=${CUBE_OBJDUMP} -DLINKER=${CMAKE_LINKER} -DPROJECT_VERSION=${PROJECT_VERSION}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_package.cmake)
    set_tests_properties(installed_package PROPERTIES TIMEOUT 120)

    # Command line: --help and every kind of invalid input give their documented exit code without opening a window
    add_test(NAME cli_exit_codes COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:${PROJECT_NAME}> -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli.cmake)
    set_tests_properties(cli_exit_codes PROPERTIES TIMEOUT 120)

    # Real renderer (portable): all combinations of options, no GL errors. SKIPPED (exit code 77) only when GLFW reports that there
    # is no display / no OpenGL 3.3 context (identified from its error code); any other start-up failure is a test failure.
    add_test(NAME verify_render COMMAND $<TARGET_FILE:${PROJECT_NAME}> --verify)
    set_tests_properties(verify_render PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)

    # Smoke test of the real UI (Windows only): opens the window, sends keys and closes with ESC. It is SKIPPED (code 77) if the
    # machine cannot create an OpenGL 3.3 context. It is launched from a folder unrelated to the executable.
    if(WIN32)
      find_program(CUBE_POWERSHELL powershell)
      if(CUBE_POWERSHELL)
        add_test(NAME smoke_ui
          COMMAND ${CUBE_POWERSHELL} -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_ui.ps1 -Exe $<TARGET_FILE:${PROJECT_NAME}>)
        set_tests_properties(smoke_ui PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)

        # The smoke harness itself: a crash or a missing DLL at start-up must FAIL, only the identified no-OpenGL condition may skip
        add_test(NAME smoke_harness_selftest
          COMMAND ${CUBE_POWERSHELL} -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_selftest.ps1 -Exe $<TARGET_FILE:${PROJECT_NAME}>)
        set_tests_properties(smoke_harness_selftest PROPERTIES TIMEOUT 240 RUN_SERIAL TRUE)

        # --capture: exit 0 and a valid PNG when the destination is writable, exit 1 when it is not
        add_test(NAME smoke_capture
          COMMAND ${CUBE_POWERSHELL} -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_capture.ps1 -Exe $<TARGET_FILE:${PROJECT_NAME}>)
        set_tests_properties(smoke_capture PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)

        # Closing the window while the solver tables load / a solve is running: clean exit 0, no hang
        add_test(NAME smoke_close
          COMMAND ${CUBE_POWERSHELL} -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_close.ps1 -Exe $<TARGET_FILE:${PROJECT_NAME}>)
        set_tests_properties(smoke_close PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)

        # Two windows of the application with their input queues attached (what UI automation tools do): the
        # window must not crash in glfwPollEvents (GetActiveWindow() returns the OTHER process' window). Without the GLFW
        # patch (cmake/PatchGlfwForeignActiveWindow.cmake) this test fails with 0xC0000005.
        add_executable(attach_input_repro tools/diag/attach_input_repro.cpp)
        add_test(NAME smoke_attached_input COMMAND attach_input_repro $<TARGET_FILE:${PROJECT_NAME}> --attach)
        set_tests_properties(smoke_attached_input PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)

        # Start menu, key list and tutorial (started WITHOUT arguments, as the user will see it)
        add_test(NAME smoke_menu
          COMMAND ${CUBE_POWERSHELL} -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_menu.ps1 -Exe $<TARGET_FILE:${PROJECT_NAME}>)
        set_tests_properties(smoke_menu PROPERTIES TIMEOUT 180 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)

        # The same smoke test on the INSTALLED PACKAGE (cmake --install into a folder of the build's own), launched from an
        # empty, unrelated working folder: it also requires cache/ to be created next to the installed executable.
        set(CUBE_SMOKE_PKG ${CMAKE_CURRENT_BINARY_DIR}/smoke_package)
        set(CUBE_SMOKE_CWD ${CMAKE_CURRENT_BINARY_DIR}/smoke_cwd)
        add_test(NAME smoke_package_prepare
          COMMAND ${CMAKE_COMMAND} -E rm -rf ${CUBE_SMOKE_PKG} ${CUBE_SMOKE_CWD})
        add_test(NAME smoke_package_install
          COMMAND ${CMAKE_COMMAND} --install ${CMAKE_CURRENT_BINARY_DIR} --config $<CONFIG> --prefix ${CUBE_SMOKE_PKG})
        add_test(NAME smoke_package_installed
          COMMAND ${CMAKE_COMMAND} -E make_directory ${CUBE_SMOKE_CWD})
        add_test(NAME smoke_package
          COMMAND ${CUBE_POWERSHELL} -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_ui.ps1
            -Exe ${CUBE_SMOKE_PKG}/${PROJECT_NAME}${CMAKE_EXECUTABLE_SUFFIX}
            -WorkDir ${CUBE_SMOKE_CWD} -RequireCacheNextToExe)
        add_test(NAME smoke_package_cleanup
          COMMAND ${CMAKE_COMMAND} -E rm -rf ${CUBE_SMOKE_PKG} ${CUBE_SMOKE_CWD})
        set_tests_properties(smoke_package_prepare PROPERTIES FIXTURES_SETUP smoke_package_fx)
        set_tests_properties(smoke_package_install PROPERTIES FIXTURES_REQUIRED smoke_package_fx FIXTURES_SETUP smoke_package_fx2 DEPENDS smoke_package_prepare)
        set_tests_properties(smoke_package_installed PROPERTIES FIXTURES_REQUIRED "smoke_package_fx;smoke_package_fx2" FIXTURES_SETUP smoke_package_fx3 DEPENDS smoke_package_install)
        set_tests_properties(smoke_package PROPERTIES TIMEOUT 240 SKIP_RETURN_CODE 77 RUN_SERIAL TRUE
          FIXTURES_REQUIRED "smoke_package_fx;smoke_package_fx2;smoke_package_fx3" DEPENDS smoke_package_installed)
        set_tests_properties(smoke_package_cleanup PROPERTIES FIXTURES_CLEANUP "smoke_package_fx;smoke_package_fx2;smoke_package_fx3")
      endif()
    endif()
  endif()
endif()

# ---------------------------------------------------------------------------
# Package (cpack): ZIP on Windows, tar.gz elsewhere. Only for the top-level project with the application.
#   cmake --build <dir> --config Release && cpack --config <dir>/CPackConfig.cmake -C Release -B <output>
# ---------------------------------------------------------------------------
if(CUBE_BUILD_APP AND CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(CPACK_PACKAGE_NAME ${PROJECT_NAME})
  set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
  set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
  set(CPACK_PACKAGE_VENDOR "Harold Alejandro Villanueva Borda")
  set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
  if(WIN32)
    set(CPACK_GENERATOR ZIP)
  else()
    set(CPACK_GENERATOR TGZ)
  endif()
  set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
  include(CPack)
endif()
