#include "light.h"

#include <algorithm>
#include <cmath>

void Light::move(const glm::vec3& delta, const glm::vec3& center, const glm::vec3& camera) {
    if (mode_ != Mode::Manual) {
        manual_ = position(center, camera) - center;
        mode_ = Mode::Manual;
    }
    manual_ += delta;
    manual_ = glm::clamp(manual_, glm::vec3(-MANUAL_LIMIT), glm::vec3(MANUAL_LIMIT));
    const float d = glm::length(manual_);
    if (d < MIN_DISTANCE) {
        manual_ = (d > 1e-6f) ? manual_ * (MIN_DISTANCE / d) : glm::vec3(0.0f, MIN_DISTANCE, 0.0f);
    }
}

glm::vec3 Light::position(const glm::vec3& center, const glm::vec3& camera) const {
    switch (mode_) {
    case Mode::Orbit:
        return center + glm::vec3(ORBIT_RADIUS * std::cos(angle_),
                                  MID_HEIGHT + HEIGHT_AMPLITUDE * std::sin(2.0f * angle_),
                                  ORBIT_RADIUS * std::sin(angle_));
    case Mode::Fix:
        return center + glm::vec3(4.0f, 5.0f, 6.0f);
    case Mode::Flashlight:
        return camera + glm::vec3(0.0f, 1.0f, 0.0f);
    case Mode::Manual:
        return center + manual_;
    }
    return center;
}

void Lighting::setSettings(const Settings& a) {
    settings_.ambient = std::clamp(a.ambient, 0.0f, 1.0f);
    settings_.diffuse = std::clamp(a.diffuse, 0.0f, 2.0f);
    settings_.specular = std::clamp(a.specular, 0.0f, 2.0f);
    settings_.brightness = std::clamp(a.brightness, 2.0f, 256.0f);
    settings_.exposure = std::clamp(a.exposure, 0.2f, 3.0f);
    settings_.tonemap = a.tonemap;
    settings_.shadowsSoft = a.shadowsSoft;
    settings_.reflection = std::clamp(a.reflection, 0.0f, 1.0f);
    settings_.sky = a.sky;
    settings_.corners = std::clamp(a.corners, 0.0f, 0.5f);
    settings_.skin = std::clamp(a.skin, 0, NUM_SKINS - 1);
    settings_.bloom = std::clamp(a.bloom, 0.0f, 1.5f);
}

glm::mat4 viewFaceLight(const glm::vec3& light, int c) {
    static const glm::vec3 dir[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    static const glm::vec3 up[6] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
    return glm::lookAt(light, light + dir[c], up[c]);
}

bool sphereSeesFace(const glm::mat4& viewFace, const glm::vec3& center, float radius) {
    const glm::vec3 p = glm::vec3(viewFace * glm::vec4(center, 1.0f));
    const float k = 0.70710678f;   // 1 / sqrt(2): signed distance to the four side planes
    return (-p.z + radius > 0.0f) && (-p.z - p.x) * k > -radius && (-p.z + p.x) * k > -radius &&
           (-p.z - p.y) * k > -radius && (-p.z + p.y) * k > -radius;
}
