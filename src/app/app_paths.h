// Explicit paths next to the executable (image, solver cache, settings, captures). The process working directory is
// never changed: the application behaves the same when launched from any folder.
#pragma once

#include <filesystem>

struct AppPaths {
    std::filesystem::path image = "image/colors.jpg";
    std::filesystem::path exeDir;   // empty if it could not be determined

    std::filesystem::path settings() const;   // empty if exeDir is unknown
    std::filesystem::path captures() const;
};

// Locates the executable and points the solver cache next to it (warnings go to the console)
AppPaths resolve_app_paths(int argc, char* argv[]);
