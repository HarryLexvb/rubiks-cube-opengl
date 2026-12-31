#include "platform.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <direct.h>
#include <windows.h>

namespace platform {

std::filesystem::path executable_path(const char* argv0) {
    constexpr DWORD CAPACITY = 4096;
    wchar_t buf[CAPACITY];
    const DWORD n = GetModuleFileNameW(nullptr, buf, CAPACITY);
    if (n > 0 && n < CAPACITY) return std::filesystem::path(std::wstring(buf, n));
    return std::filesystem::absolute(argv0);
}

bool local_time(std::time_t t, std::tm& out) {
    return localtime_s(&out, &t) == 0;   // the safe version (localtime is not reentrant and MSVC marks it deprecated)
}

namespace {
// UTF-8 -> UTF-16; false (errno = EILSEQ) for an invalid sequence
bool widen(const char* utf8, std::wstring& out) {
    out.clear();
    if (utf8 == nullptr) {
        errno = EINVAL;
        return false;
    }
    if (*utf8 == '\0') return true;
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, nullptr, 0);
    if (n <= 0) {
        errno = EILSEQ;
        return false;
    }
    out.resize(static_cast<std::size_t>(n));
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, out.data(), n) <= 0) {
        errno = EILSEQ;
        return false;
    }
    out.resize(static_cast<std::size_t>(n) - 1);   // without the terminator
    return true;
}
}   // namespace

int make_directory(const char* path) {
    std::wstring wide;
    return widen(path, wide) ? _wmkdir(wide.c_str()) : -1;
}

std::FILE* open_file(const char* path, const char* mode) {
    std::wstring widePath, wideMode;
    if (!widen(path, widePath) || !widen(mode, wideMode)) return nullptr;
#ifdef _MSC_VER
    // _wfopen is deprecated (C4996) in MSVC; the _s version reports the error by return value
    std::FILE* file = nullptr;
    if (_wfopen_s(&file, widePath.c_str(), wideMode.c_str()) != 0) return nullptr;
    return file;
#else
    return _wfopen(widePath.c_str(), wideMode.c_str());
#endif
}

int remove_file(const char* path) {
    std::wstring wide;
    return widen(path, wide) ? _wremove(wide.c_str()) : -1;
}

bool replace_file(const char* from, const char* to) {
    std::wstring wideFrom, wideTo;
    if (!widen(from, wideFrom) || !widen(to, wideTo)) return false;
    return MoveFileExW(wideFrom.c_str(), wideTo.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

unsigned long process_id() { return static_cast<unsigned long>(GetCurrentProcessId()); }

bool get_env(const char* name, std::string& value) {
#ifdef _MSC_VER
    char* buf = nullptr;
    std::size_t n = 0;
    if (_dupenv_s(&buf, &n, name) != 0 || buf == nullptr) return false;
    value = buf;
    std::free(buf);
    return true;
#else
    const char* v = std::getenv(name);
    if (v == nullptr) return false;
    value = v;
    return true;
#endif
}

}   // namespace platform
