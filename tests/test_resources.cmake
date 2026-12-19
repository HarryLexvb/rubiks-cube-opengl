# Regression: if image/colors.jpg disappears from the build, "cmake --build" must restore it even if the executable
# is up to date. It only touches the COPY inside the build directory, never the original resource.
set(copy_path "${EXE_DIR}/image/colors.jpg")   # next to the executable of the selected configuration
set(original "${SOURCE_DIR}/image/colors.jpg")
if(NOT EXISTS "${original}")
  message(FATAL_ERROR "the original resource does not exist ${original}")
endif()

# The copy must be inside the build (safety guard before deleting)
get_filename_component(copy_abs "${copy_path}" ABSOLUTE)
get_filename_component(build_abs "${BUILD_DIR}" ABSOLUTE)
string(FIND "${copy_abs}" "${build_abs}/" position)
if(NOT position EQUAL 0 OR copy_abs STREQUAL original)
  message(FATAL_ERROR "copy path outside the build: ${copy_abs}")
endif()

file(REMOVE "${copy_abs}")
execute_process(COMMAND "${CMAKE_BIN}" --build "${BUILD_DIR}" --config "${CONFIG}" --target cube_resources
  RESULT_VARIABLE r OUTPUT_VARIABLE output ERROR_VARIABLE err)
if(NOT r EQUAL 0)
  message(FATAL_ERROR "build failed: ${output} ${err}")
endif()
if(NOT EXISTS "${copy_abs}")
  message(FATAL_ERROR "the image was not restored after deleting it from the build")
endif()
file(SHA256 "${copy_abs}" h1)
file(SHA256 "${original}" h2)
if(NOT h1 STREQUAL h2)
  message(FATAL_ERROR "the restored copy differs from the original")
endif()

message(STATUS "OK: image/colors.jpg restored after deleting it from the build")
