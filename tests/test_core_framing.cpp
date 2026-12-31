// Camera framing without a window: the placement comes from the bounds of the scene (not from a hand-tuned zoom) and
// AutoFrame drives the camera smoothly and gives the user's view back. Everything is checked in the camera's own
// projection (planes, field of view, aspect, window), never by "it did not crash".
// Shared helpers and main(): test_support.h / test_support.cpp. Run one case: cubecore_tests -tc="camera*"
#include "test_support.h"

#include <cmath>

namespace {

framing::Window hud_window(float insetLeft = 0.0f) {
    return framing::make_window(framing::AutoFrame::MARGIN, insetLeft);
}

// Spheres like the snake's envelope (x 0..30, y -10..10), centered on the cube
std::vector<framing::Sphere> snake_like() {
    std::vector<framing::Sphere> v;
    for (float x : {0.0f, 30.0f})
        for (float y : {-10.0f, 0.0f, 10.0f}) v.push_back({glm::vec3(x, y, 0.0f), 2.8f});
    return v;
}

// One simulated session: a camera, the framing and the scene it is shown, advanced at 60 steps per second
struct FrameRun {
    Camera camera{glm::vec3(0.0f, 0.0f, 8.0f)};
    framing::AutoFrame autoFrame;
    framing::SceneView view;
    float worstStep = 0.0f;
    int missesPrimary = 0;
    FrameRun() {
        view.envelope = snake_like();
        view.primary = {glm::vec3(0.0f), 2.8f};
        view.now = {view.primary};   // at the start of an animation only the cube is spread out
        view.aspect = 1100.0f / 720.0f;
    }
    void stop() {
        view.animating = false;
        view.now = {view.primary};
    }
    void step(float seconds) {
        const int steps = static_cast<int>(std::lround(seconds * 60.0f));
        for (int i = 0; i < steps; ++i) {
            const glm::vec3 before = camera.Position;
            autoFrame.update(camera, view, 1.0f / 60.0f);
            worstStep = std::max(worstStep, glm::length(camera.Position - before));
            if (!framing::inside(camera, view.aspect, view.primary, framing::make_window(0.0f), 0.0f)) ++missesPrimary;
        }
    }
};

// The glide ends within a hair of its goal, and the goal touches the margin: allow 0.15 world units of numerical slack
constexpr float SLACK = -0.15f;

bool same_pose(const Camera& a, const Camera& b) {
    return glm::length(a.Position - b.Position) < 2e-3f && std::fabs(a.Yaw - b.Yaw) < 1e-3f &&
           std::fabs(a.Pitch - b.Pitch) < 1e-3f && std::fabs(a.Zoom - b.Zoom) < 2e-3f;
}

}   // namespace

TEST_CASE("camera framing (fit)") {
    begin_case();
    std::mt19937& gen = g_gen;
    using namespace framing;
    const auto frand = [&gen](float a, float b) { return std::uniform_real_distribution<float>(a, b)(gen); };

    // Every sphere ends up inside the window and between the planes, for any direction, field of view, aspect, margin
    // and HUD inset; and it is the CLOSEST such placement (a camera 1% nearer loses something)
    {
        int outside = 0, loose = 0;
        for (int k = 0; k < 400; ++k) {
            Camera cam(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), frand(-180.0f, 180.0f), frand(-85.0f, 85.0f));
            cam.Zoom = frand(15.0f, 45.0f);
            const float aspect = frand(0.6f, 2.6f);
            const Window w = make_window(frand(0.0f, 0.12f), frand(0.0f, 0.4f), frand(0.0f, 0.2f));
            std::vector<Sphere> spheres;
            const int n = 1 + static_cast<int>(frand(0.0f, 12.0f));
            for (int i = 0; i < n; ++i)
                spheres.push_back({glm::vec3(frand(-20, 20), frand(-20, 20), frand(-20, 20)), frand(0.5f, 3.0f)});
            const Fit f = fit(cam, cam.Zoom, aspect, spheres, w);
            cam.Position = f.position(cam);
            if (!f.withinFarPlane) continue;   // a scene wider than the far plane allows is reported, not framed
            if (!all_inside(cam, aspect, spheres, w, -1e-3f)) ++outside;
            Camera nearer = cam;
            nearer.Position += cam.Front * (0.01f * f.distance + 0.01f);
            if (all_inside(nearer, aspect, spheres, w, 0.0f)) ++loose;
        }
        CHECK_MSG(outside == 0, "fit: every sphere is inside the window and the planes (400 random scenes)");
        CHECK_MSG(loose == 0, "fit: it is the closest placement (not an arbitrary zoom-out)");
    }
    // A HUD at the left or a larger margin needs a farther camera; a wider window frames closer
    {
        Camera cam(glm::vec3(0.0f, 0.0f, 8.0f));
        const std::vector<Sphere> s = snake_like();
        const float a = 1100.0f / 720.0f;
        const float d0 = fit(cam, 45.0f, a, s, make_window(0.05f, 0.0f)).distance;
        const float d1 = fit(cam, 45.0f, a, s, make_window(0.05f, 0.3f)).distance;
        const float d2 = fit(cam, 45.0f, a, s, make_window(0.12f, 0.3f)).distance;
        const float d3 = fit(cam, 45.0f, 1920.0f / 1040.0f, s, make_window(0.05f, 0.18f)).distance;
        CHECK_MSG(d0 < d1 && d1 < d2, "fit: a HUD at the left and a larger margin need a farther camera");
        CHECK_MSG(d3 < d1, "fit: a wider maximized window with a relatively smaller HUD frames closer");
        CHECK_MSG(fit(cam, 45.0f, a, s, make_window(0.05f, 0.3f)).withinFarPlane,
                  "fit: the whole snake fits before the far plane");
    }
    // The scene leaves the HUD column free: its projection starts to the right of the inset
    {
        Camera cam(glm::vec3(0.0f, 0.0f, 8.0f));
        const std::vector<Sphere> s = snake_like();
        const float a = 1100.0f / 720.0f;
        cam.Position = fit(cam, 45.0f, a, s, hud_window(0.3f)).position(cam);
        float leftmost = 1e9f;
        for (const Sphere& sp : s) {
            const glm::vec3 v = sp.center - cam.Position;
            const float z = glm::dot(v, cam.Front), x = glm::dot(v, cam.Right);
            const float t = std::tan(glm::radians(cam.Zoom) * 0.5f) * a;
            leftmost = std::min(leftmost, (x - sp.radius) / (z * t));
        }
        CHECK_MSG(leftmost >= -1.0f + 2.0f * 0.3f - 0.02f, "fit: nothing is projected under the HUD column");
    }
    // Near plane: pushed away only as far as the scene allows; never closer than the default, never past the cap
    {
        const Camera far(glm::vec3(0.0f, 0.0f, 50.0f));
        CHECK_MSG(near_plane(far, {Sphere{glm::vec3(0.0f), 3.0f}}) == MAX_NEAR, "near plane: far scene -> capped");
        CHECK_MSG(near_plane(far, {Sphere{glm::vec3(0.0f, 0.0f, 49.0f), 3.0f}}) == NEAR_PLANE,
                  "near plane: camera inside the scene bounds -> default");
        const float mid = near_plane(Camera(glm::vec3(0.0f, 0.0f, 8.0f)), {Sphere{glm::vec3(0.0f), 3.0f}});
        CHECK_MSG(std::fabs(mid - 2.5f) < 1e-4f, "near plane: half the distance to the closest point");
    }
}

TEST_CASE("camera auto framing (AutoFrame)") {
    begin_case();
    using namespace framing;
    const Camera user(glm::vec3(0.0f, 0.0f, 8.0f));

    // Start, settle, stop: frames the whole animation smoothly and gives the user's view back exactly
    {
        FrameRun r;
        r.view.insetLeft = 0.3f;
        r.step(0.1f);   // at rest, the first frame with the HUD on screen places the cube clear of it at once
        r.worstStep = 0.0f;
        const Camera start = r.camera;   // the view the animation starts from (the user's, already clear of the HUD)
        r.view.animating = true;
        r.step(0.5f);
        CHECK_MSG(r.autoFrame.busy() && r.autoFrame.engaged(), "auto framing: engaged when the animation starts");
        const float halfway = glm::length(r.camera.Position - start.Position);
        r.step(3.0f);
        CHECK_MSG(all_inside(r.camera, r.view.aspect, r.view.envelope, hud_window(0.3f), SLACK),
                  "auto framing: the whole animation (envelope) is inside the margin and clear of the HUD");
        CHECK_MSG(r.camera.Zoom == doctest::Approx(45.0f), "auto framing: the widest field of view");
        CHECK_MSG(r.missesPrimary == 0, "auto framing: the cube never leaves the view, not even in the first frames");
        const float travel = glm::length(r.camera.Position - start.Position);
        CHECK_MSG(travel > 20.0f && r.worstStep < 0.06f * travel,
                  "auto framing: a smooth glide (no frame moves more than 6% of the whole way)");
        CHECK_MSG(halfway < travel, "auto framing: still moving after half a second");
        CHECK_MSG(r.autoFrame.corrections() == 0, "auto framing: the safety net never had to correct the glide");
        CHECK_MSG(same_pose(r.autoFrame.persistent(r.camera), start),
                  "auto framing: the camera to save as preference is the user's, never the framing camera");

        r.stop();
        r.step(0.4f);
        CHECK_MSG(r.autoFrame.busy() && !r.autoFrame.engaged(), "auto framing: restoring after the animation stops");
        r.step(3.5f);
        CHECK_MSG(!r.autoFrame.busy() && same_pose(r.camera, start),
                  "auto framing: the view the animation started from comes back exactly");
        CHECK_MSG(inside(r.camera, r.view.aspect, r.view.primary, make_window(0.0f, 0.3f), 0.0f),
                  "auto framing: the restored view keeps the cube clear of the HUD column");
        CHECK_MSG(same_pose(r.autoFrame.persistent(r.camera), r.camera),
                  "auto framing: idle -> the preference is the live camera");
        CHECK_MSG(r.missesPrimary == 0, "auto framing: the cube stays visible while the view comes back");
    }
    // An application that starts with the animation already running (--animation) and the HUD appearing in the same
    // frame: the cube is placed clear of the HUD at once, so not even the first frames of the glide are under the
    // panels
    {
        FrameRun r;
        r.view.animating = true;
        r.view.insetLeft = 0.38f;
        int under = 0;
        for (int i = 0; i < 240; ++i) {
            r.step(1.0f / 60.0f);
            if (!inside(r.camera, r.view.aspect, r.view.primary, make_window(0.0f, 0.38f), 0.0f)) ++under;
        }
        CHECK_MSG(under == 0, "auto framing: an animation that starts with the HUD is never under the panels");
        CHECK_MSG(r.autoFrame.corrections() == 0, "auto framing: ...and needed no correction");
    }
    // A user view that is already clear of a (narrow) HUD column comes back EXACTLY
    {
        FrameRun r;
        r.view.animating = true;
        r.view.insetLeft = 0.1f;
        r.step(3.0f);
        r.stop();
        r.step(4.0f);
        CHECK_MSG(!r.autoFrame.busy() && same_pose(r.camera, user),
                  "auto framing: the user's view (position, direction, field of view) is restored exactly");
    }
    // Fit view of the cube at rest keeps it clear of the HUD columns, with the real layout of the initial and
    // the maximized window, and without a HUD; it never fights a manual camera afterwards
    {
        struct Layout {
            const char* name;
            float aspect, left, right;
        };
        const Layout layouts[] = {{"initial 1100x720, HUD 38%", 1100.0f / 720.0f, 0.38f, 0.0f},
                                  {"maximized 1920x1040, HUD 25%", 1920.0f / 1040.0f, 0.25f, 0.0f},
                                  {"HUD both sides", 1100.0f / 720.0f, 0.3f, 0.2f},
                                  {"no HUD", 1100.0f / 720.0f, 0.0f, 0.0f}};
        for (const Layout& l : layouts) {
            FrameRun r;
            r.view.animating = false;
            r.view.aspect = l.aspect;
            r.view.insetLeft = l.left;
            r.view.insetRight = l.right;
            r.step(0.1f);   // first frame with this layout: the centred cube is under the column -> one fit
            r.step(4.0f);
            const std::string label = std::string("rest / ") + l.name;
            CHECK_MESSAGE(!r.autoFrame.busy(), label << ": the fit finished");
            CHECK_MESSAGE(inside(r.camera, r.view.aspect, r.view.primary, make_window(0.0f, l.left, l.right), 0.0f),
                          label << ": the cube is clear of the HUD columns");
            const Camera arrived = r.camera;
            r.step(2.0f);
            CHECK_MESSAGE(same_pose(r.camera, arrived), label << ": no continuous re-placing after arriving");
            // manual control: the user moves the camera (cube under the HUD again): nothing fights it
            r.camera.Position += r.camera.Right * 0.8f;
            const Camera manual = r.camera;
            r.step(2.0f);
            CHECK_MESSAGE(same_pose(r.camera, manual), label << ": a manual camera is left alone");
            // Fit view explicit
            r.autoFrame.requestFit();
            r.step(4.0f);
            CHECK_MESSAGE(inside(r.camera, r.view.aspect, r.view.primary, make_window(0.0f, l.left, l.right), 0.0f),
                          label << ": Fit view puts the cube in the free region");
            // resizing the window (or showing the panels again) re-checks once
            r.view.aspect = l.aspect * 0.7f;
            r.step(4.0f);
            CHECK_MESSAGE(inside(r.camera, r.view.aspect, r.view.primary, make_window(0.0f, l.left, l.right), 0.0f),
                          label << ": after resizing the cube is still clear of the HUD");
            CHECK_MESSAGE(r.autoFrame.corrections() == 0, label << ": no correction needed");
        }
        // A camera that already keeps the cube clear is not touched when the layout changes
        FrameRun r;
        r.camera.Position = glm::vec3(0.0f, 0.0f, 25.0f);
        r.view.insetLeft = 0.3f;
        const Camera far = r.camera;
        r.step(3.0f);
        CHECK_MSG(same_pose(r.camera, far), "rest: a view that is already clear of the HUD is left exactly as it is");
    }
    // Orbiting (mouse, arrows, auto orbit) keeps everything framed and keeps the orbit's direction afterwards
    {
        FrameRun r;
        r.view.animating = true;
        r.step(3.0f);
        bool released = false;
        for (int i = 0; i < 180; ++i) {   // 3 s of orbit at 40 degrees per second
            r.camera.SetAngles(r.camera.Yaw + 40.0f / 60.0f, r.camera.Pitch + 0.1f);
            r.camera.Position += glm::vec3(0.4f, 0.0f, 0.0f);   // the orbit code moves it around ITS pivot
            r.step(1.0f / 60.0f);
            released = released || !r.autoFrame.engaged();
            CHECK_MESSAGE(all_inside(r.camera, r.view.aspect, r.view.now, make_window(0.0f), 0.0f),
                          "auto framing: what is drawn stays visible while orbiting");
        }
        CHECK_MSG(!released, "auto framing: orbiting does not release the framing");
        r.step(2.0f);
        CHECK_MSG(all_inside(r.camera, r.view.aspect, r.view.envelope, hud_window(0.0f), SLACK),
                  "auto framing: after an orbit of 120 degrees everything is still framed");
        CHECK_MSG(r.autoFrame.corrections() == 0, "auto framing: following the orbit needed no correction");
        const float yaw = r.camera.Yaw, pitch = r.camera.Pitch;
        r.stop();
        r.step(4.0f);
        CHECK_MSG(std::fabs(r.camera.Yaw - yaw) < 1e-3f && std::fabs(r.camera.Pitch - pitch) < 1e-3f,
                  "auto framing: the direction chosen by the orbit is kept after the animation");
        CHECK_MSG(std::fabs(glm::length(r.camera.Position - r.view.primary.center) - glm::length(user.Position)) <
                      2e-3f,
                  "auto framing: ...at the user's former distance from the cube");
        CHECK_MSG(glm::dot(r.camera.Front, glm::normalize(r.view.primary.center - r.camera.Position)) > 0.9999f,
                  "auto framing: ...looking at the cube");
    }
    // A preset view (keys 4..7) turns the camera too
    {
        FrameRun r;
        r.view.animating = true;
        r.step(3.0f);
        r.view.viewTransition = true;
        for (int i = 0; i < 36; ++i) {   // 0.6 s turning to the top view
            r.camera.SetAngles(r.camera.Yaw, r.camera.Pitch + 89.0f / 36.0f);
            r.step(1.0f / 60.0f);
        }
        r.view.viewTransition = false;
        r.step(2.0f);
        CHECK_MSG(r.autoFrame.engaged() &&
                      all_inside(r.camera, r.view.aspect, r.view.envelope, hud_window(0.0f), SLACK),
                  "auto framing: a preset view keeps the animation framed");
    }
    // Moving or zooming by hand takes the camera: the framing lets go and does not fight; Fit view takes it back
    {
        FrameRun r;
        r.view.animating = true;
        r.step(3.0f);
        const Camera framed = r.camera;
        r.camera.Position += r.camera.Right * 2.0f;   // Shift + arrow: sideways
        const Camera manual = r.camera;
        r.step(1.0f);
        CHECK_MSG(r.autoFrame.released() && !r.autoFrame.busy(), "auto framing: panning by hand releases the framing");
        CHECK_MSG(same_pose(r.camera, manual), "auto framing: a released camera stays exactly where the user put it");
        CHECK_MSG(same_pose(r.autoFrame.persistent(r.camera), r.camera),
                  "auto framing: the user's own camera is what gets saved");
        r.autoFrame.requestFit();
        r.step(3.0f);
        CHECK_MSG(r.autoFrame.engaged() && glm::length(r.camera.Position - framed.Position) < 0.05f,
                  "auto framing: Fit view re-engages and returns to the framed pose");
        r.camera.Zoom = 20.0f;   // wheel
        r.step(0.5f);
        CHECK_MSG(r.autoFrame.released(), "auto framing: zooming by hand releases the framing too");
        // stop while released: the camera is left alone because the cube is still in view
        r.camera = user;
        r.stop();
        r.step(2.0f);
        CHECK_MSG(!r.autoFrame.busy() && same_pose(r.camera, user),
                  "auto framing: stopping with a camera the user took leaves it untouched");
    }
    // ...but a cube the user left out of view is brought back when the animation stops
    {
        FrameRun r;
        r.view.animating = true;
        r.step(2.0f);
        r.camera.Position += r.camera.Right * 200.0f;
        r.step(0.2f);
        r.stop();
        r.step(4.0f);
        CHECK_MSG(inside(r.camera, r.view.aspect, r.view.primary, make_window(0.0f), 0.0f),
                  "auto framing: if the user left the cube out of view, stopping brings it back");
    }
    // Starting again before the view came back keeps the ORIGINAL user view (quick 1, 1, 1 presses)
    {
        FrameRun r;
        for (int k = 0; k < 4; ++k) {
            r.view.animating = true;
            r.step(0.7f);
            r.stop();
            r.step(0.3f);
        }
        r.step(5.0f);
        CHECK_MSG(same_pose(r.camera, user), "auto framing: repeated start/stop ends at the user's original view");
        CHECK_MSG(r.missesPrimary == 0, "auto framing: the cube stays visible during repeated start/stop");
    }
    // Resizing the window and hiding the HUD while it runs: the framing follows
    {
        FrameRun r;
        r.view.animating = true;
        r.view.insetLeft = 0.3f;
        r.step(3.0f);
        r.view.aspect = 1920.0f / 1040.0f;
        r.view.insetLeft = 0.18f;
        r.step(3.0f);
        CHECK_MSG(all_inside(r.camera, r.view.aspect, r.view.envelope, hud_window(0.18f), SLACK),
                  "auto framing: after maximizing the animation is framed for the new window");
        r.view.insetLeft = 0.0f;   // F2: HUD hidden
        r.step(3.0f);
        CHECK_MSG(all_inside(r.camera, r.view.aspect, r.view.envelope, hud_window(0.0f), SLACK),
                  "auto framing: hiding the HUD frames the whole window");
        r.view.aspect = 0.8f;   // a tall window
        r.step(3.0f);
        CHECK_MSG(all_inside(r.camera, r.view.aspect, r.view.envelope, hud_window(0.0f), SLACK),
                  "auto framing: a tall window is framed too");
    }
    // Fit view at rest frames the cube from the current direction without touching anything else
    {
        FrameRun r;
        r.camera.SetAngles(-50.0f, 25.0f);
        r.camera.Position = r.view.primary.center - r.camera.Front * 30.0f;   // the user zoomed far out
        r.camera.Zoom = 12.0f;
        const float yaw = r.camera.Yaw, pitch = r.camera.Pitch;
        r.autoFrame.requestFit();
        r.step(4.0f);
        CHECK_MSG(!r.autoFrame.busy() && std::fabs(r.camera.Yaw - yaw) < 1e-3f &&
                      std::fabs(r.camera.Pitch - pitch) < 1e-3f,
                  "fit view: arrives and keeps the direction");
        CHECK_MSG(inside(r.camera, r.view.aspect, r.view.primary, make_window(AutoFrame::FIT_MARGIN * 0.9f), 0.0f) &&
                      r.camera.Zoom == doctest::Approx(45.0f),
                  "fit view: the cube is framed with margin");
    }
    // cancel(): the camera was replaced from outside (leaving the tutorial): nothing is "restored" over it
    {
        FrameRun r;
        r.view.animating = true;
        r.step(2.0f);
        r.autoFrame.cancel();
        r.camera = user;
        r.stop();
        r.step(2.0f);
        CHECK_MSG(!r.autoFrame.busy() && same_pose(r.camera, user), "auto framing: cancel() forgets everything");
    }
}
