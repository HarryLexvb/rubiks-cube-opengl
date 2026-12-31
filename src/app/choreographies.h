#pragma once
// Choreographies of the 20 animation cubes (keys 1, 2 and 3). Ported as-is from main.cpp: same order of
// moves, same thresholds and same speed. No window or OpenGL of its own: it only moves Rubik objects.
//
//   snake     (key 1): cubes 1..19 follow the primary, forming a snake
//   breathing (key 2): expands and contracts all cubes (combines with the other two)
//   expansion (key 3): the 20 cubes fan out
#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <vector>
#include <glm/glm.hpp>

class Rubik;

class Choreographies {
public:
    static constexpr float STEP = 0.004f;         // displacement per animation step
    static constexpr int SPEED = 9;               // speed multiplier for 1, 2 and 3 (1 = original speed)
    static constexpr int BREATHING_STEPS = 250;   // steps to expand (and the same number to collapse)

    bool snake() const { return snake_; }
    bool breathing() const { return breathing_; }
    bool expansion() const { return expansion_; }
    bool anyActive() const { return snake_ || breathing_ || expansion_; }
    // The copies (cubes 1..19) move and are drawn only with snake or expansion
    bool usesCopies() const { return snake_ || expansion_; }

    // How many cubes are moved and drawn out of 'total' (the primary first): only the primary without snake or
    // expansion; every cube with snake; with expansion all but the last 3.
    std::size_t visibleCubes(std::size_t total) const {
        if (!usesCopies()) return std::min<std::size_t>(1, total);
        return snake_ ? total : total - std::min<std::size_t>(3, total - 1);
    }

    // Box swept by the center of each cube (relative to where it starts) from the start of the animation to its end.
    // A dry run of the very same step code the cubes use, without any cube: used to frame the camera for the whole
    // animation. 'snake' and 'expansion' choose the choreographies (breathing moves no cube).
    struct SweptBox {
        glm::vec3 low{0.0f}, high{0.0f};
    };
    static std::vector<SweptBox> sweptBoxes(bool snake, bool expansion, std::size_t cubeCount);

    void setSnake(bool v) { snake_ = v; }
    void setBreathing(bool v) { breathing_ = v; }
    void setExpansion(bool v) { expansion_ = v; }
    void resetCounters() {
        increment_ = 0.0f;
        increment3_ = 0.0f;
    }
    void resetAll() {
        snake_ = breathing_ = expansion_ = false;
        breathingStep_ = 0;
        resetCounters();
    }

    // One logic step (1/60 s). 'expandAll(d)' applies an expansion d to all cubes (whoever owns it accumulates it).
    using ExpandAll = std::function<void(float)>;
    void advance(std::vector<std::unique_ptr<Rubik>>& cubes, bool primaryTurning, const ExpandAll& expandAll);

private:
    void advanceSnake(std::vector<std::unique_ptr<Rubik>>& cubes);
    void advanceExpansion(std::vector<std::unique_ptr<Rubik>>& cubes);

    bool snake_ = false, breathing_ = false, expansion_ = false;
    int breathingStep_ = 0;
    float increment_ = 0.0f;
    float increment3_ = 0.0f;
};
