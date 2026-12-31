# glfwPollEvents() crashes (access violation) when another process' window is the ACTIVE window of the calling
# thread's input queue. That happens when a tool attaches the input queues (AttachThreadInput: UI-automation, remote
# control and accessibility tools do it to drive a window): GetActiveWindow() then returns a window of the other process,
# and GLFW 3.5.1 (src/win32_window.c, _glfwPollEventsWin32) reads that window's "GLFW" property as a pointer to ITS OWN
# window struct. The property belongs to the other process (typically another GLFW application) and is a pointer of
# that address space; dereferencing it faults at window->keys[...].
# Regression: tools/diag/attach_input_repro.cpp. Not fixed upstream in 3.5.1.
#
# The fix only trusts the property when the active window belongs to this process. It is applied to the fetched sources
# (idempotent: the marker is looked for first); nothing else in GLFW changes, and the version stays pinned.
function(cube_patch_glfw_foreign_active_window glfw_source_dir)
  set(file "${glfw_source_dir}/src/win32_window.c")
  if(CUBE_GLFW_HAS_FOREIGN_WINDOW_FIX)
    message(STATUS "GLFW: the pinned version is declared to include the foreign-active-window fix; no patch applied")
    return()
  endif()
  if(NOT EXISTS "${file}")
    message(FATAL_ERROR "GLFW: ${file} not found; cannot apply the foreign-active-window fix")
  endif()
  file(READ "${file}" text)
  if(text MATCHES "CUBE-PATCH: foreign active window")
    return()
  endif()
  set(old "    handle = GetActiveWindow();\n    if (handle)\n    {\n        window = GetPropW(handle, L\"GLFW\");\n")
  string(FIND "${text}" "${old}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "GLFW: the code to patch was not found in ${file}. The pinned GLFW changed: check "
            "_glfwPollEventsWin32 and either update cmake/PatchGlfwForeignActiveWindow.cmake or, if the new version "
            "already ignores a foreign active window, configure with -DCUBE_GLFW_HAS_FOREIGN_WINDOW_FIX=ON")
  endif()
  set(new "    handle = GetActiveWindow();\n    if (handle)\n    {\n        // CUBE-PATCH: foreign active window. With input queues attached by another process GetActiveWindow() can\n        // return a window of that process; its \"GLFW\" property is a pointer of ITS address space.\n        DWORD activeProcess = 0;\n        GetWindowThreadProcessId(handle, &activeProcess);\n        window = (activeProcess == GetCurrentProcessId()) ? GetPropW(handle, L\"GLFW\") : NULL;\n")
  string(REPLACE "${old}" "${new}" text "${text}")
  file(WRITE "${file}" "${text}")
  message(STATUS "GLFW: patched _glfwPollEventsWin32 against a foreign active window")
endfunction()
