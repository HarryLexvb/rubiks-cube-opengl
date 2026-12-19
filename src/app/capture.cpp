#include "capture.h"

#include <glad/gl.h>
#include <stb/stb_image_write.h>

#include <ctime>
#include <fstream>
#include <vector>

#include "platform.h"

namespace {

// RGB pixels of the back buffer, bottom row first (OpenGL order)
std::vector<unsigned char> readBackBuffer(int width, int height) {
    std::vector<unsigned char> px(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    return px;
}

// PNG bytes of the pixels; empty if the image could not be encoded
std::vector<unsigned char> encodePng(const std::vector<unsigned char>& px, int width, int height) {
    stbi_flip_vertically_on_write(1);
    struct Output {
        std::vector<unsigned char> bytes;
        bool failure = false;
    } output;   // 'failure' is sticky: a later callback does not clear it
    stbi_write_png_to_func(
        [](void* ctx, void* data, int n) {
            auto* s = static_cast<Output*>(ctx);
            if (s->failure) return;
            try {
                s->bytes.insert(s->bytes.end(), static_cast<unsigned char*>(data),
                                static_cast<unsigned char*>(data) + n);
            } catch (...) {
                s->failure = true;
                s->bytes.clear();
            }
        },
        &output, width, height, 3, px.data(), width * 3);
    if (output.failure) output.bytes.clear();
    return output.bytes;
}

std::string timestampedName() {
    const std::time_t t = std::time(nullptr);
    char name[64];
    std::tm tm{};
    if (!platform::local_time(t, tm)) tm = std::tm{};
    std::strftime(name, sizeof(name), "capture_%Y%m%d_%H%M%S.png", &tm);
    return name;
}

// Two screenshots in the same second do not overwrite each other
std::filesystem::path uniquePath(const std::filesystem::path& folder) {
    std::error_code ec;
    const std::string name = timestampedName();
    std::filesystem::path path = folder / name;
    for (int n = 2; n < 1000 && std::filesystem::exists(path, ec); ++n) {
        std::string base = name;
        base.erase(base.size() - 4);   // ".png"
        path = folder / (base + "_" + std::to_string(n) + ".png");
    }
    return path;
}

}   // namespace

bool saveCapture(const std::filesystem::path& folder, int width, int height, std::string& result) {
    if (width <= 0 || height <= 0) {
        result = "Screenshot not taken: window has no size";
        return false;
    }
    const std::vector<unsigned char> png = encodePng(readBackBuffer(width, height), width, height);
    if (png.empty()) {
        result = "Screenshot not taken: could not encode the image";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path path = uniquePath(folder);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (f) f.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    if (f) f.close();   // the data may only reach the disk (and fail) when the stream is closed
    const bool ok = static_cast<bool>(f);
    result = ok ? "Screenshot saved: " + path.u8string() : "Screenshot not taken: could not write " + path.u8string();
    return ok;
}
