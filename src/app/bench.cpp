// --bench: N frames with a fixed scene; the GPU time of draw() is measured with a timer query.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <algorithm>
#include <iostream>
#include <numeric>
#include <vector>

#include "session.h"

namespace {

constexpr int WARMUP_FRAMES = 30;
constexpr int MEASURED_FRAMES = 300;

void configureScene(Session& s) {
    const Options& o = s.options;
    Lighting& lighting = s.controller.lighting();
    Lighting::Settings shading = lighting.settings();
    shading.shadowsSoft = o.benchSoft;
    shading.sky = o.benchSky;
    if (o.benchBloom >= 0.0f) shading.bloom = o.benchBloom;
    lighting.setSettings(shading);
    lighting.setOptions(o.benchShadows, lighting.bevel(), lighting.attenuation());
}

// GPU milliseconds of each measured frame, sorted
std::vector<double> measureFrames(Session& s) {
    GLuint query = 0;
    glGenQueries(1, &query);
    std::vector<double> ms;
    for (int i = 0; i < WARMUP_FRAMES + MEASURED_FRAMES; ++i) {
        glBeginQuery(GL_TIME_ELAPSED, query);
        s.drawScene(s.application.width, s.application.height);
        glEndQuery(GL_TIME_ELAPSED);
        GLuint64 ns = 0;
        glGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);   // waits for the result
        glfwSwapBuffers(s.window);
        glfwPollEvents();
        if (i >= WARMUP_FRAMES) ms.push_back(static_cast<double>(ns) / 1.0e6);
    }
    glDeleteQueries(1, &query);
    std::sort(ms.begin(), ms.end());
    return ms;
}

}   // namespace

void run_bench(Session& s) {
    configureScene(s);
    const std::vector<double> ms = measureFrames(s);
    const double sum = std::accumulate(ms.begin(), ms.end(), 0.0);
    const Options& o = s.options;
    std::cout << "BENCH msaa=" << o.samples << " shadows=" << o.benchShadows << " soft=" << o.benchSoft
              << " sky=" << o.benchSky << " bloom=" << s.controller.lighting().settings().bloom
              << " mean_ms=" << sum / static_cast<double>(ms.size()) << " median_ms=" << ms[ms.size() / 2]
              << " p95_ms=" << ms[ms.size() * 95 / 100] << " window=" << s.application.width << "x"
              << s.application.height << std::endl;
}
