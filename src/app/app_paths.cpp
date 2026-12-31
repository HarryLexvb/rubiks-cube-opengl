#include "app_paths.h"

#include <iostream>
#include <string>

#include "platform.h"
#include "solve.h"

std::filesystem::path AppPaths::settings() const {
    return exeDir.empty() ? std::filesystem::path() : exeDir / "settings.ini";
}

std::filesystem::path AppPaths::captures() const {
    return exeDir.empty() ? std::filesystem::path("captures") : exeDir / "captures";
}

AppPaths resolve_app_paths(int argc, char* argv[]) {
    AppPaths paths;
    try {
        const std::filesystem::path exe = platform::executable_path(argc > 0 ? argv[0] : "");
        if (exe.has_parent_path()) {
            const std::filesystem::path dir = exe.parent_path();
            paths.exeDir = dir;
            paths.image = dir / "image" / "colors.jpg";
            if (!set_cache_directory((dir / "cache").u8string()))   // UTF-8: see platform.h
                std::cout << "Warning: invalid cache path; the path relative to the current directory will be used"
                          << std::endl;
        }
    } catch (const std::exception& e) {
        std::cout << "Warning: could not determine the executable directory (" << e.what()
                  << "). Image and cache paths will be relative to the current directory." << std::endl;
    }
    return paths;
}
