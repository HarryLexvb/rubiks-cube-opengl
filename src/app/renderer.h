#pragma once
// Shared graphics resources and scene drawing: shader program and texture (exclusive ownership, not copyable;
// released in the destructor with the OpenGL context current), the shadow maps, the ground, the light markers
// and the drawing of the visible cubes.
//
// One frame:
//   1) Shadows (if enabled): for each light that is on, the cube is drawn into the faces of a CUBE depth map
//      (omnidirectional, 6 faces of 1024x1024, 90 degree perspective). Only the faces that see the cube are drawn
//      (bounding sphere against each face's pyramid); a face that stops being used is cleared to depth 1 once. The same
//      program is reused (stepShadow flag) so the "model" uniform location is the same as in the normal pass.
//   2) Scene: procedural sky background, cubes (Phong, shadows, relief and reflections), checkered ground with fog and
//   an
//      emissive cubie at each light. With bloom enabled it is drawn into a multisampled HDR framebuffer and a final
//      pass adds the glow of the very bright parts, applies exposure + ACES + gamma and writes to the window.
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include "camera.h"
#include "cubie.h"
#include "ground.h"
#include "light.h"

class Renderer {
public:
    static constexpr int SHADOW_SIZE =
        1024;   // side of each cube map face (texels); the shader repeats it as SHADOW_SIZE
    static constexpr float SHADOW_NEAR = 0.3f;   // planes of the cube maps (the shader repeats them as SN and SF)
    static constexpr float SHADOW_FAR = 60.0f;
    static constexpr float GROUND_Y =
        ground::BASE;   // normal ground surface height (it drops if the cubes get close: ground.h)

    // What the renderer needs from a scene, type-erased so that the drawing code lives in renderer.cpp. A scene (the
    // 3x3 CubeController or the NxN SceneN) offers lighting() and forEachVisible(f); f receives each cube, which must
    // offer Draw(), centerCurrent(), radiusCurrent() and minY().
    struct SceneHooks {
        const Lighting& lighting;
        std::function<void(std::vector<std::pair<glm::vec3, float>>&)>
            collectSpheres;                   // bounding spheres of the visible cubes
        std::function<float()> lowestPoint;   // minimum Y of the visible cubes
        std::function<void()> drawCubes;      // Draw() of every visible cube
    };

    Renderer() = default;
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    ~Renderer() { release(); }

    // HDR framebuffer samples (--msaa): 0 or 1 = no multisampling. Forces the bloom to be recreated on the next frame.
    void setSamples(int n);

    // Compiles the shaders and loads the texture. Returns false (and prints a message) on failure; leaves no
    // half-created resources.
    bool create(const std::filesystem::path& pathImage);

    GLuint program() const { return program_; }
    GLuint texture() const { return texture_; }
    bool shadowsAvailable() const { return shadowsOk_; }
    float heightGround() const { return groundY_; }   // current ground surface height

    // Draws the visible cubes indicated by the scene (any type with lighting() and forEachVisible(f), see SceneHooks).
    template <class Scene> void draw(const Camera& camera, int width, int height, const Scene& scene) {
        const SceneHooks hooks{scene.lighting(),
                               [&scene](std::vector<std::pair<glm::vec3, float>>& spheres) {
                                   scene.forEachVisible([&spheres](const auto& r) {
                                       spheres.emplace_back(r.centerCurrent(), r.radiusCurrent());
                                   });
                               },
                               [&scene]() {
                                   float minY = 1e30f;
                                   scene.forEachVisible([&minY](const auto& r) { minY = std::min(minY, r.minY()); });
                                   return minY;
                               },
                               [&scene]() { scene.forEachVisible([](const auto& r) { r.Draw(); }); }};
        drawFrame(camera, width, height, hooks);
    }

private:
    struct FrameLights;   // lights that are on, translated to what the shaders need (renderer.cpp)

    void drawFrame(const Camera& camera, int width, int height, const SceneHooks& scene);
    void drawShadowMaps(const FrameLights& lights, const SceneHooks& scene, int width, int height);
    void setSceneUniforms(const FrameLights& lights, const Lighting& lighting, const Camera& camera, bool withShadows,
                          bool withBloom) const;
    void updateGround(const SceneHooks& scene);
    void drawMarkers(const FrameLights& lights, const Lighting& lighting);
    void drawSky(const glm::mat4& vp, const glm::vec3& cameraPos, const Lighting::Settings& shading, bool hdr) const;
    bool prepareBloom(int width, int height);
    void finishBloom(int width, int height, const Lighting::Settings& shading);
    void releaseBloom() noexcept;
    void createSky();
    bool createProgram();
    void queryUniforms();
    bool createShadowMaps();
    void loadTexture(const std::filesystem::path& path);
    void release() noexcept;

    GLuint program_ = 0, texture_ = 0;
    GLuint fbo_[2] = {0, 0}, map_[2] = {0, 0};
    bool facesUsed_[2][6] = {};   // cube map faces with content (they must be cleared when they stop being used)
    bool shadowsOk_ = false;
    float groundY_ = ground::BASE;   // current ground height
    std::chrono::steady_clock::time_point lastGround_{};
    bool firstGround_ = true;
    GLint projectionPos_ = -1, viewPos_ = -1;
    GLint lightPos_ = -1, emissivePos_ = -1, groundPos_ = -1, bevelPos_ = -1, attenuationOnPos_ = -1, shadowsPos_ = -1;
    GLint stepShadowPos_ = -1, numLightsPos_ = -1, lightPosPos_ = -1, lightColorPos_ = -1;
    GLint cameraPosPos_ = -1, emissiveColorPos_ = -1;
    GLint kAmbientPos_ = -1, kDiffusePos_ = -1, kSpecularPos_ = -1, brightnessPos_ = -1, exposurePos_ = -1,
          tonemapPos_ = -1, softPos_ = -1;
    GLint kReflectionPos_ = -1, cornersPos_ = -1, skinPos_ = -1, skyOnPos_ = -1, outputHDRPos_ = -1;
    // Sky and bloom
    GLuint sky_ = 0, screen_ = 0, vaoEmpty_ = 0;
    GLint skyInvVPPos_ = -1, skyCamPos_ = -1, skyExpPos_ = -1, skyTonePos_ = -1, skyHdrPos_ = -1;
    GLint screenModePos_ = -1, screenExposurePos_ = -1, screenBloomPos_ = -1;
    bool skyOk_ = false, bloomOk_ = false;
    int samples_ = 4;   // HDR framebuffer samples (clamped to the driver maximum)
    GLuint sceneMsaa_ = 0, rbMsaa_[2] = {0, 0}, fboBloom_[3] = {0, 0, 0}, texBloom_[3] = {0, 0, 0};
    int bloomWidth_ = 0, bloomHeight_ = 0;
    std::unique_ptr<Cubie> marker_, ground_;
};
