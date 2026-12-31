// Small platform layer: the ONLY place with operating system specific code (Win32 / POSIX).
// platform_win32.cpp is built on Windows, platform_posix.cpp on Linux, macOS and the rest (selected in CMakeLists.txt).
// Everything else in the project is plain standard C++17.
#pragma once

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <string>

namespace platform {

// Real path of the running executable (it does not depend on how it was launched or on the current directory).
// Windows: GetModuleFileNameW. Linux: /proc/self/exe. macOS: _NSGetExecutablePath. Fallback: absolute(argv0).
std::filesystem::path executable_path(const char* argv0);

// Thread-safe broken-down local time (localtime_s / localtime_r). False on failure.
bool local_time(std::time_t t, std::tm& out);

// File names: every `const char*` path of this layer is UTF-8 (on Windows it is converted to UTF-16 and the wide API is
// used, so folders with any Unicode characters work whatever the active code page is; an invalid UTF-8 sequence fails
// with errno = EILSEQ). On POSIX the bytes are passed through unchanged.

// Creates one directory (not the parents). Like mkdir(2): 0 on success, -1 with errno set otherwise (EEXIST if it
// exists).
int make_directory(const char* path);

// fopen / remove with a UTF-8 path (see above).
std::FILE* open_file(const char* path, const char* mode);
int remove_file(const char* path);

// Atomically replaces 'to' with 'from' (which must be on the same file system); the previous 'to' only disappears when
// the new content is in place. Windows: MoveFileEx(REPLACE_EXISTING | WRITE_THROUGH). POSIX: fsync(from) + rename(2) +
// fsync of the directory (best effort). False on failure; 'from' is then left untouched.
bool replace_file(const char* from, const char* to);

unsigned long process_id();

// Value of an environment variable; false if it is not defined.
bool get_env(const char* name, std::string& value);

}   // namespace platform
