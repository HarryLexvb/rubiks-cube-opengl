// Scene drawing (see renderer.h): shader programs, shadow maps, sky, ground, light markers and the bloom passes.
#include "renderer.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <glm/gtc/matrix_transform.hpp>
#include <stb/stb_image.h>
#include "shader.h"

namespace {

// Replaces the "//@SKY@" marker with the sky function
std::string withSky(const char* source) {
    std::string s(source);
    const std::string mark = "//@SKY@";
    const std::size_t p = s.find(mark);
    if (p != std::string::npos) s.replace(p, mark.size(), skyGLSL);
    return s;
}

bool compile(GLuint id, const char* name) {
    glCompileShader(id);
    GLint ok = 0;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(id, sizeof(log), nullptr, log);
        std::cout << "Error compiling the " << name << " shader:\n" << log << std::endl;
        return false;
    }
    return true;
}

// Compiles and links a vertex + fragment pair. Returns 0 (after reporting) on failure. 'linkMessage' is printed before
// the log.
GLuint programOf(const char* vsSource, const std::string& fsSource, const char* name, const char* linkMessage) {
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    const char* f = fsSource.c_str();
    glShaderSource(vs, 1, &vsSource, nullptr);
    glShaderSource(fs, 1, &f, nullptr);
    GLuint p = 0;
    if (compile(vs, name) && compile(fs, name)) {
        p = glCreateProgram();
        glAttachShader(p, vs);
        glAttachShader(p, fs);
        glLinkProgram(p);
        GLint linked = 0;
        glGetProgramiv(p, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[1024];
            glGetProgramInfoLog(p, sizeof(log), nullptr, log);
            std::cout << linkMessage << ":\n" << log << std::endl;
            glDeleteProgram(p);
            p = 0;
        }
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

void setTextureParameters(GLenum target, GLint filter, GLint wrap) {
    glTexParameteri(target, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(target, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(target, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(target, GL_TEXTURE_WRAP_T, wrap);
}

bool framebufferComplete() { return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; }

}   // namespace

// Lights that are on (the lighting lives in the scene; here it is only translated to uniforms)
struct Renderer::FrameLights {
    glm::vec3 position[Lighting::MAX_LIGHTS];
    glm::vec3 color[Lighting::MAX_LIGHTS];
    int source[Lighting::MAX_LIGHTS] = {0, 0};
    int count = 0;

    FrameLights(const Lighting& lighting, const glm::vec3& cameraPosition) {
        for (int i = 0; i < Lighting::MAX_LIGHTS; ++i) {
            if (!lighting.light(i).on()) continue;
            position[count] = lighting.light(i).position(glm::vec3(0.0f), cameraPosition);
            color[count] = lighting.light(i).color();
            source[count] = i;
            ++count;
        }
    }
};

void Renderer::setSamples(int n) {
    n = std::max(1, std::min(16, n));
    if (n == samples_) return;
    samples_ = n;
    bloomWidth_ = -1;
    bloomHeight_ = -1;
}

bool Renderer::create(const std::filesystem::path& pathImage) {
    if (!createProgram()) {
        release();
        return false;
    }
    loadTexture(pathImage);   // without a texture a 1x1 white one is used: not a fatal error
    createSky();
    shadowsOk_ = createShadowMaps();
    if (!shadowsOk_) std::cout << "Could not create the shadow maps; drawing without shadows" << std::endl;
    try {
        const std::vector<glm::vec3> whites(6, glm::vec3(1.0f));
        const std::vector<glm::vec2> withoutTexture(24, glm::vec2(0.0f));
        // Light marker: cubie with 0.35 edge centered at the origin (placed with its model matrix)
        marker_ =
            std::make_unique<Cubie>(glm::vec3(0.0f), glm::vec3(0.35f), whites, withoutTexture, program_, texture_);
        // Ground: very wide, thin slab (the shader paints it as a checkerboard, ignoring color and texture)
        ground_ = std::make_unique<Cubie>(glm::vec3(0.0f), glm::vec3(80.0f, 0.2f, 80.0f), whites, withoutTexture,
                                          program_, texture_);
        ground_->model = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, GROUND_Y - 0.1f, 0.0f));
    } catch (const std::exception& e) {
        std::cout << "Could not create the ground or the light marker (" << e.what() << "); drawing without them"
                  << std::endl;
        marker_.reset();
        ground_.reset();
    }
    return true;
}

// ------------------------------------------------------------------------------------------------ one frame
void Renderer::drawFrame(const Camera& camera, int width, int height, const SceneHooks& scene) {
    const float aspect = (height > 0) ? (float)width / (float)height : 1.0f;
    const glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), aspect, camera.Near, camera.Far);
    const glm::mat4 view = camera.GetViewMatrix();
    glUseProgram(program_);

    const Lighting& il = scene.lighting;
    const FrameLights lights(il, camera.Position);
    const int n = lights.count;
    const bool withShadows = il.shadows() && shadowsOk_ && n > 0;

    // 1) Cube shadow maps: the cube seen from each light in the faces that see it, depth only
    if (withShadows) drawShadowMaps(lights, scene, width, height);

    // Scene target: the window, or the HDR framebuffer if bloom is on (only with HDR enabled and a window with non-zero
    // area)
    const Lighting::Settings& sceneSettings = il.settings();
    const bool withBloom = sceneSettings.tonemap && sceneSettings.bloom > 0.0f && bloomOk_ && width > 0 && height > 0 &&
                           prepareBloom(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, withBloom ? sceneMsaa_ : 0);
    glViewport(0, 0, width, height);

    // 2) Scene
    glUniformMatrix4fv(projectionPos_, 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(viewPos_, 1, GL_FALSE, &view[0][0]);
    setSceneUniforms(lights, il, camera, withShadows, withBloom);

    glClearColor(0.25f, 0.25f, 0.25f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (sceneSettings.sky && skyOk_) drawSky(projection * view, camera.Position, sceneSettings, withBloom);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_CUBE_MAP, map_[0]);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_CUBE_MAP, map_[1]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);   // shared program and texture: once per frame, not per piece
    scene.drawCubes();

    updateGround(scene);
    if (ground_ && il.shadows()) {   // only with shadows enabled: it is where the cube's shadow is seen
        glUniform1i(groundPos_, 1);
        ground_->draw();
        glUniform1i(groundPos_, 0);
    }
    drawMarkers(lights, il);

    if (withBloom) finishBloom(width, height, sceneSettings);
}

void Renderer::drawShadowMaps(const FrameLights& lights, const SceneHooks& scene, int width, int height) {
    const glm::mat4 identity(1.0f);
    const glm::mat4 projFace = glm::perspective(glm::radians(90.0f), 1.0f, SHADOW_NEAR, SHADOW_FAR);
    // Bounding spheres of what is drawn (the main cube and, with the animations, its copies)
    std::vector<std::pair<glm::vec3, float>> spheres;
    scene.collectSpheres(spheres);
    glUniform1i(stepShadowPos_, 1);
    glUniformMatrix4fv(viewPos_, 1, GL_FALSE, &identity[0][0]);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
    for (int i = 0; i < lights.count; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo_[i]);
        for (int c = 0; c < 6; ++c) {
            const glm::mat4 viewFace = viewFaceLight(lights.position[i], c);
            bool use = false;
            for (const auto& e : spheres)
                if (sphereSeesFace(viewFace, e.first, e.second)) {
                    use = true;
                    break;
                }
            if (!use && !facesUsed_[i][c]) continue;   // still clear from before
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X + c, map_[i], 0);
            glClear(GL_DEPTH_BUFFER_BIT);
            facesUsed_[i][c] = use;
            if (!use) continue;
            const glm::mat4 vp = projFace * viewFace;
            glUniformMatrix4fv(projectionPos_, 1, GL_FALSE, &vp[0][0]);
            scene.drawCubes();
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, width, height);
    glUniform1i(stepShadowPos_, 0);
}

void Renderer::setSceneUniforms(const FrameLights& lights, const Lighting& il, const Camera& camera, bool withShadows,
                                bool withBloom) const {
    const int n = lights.count;
    glUniform1i(lightPos_, n > 0 ? 1 : 0);
    glUniform1i(emissivePos_, 0);
    glUniform1i(groundPos_, 0);
    glUniform1i(bevelPos_, il.bevel() ? 1 : 0);
    glUniform1i(attenuationOnPos_, il.attenuation() ? 1 : 0);
    glUniform1i(shadowsPos_, withShadows ? 1 : 0);
    glUniform1i(numLightsPos_, n);
    if (n > 0) {
        glUniform3fv(lightPosPos_, n, &lights.position[0].x);
        glUniform3fv(lightColorPos_, n, &lights.color[0].x);
    }
    const Lighting::Settings& shading = il.settings();
    glUniform1f(kAmbientPos_, shading.ambient);
    glUniform1f(kDiffusePos_, shading.diffuse);
    glUniform1f(kSpecularPos_, shading.specular);
    glUniform1f(brightnessPos_, shading.brightness);
    glUniform1f(exposurePos_, shading.exposure);
    glUniform1i(tonemapPos_, shading.tonemap ? 1 : 0);
    glUniform1i(softPos_, shading.shadowsSoft ? 1 : 0);
    glUniform1f(kReflectionPos_, shading.reflection);
    glUniform1f(cornersPos_, shading.corners);
    glUniform1i(skinPos_, shading.skin);
    glUniform1i(skyOnPos_, shading.sky && skyOk_ ? 1 : 0);
    glUniform1i(outputHDRPos_, withBloom ? 1 : 0);
    glUniform3f(cameraPosPos_, camera.Position.x, camera.Position.y, camera.Position.z);
}

// The ground drops instantly if some cube (the Snake and Expansion copies) gets close to it and rises smoothly when
// they come back: they never go through it.
void Renderer::updateGround(const SceneHooks& scene) {
    const float minY = scene.lowestPoint();
    const auto groundNow = std::chrono::steady_clock::now();
    const float dt =
        firstGround_ ? 0.0f : std::min(0.1f, std::chrono::duration<float>(groundNow - lastGround_).count());
    lastGround_ = groundNow;
    firstGround_ = false;
    groundY_ = ground::update(groundY_, ground::target(minY), dt);
    if (ground_) ground_->model = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, groundY_ - 0.1f, 0.0f));
}

// Markers: emissive cubie in each light's color, spinning on itself; the selected light looks bigger.
// Not drawn in flashlight mode (the light is at the camera).
void Renderer::drawMarkers(const FrameLights& lights, const Lighting& il) {
    if (!marker_) return;
    const int n = lights.count;
    for (int i = 0; i < n; ++i) {
        const Light& light = il.light(lights.source[i]);
        if (light.mode() == Light::Mode::Flashlight) continue;
        const float scale = (n > 1 && lights.source[i] == il.selection()) ? 1.5f : 1.0f;
        marker_->model = glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), lights.position[i]),
                                                light.markerAngle(), glm::vec3(0.3f, 1.0f, 0.2f)),
                                    glm::vec3(scale));
        glUniform1i(emissivePos_, 1);
        glUniform3f(emissiveColorPos_, lights.color[i].x, lights.color[i].y, lights.color[i].z);
        marker_->draw();
    }
    glUniform1i(emissivePos_, 0);
}

// Background: full-screen triangle with the procedural sky (without writing depth)
void Renderer::drawSky(const glm::mat4& vp, const glm::vec3& cameraPos, const Lighting::Settings& shading,
                       bool hdr) const {
    const glm::mat4 inv = glm::inverse(vp);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(sky_);
    glUniformMatrix4fv(skyInvVPPos_, 1, GL_FALSE, &inv[0][0]);
    glUniform3f(skyCamPos_, cameraPos.x, cameraPos.y, cameraPos.z);
    glUniform1f(skyExpPos_, shading.exposure);
    glUniform1i(skyTonePos_, shading.tonemap ? 1 : 0);
    glUniform1i(skyHdrPos_, hdr ? 1 : 0);
    glBindVertexArray(vaoEmpty_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_DEPTH_TEST);
    glUseProgram(program_);
}

// ------------------------------------------------------------------------------------------------ bloom
// (Re)creates the bloom framebuffers if the window size changed. Returns false on failure (bloom is disabled).
bool Renderer::prepareBloom(int width, int height) {
    if (width == bloomWidth_ && height == bloomHeight_) return true;
    releaseBloom();
    GLint maxSamples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    const int samples = std::max(1, std::min(samples_, (int)maxSamples));
    glGenFramebuffers(1, &sceneMsaa_);
    glGenRenderbuffers(2, rbMsaa_);
    glBindRenderbuffer(GL_RENDERBUFFER, rbMsaa_[0]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA16F, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, rbMsaa_[1]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneMsaa_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rbMsaa_[0]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbMsaa_[1]);
    bool ok = framebufferComplete();
    glGenFramebuffers(3, fboBloom_);
    glGenTextures(3, texBloom_);
    const int w[3] = {width, std::max(1, width / 2), std::max(1, width / 2)};
    const int h[3] = {height, std::max(1, height / 2), std::max(1, height / 2)};
    for (int i = 0; i < 3; ++i) {   // 0 = resolved scene (full size), 1 and 2 = half resolution (ping-pong)
        glBindTexture(GL_TEXTURE_2D, texBloom_[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w[i], h[i], 0, GL_RGBA, GL_FLOAT, nullptr);
        setTextureParameters(GL_TEXTURE_2D, GL_LINEAR, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, fboBloom_[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texBloom_[i], 0);
        if (!framebufferComplete()) ok = false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (!ok) {
        std::cout << "Could not create the HDR framebuffer; disabling bloom" << std::endl;
        releaseBloom();
        bloomOk_ = false;
        return false;
    }
    bloomWidth_ = width;
    bloomHeight_ = height;
    return true;
}

// Resolves the multisampling, extracts the bright parts, blurs them (2 rounds at half resolution) and composites into
// the window
void Renderer::finishBloom(int width, int height, const Lighting::Settings& shading) {
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneMsaa_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fboBloom_[0]);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glUseProgram(screen_);
    glUniform1f(screenExposurePos_, shading.exposure);
    glUniform1f(screenBloomPos_, shading.bloom);
    glBindVertexArray(vaoEmpty_);
    const int mw = std::max(1, width / 2), mh = std::max(1, height / 2);
    glViewport(0, 0, mw, mh);
    auto pass = [&](int mode, GLuint source, GLuint destinationFbo) {
        glBindFramebuffer(GL_FRAMEBUFFER, destinationFbo);
        glUniform1i(screenModePos_, mode);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, source);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    };
    pass(0, texBloom_[0], fboBloom_[1]);   // bright -> A
    for (int i = 0; i < 2; ++i) {
        pass(1, texBloom_[1], fboBloom_[2]);   // horizontal A -> B
        pass(2, texBloom_[2], fboBloom_[1]);   // vertical   B -> A
    }
    glViewport(0, 0, width, height);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, texBloom_[1]);
    glActiveTexture(GL_TEXTURE0);
    pass(3, texBloom_[0], 0);   // scene + glow -> window
    glEnable(GL_DEPTH_TEST);
    glUseProgram(program_);
}

void Renderer::releaseBloom() noexcept {
    if (sceneMsaa_ != 0) {
        glDeleteFramebuffers(1, &sceneMsaa_);
        sceneMsaa_ = 0;
    }
    if (rbMsaa_[0] != 0 || rbMsaa_[1] != 0) {
        glDeleteRenderbuffers(2, rbMsaa_);
        rbMsaa_[0] = rbMsaa_[1] = 0;
    }
    if (fboBloom_[0] != 0) {
        glDeleteFramebuffers(3, fboBloom_);
        fboBloom_[0] = fboBloom_[1] = fboBloom_[2] = 0;
    }
    if (texBloom_[0] != 0) {
        glDeleteTextures(3, texBloom_);
        texBloom_[0] = texBloom_[1] = texBloom_[2] = 0;
    }
    bloomWidth_ = bloomHeight_ = 0;
}

// ------------------------------------------------------------------------------------------------ resources
// Sky and final pass programs. If they fail, the scene continues without sky or bloom (not a fatal error).
void Renderer::createSky() {
    glGenVertexArrays(1, &vaoEmpty_);
    sky_ = programOf(skyVertexSource, withSky(skyFragmentSource), "sky", "Error linking sky");
    skyOk_ = sky_ != 0;
    if (skyOk_) {
        skyInvVPPos_ = glGetUniformLocation(sky_, "invVP");
        skyCamPos_ = glGetUniformLocation(sky_, "cameraPos");
        skyExpPos_ = glGetUniformLocation(sky_, "exposure");
        skyTonePos_ = glGetUniformLocation(sky_, "tonemap");
        skyHdrPos_ = glGetUniformLocation(sky_, "outputHDR");
    } else
        std::cout << "Could not create the sky; using the gray background" << std::endl;
    screen_ = programOf(screenVertexSource, screenFragmentSource, "final pass", "Error linking final pass");
    bloomOk_ = screen_ != 0;
    if (bloomOk_) {
        screenModePos_ = glGetUniformLocation(screen_, "mode");
        screenExposurePos_ = glGetUniformLocation(screen_, "exposure");
        screenBloomPos_ = glGetUniformLocation(screen_, "bloom");
        glUseProgram(screen_);
        glUniform1i(glGetUniformLocation(screen_, "image"), 0);
        glUniform1i(glGetUniformLocation(screen_, "glow"), 1);
        glUseProgram(program_);
    } else
        std::cout << "Could not create the final pass; disabling bloom" << std::endl;
}

bool Renderer::createProgram() {
    program_ = programOf(vertexShaderSource, withSky(fragmentShaderSource), "vertex/fragment",
                         "Error linking the shader program");
    if (program_ == 0) return false;
    queryUniforms();
    // Texture units: 0 = sticker colors, 1 and 2 = shadow maps of lights 0 and 1
    glUseProgram(program_);
    glUniform1i(glGetUniformLocation(program_, "texture1"), 0);
    glUniform1i(glGetUniformLocation(program_, "shadowMap0"), 1);
    glUniform1i(glGetUniformLocation(program_, "shadowMap1"), 2);
    return true;
}

void Renderer::queryUniforms() {
    projectionPos_ = glGetUniformLocation(program_, "projection");
    viewPos_ = glGetUniformLocation(program_, "view");
    lightPos_ = glGetUniformLocation(program_, "light");
    emissivePos_ = glGetUniformLocation(program_, "emissive");
    groundPos_ = glGetUniformLocation(program_, "ground");
    bevelPos_ = glGetUniformLocation(program_, "bevel");
    attenuationOnPos_ = glGetUniformLocation(program_, "attenuationOn");
    shadowsPos_ = glGetUniformLocation(program_, "shadows");
    stepShadowPos_ = glGetUniformLocation(program_, "stepShadow");
    numLightsPos_ = glGetUniformLocation(program_, "numLights");
    lightPosPos_ = glGetUniformLocation(program_, "lightPos");
    lightColorPos_ = glGetUniformLocation(program_, "lightColor");
    cameraPosPos_ = glGetUniformLocation(program_, "cameraPos");
    emissiveColorPos_ = glGetUniformLocation(program_, "emissiveColor");
    kAmbientPos_ = glGetUniformLocation(program_, "kAmbient");
    kDiffusePos_ = glGetUniformLocation(program_, "kDiffuse");
    kSpecularPos_ = glGetUniformLocation(program_, "kSpecular");
    brightnessPos_ = glGetUniformLocation(program_, "brightness");
    exposurePos_ = glGetUniformLocation(program_, "exposure");
    tonemapPos_ = glGetUniformLocation(program_, "tonemap");
    softPos_ = glGetUniformLocation(program_, "soft");
    kReflectionPos_ = glGetUniformLocation(program_, "kReflection");
    cornersPos_ = glGetUniformLocation(program_, "corners");
    skinPos_ = glGetUniformLocation(program_, "skin");
    skyOnPos_ = glGetUniformLocation(program_, "skyOn");
    outputHDRPos_ = glGetUniformLocation(program_, "outputHDR");
}

// One cube depth map (6 faces of SHADOW_SIZE) and one framebuffer per light. All faces start at depth 1:
// there is never shadow where nothing was drawn.
bool Renderer::createShadowMaps() {
    glGenTextures(2, map_);
    glGenFramebuffers(2, fbo_);
    bool ok = true;
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_CUBE_MAP, map_[i]);
        for (int c = 0; c < 6; ++c)
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + c, 0, GL_DEPTH_COMPONENT32F, SHADOW_SIZE, SHADOW_SIZE, 0,
                         GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        setTextureParameters(GL_TEXTURE_CUBE_MAP, GL_NEAREST, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo_[i]);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        for (int c = 0; c < 6; ++c) {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_CUBE_MAP_POSITIVE_X + c, map_[i], 0);
            if (!framebufferComplete()) ok = false;
            glClear(GL_DEPTH_BUFFER_BIT);
            facesUsed_[i][c] = false;
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    return ok;
}

void Renderer::loadTexture(const std::filesystem::path& path) {
    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    setTextureParameters(GL_TEXTURE_2D, GL_LINEAR, GL_REPEAT);
    int width = 0, height = 0, channels = 0;
    // RGBA (4 channels) is forced whatever the file format: a single case to handle
    unsigned char* data = nullptr;
    {
        std::ifstream f(path, std::ios::binary);   // std::filesystem::path: supports paths with non-ASCII characters
        if (f) {
            std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (!bytes.empty())
                data = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &width, &height, &channels, 4);
        }
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (data) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        // No mipmaps on purpose: the image is a color atlas and the filter is GL_LINEAR; mixing mipmap levels
        // would contaminate neighboring atlas cells at a distance.
    } else {
        // Valid fallback: 1x1 white texture (the cube is shown with the vertex colors)
        std::cout << "Could not load the texture: " << path.string() << std::endl;
        const unsigned char white[4] = {255, 255, 255, 255};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    }
    stbi_image_free(data);
}

void Renderer::release() noexcept {
    marker_.reset();   // before the program, and with the context current
    ground_.reset();
    releaseBloom();
    if (vaoEmpty_ != 0) {
        glDeleteVertexArrays(1, &vaoEmpty_);
        vaoEmpty_ = 0;
    }
    if (sky_ != 0) {
        glDeleteProgram(sky_);
        sky_ = 0;
    }
    if (screen_ != 0) {
        glDeleteProgram(screen_);
        screen_ = 0;
    }
    if (fbo_[0] != 0 || fbo_[1] != 0) {
        glDeleteFramebuffers(2, fbo_);
        fbo_[0] = fbo_[1] = 0;
    }
    if (map_[0] != 0 || map_[1] != 0) {
        glDeleteTextures(2, map_);
        map_[0] = map_[1] = 0;
    }
    if (texture_ != 0) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
}
