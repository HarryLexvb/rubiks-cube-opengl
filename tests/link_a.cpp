// Link test: src/app/shader.h is included from two translation units (link_a.cpp and link_b.cpp).
// Before the header was include-guarded and its constants made inline, linking failed with "multiple definition".
#include <cstdio>
#include <cstring>
#include "shader.h"
#include "shader.h"   // the second inclusion must also be harmless (include guard)

const char* const* shader_vertex_b();
const char* const* shader_fragment_b();

int main() {
    const bool sameAddress = shader_vertex_b() == &vertexShaderSource && shader_fragment_b() == &fragmentShaderSource;
    const bool content =
        std::strstr(vertexShaderSource, "#version 330 core") && std::strstr(fragmentShaderSource, "fragColor");
    if (!sameAddress || !content) {
        std::printf("FAIL linking shader.h (same=%d content=%d)\n", sameAddress, content);
        return 1;
    }
    std::printf("OK: shader.h linked from two units\n");
    return 0;
}
