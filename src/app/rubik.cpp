#include "rubik.h"

#include <algorithm>
#include <glm/gtc/constants.hpp>

namespace {

// One of the 27 pieces: grid position, facelet that colors each of its 6 sides (nullptr = black, no sticker) and the
// position (1..9, 0 = none) of that sticker inside the color strip of the texture. Order of the sides: -Z, +Z, -Y, +Y,
// -X, +X.
struct PieceSpec {
    int i, j, k;
    const char* facelet[6];
    int texturePosition[6];
};

/// F -> Yellow face, L -> Blue face, B -> White face, R -> Green face, U -> Orange face, D -> Red face
const PieceSpec PIECES[27] = {
    {2, 1, 1, {nullptr, nullptr, nullptr, nullptr, nullptr, "F5"}, {0, 0, 0, 0, 0, 5}},      // 0
    {1, 1, 1, {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr}, {0, 0, 0, 0, 0, 0}},   // 1
    {0, 1, 1, {nullptr, nullptr, nullptr, nullptr, "B5", nullptr}, {0, 0, 0, 0, 5, 0}},      // 2
    {2, 0, 1, {nullptr, nullptr, "L6", nullptr, nullptr, "F4"}, {0, 0, 6, 0, 0, 4}},         // 3
    {1, 0, 1, {nullptr, nullptr, "L5", nullptr, nullptr, nullptr}, {0, 0, 5, 0, 0, 0}},      // 4
    {0, 0, 1, {nullptr, nullptr, "L4", nullptr, "B6", nullptr}, {0, 0, 4, 0, 6, 0}},         // 5
    {2, 2, 1, {nullptr, nullptr, nullptr, "R4", nullptr, "F6"}, {0, 0, 0, 4, 0, 6}},         // 6
    {1, 2, 1, {nullptr, nullptr, nullptr, "R5", nullptr, nullptr}, {0, 0, 0, 5, 0, 0}},      // 7
    {0, 2, 1, {nullptr, nullptr, nullptr, "R6", "B4", nullptr}, {0, 0, 0, 6, 4, 0}},         // 8
    {2, 0, 2, {nullptr, "U7", "L3", nullptr, nullptr, "F1"}, {0, 7, 3, 0, 0, 1}},            // 9
    {1, 0, 2, {nullptr, "U4", "L2", nullptr, nullptr, nullptr}, {0, 4, 2, 0, 0, 0}},         // 10
    {0, 0, 2, {nullptr, "U1", "L1", nullptr, "B3", nullptr}, {0, 1, 1, 0, 3, 0}},            // 11
    {2, 1, 2, {nullptr, "U8", nullptr, nullptr, nullptr, "F2"}, {0, 8, 0, 0, 0, 2}},         // 12
    {1, 1, 2, {nullptr, "U5", nullptr, nullptr, nullptr, nullptr}, {0, 5, 0, 0, 0, 0}},      // 13
    {0, 1, 2, {nullptr, "U2", nullptr, nullptr, "B2", nullptr}, {0, 2, 0, 0, 2, 0}},         // 14
    {2, 2, 2, {nullptr, "U9", nullptr, "R1", nullptr, "F3"}, {0, 9, 0, 1, 0, 3}},            // 15
    {1, 2, 2, {nullptr, "U6", nullptr, "R2", nullptr, nullptr}, {0, 6, 0, 2, 0, 0}},         // 16
    {0, 2, 2, {nullptr, "U3", nullptr, "R3", "B1", nullptr}, {0, 3, 0, 3, 1, 0}},            // 17
    {2, 0, 0, {"D1", nullptr, "L9", nullptr, nullptr, "F7"}, {1, 0, 9, 0, 0, 7}},            // 18
    {1, 0, 0, {"D4", nullptr, "L8", nullptr, nullptr, nullptr}, {4, 0, 8, 0, 0, 0}},         // 19
    {0, 0, 0, {"D7", nullptr, "L7", nullptr, "B9", nullptr}, {7, 0, 7, 0, 9, 0}},            // 20
    {2, 1, 0, {"D2", nullptr, nullptr, nullptr, nullptr, "F8"}, {2, 0, 0, 0, 0, 8}},         // 21
    {1, 1, 0, {"D5", nullptr, nullptr, nullptr, nullptr, nullptr}, {5, 0, 0, 0, 0, 0}},      // 22
    {0, 1, 0, {"D8", nullptr, nullptr, nullptr, "B8", nullptr}, {8, 0, 0, 0, 8, 0}},         // 23
    {2, 2, 0, {"D3", nullptr, nullptr, "R7", nullptr, "F9"}, {3, 0, 0, 7, 0, 9}},            // 24
    {1, 2, 0, {"D6", nullptr, nullptr, "R8", nullptr, nullptr}, {6, 0, 0, 8, 0, 0}},         // 25
    {0, 2, 0, {"D9", nullptr, nullptr, "R9", "B7", nullptr}, {9, 0, 0, 9, 7, 0}},            // 26
};

}   // namespace

Rubik::Rubik(glm::vec3 mid_, GLfloat edge_, GLfloat offset_, GLuint shaderProgram_, unsigned int textureId)
    : cubies(27), texture(textureId), Animation(false), AnimationCounter(0), AnimationTime(STEPS_PER_TURN) {
    this->midX = mid_.x;
    this->midY = mid_.y;
    this->midZ = mid_.z;
    this->edge = edge_;
    this->offset = offset_;
    this->shaderProgram = shaderProgram_;

    regenerate();   // the object is born complete: 27 valid pieces (needs the current OpenGL context)
}

float Rubik::radiusCurrent() const {
    float r = 0.0f;
    const glm::vec3 c = centerCurrent();
    for (const auto& p : cubies) r = std::max(r, glm::length(p->center_cube - c));
    return r + 0.87f * edge;   // plus the half diagonal of a piece
}

float Rubik::minY() const {
    float m = 1e30f;
    for (const auto& p : cubies) m = std::min(m, p->center_cube.y);
    return m - 0.87f * 1.5f * edge;   // a piece measures 1.5 * edge per side
}

Rubik::PreparedPieces Rubik::build(const cube::CubeState& cubeState, GLfloat off) {
    const std::string col = cubeState.facelets();   // may throw; nothing has been created yet
    PreparedPieces res;
    res.pieces.resize(
        27);   // if anything throws, the unique_ptrs free those already created and the current cube is untouched
    glm::vec3 cellSize[3][3][3];
    getSizes(cellSize);
    glm::vec3 centers[3][3][3];
    getCenters(centers, off);
    std::vector<glm::vec3> stickerColors(6, glm::vec3(static_cast<float>(0.1)));
    for (std::size_t n = 0; n < 27; ++n) {
        const PieceSpec& spec = PIECES[n];
        std::vector<glm::vec3> newColors(6, BLACK);
        for (std::size_t s = 0; s < 6; ++s)
            if (spec.facelet[s]) newColors[s] = getVarColor(col[getFaceletIndex(spec.facelet[s])]);
        UpdateColors(stickerColors, newColors);
        const std::vector<int> positions(spec.texturePosition, spec.texturePosition + 6);
        res.pieces[n] =
            std::make_unique<Cubie>(centers[spec.i][spec.j][spec.k], cellSize[spec.i][spec.j][spec.k], stickerColors,
                                    getTextureCoords(stickerColors, positions), shaderProgram, texture);
    }

    // Convention: the pieces are built with the corner (0,0,0) as the design origin; they are converted to local
    // coordinates with the cube center at (0,0,0) and then that center is placed at the requested initial position
    // (mid_).
    const glm::vec3 centerInitial(midX, midY, midZ);
    for (auto& cubie : res.pieces) cubie->translate(centerInitial - centers[1][1][1]);

    res.state = cubeState;
    res.offset = off;
    return res;
}

void Rubik::confirm(PreparedPieces& p, bool discardMoves) noexcept {
    cubies.swap(p.pieces);
    state_ = p.state;
    ++version_;
    offset = p.offset;
    displacement = glm::vec3(0.0f);
    if (discardMoves) {
        // Emptied with pop(): building a temporary std::queue<std::string> would allocate memory (an empty deque does)
        while (!ScrambleQueue.empty()) ScrambleQueue.pop();
        while (!SolutionQueue.empty()) SolutionQueue.pop();
        Animation = false;
        AnimationCounter = 0;
    }
}

void Rubik::regenerate() {
    PreparedPieces p = build(state_, offset);
    confirm(p, false);
}

void Rubik::resetAll(const std::vector<Rubik*>& cubes, std::size_t from, const GLfloat* freshOffsetPtr) {
    std::vector<PreparedPieces> prepared;
    prepared.reserve(cubes.size());
    for (std::size_t i = from; i < cubes.size(); ++i)
        prepared.push_back(cubes[i]->prepareReset(freshOffsetPtr ? *freshOffsetPtr : cubes[i]->offset));
    for (std::size_t i = from, k = 0; i < cubes.size(); ++i, ++k)
        cubes[i]->confirmReset(prepared[k]);   // noexcept: nothing can fail here anymore
}

void Rubik::Draw() const {
    for (const auto& cubie : cubies) cubie->draw();
}

void Rubik::Moves() {
    if (!Animation) {   // the next turn: scramble first, then the solution (same as before)
        if (!ScrambleQueue.empty()) {
            setAnimation(ScrambleQueue.front());
            ScrambleQueue.pop();
        } else if (!SolutionQueue.empty()) {
            setAnimation(SolutionQueue.front());
            SolutionQueue.pop();
        }
    }
    if (AnimationCounter == AnimationTime) {
        Animation = false;
        FinishTurn();
        AnimationCounter++;
    }
    if (Animation) {
        Move();
        AnimationCounter++;
    }
}

void Rubik::Reset() {
    // Strong guarantee: the fresh cube is prepared first; queues and animation are only discarded on confirm
    PreparedPieces p = prepareReset(offset);
    confirmReset(p);
}

void Rubik::Expand(float distance_) {
    for (auto& cubie : cubies) {
        if (cubie != cubies[1]) cubie->ZoomOut(cubies[1]->center_cube, distance_);
    }
}

void Rubik::move(glm::vec3 t) {
    for (auto& cubie : cubies) cubie->translate(t);
    displacement += t;
}

void Rubik::restoreOffset() {
    if (displacement != glm::vec3(0.0f)) move(-displacement);
    displacement = glm::vec3(0.0f);
}

bool Rubik::setAnimation(cube::Move m) {
    if (Animation) return false;
    currentMove_ = m;
    Animation = true;
    AnimationCounter = 0;
    AnimationTime = cube_geo::steps_of_turn(m, stepsPerTurn_);
    return true;
}

bool Rubik::enqueueText(std::queue<cube::Move>& queue, const std::vector<std::string>& texts) {
    auto movs = cube::parse_sequence(texts);
    return movs.has_value() && enqueue(queue, *movs);
}

bool Rubik::enqueue(std::queue<cube::Move>& queue, const std::vector<cube::Move>& moves) {
    std::queue<cube::Move> copy(queue);   // may throw: nothing has been modified yet
    for (const cube::Move& m : moves) copy.push(m);
    queue.swap(copy);   // commit without throwing
    return true;
}

void Rubik::Move() {
    const cube_geo::Layer& layer = cube_geo::layer(currentMove_.face);
    const float direction = (currentMove_.quarters == 3) ? -1.0f : 1.0f;
    // Total angle: a quarter turn (two for a half turn), spread with smoothing over the turn steps
    const float total = (currentMove_.quarters == 2 ? 2.0f : 1.0f) * glm::half_pi<float>();
    const float t0 = static_cast<float>(AnimationCounter) / static_cast<float>(AnimationTime);
    const float t1 = static_cast<float>(AnimationCounter + 1) / static_cast<float>(AnimationTime);
    const float angle = layer.sign * direction * total * (smooth(t1) - smooth(t0));
    const glm::vec3 pivot =
        cubies[1]->center_cube;   // the center cubie neither turns nor expands: it is the real center of the cube
    const glm::mat4 turn = cube_math::pivot_rotation(angle, layer.axis, pivot);
    for (int i : layer.ring) cubies[static_cast<std::size_t>(i)]->applyTurn(turn);
    cubies[static_cast<std::size_t>(layer.center)]->applyTurn(turn);
}

void Rubik::UpdateIndex() {
    const cube_geo::Layer& layer = cube_geo::layer(currentMove_.face);
    const std::size_t phase = static_cast<std::size_t>(
        8 - 2 * currentMove_.quarters);   // 1 quarter -> 6, half turn -> 4, counterclockwise -> 2
    std::array<std::unique_ptr<Cubie>, 8> originals;
    for (std::size_t i = 0; i < 8; ++i) originals[i] = std::move(cubies[static_cast<std::size_t>(layer.ring[i])]);
    for (std::size_t i = 0; i < 8; ++i)
        cubies[static_cast<std::size_t>(layer.ring[i])] = std::move(originals[(i + phase) % 8]);
}

void Rubik::FinishTurn() {
    const cube_geo::Layer& layer = cube_geo::layer(currentMove_.face);
    for (int i : layer.ring) cubies[static_cast<std::size_t>(i)]->normalizeOrientation();
    cubies[static_cast<std::size_t>(layer.center)]->normalizeOrientation();
    UpdateIndex();
    state_.apply(currentMove_);
    ++version_;
}

void Rubik::getCenters(glm::vec3 cube[3][3][3], GLfloat off) const {
    glm::vec3 cellSize[3][3][3];
    getSizes(cellSize);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            for (int k = 0; k < 3; ++k) {
                cube[i][j][k].x = cellSize[i][j][k].x / 2;
                if (i > 0) cube[i][j][k].x += cube[i - 1][j][k].x + cellSize[i - 1][j][k].x / 2 + off;

                cube[i][j][k].y = cellSize[i][j][k].y / 2;
                if (j > 0) cube[i][j][k].y += cube[i][j - 1][k].y + cellSize[i][j - 1][k].y / 2 + off;

                cube[i][j][k].z = cellSize[i][j][k].z / 2;
                if (k > 0) cube[i][j][k].z += cube[i][j][k - 1].z + cellSize[i][j][k - 1].z / 2 + off;
            }
        }
    }
}

void Rubik::getSizes(glm::vec3 cube[3][3][3]) const {
    const float change = 0.5;
    const float side = change * 3 * edge;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) cube[i][j][k] = glm::vec3(side);
}

unsigned int Rubik::getFaceletIndex(const std::string& facelet_) {
    int side = 0;
    switch (facelet_[0]) {
    case 'F':
        side = 2;
        break;   // 2 is the Z axis
    case 'D':
        side = 3;
        break;   // 3 is the Y axis
    case 'U':
        side = 0;
        break;   // 0 is the Y axis
    case 'B':
        side = 5;
        break;   // 5 is the Z axis
    case 'R':
        side = 1;
        break;   // 1 is the X axis
    case 'L':
        side = 4;
        break;   // 4 is the X axis
    default:
        break;
    }
    const int num = facelet_[1] - '0';
    return static_cast<unsigned int>(side * 9 + num - 1);
}

std::vector<glm::vec2> Rubik::getTextureCoords(const std::vector<glm::vec3>& colors_,
                                               const std::vector<int>& position_) {
    std::vector<glm::vec2> coordinates;
    coordinates.reserve(24);
    const GLfloat varOffset = static_cast<GLfloat>(1.0 / 18.0);
    for (std::size_t i = 0, top = colors_.size(); i < top; ++i) {
        if (colors_[i] != BLACK) {
            const glm::vec2 shift = getOffsetPosition(position_[i]);
            const GLfloat offsetX = getOffsetColors(colors_[i]) + shift.x;
            const GLfloat offsetY = shift.y;
            coordinates.emplace_back(offsetX, offsetY + varOffset * 6);
            coordinates.emplace_back(offsetX, offsetY);
            coordinates.emplace_back(offsetX + varOffset, offsetY);
            coordinates.emplace_back(offsetX + varOffset, offsetY + varOffset * 6);
        } else {
            coordinates.emplace_back(0.0, 0.0);
            coordinates.emplace_back(0.0, 0.01);
            coordinates.emplace_back(0.01, 0.01);
            coordinates.emplace_back(0.01, 0.0);
        }
    }
    return coordinates;
}

glm::vec3 Rubik::getVarColor(char c) {
    switch (c) {
    case 'F':
        return YELLOW;
    case 'D':
        return GREEN;
    case 'U':
        return BLUE;
    case 'B':
        return WHITE;
    case 'R':
        return ORANGE;
    case 'L':
        return RED;
    default:
        return BLACK;
    }
}

void Rubik::UpdateColors(std::vector<glm::vec3>& colors_, const std::vector<glm::vec3>& newColors_) {
    for (std::size_t i = 0, top = newColors_.size(); i < top; ++i) colors_[i] = newColors_[i];
}

GLfloat Rubik::getOffsetColors(glm::vec3 color_) {
    const GLfloat varColor = static_cast<GLfloat>(1.0 / 6.0);
    if (color_ == YELLOW) return 0.0f;
    if (color_ == ORANGE) return varColor;
    if (color_ == BLUE) return varColor * 2;
    if (color_ == WHITE) return varColor * 3;
    if (color_ == RED) return varColor * 4;
    if (color_ == GREEN) return varColor * 5;
    return 0.0f;
}

glm::vec2 Rubik::getOffsetPosition(int position_) {
    const float varOffset = static_cast<float>(1.0 / 18.0);
    const int column = (position_ - 1) % 3;
    const int row = (position_ - 1) / 3;   // integer division on purpose: the row of the atlas
    return glm::vec2(varOffset * static_cast<float>(column), varOffset * static_cast<float>(row) * 6);
}
