// Choreographies of the animation cubes (snake, breathing, expansion): see choreographies.h.
#include "choreographies.h"

#include <algorithm>

#include "rubik.h"

namespace {
constexpr float MOVE_STEP = Choreographies::STEP;
}

namespace {

// One logic sub-step of each choreography. 'R(i)' gives cube i (anything with move_north/south/east/west): the real
// animation moves Rubik objects, the dry run (Choreographies::sweptBoxes) moves plain offsets with exactly the same
// code.
template <class At> void snakeStep(At R, float& increment) {
    const float moveStep = MOVE_STEP;
    if (increment < 5.0f) {
        for (int i = 1; i < 5; i++) R(i).move_north(moveStep);
        for (int i = 5; i < 9; i++) R(i).move_south(moveStep);
    } else if (increment >= 5.0f && increment < 10.0f) {
        for (int i = 2; i < 5; i++) R(i).move_north(moveStep);
        for (int i = 6; i < 9; i++) R(i).move_south(moveStep);
    } else if (increment >= 10.0f && increment < 15.0f) {
        R(3).move_east(moveStep);
        R(4).move_east(moveStep);
        R(7).move_east(moveStep);
        R(8).move_east(moveStep);
        for (int i = 9; i < 20; i++) R(i).move_east(moveStep);
    } else if (increment >= 15.0f && increment < 20.0f) {
        R(4).move_east(moveStep);
        R(8).move_east(moveStep);
        for (int i = 9; i < 20; i++) R(i).move_east(moveStep);
    } else if (increment >= 20.0f && increment < 30.0f) {
        for (int i = 9; i < 20; i++) R(i).move_east(moveStep);
    } else if (increment >= 30.0f && increment < 35.0f) {
        for (int i = 14; i < 20; i++) R(i).move_east(moveStep);
    } else if (increment >= 35.0f && increment < 40.0f) {
        for (int i = 15; i < 20; i++) R(i).move_east(moveStep);
    } else if (increment >= 40.0f && increment < 45.0f) {
        for (int i = 10; i < 14; i++) R(i).move_north(moveStep);
        for (int i = 16; i < 20; i++) R(i).move_south(moveStep);
    } else if (increment >= 45.0f && increment < 50.0f) {
        for (int i = 11; i < 14; i++) R(i).move_north(moveStep);
        for (int i = 17; i < 20; i++) R(i).move_south(moveStep);
    } else if (increment >= 50.0f && increment < 55.0f) {
        R(12).move_east(moveStep);
        R(13).move_east(moveStep);
        R(18).move_west(moveStep);
        R(19).move_west(moveStep);
    } else if (increment >= 55.0f && increment < 60.0f) {
        R(13).move_east(moveStep);
        R(19).move_west(moveStep);
    }
    increment += moveStep;
}

template <class At> void expansionStep(At R, float& increment, float& increment3) {
    const float moveStep = MOVE_STEP;
    if (increment < 13.0f) {
        R(0).move_north(moveStep);
        R(1).move_north(moveStep);
        R(5).move_north(moveStep);
        R(3).move_south(moveStep);
        R(4).move_south(moveStep);
        R(6).move_south(moveStep);
        R(8).move_north(moveStep);
        R(9).move_north(moveStep);
        R(10).move_north(moveStep);
        R(11).move_south(moveStep);
        R(12).move_south(moveStep);
        R(13).move_south(moveStep);
        R(15).move_east(moveStep);
        increment += moveStep;
    }
    if (increment < 8.0f) {
        R(2).move_north(moveStep);
        R(7).move_south(moveStep);
        R(0).move_west(moveStep);
        R(3).move_west(moveStep);
        R(8).move_east(moveStep);
        R(11).move_east(moveStep);
        R(14).move_north(moveStep);
        R(14).move_east(moveStep);
        R(16).move_south(moveStep);
        increment += moveStep;
    }

    if (increment3 > -18.0f) {
        R(1).move_west(moveStep);
        R(4).move_west(moveStep);
        R(9).move_east(moveStep);
        R(12).move_east(moveStep);
        increment3 -= moveStep;
    }
    if (increment3 > -23.0f) {
        R(5).move_west(moveStep);
        R(6).move_west(moveStep);
        R(2).move_west(moveStep);
        R(7).move_west(moveStep);
        R(10).move_east(moveStep);
        R(13).move_east(moveStep);
        R(16).move_east(moveStep);
        increment3 -= moveStep;
    }
}

// Dry-run stand-in for a cube: only its accumulated displacement and the box it has swept
struct Probe {
    glm::vec3 offset{0.0f}, low{0.0f}, high{0.0f};
    void go(const glm::vec3& t) {
        offset += t;
        low = glm::min(low, offset);
        high = glm::max(high, offset);
    }
    void move_north(float d) { go({0.0f, d, 0.0f}); }
    void move_south(float d) { go({0.0f, -d, 0.0f}); }
    void move_east(float d) { go({d, 0.0f, 0.0f}); }
    void move_west(float d) { go({-d, 0.0f, 0.0f}); }
};

}   // namespace

void Choreographies::advanceSnake(std::vector<std::unique_ptr<Rubik>>& cubes) {
    auto R = [&cubes](size_t i) -> Rubik& { return *cubes[i]; };
    for (int v = 0; v < SPEED; ++v) snakeStep(R, increment_);
}

void Choreographies::advanceExpansion(std::vector<std::unique_ptr<Rubik>>& cubes) {
    auto R = [&cubes](size_t i) -> Rubik& { return *cubes[i]; };
    for (int v = 0; v < SPEED; ++v) expansionStep(R, increment_, increment3_);
}

namespace {

// All the cubes the choreographies address (indices 0..19)
std::vector<Choreographies::SweptBox> dryRunUncached(bool snake, bool expansion) {
    std::vector<Probe> probes(20);
    auto R = [&probes](size_t i) -> Probe& { return probes[i]; };
    constexpr long MAX_STEPS = 1000000;   // both choreographies end after ~15000 steps; this only guards a bad edit
    if (snake) {
        float increment = 0.0f;
        for (long n = 0; increment < 60.0f && n < MAX_STEPS; ++n) snakeStep(R, increment);
    }
    if (expansion) {
        float increment = 0.0f, increment3 = 0.0f;
        for (long n = 0; (increment < 13.0f || increment3 > -23.0f) && n < MAX_STEPS; ++n)
            expansionStep(R, increment, increment3);
    }
    std::vector<Choreographies::SweptBox> boxes(probes.size());
    for (std::size_t i = 0; i < probes.size(); ++i) boxes[i] = {probes[i].low, probes[i].high};
    return boxes;
}

}   // namespace

namespace {

// The dry run is ~15000 steps: do it once per combination (the result never changes)
const std::vector<Choreographies::SweptBox>& dryRun(bool snake, bool expansion) {
    static const std::vector<Choreographies::SweptBox> table[4] = {
        dryRunUncached(false, false), dryRunUncached(true, false), dryRunUncached(false, true),
        dryRunUncached(true, true)};
    return table[(snake ? 1 : 0) + (expansion ? 2 : 0)];
}

}   // namespace

std::vector<Choreographies::SweptBox> Choreographies::sweptBoxes(bool snake, bool expansion, std::size_t cubeCount) {
    const std::vector<SweptBox>& all = dryRun(snake, expansion);
    std::vector<SweptBox> boxes(cubeCount);
    for (std::size_t i = 0; i < cubeCount && i < all.size(); ++i) boxes[i] = all[i];
    return boxes;
}

void Choreographies::advance(std::vector<std::unique_ptr<Rubik>>& cubes, bool primaryTurning,
                             const ExpandAll& expandAll) {
    const float moveStep = MOVE_STEP;
    if (snake_) advanceSnake(cubes);
    // The expansion pauses while a layer turns: if the pieces move apart halfway through
    // a turn they stay misaligned relative to the cube grid.
    if (breathing_ && !primaryTurning) {
        // Breathing: BREATHING_STEPS steps outward and the same number inward
        for (int v = 0; v < SPEED; ++v) {
            expandAll(breathingStep_ < BREATHING_STEPS ? moveStep : -moveStep);
            breathingStep_ = (breathingStep_ + 1) % (2 * BREATHING_STEPS);
        }
    }
    if (expansion_) advanceExpansion(cubes);
}
