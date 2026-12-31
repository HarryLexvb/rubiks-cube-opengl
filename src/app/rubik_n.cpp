#include "rubik_n.h"

#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>

void RubikN::rebuild(int n) {
    cube_n::Cube fresh(n);
    std::vector<std::unique_ptr<Cubie>> pieces(fresh.pieces().size());
    const float step = TOTAL_SIDE / static_cast<float>(fresh.n());
    for (std::size_t i = 0; i < fresh.pieces().size(); ++i) {
        const cube_n::Piece& p = fresh.pieces()[i];
        if (!p.visible()) continue;   // interior pieces (4x4, 5x5) are never seen
        std::vector<glm::vec3> colors(6, BLACK);
        std::vector<glm::vec2> uv(24);
        for (int s = 0; s < 6; ++s) {
            if (p.color[s] >= 0) {
                colors[static_cast<std::size_t>(s)] = macro_of_color(p.color[s]);
                // A single atlas sample (center of the color's middle cell): plain colored sticker
                const glm::vec2 c(static_cast<float>(cell_of_color(p.color[s])) / 6.0f + 1.0f / 12.0f, 0.5f);
                for (int v = 0; v < 4; ++v) uv[static_cast<std::size_t>(s) * 4 + v] = c;
            } else {
                uv[static_cast<std::size_t>(s) * 4 + 0] = glm::vec2(0.0f, 0.0f);
                uv[static_cast<std::size_t>(s) * 4 + 1] = glm::vec2(0.0f, 0.01f);
                uv[static_cast<std::size_t>(s) * 4 + 2] = glm::vec2(0.01f, 0.01f);
                uv[static_cast<std::size_t>(s) * 4 + 3] = glm::vec2(0.01f, 0.0f);
            }
        }
        pieces[i] = std::make_unique<Cubie>(center_of(p.pos0, step), glm::vec3(step), colors, uv, program_, texture_);
    }
    // Nothing throws from here on
    model_ = std::move(fresh);
    cubies_.swap(pieces);
    step_ = step;
    animating_ = false;
    animatedLayer_.clear();
}

float RubikN::minY() const {
    float m = 1e30f;
    for (const auto& c : cubies_)
        if (c) m = std::min(m, c->center_cube.y);
    return m - 0.87f * step_;
}

bool RubikN::startTurn(const cube_n::Turn& g, int steps) {
    if (animating_ || !model_.valid(g)) return false;
    turn_ = g;
    total_ = steps < 1 ? 1 : steps;
    current_ = 0;
    animatedLayer_ = model_.layerPieces(g.axis, g.layer);
    animating_ = true;
    return true;
}

bool RubikN::advance() {
    if (!animating_) return false;
    ++current_;
    const float total = glm::radians(turn_.quarters == 3 ? -90.0f : 90.0f * static_cast<float>(turn_.quarters));
    const float delta = total * (smooth(static_cast<float>(current_) / static_cast<float>(total_)) -
                                 smooth(static_cast<float>(current_ - 1) / static_cast<float>(total_)));
    const glm::mat4 m = cube_math::pivot_rotation(delta, turn_.axis, glm::vec3(0.0f));
    for (int i : animatedLayer_)
        if (cubies_[static_cast<std::size_t>(i)]) cubies_[static_cast<std::size_t>(i)]->applyTurn(m);
    if (current_ < total_) return false;
    model_.turn(turn_);
    for (int i : animatedLayer_) resync(static_cast<std::size_t>(i));
    animating_ = false;
    animatedLayer_.clear();
    return true;
}

bool RubikN::turnInstantly(const cube_n::Turn& g) {
    if (animating_ || !model_.valid(g)) return false;
    const std::vector<int> layer = model_.layerPieces(g.axis, g.layer);
    model_.turn(g);
    for (int i : layer) resync(static_cast<std::size_t>(i));
    return true;
}

void RubikN::Draw() const {
    for (const auto& c : cubies_)
        if (c) c->draw();
}

std::vector<glm::vec3> RubikN::centers(std::vector<int>* indices) const {
    std::vector<glm::vec3> r;
    if (indices) indices->clear();
    for (std::size_t i = 0; i < cubies_.size(); ++i)
        if (cubies_[i]) {
            r.push_back(cubies_[i]->center_cube);
            if (indices) indices->push_back(static_cast<int>(i));
        }
    return r;
}

glm::vec3 RubikN::macro_of_color(int c) {
    switch (c) {
    case 5:
        return YELLOW;   // F (+X)
    case 4:
        return WHITE;   // B (-X)
    case 3:
        return ORANGE;   // R (+Y)
    case 2:
        return RED;   // L (-Y)
    case 1:
        return BLUE;   // U (+Z)
    default:
        return GREEN;   // D (-Z)
    }
}

int RubikN::cell_of_color(int c) {
    switch (c) {
    case 5:
        return 0;   // YELLOW
    case 4:
        return 3;   // WHITE
    case 3:
        return 1;   // ORANGE
    case 2:
        return 4;   // RED
    case 1:
        return 2;   // BLUE
    default:
        return 5;   // GREEN
    }
}

void RubikN::resync(std::size_t i) {
    Cubie* c = cubies_[i].get();
    if (!c) return;
    const cube_n::Piece& p = model_.pieces()[i];
    glm::mat4 R(1.0f);
    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 3; ++row)
            R[col][row] = static_cast<float>(p.rot[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)]);
    const glm::vec3 c0 = center_of(p.pos0, step_), c1 = center_of(p.pos, step_);
    const glm::vec3 t = c1 - glm::vec3(R * glm::vec4(c0, 1.0f));
    c->model = glm::translate(glm::mat4(1.0f), t) * R;
    c->center_cube = c1;
}
