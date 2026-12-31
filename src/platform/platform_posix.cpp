#include "platform.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace platform {

namespace {

#if defined(__linux__)
std::filesystem::path self_path() {
    std::vector<char> buf(256);
    for (;;) {
        const ssize_t n = readlink("/proc/self/exe", buf.data(), buf.size());
        if (n < 0) return {};
        if (static_cast<std::size_t>(n) < buf.size())
            return std::filesystem::path(std::string(buf.data(), static_cast<std::size_t>(n)));
        if (buf.size() >= 1u << 20) return {};
        buf.resize(buf.size() * 2);   // possibly truncated: retry with a larger buffer
    }
}
#elif defined(__APPLE__)
std::filesystem::path self_path() {
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);   // fails with the required size
    if (size == 0) return {};
    std::vector<char> buf(size + 1, '\0');
    if (_NSGetExecutablePath(buf.data(), &size) != 0) return {};
    char* resolved = realpath(buf.data(), nullptr);   // removes ./, ../ and symbolic links
    if (resolved == nullptr) return std::filesystem::path(buf.data());
    std::filesystem::path p(resolved);
    std::free(resolved);
    return p;
}
#else
std::filesystem::path self_path() { return {}; }   // other POSIX systems: the argv[0] fallback is used
#endif

}   // namespace

std::filesystem::path executable_path(const char* argv0) {
    std::filesystem::path p = self_path();
    if (!p.empty()) return p;
    return std::filesystem::absolute(argv0);
}

bool local_time(std::time_t t, std::tm& out) { return localtime_r(&t, &out) != nullptr; }

int make_directory(const char* path) { return mkdir(path, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH); }

std::FILE* open_file(const char* path, const char* mode) { return std::fopen(path, mode); }

int remove_file(const char* path) { return std::remove(path); }

bool replace_file(const char* from, const char* to) {
    // Durability: the content is on disk BEFORE the rename (fclose has already flushed the stdio buffer to the kernel).
    const int fd = open(from, O_RDONLY);
    if (fd >= 0) {
        const bool synced = fsync(fd) == 0;
        close(fd);
        if (!synced) return false;
    }
    if (rename(from, to) != 0) return false;   // rename(2) replaces the destination atomically

    // Best effort: persist the directory entry too (a failure here does not undo the replacement)
    std::string dir(to);
    const std::size_t slash = dir.find_last_of('/');
    dir = slash == std::string::npos ? "." : (slash == 0 ? "/" : dir.substr(0, slash));
    const int dfd = open(dir.c_str(), O_RDONLY);
    if (dfd >= 0) {
        (void)fsync(dfd);
        close(dfd);
    }
    return true;
}

unsigned long process_id() { return static_cast<unsigned long>(getpid()); }

bool get_env(const char* name, std::string& value) {
    const char* v = std::getenv(name);
    if (v == nullptr) return false;
    value = v;
    return true;
}

}   // namespace platform
