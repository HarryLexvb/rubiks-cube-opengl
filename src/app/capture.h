// Screenshots of the current frame
#pragma once

#include <filesystem>
#include <string>

// Captures the current back buffer to <folder>/capture_YYYYMMDD_HHMMSS.png. On failure 'result' holds the reason.
bool saveCapture(const std::filesystem::path& folder, int width, int height, std::string& result);
