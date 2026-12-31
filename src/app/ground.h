#pragma once
// Ground height (no OpenGL): the checkered ground stays at its normal height and DROPS when some cube gets close to it
// (the Snake and Expansion animations create copies that move away from the main cube), so that no cube goes through
// it. When the cubes come back, the ground rises gradually.
#include <algorithm>
#include <cmath>

namespace ground {

constexpr float BASE = -2.6f;        // surface height with the cube in place
constexpr float MARGIN = 0.3f;       // minimum distance between the lowest point of the cubes and the ground
constexpr float RISE_SPEED = 4.0f;   // 1/s: how much of the way to its target it covers per second when rising

// Height the ground must have for the lowest point 'minY' of all visible cubes
inline float target(float minY) { return std::min(BASE, minY - MARGIN); }

// Next height: DROPS instantly (a cube can never go through the ground, not even for a single frame) and RISES smoothly
inline float update(float current, float goal, float dt) {
    if (goal <= current) return goal;
    const float k = 1.0f - std::exp(-RISE_SPEED * std::max(dt, 0.0f));
    const float v = current + (goal - current) * k;
    return (goal - v < 1e-3f) ? goal : v;
}

}   // namespace ground
