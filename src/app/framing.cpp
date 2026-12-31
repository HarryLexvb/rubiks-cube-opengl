#include "framing.h"

#include <algorithm>
#include <cmath>

namespace framing {

namespace {

constexpr float ORIENTATION_EPS = 1e-3f;   // degrees: below this a direction is "unchanged"
constexpr float MOVE_EPS = 1e-3f;          // world units / degrees: below this a pose is "unchanged"

float tan_half(float zoomDegrees) { return std::tan(glm::radians(std::clamp(zoomDegrees, 1.0f, 179.0f)) * 0.5f); }

// Sphere in camera axes relative to a point: x right, y up, z forward
struct Local {
    double x, y, z, r;
};

// Constant of one window side: plane  coordinate = slope * z  with the sphere on the inner side
struct Side {
    double slope;   // NDC bound * tan(half angle) of that axis
    double k;       // sqrt(1 + slope^2): distance of a point to the plane = (slope * z - coordinate) / k
};
Side side_of(float bound, double tanAxis) {
    const double slope = static_cast<double>(bound) * tanAxis;
    return {slope, std::sqrt(1.0 + slope * slope)};
}

float smooth_damp(float current, float target, float& speed, float smoothTime, float dt) {
    // Critically damped spring: no overshoot, continuous speed when the target moves
    const float omega = 2.0f / smoothTime;
    const float x = omega * dt;
    const float damp = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
    const float change = current - target;
    const float temp = (speed + omega * change) * dt;
    speed = (speed - omega * temp) * damp;
    return target + (change + temp) * damp;
}

glm::vec3 smooth_damp(const glm::vec3& current, const glm::vec3& target, glm::vec3& speed, float smoothTime, float dt) {
    return {smooth_damp(current.x, target.x, speed.x, smoothTime, dt),
            smooth_damp(current.y, target.y, speed.y, smoothTime, dt),
            smooth_damp(current.z, target.z, speed.z, smoothTime, dt)};
}

bool same_orientation(const Camera& c, float yaw, float pitch) {
    return std::fabs(c.Yaw - yaw) <= ORIENTATION_EPS && std::fabs(c.Pitch - pitch) <= ORIENTATION_EPS;
}

}   // namespace

Window make_window(float margin, float insetLeft, float insetRight) {
    Window w;
    w.left = -1.0f + 2.0f * (margin + std::max(insetLeft, 0.0f));
    w.right = 1.0f - 2.0f * (margin + std::max(insetRight, 0.0f));
    w.bottom = -1.0f + 2.0f * margin;
    w.top = 1.0f - 2.0f * margin;
    // The window must contain the screen center (the fit is solved for a camera looking inside it)
    w.left = std::min(w.left, -0.05f);
    w.right = std::max(w.right, 0.05f);
    w.bottom = std::min(w.bottom, -0.05f);
    w.top = std::max(w.top, 0.05f);
    return w;
}

Fit fit(const Camera& orientation, float zoomDegrees, float aspect, const std::vector<Sphere>& spheres,
        const Window& window) {
    Fit result;
    if (spheres.empty() || !(aspect > 0.0f)) {
        result.focus = glm::vec3(0.0f);
        result.distance = 8.0f;
        return result;
    }
    // Focus: center of the box that holds all the spheres
    glm::vec3 low(1e30f), high(-1e30f);
    for (const Sphere& s : spheres) {
        low = glm::min(low, s.center - glm::vec3(s.radius));
        high = glm::max(high, s.center + glm::vec3(s.radius));
    }
    result.focus = (low + high) * 0.5f;

    const double ty = tan_half(zoomDegrees), tx = ty * static_cast<double>(aspect);
    const Side right = side_of(window.right, tx), left = side_of(window.left, tx);
    const Side top = side_of(window.top, ty), bottom = side_of(window.bottom, ty);

    std::vector<Local> local;
    local.reserve(spheres.size());
    for (const Sphere& s : spheres) {
        const glm::vec3 v = s.center - result.focus;
        local.push_back(
            {glm::dot(v, orientation.Right), glm::dot(v, orientation.Up), glm::dot(v, orientation.Front), s.radius});
    }

    // The camera is at  focus - Front * d + Right * sx + Up * sy.  Relative to it a sphere is at (x - sx, y - sy, z +
    // d). Inside side 'S' of an axis:  slope * Z - X >= r * k  (right/top)  or  X - slope * Z >= r * k  (left/bottom).
    double d = 0.0, sx = 0.0, sy = 0.0;
    for (int pass = 0; pass < 12; ++pass) {
        // 1) the smallest distance for the current shifts
        double need = 0.0;
        bool first = true;
        auto raise = [&](double v) {
            need = first ? v : std::max(need, v);
            first = false;
        };
        for (const Local& s : local) {
            const double X = s.x - sx, Y = s.y - sy;
            raise(static_cast<double>(NEAR_PLANE) + s.r - s.z);
            if (right.slope > 0.0) raise((X + s.r * right.k) / right.slope - s.z);
            if (left.slope < 0.0) raise((X - s.r * left.k) / left.slope - s.z);
            if (top.slope > 0.0) raise((Y + s.r * top.k) / top.slope - s.z);
            if (bottom.slope < 0.0) raise((Y - s.r * bottom.k) / bottom.slope - s.z);
        }
        d = need;
        // 2) with that distance, the shifts that leave the same slack on both sides of each axis
        double sxLow = -1e30, sxHigh = 1e30, syLow = -1e30, syHigh = 1e30;
        for (const Local& s : local) {
            const double Z = s.z + d;
            sxLow = std::max(sxLow, s.x - right.slope * Z + s.r * right.k);
            sxHigh = std::min(sxHigh, s.x - left.slope * Z - s.r * left.k);
            syLow = std::max(syLow, s.y - top.slope * Z + s.r * top.k);
            syHigh = std::min(syHigh, s.y - bottom.slope * Z - s.r * bottom.k);
        }
        const double nextSx = 0.5 * (sxLow + sxHigh), nextSy = 0.5 * (syLow + syHigh);
        const bool settled = std::fabs(nextSx - sx) < 1e-6 && std::fabs(nextSy - sy) < 1e-6;
        sx = nextSx;
        sy = nextSy;
        if (settled) break;
    }
    result.distance = static_cast<float>(d);
    result.shiftRight = static_cast<float>(sx);
    result.shiftUp = static_cast<float>(sy);
    for (const Local& s : local)
        if (s.z + d + s.r > static_cast<double>(FAR_PLANE)) result.withinFarPlane = false;
    return result;
}

float near_plane(const Camera& camera, const std::vector<Sphere>& spheres) {
    if (spheres.empty()) return NEAR_PLANE;
    float closest = 1e30f;
    for (const Sphere& s : spheres)
        closest = std::min(closest, glm::dot(s.center - camera.Position, camera.Front) - s.radius);
    return std::clamp(0.5f * closest, NEAR_PLANE, MAX_NEAR);
}

bool inside(const Camera& camera, float aspect, const Sphere& sphere, const Window& window, float tolerance) {
    if (!(aspect > 0.0f)) return false;
    const double ty = tan_half(camera.Zoom), tx = ty * static_cast<double>(aspect);
    const glm::vec3 v = sphere.center - camera.Position;
    const double x = glm::dot(v, camera.Right), y = glm::dot(v, camera.Up), z = glm::dot(v, camera.Front);
    const double r = static_cast<double>(sphere.radius) + tolerance;
    if (z - r < static_cast<double>(camera.Near) - 1e-9 || z + r > static_cast<double>(camera.Far) + 1e-9) return false;
    const Side right = side_of(window.right, tx), left = side_of(window.left, tx);
    const Side top = side_of(window.top, ty), bottom = side_of(window.bottom, ty);
    return right.slope * z - x >= r * right.k && x - left.slope * z >= r * left.k && top.slope * z - y >= r * top.k &&
           y - bottom.slope * z >= r * bottom.k;
}

bool all_inside(const Camera& camera, float aspect, const std::vector<Sphere>& spheres, const Window& window,
                float tolerance) {
    return std::all_of(spheres.begin(), spheres.end(),
                       [&](const Sphere& s) { return inside(camera, aspect, s, window, tolerance); });
}

// ------------------------------------------------------------------------------------------------ AutoFrame

void AutoFrame::cancel() {
    mode_ = Mode::Idle;
    released_ = fitRequested_ = lastValid_ = savedValid_ = false;
}

AutoFrame::Goal AutoFrame::sceneGoal(const Camera& camera, const SceneView& scene) const {
    const Window w = make_window(MARGIN, scene.insetLeft, scene.insetRight);
    const Fit f = fit(camera, ZOOM, scene.aspect, scene.envelope, w);
    return {f.focus, f.distance, f.shiftRight, f.shiftUp, ZOOM};
}

AutoFrame::Goal AutoFrame::primaryGoal(const Camera& camera, const SceneView& scene) const {
    // The cube is framed in the part of the viewport the HUD leaves free, at rest as well as while animating
    const Window w = make_window(FIT_MARGIN, scene.insetLeft, scene.insetRight);
    const Fit f = fit(camera, ZOOM, scene.aspect, {scene.primary}, w);
    return {f.focus, f.distance, f.shiftRight, f.shiftUp, ZOOM};
}

// The user's remembered view, expressed relative to the cube for the CURRENT direction: if the camera was not orbited
// it is exactly the remembered position, otherwise the same distance looking at the cube from the new direction.
AutoFrame::Goal AutoFrame::restoreGoal(const Camera& camera, const glm::vec3& primaryCenter) const {
    Goal g;
    g.focus = primaryCenter;
    g.zoom = saved_.Zoom;
    if (same_orientation(camera, saved_.Yaw, saved_.Pitch)) {
        const glm::vec3 v = saved_.Position - primaryCenter;
        g.distance = -glm::dot(v, camera.Front);
        g.shiftRight = glm::dot(v, camera.Right);
        g.shiftUp = glm::dot(v, camera.Up);
    } else {
        g.distance = glm::length(saved_.Position - primaryCenter);
    }
    return g;
}

void AutoFrame::adopt(const Camera& camera, const Goal& goal) {
    focus_ = goal.focus;
    const glm::vec3 v = camera.Position - focus_;
    distance_ = -glm::dot(v, camera.Front);
    right_ = glm::dot(v, camera.Right);
    up_ = glm::dot(v, camera.Up);
    zoom_ = camera.Zoom;
    focusSpeed_ = glm::vec3(0.0f);
    distanceSpeed_ = rightSpeed_ = upSpeed_ = zoomSpeed_ = 0.0f;
}

void AutoFrame::apply(Camera& camera) {
    camera.Position = focus_ - camera.Front * distance_ + camera.Right * right_ + camera.Up * up_;
    camera.Zoom = zoom_;
    lastPosition_ = camera.Position;
    lastYaw_ = camera.Yaw;
    lastPitch_ = camera.Pitch;
    lastZoom_ = camera.Zoom;
    lastValid_ = true;
}

bool AutoFrame::arrived(const Goal& g) const {
    return glm::length(focus_ - g.focus) < MOVE_EPS && std::fabs(distance_ - g.distance) < MOVE_EPS &&
           std::fabs(right_ - g.shiftRight) < MOVE_EPS && std::fabs(up_ - g.shiftUp) < MOVE_EPS &&
           std::fabs(zoom_ - g.zoom) < MOVE_EPS;
}

Camera AutoFrame::persistent(const Camera& live) const {
    if ((mode_ != Mode::Scene && mode_ != Mode::Restore) || released_ || !savedValid_) return live;
    Camera c = live;
    const Goal g = restoreGoal(live, primaryCenter_);
    c.Position = g.focus - live.Front * g.distance + live.Right * g.shiftRight + live.Up * g.shiftUp;
    c.Zoom = g.zoom;
    return c;
}

void AutoFrame::update(Camera& camera, const SceneView& scene, float dt) {
    primaryCenter_ = scene.primary.center;
    dt = std::clamp(dt, 0.0f, 0.25f);

    // 1) Did someone else move the camera since we wrote it?
    if (mode_ != Mode::Idle && !released_ && lastValid_) {
        const bool turned = !same_orientation(camera, lastYaw_, lastPitch_) || scene.viewTransition;
        const bool zoomed = std::fabs(camera.Zoom - lastZoom_) > MOVE_EPS;
        const bool moved = glm::length(camera.Position - lastPosition_) > MOVE_EPS;
        // Orbiting (also the view presets) turns the camera: the framing follows. Zooming or moving it takes control.
        if (zoomed || (moved && !turned)) {
            released_ = true;
            if (mode_ == Mode::Restore || mode_ == Mode::Primary) mode_ = Mode::Idle;
        }
    }

    // 1b) The layout changed (first frame, window shape, HUD columns shown or resized) while the camera is at rest: if
    // the cube is now under the panels, ONE fit puts it in the free region. A camera that already keeps the cube clear
    // is left alone, and afterwards the camera is the user's again (nothing is re-placed continuously).
    const bool layoutChanged = std::fabs(scene.aspect - layoutAspect_) > 1e-3f ||
                               std::fabs(scene.insetLeft - layoutInsetLeft_) > 1e-3f ||
                               std::fabs(scene.insetRight - layoutInsetRight_) > 1e-3f;
    if (layoutChanged) {
        const bool hasHud = scene.insetLeft > 0.0f || scene.insetRight > 0.0f;
        const bool firstHud = hasHud && !hudSeen_;   // the very first time panels are on screen
        if (hasHud) hudSeen_ = true;
        layoutAspect_ = scene.aspect;
        layoutInsetLeft_ = scene.insetLeft;
        layoutInsetRight_ = scene.insetRight;
        if (mode_ == Mode::Idle && !scene.viewTransition &&
            !inside(camera, scene.aspect, scene.primary, make_window(0.0f, scene.insetLeft, scene.insetRight), 0.0f)) {
            if (scene.animating || firstHud) {
                // The first layout with the HUD on screen (or an animation that starts in this very frame): there is no
                // earlier picture to glide from, so the cube is placed in the free region at once and whatever follows
                // glides from there (otherwise the first frames, and the view saved to restore, are under the HUD)
                const Goal g = primaryGoal(camera, scene);
                focus_ = g.focus;
                distance_ = g.distance;
                right_ = g.shiftRight;
                up_ = g.shiftUp;
                zoom_ = g.zoom;
                apply(camera);
                lastValid_ = false;
            } else {
                fitRequested_ = true;
            }
        }
    }

    // 2) Mode changes
    if (scene.animating && mode_ != Mode::Scene) {
        if (mode_ == Mode::Idle || mode_ == Mode::Primary || !savedValid_) {
            saved_ = camera;   // the user's view (only when no earlier one is still waiting to be restored)
            savedValid_ = true;
        }
        mode_ = Mode::Scene;
        released_ = false;
        lastValid_ = false;
        adopt(camera, sceneGoal(camera, scene));
    } else if (!scene.animating && mode_ == Mode::Scene) {
        if (released_) {
            // The user took the camera: leave it, unless the cube is lost
            mode_ = Mode::Idle;
            released_ = false;
            savedValid_ = false;
            if (!inside(camera, scene.aspect, scene.primary, make_window(0.0f))) {
                mode_ = Mode::Primary;
                lastValid_ = false;
                adopt(camera, primaryGoal(camera, scene));
            }
        } else {
            mode_ = Mode::Restore;
        }
    }
    if (fitRequested_) {
        fitRequested_ = false;
        if (mode_ == Mode::Scene && released_) {
            released_ = false;
            lastValid_ = false;
            adopt(camera, sceneGoal(camera, scene));
        } else if (mode_ == Mode::Idle) {
            mode_ = Mode::Primary;
            released_ = false;
            lastValid_ = false;
            adopt(camera, primaryGoal(camera, scene));
        }
    }
    if (mode_ == Mode::Idle || released_) return;

    // 3) Smooth the camera toward the goal of the current mode (for the current direction)
    Goal goal;
    if (mode_ == Mode::Scene)
        goal = sceneGoal(camera, scene);
    else if (mode_ == Mode::Restore) {
        goal = restoreGoal(camera, scene.primary.center);
        // The user's view is only useful if the cube fits in it: breathing that stops half way leaves the pieces apart,
        // and a cube that does not fit at the old distance is framed instead (same direction)
        Camera there = camera;
        there.Position =
            goal.focus - camera.Front * goal.distance + camera.Right * goal.shiftRight + camera.Up * goal.shiftUp;
        there.Zoom = goal.zoom;
        // (the old view must also keep the cube clear of the HUD columns, not just inside the window)
        if (!inside(there, scene.aspect, scene.primary, make_window(0.0f, scene.insetLeft, scene.insetRight), 0.0f))
            goal = primaryGoal(camera, scene);
    } else
        goal = primaryGoal(camera, scene);
    focus_ = smooth_damp(focus_, goal.focus, focusSpeed_, SMOOTH_TIME, dt);
    distance_ = smooth_damp(distance_, goal.distance, distanceSpeed_, SMOOTH_TIME, dt);
    right_ = smooth_damp(right_, goal.shiftRight, rightSpeed_, SMOOTH_TIME, dt);
    up_ = smooth_damp(up_, goal.shiftUp, upSpeed_, SMOOTH_TIME, dt);
    zoom_ = smooth_damp(zoom_, goal.zoom, zoomSpeed_, SMOOTH_TIME, dt);
    if (mode_ != Mode::Scene && arrived(goal)) {
        focus_ = goal.focus;
        distance_ = goal.distance;
        right_ = goal.shiftRight;
        up_ = goal.shiftUp;
        zoom_ = goal.zoom;
        apply(camera);
        mode_ = Mode::Idle;
        savedValid_ = false;
        lastValid_ = false;
        return;
    }
    apply(camera);

    // 4) Safety net: whatever the smooth path did, what is drawn now must be visible (never clip, even if it costs a
    // jump)
    if (mode_ == Mode::Scene && !scene.now.empty() &&
        !all_inside(camera, scene.aspect, scene.now, make_window(0.0f), 0.0f)) {
        ++corrections_;
        const Fit f =
            fit(camera, camera.Zoom, scene.aspect, scene.now, make_window(MARGIN, scene.insetLeft, scene.insetRight));
        focus_ = f.focus;
        distance_ = f.distance;
        right_ = f.shiftRight;
        up_ = f.shiftUp;
        focusSpeed_ = glm::vec3(0.0f);
        distanceSpeed_ = rightSpeed_ = upSpeed_ = 0.0f;
        apply(camera);
    }
}

}   // namespace framing
