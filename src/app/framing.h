#pragma once
// Camera framing without OpenGL or a window (GLM only): where the camera must be, for its current orientation, so that
// a set of bounding spheres lies inside the usable part of the viewport; and AutoFrame, which drives the camera
// smoothly to that place while the 3x3 animations (keys 1, 2 and 3) run and brings the user's view back when they stop.
//
// The numbers come from the scene, not from a hand-tuned zoom: the camera distance follows from the bounds of what is
// drawn, the field of view, the aspect ratio, the projection planes (camera.h) and the part of the window the HUD
// covers.
#include <vector>

#include <glm/glm.hpp>

#include "camera.h"

namespace framing {

struct Sphere {
    glm::vec3 center{0.0f};
    float radius = 0.0f;
};

// Usable part of the viewport in normalized device coordinates (-1 .. 1). It must contain the screen center.
struct Window {
    float left = -1.0f, right = 1.0f, bottom = -1.0f, top = 1.0f;
};

// 'margin' is a fraction of the viewport on every side; 'insetLeft' / 'insetRight' are fractions of the viewport width
// that the HUD covers at the left / right (the scene keeps clear of them).
Window make_window(float margin, float insetLeft = 0.0f, float insetRight = 0.0f);

// Camera placement for a given orientation: the position is  focus - Front * distance + Right * shiftRight + Up *
// shiftUp. 'focus' is the center of the bounds; the shifts move the scene into the middle of an off-center window.
struct Fit {
    glm::vec3 focus{0.0f};
    float distance = 0.0f, shiftRight = 0.0f, shiftUp = 0.0f;
    bool withinFarPlane = true;   // false: even the best placement leaves part of the scene beyond FAR_PLANE
    glm::vec3 position(const Camera& orientation) const {
        return focus - orientation.Front * distance + orientation.Right * shiftRight + orientation.Up * shiftUp;
    }
};

// Closest placement (for the orientation of 'orientation' and the field of view 'zoomDegrees') where every sphere is
// inside 'window' and between the near and far planes. An empty list gives a default placement.
Fit fit(const Camera& orientation, float zoomDegrees, float aspect, const std::vector<Sphere>& spheres,
        const Window& window);

// true if the whole sphere is inside the window and between the planes, seen from 'camera' (position, orientation and
// camera.Zoom). 'tolerance' is in world units.
bool inside(const Camera& camera, float aspect, const Sphere& sphere, const Window& window, float tolerance = 1e-3f);
bool all_inside(const Camera& camera, float aspect, const std::vector<Sphere>& spheres, const Window& window,
                float tolerance = 1e-3f);

// Near plane for a camera that looks at 'spheres': half the distance to the closest point of the scene, between
// NEAR_PLANE and MAX_NEAR. A scene 50 units away does not need to see things 0.1 units from the lens, and pushing the
// plane out multiplies the depth resolution where the scene is.
inline constexpr float MAX_NEAR = 3.0f;
float near_plane(const Camera& camera, const std::vector<Sphere>& spheres);

// What AutoFrame needs from the application each frame
struct SceneView {
    bool animating = false;                      // some 3x3 animation is running and the 3x3 cube is the one shown
    std::vector<Sphere> envelope;                // bounds of the WHOLE animation (stable while it runs)
    std::vector<Sphere> now;                     // bounds of what is drawn right now (safety net)
    Sphere primary;                              // the user's cube
    float aspect = 1.0f;                         // framebuffer width / height
    float insetLeft = 0.0f, insetRight = 0.0f;   // fraction of the width covered by the HUD at each side
    bool viewTransition = false;   // a preset view (CameraTransition) is moving the camera: it is not manual control
};

// Smoothly frames the animations and gives the user's view back afterwards.
//
//  * Engages when an animation starts: the user's camera is remembered, then the camera glides to a pose that frames
//  the
//    whole animation (margin, HUD, aspect) for its CURRENT orientation. Orbiting (mouse, arrows, auto orbit, view
//    presets) keeps working and the framing follows it; panning, dollying or zooming by hand RELEASES the framing (the
//    camera stays where the user put it) until requestFit().
//  * Disengages when the last animation stops: the camera glides back to the remembered view (same distance, field of
//    view and, if it was not orbited meanwhile, the same direction). A camera the user took over is left alone unless
//    the cube is no longer inside the view.
//  * persistent() is what must be saved as the user's camera preference: never the framing camera.
class AutoFrame {
public:
    static constexpr float MARGIN = 0.05f;        // free band around the scene, as a fraction of the viewport
    static constexpr float FIT_MARGIN = 0.16f;    // margin when only the cube is framed ("Fit view" at rest)
    static constexpr float SMOOTH_TIME = 0.45f;   // seconds to (nearly) arrive at a new goal

    void update(Camera& camera, const SceneView& scene, float dt);

    // "Fit view": re-engages a released framing; at rest it frames the cube from the current direction.
    void requestFit() { fitRequested_ = true; }
    // Forget everything without touching the camera (the caller replaced the camera, e.g. leaving the tutorial)
    void cancel();

    bool engaged() const { return mode_ == Mode::Scene && !released_; }   // framing the animations right now
    bool released() const { return mode_ != Mode::Idle && released_; }
    bool busy() const { return mode_ != Mode::Idle && !released_; }   // the camera moves by itself
    // Camera to store as the user's preference: the remembered view while the framing owns the camera, else 'live'
    Camera persistent(const Camera& live) const;
    // Frames in which the safety net had to correct the camera (the smooth path did not keep everything visible)
    int corrections() const { return corrections_; }

private:
    enum class Mode { Idle, Scene, Restore, Primary };

    struct Goal {
        glm::vec3 focus{0.0f};
        float distance = 0.0f, shiftRight = 0.0f, shiftUp = 0.0f, zoom = ZOOM;
    };

    Goal sceneGoal(const Camera& camera, const SceneView& scene) const;
    Goal restoreGoal(const Camera& camera, const glm::vec3& primaryCenter) const;
    Goal primaryGoal(const Camera& camera, const SceneView& scene) const;
    void adopt(const Camera& camera, const Goal& goal);   // relative state = the camera as it is
    void apply(Camera& camera);
    bool arrived(const Goal& goal) const;

    Mode mode_ = Mode::Idle;
    bool released_ = false, fitRequested_ = false, lastValid_ = false, savedValid_ = false;
    bool hudSeen_ = false;
    float layoutAspect_ = 0.0f, layoutInsetLeft_ = 0.0f, layoutInsetRight_ = 0.0f;   // layout last checked at rest
    Camera saved_;
    glm::vec3 lastPosition_{0.0f}, primaryCenter_{0.0f};
    float lastYaw_ = 0.0f, lastPitch_ = 0.0f, lastZoom_ = 0.0f;
    // Smoothed state: the camera is  focus_ - Front * distance_ + Right * right_ + Up * up_  with the CURRENT
    // orientation
    glm::vec3 focus_{0.0f}, focusSpeed_{0.0f};
    float distance_ = 0.0f, right_ = 0.0f, up_ = 0.0f, zoom_ = ZOOM;
    float distanceSpeed_ = 0.0f, rightSpeed_ = 0.0f, upSpeed_ = 0.0f, zoomSpeed_ = 0.0f;
    int corrections_ = 0;
};

}   // namespace framing
