#pragma once
// Settings persisted between sessions (settings.ini next to the executable): "key=value" format, one per line, with
// '#' for comments. No OpenGL or window. Unknown keys are ignored and non-numeric values are discarded
// (the default value is kept): an old or hand-edited file never prevents startup.
#include <filesystem>
#include <string>
#include "light.h"

struct SavedSettings {
    Lighting::Settings shading;
    bool shadows = true, bevel = true, attenuation = true;
    int speed = 15;
    int size = 3;   // 2, 3, 4 or 5
    bool hud = true;
    bool hasCamera = false;
    float camX = 0.0f, camY = 0.0f, camZ = 8.0f, yaw = -90.0f, pitch = 0.0f, zoom = 45.0f;
};

std::string serialize_settings(const SavedSettings& a);
SavedSettings parse_settings(const std::string& text);
bool save_settings(const std::filesystem::path& path, const SavedSettings& a);
SavedSettings load_settings(const std::filesystem::path& path);
