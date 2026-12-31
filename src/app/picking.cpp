#include "picking.h"

#include <algorithm>
#include <cmath>

namespace picking {

Ray ray_from_screen(const glm::mat4& view, const glm::mat4& proj, float px, float py, int width, int height) {
    const float nx = 2.0f * px / static_cast<float>(std::max(width, 1)) - 1.0f;
    const float ny = 1.0f - 2.0f * py / static_cast<float>(std::max(height, 1));
    const glm::mat4 inv = glm::inverse(proj * view);
    glm::vec4 a = inv * glm::vec4(nx, ny, -1.0f, 1.0f);
    glm::vec4 b = inv * glm::vec4(nx, ny, 1.0f, 1.0f);
    const glm::vec3 pa = glm::vec3(a) / a.w, pb = glm::vec3(b) / b.w;
    Ray r;
    r.origin = pa;
    r.dir = glm::normalize(pb - pa);
    return r;
}

Hit hit(const Ray& r, const std::vector<glm::vec3>& centers, float half) {
    Hit best;
    for (std::size_t i = 0; i < centers.size(); ++i) {
        float t0 = 0.0f, t1 = 1e30f;
        int entryAxis = -1;
        float entrySign = 0.0f;
        bool inside = true;
        for (int a = 0; a < 3 && inside; ++a) {
            const float lo = centers[i][a] - half, hi = centers[i][a] + half;
            if (std::fabs(r.dir[a]) < 1e-9f) {
                if (r.origin[a] < lo || r.origin[a] > hi) inside = false;
                continue;
            }
            float ta = (lo - r.origin[a]) / r.dir[a], tb = (hi - r.origin[a]) / r.dir[a];
            float sign = -1.0f;   // the entry face is the one on the side the ray comes from
            if (ta > tb) {
                std::swap(ta, tb);
                sign = 1.0f;
            }
            if (ta > t0) {
                t0 = ta;
                entryAxis = a;
                entrySign = sign;
            }
            t1 = std::min(t1, tb);
            if (t0 > t1) inside = false;
        }
        if (!inside || entryAxis < 0) continue;
        if (!best.has || t0 < best.t) {
            best.has = true;
            best.piece = static_cast<int>(i);
            best.t = t0;
            best.normal = glm::vec3(0.0f);
            best.normal[entryAxis] = entrySign;
            best.point = r.origin + r.dir * t0;
        }
    }
    return best;
}

glm::vec2 to_screen(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& p, int width, int height) {
    const glm::vec4 c = proj * view * glm::vec4(p, 1.0f);
    const glm::vec2 n = glm::vec2(c.x, c.y) / c.w;
    return glm::vec2((n.x * 0.5f + 0.5f) * static_cast<float>(width), (0.5f - n.y * 0.5f) * static_cast<float>(height));
}

cube::Face face_of_axis(int axis, float sign) {
    static const cube::Face positive[3] = {cube::Face::F, cube::Face::R, cube::Face::U};
    static const cube::Face negative[3] = {cube::Face::B, cube::Face::L, cube::Face::D};
    return sign > 0.0f ? positive[axis] : negative[axis];
}

std::optional<TurnAxis> axis_from_drag(const Hit& g, const glm::vec3& centerCube, const glm::vec2& drag,
                                       const std::vector<glm::vec3>& centers, const glm::mat4& view,
                                       const glm::mat4& proj, int width, int height) {
    if (!g.has || g.piece < 0 || static_cast<std::size_t>(g.piece) >= centers.size()) return std::nullopt;
    const float length = glm::length(drag);
    if (length < 1e-3f) return std::nullopt;
    const glm::vec2 ad = drag / length;
    int axisN = 0;
    for (int a = 0; a < 3; ++a)
        if (std::fabs(g.normal[a]) > 0.5f) axisN = a;

    int bestAxis = -1;
    float bestScore = 0.0f, bestSign = 1.0f;
    for (int a = 0; a < 3; ++a) {
        if (a == axisN) continue;
        glm::vec3 e(0.0f);
        e[a] = 1.0f;
        glm::vec2 dir =
            to_screen(view, proj, g.point + e, width, height) - to_screen(view, proj, g.point, width, height);
        if (glm::length(dir) < 1e-6f) continue;
        const float c = glm::dot(glm::normalize(dir), ad);
        if (std::fabs(c) > bestScore) {
            bestScore = std::fabs(c);
            bestAxis = a;
            bestSign = c < 0.0f ? -1.0f : 1.0f;
        }
    }
    if (bestAxis < 0) return std::nullopt;

    glm::vec3 t(0.0f);
    t[bestAxis] = 1.0f;
    const glm::vec3 w =
        bestSign * glm::cross(g.normal, t);   // turn axis (signed): the sticker moves along with the drag
    int axisG = 0;
    for (int a = 0; a < 3; ++a)
        if (std::fabs(w[a]) > 0.5f) axisG = a;
    TurnAxis r;
    r.axis = axisG;
    r.sign = w[axisG] > 0.0f ? 1.0f : -1.0f;
    r.coordinate = centers[static_cast<std::size_t>(g.piece)][axisG] - centerCube[axisG];
    return r;
}

std::optional<cube::Move> turn_from_drag(const Hit& g, const glm::vec3& centerCube, float step, const glm::vec2& drag,
                                         const std::vector<glm::vec3>& centers, const glm::mat4& view,
                                         const glm::mat4& proj, int width, int height) {
    const std::optional<TurnAxis> e = axis_from_drag(g, centerCube, drag, centers, view, proj, width, height);
    if (!e) return std::nullopt;
    if (std::fabs(e->coordinate) < 0.5f * step) return std::nullopt;   // middle layer: not a face turn
    const float c = e->coordinate > 0.0f ? 1.0f : -1.0f;
    // Clockwise as seen from outside the face = -90 degrees around its outward normal
    return cube::Move(face_of_axis(e->axis, c), (e->sign * c < 0.0f) ? 1 : 3);
}

std::optional<cube_n::Turn> any_layer_turn_from_drag(const Hit& g, const glm::vec3& centerCube, float step, int n,
                                                     const glm::vec2& drag, const std::vector<glm::vec3>& centers,
                                                     const glm::mat4& view, const glm::mat4& proj, int width,
                                                     int height) {
    const std::optional<TurnAxis> e = axis_from_drag(g, centerCube, drag, centers, view, proj, width, height);
    if (!e || step <= 0.0f || n < 1) return std::nullopt;
    const int layer = static_cast<int>(std::lround(e->coordinate / step + 0.5f * static_cast<float>(n - 1)));
    if (layer < 0 || layer >= n) return std::nullopt;
    return cube_n::Turn{e->axis, layer,
                        e->sign > 0.0f ? 1 : 3};   // +90 degrees around +axis = 1 quarter turn counterclockwise
}

}   // namespace picking
