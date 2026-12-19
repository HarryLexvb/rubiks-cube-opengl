#pragma once
// Lighting model of the scene. GLM only: no OpenGL and no window, so it can be tested automatically.
//
// Light: a point light with four modes (the L key cycles through them):
//   Fixed      : fixed position in the scene (above, to the right of and in front of the cube).
//   Flashlight : the light travels with the camera (slightly above it), so it follows camera moves.
//   Orbit      : follows a circular path around the cube while moving up and down (translation), and the marker
//                that represents it spins on itself (rotation).
//   Manual     : the user places it with the A/D (X), U/J (Y) and O/P (Z) keys; moving a light in any other mode
//                switches it to manual from where it currently is.
// It can be switched off (K key) and its color changed (V key).
//
// Lighting: two lights (TAB chooses which one K, L, V and manual movement apply to; the second starts off) and the
// global options: shadows on the ground (B), sticker relief (H) and distance attenuation (G).
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Light {
public:
    enum class Mode { Orbit, Fix, Flashlight, Manual };

    static constexpr float ORBIT_RADIUS = 5.5f;        // horizontal distance to the cube center
    static constexpr float MID_HEIGHT = 2.5f;          // mean height above the center
    static constexpr float HEIGHT_AMPLITUDE = 2.0f;    // how far it moves up and down
    static constexpr float SPEED = 0.9f;               // radians per second
    static constexpr float MARKER_TURN_SPEED = 3.0f;   // radians per second
    static constexpr float MANUAL_SPEED = 5.0f;        // units per second when moving the light with the keys
    static constexpr float MANUAL_LIMIT = 12.0f;       // the manual light stays inside a +-12 cube around the center
    static constexpr float MIN_DISTANCE = 3.0f;   // and never closer to the center than this (the shadow map needs it)
    static constexpr float PI = 3.14159265358979f;
    static constexpr float TWO_PI = 2.0f * PI;

    // Light color palette (V key)
    static constexpr int NUM_COLORS = 5;
    static glm::vec3 paletteColor(int i) {
        static const std::array<glm::vec3, NUM_COLORS> p = {{
            glm::vec3(1.0f, 1.0f, 1.0f),     // white
            glm::vec3(1.0f, 0.85f, 0.6f),    // warm
            glm::vec3(0.65f, 0.8f, 1.0f),    // cool
            glm::vec3(1.0f, 0.45f, 0.45f),   // red
            glm::vec3(0.5f, 1.0f, 0.6f)      // green
        }};
        return p[static_cast<std::size_t>(((i % NUM_COLORS) + NUM_COLORS) % NUM_COLORS)];
    }

    // 'direction' (+1 / -1) is the direction the orbit runs in; 'angle' is the initial phase.
    explicit Light(Mode mode = Mode::Fix, int color = 0, bool on = true, float angle = 0.0f, float direction = 1.0f)
        : on_(on), mode_(mode), angle_(wrap(angle)), colorIndex_(((color % NUM_COLORS) + NUM_COLORS) % NUM_COLORS),
          direction_(direction < 0.0f ? -1.0f : 1.0f) {}

    // ---------------------------------------------------------------- state
    bool on() const { return on_; }
    Mode mode() const { return mode_; }
    float angle() const { return angle_; }
    float markerAngle() const { return markerTurn_; }
    int colorIndex() const { return colorIndex_; }
    glm::vec3 color() const { return paletteColor(colorIndex_); }
    const glm::vec3& manualOffset() const { return manual_; }

    // true if something changes over time (the application must keep advancing and drawing without waiting for events)
    bool animated() const { return on_ && mode_ == Mode::Orbit; }

    // ---------------------------------------------------------------- commands
    void toggleOn() { on_ = !on_; }
    void nextMode() {
        switch (mode_) {
        case Mode::Fix:
            mode_ = Mode::Flashlight;
            break;
        case Mode::Flashlight:
            mode_ = Mode::Orbit;
            break;
        case Mode::Orbit:
            mode_ = Mode::Manual;
            break;
        case Mode::Manual:
            mode_ = Mode::Fix;
            break;
        }
    }
    void nextColor() { colorIndex_ = (colorIndex_ + 1) % NUM_COLORS; }

    // One time step (seconds). Angles are kept in [0, 2*pi): they do not grow without bound.
    void advance(float dt) {
        markerTurn_ = wrap(markerTurn_ + MARKER_TURN_SPEED * dt);
        if (mode_ == Mode::Orbit && on_) angle_ = wrap(angle_ + direction_ * SPEED * dt);
    }

    // Moves the light by 'delta' (scene units). If it was not in manual mode, it switches to manual from its current
    // position. The result stays inside the +-MANUAL_LIMIT cube and at a distance >= MIN_DISTANCE from the center.
    void move(const glm::vec3& delta, const glm::vec3& center, const glm::vec3& camera);

    // Position of the light in the scene. 'center' is the cube center; 'camera' is the camera position.
    glm::vec3 position(const glm::vec3& center, const glm::vec3& camera) const;

private:
    static float wrap(float a) {
        a = std::fmod(a, TWO_PI);
        return a < 0.0f ? a + TWO_PI : a;
    }

    bool on_ = true;
    Mode mode_ = Mode::Fix;
    float angle_ = 0.0f;
    float markerTurn_ = 0.0f;
    int colorIndex_ = 0;
    float direction_ = 1.0f;
    glm::vec3 manual_{4.0f, 5.0f, 6.0f};   // offset relative to the center in manual mode
};

// Cube (omnidirectional) shadow maps. View of face c from the light position, using the OpenGL convention for
// cube maps: 0 = +X, 1 = -X, 2 = +Y, 3 = -Y, 4 = +Z, 5 = -Z. Each face is a 90-degree perspective.
glm::mat4 viewFaceLight(const glm::vec3& light, int c);

// true if the sphere (center, radius) touches the 90-degree pyramid of that face: in its view space the pyramid is
// |x| <= -z and |y| <= -z. Used to skip cube-map faces that see nothing of the cube.
bool sphereSeesFace(const glm::mat4& viewFace, const glm::vec3& center, float radius);

// The scene's two lights and the global lighting options.
class Lighting {
public:
    static constexpr int MAX_LIGHTS = 2;

    Lighting()
        : lights_{{Light(Light::Mode::Fix, 0, true, 0.0f, 1.0f),   // primary: fixed, white, on
                   Light(Light::Mode::Orbit, 2, false, Light::PI, -1.0f)}} {
    }   // second: counter-rotating orbit, cool, off

    const Light& light(int i) const { return lights_.at(static_cast<std::size_t>(i)); }
    Light& light(int i) { return lights_.at(static_cast<std::size_t>(i)); }
    int selection() const { return selection_; }
    const Light& selected() const { return lights_[static_cast<std::size_t>(selection_)]; }
    Light& selected() { return lights_[static_cast<std::size_t>(selection_)]; }
    void nextSelection() { selection_ = (selection_ + 1) % MAX_LIGHTS; }

    bool shadows() const { return shadows_; }
    bool bevel() const { return bevel_; }
    bool attenuation() const { return attenuation_; }
    void setOptions(bool shadows, bool bevel, bool attenuation) {
        shadows_ = shadows;
        bevel_ = bevel;
        attenuation_ = attenuation;
    }
    void toggleShadows() { shadows_ = !shadows_; }
    void toggleBevel() { bevel_ = !bevel_; }
    void toggleAttenuation() { attenuation_ = !attenuation_; }

    // Shading settings (lighting panel). The defaults reproduce the previous Phong look.
    struct Settings {
        float ambient = 0.45f;      // 0..1
        float diffuse = 0.75f;      // 0..2
        float specular = 0.45f;     // 0..2
        float brightness = 48.0f;   // specular exponent, 2..256
        float exposure = 1.0f;      // 0.2..3 (only with tone mapping)
        bool tonemap = true;        // HDR: linearize, expose, ACES, then gamma-encode
        bool shadowsSoft = true;    // PCF with a per-pixel rotated Poisson disk; otherwise the classic 3x3
        float reflection = 0.35f;   // 0..1: strength of the sky reflection on the stickers (with Fresnel)
        bool sky = true;            // background: procedural sky (and ground fog); otherwise plain gray
        float corners = 0.15f;      // 0..0.5: radius of the sticker rounded corners (0 = square)
        int skin = 0;               // 0 = classic (texture), 1 = glossy, 2 = pastel, 3 = dark
        float bloom = 0.35f;        // 0..1.5: glow of very bright areas; 0 = off
    };
    static constexpr int NUM_SKINS = 4;
    const Settings& settings() const { return settings_; }
    void setSettings(const Settings& a);
    void nextSkin() { settings_.skin = (settings_.skin + 1) % NUM_SKINS; }
    void toggleSky() { settings_.sky = !settings_.sky; }
    void toggleBloom() { settings_.bloom = (settings_.bloom > 0.0f) ? 0.0f : 0.35f; }
    void toggleTonemap() { settings_.tonemap = !settings_.tonemap; }
    void toggleShadowsSoft() { settings_.shadowsSoft = !settings_.shadowsSoft; }

    int active() const {
        int n = 0;
        for (const Light& l : lights_)
            if (l.on()) ++n;
        return n;
    }
    bool animated() const {
        for (const Light& l : lights_)
            if (l.animated()) return true;
        return false;
    }
    void advance(float dt) {
        for (Light& l : lights_) l.advance(dt);
    }

private:
    std::array<Light, MAX_LIGHTS> lights_;
    int selection_ = 0;
    bool shadows_ = true;
    bool bevel_ = true;
    bool attenuation_ = true;
    Settings settings_;
};
