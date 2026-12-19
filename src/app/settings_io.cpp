// Settings persistence: serialization, tolerant parsing and atomic save of settings.ini (see settings_io.h).
#include "settings_io.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

std::string serialize_settings(const SavedSettings& a) {
    std::ostringstream o;
    o << "# Rubik's Cube settings (written on exit)\n";
    o << "ambient=" << a.shading.ambient << "\ndiffuse=" << a.shading.diffuse << "\nspecular=" << a.shading.specular
      << "\nbrightness=" << a.shading.brightness << "\nexposure=" << a.shading.exposure
      << "\ntonemap=" << a.shading.tonemap << "\nsoft_shadows=" << a.shading.shadowsSoft
      << "\nreflection=" << a.shading.reflection << "\nsky=" << a.shading.sky << "\ncorners=" << a.shading.corners
      << "\nskin=" << a.shading.skin << "\nbloom=" << a.shading.bloom << "\nshadows=" << a.shadows
      << "\nbevel=" << a.bevel << "\nattenuation=" << a.attenuation << "\nsize=" << a.size << "\nspeed=" << a.speed
      << "\nhud=" << a.hud << "\n";
    if (a.hasCamera)
        o << "cam_x=" << a.camX << "\ncam_y=" << a.camY << "\ncam_z=" << a.camZ << "\nyaw=" << a.yaw
          << "\npitch=" << a.pitch << "\nzoom=" << a.zoom << "\n";
    return o.str();
}

SavedSettings parse_settings(const std::string& text) {
    SavedSettings a;
    std::map<std::string, float> v;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == '#') continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string value = line.substr(eq + 1);
        char* end = nullptr;
        const float x = std::strtof(value.c_str(), &end);
        if (end == value.c_str()) continue;              // non-numeric: discarded
        if (x != x || x > 1e6f || x < -1e6f) continue;   // NaN or out of range
        v[line.substr(0, eq)] = x;
    }
    auto take = [&](const char* k, float& dst) {
        auto it = v.find(k);
        if (it != v.end()) dst = it->second;
    };
    auto takeB = [&](const char* k, bool& dst) {
        auto it = v.find(k);
        if (it != v.end()) dst = it->second != 0.0f;
    };
    Lighting::Settings s = a.shading;
    take("ambient", s.ambient);
    take("diffuse", s.diffuse);
    take("specular", s.specular);
    take("brightness", s.brightness);
    take("exposure", s.exposure);
    takeB("tonemap", s.tonemap);
    takeB("soft_shadows", s.shadowsSoft);
    take("reflection", s.reflection);
    takeB("sky", s.sky);
    take("corners", s.corners);
    take("bloom", s.bloom);
    {
        float sk = static_cast<float>(s.skin);
        take("skin", sk);
        s.skin = static_cast<int>(sk);
    }
    Lighting temporary;
    temporary.setSettings(s);   // applies the limits of each value
    a.shading = temporary.settings();
    takeB("shadows", a.shadows);
    takeB("bevel", a.bevel);
    takeB("attenuation", a.attenuation);
    takeB("hud", a.hud);
    float speed = static_cast<float>(a.speed);
    take("speed", speed);
    a.speed = static_cast<int>(speed);
    float size = static_cast<float>(a.size);
    take("size", size);
    a.size = std::min(5, std::max(2, static_cast<int>(size)));
    if (v.count("cam_x") && v.count("cam_y") && v.count("cam_z") && v.count("yaw") && v.count("pitch")) {
        a.hasCamera = true;
        a.camX = v["cam_x"];
        a.camY = v["cam_y"];
        a.camZ = v["cam_z"];
        a.yaw = v["yaw"];
        a.pitch = std::min(89.0f, std::max(-89.0f, v["pitch"]));
        take("zoom", a.zoom);
        a.zoom = std::min(45.0f, std::max(1.0f, a.zoom));
    }
    return a;
}

bool save_settings(const std::filesystem::path& path, const SavedSettings& a) {
    // Write to a temporary file next to the destination and replace it only on success: a failure never destroys the
    // previous settings
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    std::error_code ec;
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << serialize_settings(a);
        f.flush();
        if (!f) {
            f.close();
            std::filesystem::remove(tmp, ec);
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec);   // on Windows and POSIX this replaces the existing destination
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

SavedSettings load_settings(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return SavedSettings();
    std::ostringstream o;
    o << f.rdbuf();
    return parse_settings(o.str());
}
