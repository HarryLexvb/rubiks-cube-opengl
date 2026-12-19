// Windowless application logic: piece math, lighting, picking, NxN/2x2 model, floor, tutorial, settings, logical state.
// Shared helpers and main(): test_support.h / test_support.cpp. Run one case: cubecore_tests -tc="solver*"
#include "test_support.h"

// ---------------------------------------------------------------------------------------------
TEST_CASE("piece math (cube_math)") {
    begin_case();
    std::mt19937& gen = g_gen;
    using namespace cube_math;
    const float PI2 = glm::half_pi<float>();

    // Translation: the center must include the translation (it used to be dropped when converting mat4 to mat3)
    {
        glm::mat4 m(1.0f);
        glm::vec3 c(1, 2, 3);
        translate(m, c, glm::vec3(10, 20, 30));
        CHECK_MSG(close_to(c, glm::vec3(11, 22, 33)), "translate updates the center");
        CHECK_MSG(is_consistent(m, c, glm::vec3(1, 2, 3)), "translate keeps model and center consistent");
    }
    // 90-degree turn about Z with pivot (5,0,0): (6,0,0) -> (5,1,0)
    {
        glm::mat4 m(1.0f);
        glm::vec3 c(6, 0, 0);
        rotate(m, c, PI2, 2, glm::vec3(5, 0, 0));
        CHECK_MSG(close_to(c, glm::vec3(5, 1, 0)), "rotate uses the given pivot");
        CHECK_MSG(is_consistent(m, c, glm::vec3(6, 0, 0)), "rotate keeps model and center consistent");
    }
    // A piece on the pivot does not move
    {
        glm::mat4 m(1.0f);
        glm::vec3 c(2, 3, 4);
        rotate(m, c, 1.234f, 1, glm::vec3(2, 3, 4));
        CHECK_MSG(close_to(c, glm::vec3(2, 3, 4)), "a piece located at the pivot does not move when rotated");
    }
    // Four quarter turns = identity, with any axis and pivot
    for (int axis = 0; axis < 3; ++axis) {
        glm::mat4 m(1.0f);
        glm::vec3 c(1.5f, -2.0f, 0.7f), c0 = c, pivot(0.3f, 2.0f, -1.0f);
        for (int k = 0; k < 4; ++k) rotate(m, c, PI2, axis, pivot);
        CHECK_MSG(close_to(c, c0), "four quarter turns return the piece to its place");
        CHECK_MSG(close_to(glm::vec3(m * glm::vec4(c0, 1)), c0), "...and so does the matrix");
    }
    // Move-away direction relative to the cube center (which may be offset)
    {
        glm::vec3 cubeCenter(3, -2, 1);
        CHECK_MSG(close_to(zoom_out_direction(cubeCenter, cubeCenter), glm::vec3(0)),
                  "the central piece does not separate");
        CHECK_MSG(close_to(zoom_out_direction(glm::vec3(4.2f, -3.2f, 1.0f), cubeCenter), glm::vec3(1, -1, 0)),
                  "the direction is relative to the cube center, not the origin");
        CHECK_MSG(close_to(zoom_out_direction(glm::vec3(3.004f, -2.0f, 1.0f), cubeCenter), glm::vec3(0)),
                  "numerical noise (smaller than eps) does not count as a direction");
    }
    // Expanding and contracting is reversible
    {
        glm::mat4 m(1.0f);
        glm::vec3 c(1.2f, -1.2f, 0.0f), c0 = c, cubeCenter(0, 0, 0);
        zoomOut(m, c, cubeCenter, 0.5f);
        CHECK_MSG(close_to(c, glm::vec3(1.7f, -1.7f, 0.0f)), "zoomOut moves according to the sign of each axis");
        zoomOut(m, c, cubeCenter, -0.5f);
        CHECK_MSG(close_to(c, c0), "expanding and contracting returns the piece to its place");
    }
    // A layer of 9 pieces turning with the cube offset and expanded
    {
        const float s = 1.2f, e = 0.3f;
        const glm::vec3 D(4.0f, -3.0f, 2.0f);   // cube offset (animation 3)
        auto layer = [&](glm::vec3 pivot, std::vector<glm::vec3>& initial, std::vector<glm::vec3>& final_) {
            for (int i = -1; i <= 1; ++i)
                for (int j = -1; j <= 1; ++j) {
                    glm::vec3 base(i * s, j * s, s);
                    glm::mat4 m(1.0f);
                    glm::vec3 c = base;
                    translate(m, c, D);    // offset cube
                    zoomOut(m, c, D, e);   // expanded
                    initial.push_back(c);
                    rotate(m, c, PI2, 2, pivot);   // turn of the top layer
                    CHECK_MSG(is_consistent(m, c, base),
                              "model and center consistent after offsetting, expanding and turning");
                    final_.push_back(c);
                }
        };
        std::vector<glm::vec3> startPos, endPos;
        layer(D, startPos, endPos);
        CHECK_MSG(same_set(startPos, endPos), "with the pivot at the cube center the layer turns on its own grid");
        std::vector<glm::vec3> startPos2, endPos2;
        layer(glm::vec3(0.0f), startPos2, endPos2);   // the old bug: turning around the global origin
        CHECK_MSG(!same_set(startPos2, endPos2),
                  "turning around the global origin misplaces the layer (confirms the old bug)");
    }
    // Property: after any sequence of operations, model and center remain consistent
    {
        std::uniform_real_distribution<float> u(-2.0f, 2.0f);
        std::uniform_int_distribution<int> op(0, 2), axis(0, 2);
        glm::mat4 m(1.0f);
        glm::vec3 c0(1.2f, 0.0f, -1.2f), c = c0;
        bool good = true;
        for (int k = 0; k < 500 && good; ++k) {
            switch (op(gen)) {
            case 0:
                rotate(m, c, u(gen), axis(gen), glm::vec3(u(gen), u(gen), u(gen)));
                break;
            case 1:
                translate(m, c, glm::vec3(u(gen), u(gen), u(gen)));
                break;
            default:
                zoomOut(m, c, glm::vec3(u(gen), u(gen), u(gen)), u(gen) * 0.1f);
                break;
            }
            good = is_consistent(m, c, c0);
        }
        CHECK_MSG(good, "500 random operations keep model and center consistent");
    }
}

// ---------------------------------------------------------------------------------------------
// Point light (GLM only, no OpenGL): modes, orbit, color and time advance
TEST_CASE("light and shadow maths") {
    begin_case();
    const glm::vec3 center(0.0f), camera(1.0f, 2.0f, 8.0f);
    auto close_to = [](float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; };
    {
        Light l;
        CHECK_MSG(l.on() && l.mode() == Light::Mode::Fix && l.colorIndex() == 0,
                  "light: on, fixed and white by default");
        CHECK_MSG(!l.animated(), "fixed light: does not require continued animation (the application may sleep)");
        CHECK_MSG(close_to(l.color().x, 1.0f) && close_to(l.color().y, 1.0f) && close_to(l.color().z, 1.0f),
                  "light: color 0 is white");
        const glm::vec3 before = l.position(center, camera);
        l.advance(10.0f);
        CHECK_MSG(l.position(center, camera) == before && close_to(l.angle(), 0.0f),
                  "fixed light: time does not move it");
    }
    {   // mode cycle: Fixed -> Flashlight -> Orbit (Manual is tested separately)
        Light l;
        l.nextMode();
        CHECK_MSG(l.mode() == Light::Mode::Flashlight, "light: after Fixed comes Flashlight");
        l.nextMode();
        CHECK_MSG(l.mode() == Light::Mode::Orbit, "light: after Flashlight comes Orbit");
    }
    {   // orbit: constant horizontal radius, bounded height, period 2*pi/speed, animated only if on
        Light l;
        l.nextMode();
        l.nextMode();
        CHECK_MSG(l.mode() == Light::Mode::Orbit && l.animated(), "light in orbit and on: animated");
        bool radiusOk = true, heightOk = true, advances = true;
        glm::vec3 previous = l.position(center, camera);
        for (int i = 0; i < 600; ++i) {
            l.advance(1.0f / 60.0f);
            const glm::vec3 p = l.position(center, camera);
            if (!close_to(std::hypot(p.x, p.z), Light::ORBIT_RADIUS, 1e-3f)) radiusOk = false;
            if (p.y < Light::MID_HEIGHT - Light::HEIGHT_AMPLITUDE - 1e-3f ||
                p.y > Light::MID_HEIGHT + Light::HEIGHT_AMPLITUDE + 1e-3f)
                heightOk = false;
            if (p == previous) advances = false;
            previous = p;
        }
        CHECK_MSG(radiusOk, "orbit: the horizontal distance to the center is always ORBIT_RADIUS");
        CHECK_MSG(heightOk, "orbit: the height stays in [mean - amplitude, mean + amplitude]");
        CHECK_MSG(advances, "orbit: the position changes at every step");
        CHECK_MSG(l.angle() >= 0.0f && l.angle() < Light::TWO_PI, "orbit: the angle stays in [0, 2*pi) after 10 s");
        // a full revolution returns the light to its place
        Light m;
        m.nextMode();
        m.nextMode();
        const glm::vec3 start = m.position(center, camera);
        const int steps = (int)std::lround(Light::TWO_PI / Light::SPEED * 60.0f);
        for (int i = 0; i < steps; ++i) m.advance(1.0f / 60.0f);
        const glm::vec3 endPos = m.position(center, camera);
        CHECK_MSG(glm::length(endPos - start) < 0.15f,
                  "orbit: after one period the light returns (almost) to the starting point");
        // the cube center shifts the whole orbit (translation)
        const glm::vec3 shifted = m.position(glm::vec3(10.0f, 0.0f, -3.0f), camera);
        CHECK_MSG(glm::length((shifted - endPos) - glm::vec3(10.0f, 0.0f, -3.0f)) < 1e-4f,
                  "orbit: it translates with the cube center");
        // off: it is not animated and the angle freezes
        m.toggleOn();
        const float a = m.angle();
        m.advance(5.0f);
        CHECK_MSG(!m.on() && !m.animated() && close_to(m.angle(), a),
                  "light off: it is not animated and the orbit stops");
        m.toggleOn();
        CHECK_MSG(m.on() && m.animated(), "turning it back on resumes the animation");
    }
    {   // flashlight: follows the camera
        Light l;
        l.nextMode();
        const glm::vec3 p1 = l.position(center, glm::vec3(0, 0, 8));
        const glm::vec3 p2 = l.position(center, glm::vec3(3, -1, 5));
        CHECK_MSG(!l.animated() && glm::length((p2 - p1) - glm::vec3(3, -1, -3)) < 1e-5f,
                  "flashlight: follows the camera, with no animation of its own");
    }
    {   // the marker always spins, the color wraps around the palette, the angle does not grow without bound
        Light l;
        const float g0 = l.markerAngle();
        l.advance(0.5f);
        CHECK_MSG(l.markerAngle() > g0, "the light marker spins on itself");
        for (int i = 0; i < 100000; ++i) l.advance(0.1f);
        CHECK_MSG(l.markerAngle() >= 0.0f && l.markerAngle() < Light::TWO_PI, "the marker spin stays in [0, 2*pi)");
        for (int i = 0; i < Light::NUM_COLORS; ++i) l.nextColor();
        CHECK_MSG(l.colorIndex() == 0, "the colors wrap around the palette");
        bool distinct = true;
        for (int i = 0; i < Light::NUM_COLORS; ++i)
            for (int j = i + 1; j < Light::NUM_COLORS; ++j)
                if (Light::paletteColor(i) == Light::paletteColor(j)) distinct = false;
        CHECK_MSG(distinct, "the palette colors are all distinct");
        CHECK_MSG(Light::paletteColor(-1) == Light::paletteColor(Light::NUM_COLORS - 1),
                  "negative color index: wraps around");
    }
    {   // manual mode: moving switches to manual from where it was, respects the limits and the minimum distance
        Light l;   // fixed at (4, 5, 6)
        const glm::vec3 before = l.position(center, camera);
        l.move(glm::vec3(0.0f), center, camera);
        CHECK_MSG(l.mode() == Light::Mode::Manual && glm::length(l.position(center, camera) - before) < 1e-5f,
                  "manual: moving switches to manual WITHOUT jumping position");
        l.move(glm::vec3(1.0f, -2.0f, 0.5f), center, camera);
        CHECK_MSG(glm::length(l.position(center, camera) - (before + glm::vec3(1.0f, -2.0f, 0.5f))) < 1e-5f,
                  "manual: it moves exactly 'delta'");
        l.move(glm::vec3(100.0f, 100.0f, 100.0f), center, camera);
        const glm::vec3 d = l.manualOffset();
        CHECK_MSG(std::fabs(d.x) <= Light::MANUAL_LIMIT + 1e-5f && std::fabs(d.y) <= Light::MANUAL_LIMIT + 1e-5f &&
                      std::fabs(d.z) <= Light::MANUAL_LIMIT + 1e-5f,
                  "manual: it never leaves the cube of +-MANUAL_LIMIT");
        l.move(-l.manualOffset(), center, camera);   // attempt to put it at the cube center
        CHECK_MSG(glm::length(l.manualOffset()) >= Light::MIN_DISTANCE - 1e-4f,
                  "manual: never closer to the center than MIN_DISTANCE (the shadow map needs it)");
        const glm::vec3 p = l.position(glm::vec3(5.0f, 0.0f, 0.0f), camera);
        CHECK_MSG(glm::length((p - glm::vec3(5.0f, 0.0f, 0.0f)) - l.manualOffset()) < 1e-5f,
                  "manual: the position is relative to the cube center");
        // moving from the flashlight starts at the flashlight position
        Light k;
        k.nextMode();   // Flashlight
        const glm::vec3 pk = k.position(center, camera);
        k.move(glm::vec3(0.0f), center, camera);
        CHECK_MSG(k.mode() == Light::Mode::Manual && glm::length(k.position(center, camera) - pk) < 1e-5f,
                  "manual from the flashlight: starts where the flashlight was");
        // full cycle: Fixed -> Flashlight -> Orbit -> Manual -> Fixed
        Light c;
        c.nextMode();
        c.nextMode();
        c.nextMode();
        CHECK_MSG(c.mode() == Light::Mode::Manual && !c.animated(),
                  "cycle: after Orbit comes Manual (with no animation of its own)");
        c.nextMode();
        CHECK_MSG(c.mode() == Light::Mode::Fix, "cycle: after Manual it returns to Fixed");
    }
    {   // two lights: the second starts off, in the opposite orbit and with a cool color; TAB chooses which one the
        // commands apply to
        Lighting il;
        CHECK_MSG(il.light(0).on() && !il.light(1).on() && il.active() == 1,
                  "lighting: only the first light starts on");
        CHECK_MSG(il.light(1).mode() == Light::Mode::Orbit && il.light(1).colorIndex() == 2,
                  "lighting: the second is an orbit and has a cool color");
        CHECK_MSG(il.selection() == 0 && &il.selected() == &il.light(0), "lighting: the first one starts selected");
        il.nextSelection();
        CHECK_MSG(il.selection() == 1 && &il.selected() == &il.light(1), "lighting: TAB selects the second");
        il.selected().toggleOn();
        CHECK_MSG(il.active() == 2 && il.animated(),
                  "lighting: with the second on there are 2 active lights and one animated");
        il.nextSelection();
        CHECK_MSG(il.selection() == 0, "lighting: the selection wraps around");
        // opposite orbits: after a quarter of a second the two lights have moved in opposite directions
        Lighting o;
        o.light(0).nextMode();
        o.light(0).nextMode();   // the first one in orbit too
        o.light(1).toggleOn();
        const float a0 = o.light(0).angle(), b0 = o.light(1).angle();
        o.advance(0.25f);
        const float da = o.light(0).angle() - a0, db = o.light(1).angle() - b0;
        CHECK_MSG(da > 0.0f && db < 0.0f && std::fabs(da + db) < 1e-4f,
                  "lighting: the two orbits turn in opposite directions at equal speed");
        // global options
        CHECK_MSG(il.shadows() && il.bevel() && il.attenuation(),
                  "lighting: shadows, bevel and attenuation start enabled");
        il.toggleShadows();
        il.toggleBevel();
        il.toggleAttenuation();
        CHECK_MSG(!il.shadows() && !il.bevel() && !il.attenuation(), "lighting: B, H and G toggle each option");
        il.toggleShadows();
        CHECK_MSG(il.shadows() && !il.bevel(), "lighting: the options are independent");
        bool outside = false;
        try {
            (void)il.light(2);
        } catch (const std::out_of_range&) { outside = true; }
        CHECK_MSG(outside, "lighting: a light index out of range throws out_of_range");
    }
    {   // cube shadow maps: the chosen face, face culling and the property that must never fail
        // (1) the +X face looks toward +X: a point in front lands at the center and one to the side, outside
        const glm::vec3 light(3.0f, 2.0f, -1.0f);
        const glm::mat4 vx = viewFaceLight(light, 0);
        const glm::vec3 front = glm::vec3(vx * glm::vec4(light + glm::vec3(5.0f, 0.0f, 0.0f), 1.0f));
        CHECK_MSG(std::fabs(front.x) < 1e-4f && std::fabs(front.y) < 1e-4f && front.z < -4.9f,
                  "cube face +X: a point in front ends up on the axis and in front of the camera");
        CHECK_MSG(!sphereSeesFace(vx, light + glm::vec3(-5.0f, 0.0f, 0.0f), 1.0f),
                  "cube face +X: a sphere behind is not seen");
        CHECK_MSG(!sphereSeesFace(vx, light + glm::vec3(1.0f, 8.0f, 0.0f), 1.0f),
                  "cube face +X: a sphere far off to one side is not seen");
        CHECK_MSG(sphereSeesFace(vx, light + glm::vec3(5.0f, 0.0f, 0.0f), 0.5f),
                  "cube face +X: a sphere in front is seen");
        CHECK_MSG(sphereSeesFace(vx, light + glm::vec3(5.0f, 6.0f, 0.0f), 2.0f),
                  "cube face +X: a sphere at the edge with enough radius touches the pyramid");
        CHECK_MSG(sphereSeesFace(vx, light, 1.0f), "cube face: if the light is inside the sphere, all faces see it");
        // (2) property: for ANY light and ANY point of the sphere, the face that corresponds to it (the one of the
        // dominant axis of the light -> point direction) is NOT culled. If it failed, a shadow would be missing
        // somewhere.
        std::mt19937 gen(4242);
        std::uniform_real_distribution<float> u(-1.0f, 1.0f);
        bool neverCulled = true;
        int faces[6] = {0, 0, 0, 0, 0, 0};
        for (int trial = 0; trial < 4000; ++trial) {
            const glm::vec3 sphereCenter(u(gen) * 4.0f, u(gen) * 4.0f, u(gen) * 4.0f);
            const float radius = 0.5f + std::fabs(u(gen)) * 4.0f;
            glm::vec3 l(u(gen) * 14.0f, u(gen) * 14.0f, u(gen) * 14.0f);
            glm::vec3 p;
            do { p = glm::vec3(u(gen), u(gen), u(gen)); } while (glm::length(p) > 1.0f);
            p = sphereCenter + p * radius;
            const glm::vec3 d = p - l;
            const glm::vec3 a = glm::abs(d);
            const int face = (a.x >= a.y && a.x >= a.z) ? (d.x >= 0 ? 0 : 1)
                             : (a.y >= a.z)             ? (d.y >= 0 ? 2 : 3)
                                                        : (d.z >= 0 ? 4 : 5);
            ++faces[face];
            if (!sphereSeesFace(viewFaceLight(l, face), sphereCenter, radius)) neverCulled = false;
        }
        CHECK_MSG(neverCulled,
                  "cube face: culling never removes the face containing a point of the sphere (4000 random cases)");
        CHECK_MSG(faces[0] && faces[1] && faces[2] && faces[3] && faces[4] && faces[5],
                  "cube face: the random test touched all six faces");
        // (3) culling really culls: a cube 7 away from the light is seen by only a few faces
        int seen = 0;
        for (int c = 0; c < 6; ++c)
            if (sphereSeesFace(viewFaceLight(glm::vec3(0.0f, 7.0f, 0.0f), c), glm::vec3(0.0f), 2.2f)) ++seen;
        CHECK_MSG(seen == 1, "cube face: a cube (radius 2.2) 7 units right below the light is seen by only one face");
    }
}

// Mouse picking: ray, touched piece and turn deduced from the drag (GLM only)
TEST_CASE("picking") {
    begin_case();
    const int W = 800, H = 600;
    const glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 8.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)W / (float)H, 0.1f, 100.0f);
    const float step = 1.2f;
    std::vector<glm::vec3> centers;
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; ++j)
            for (int k = -1; k <= 1; ++k) centers.push_back(glm::vec3(i, j, k) * step);
    auto hit = [&](float px, float py) {
        return picking::hit(picking::ray_from_screen(view, proj, px, py, W, H), centers, 0.6f);
    };
    auto turn = [&](const picking::Hit& g, float dx, float dy) {
        return picking::turn_from_drag(g, glm::vec3(0.0f), step, glm::vec2(dx, dy), centers, view, proj, W, H);
    };
    const picking::Hit c = hit(W / 2.0f, H / 2.0f);
    CHECK_MSG(c.has && c.normal == glm::vec3(0.0f, 0.0f, 1.0f), "picking: the screen center touches the +Z face (U)");
    CHECK_MSG(centers[(std::size_t)c.piece] == glm::vec3(0.0f, 0.0f, step),
              "picking: the touched piece is the center of that face");
    CHECK_MSG(!hit(5.0f, 5.0f).has, "picking: a pixel outside the cube touches nothing");
    // Top-center piece (R layer, +Y): dragging left (-X) is R, right is R'
    const picking::Hit up = hit(W / 2.0f, H / 2.0f - 95.0f);
    CHECK_MSG(up.has && centers[(std::size_t)up.piece].y > 0.5f,
              "picking: a point above the center touches the +Y row");
    auto m = turn(up, -60.0f, 0.0f);
    CHECK_MSG(m && *m == cube::Move(cube::Face::R, 1), "picking: drag left on the +Y row = R");
    m = turn(up, 60.0f, 0.0f);
    CHECK_MSG(m && *m == cube::Move(cube::Face::R, 3), "picking: drag right on the +Y row = R'");
    // Right column (F layer, +X): dragging up is F
    const picking::Hit right = hit(W / 2.0f + 95.0f, H / 2.0f);
    m = turn(right, 0.0f, -60.0f);
    CHECK_MSG(m && *m == cube::Move(cube::Face::F, 1), "picking: drag up on the +X column = F");
    m = turn(right, 0.0f, 60.0f);
    CHECK_MSG(m && *m == cube::Move(cube::Face::F, 3), "picking: drag down on the +X column = F'");
    // Middle layer: dragging the center vertically is not a face turn
    CHECK_MSG(!turn(c, 0.0f, -60.0f) && !turn(c, 60.0f, 0.0f), "picking: the middle layer produces no turns");
    CHECK_MSG(!turn(picking::Hit(), 60.0f, 0.0f), "picking: without a hit there is no turn");
    // Bottom row (L layer, -Y): left is L'
    const picking::Hit down = hit(W / 2.0f, H / 2.0f + 95.0f);
    m = turn(down, -60.0f, 0.0f);
    CHECK_MSG(m && *m == cube::Move(cube::Face::L, 3), "picking: drag left on the -Y row = L'");
}

// NxN cube (2..5): geometric model, notation, group properties, optimal 2x2 solver and mouse dragging on inner layers
TEST_CASE("NxN cube model and 2x2 solver") {
    begin_case();
    using namespace cube_n;
    // Pieces and stickers: n^3 pieces, only those on the surface are visible, each color has n^2 stickers
    const int visible[] = {0, 0, 8, 26, 56, 98};
    for (int n = MIN_SIZE; n <= MAX_SIZE; ++n) {
        Cube c(n);
        int vis = 0, perColor[6] = {0, 0, 0, 0, 0, 0};
        for (const Piece& p : c.pieces()) {
            if (p.visible()) ++vis;
            for (int k = 0; k < 6; ++k)
                if (p.color[static_cast<std::size_t>(k)] >= 0) ++perColor[p.color[static_cast<std::size_t>(k)]];
        }
        bool same = true;
        for (int k : perColor)
            if (k != n * n) same = false;
        CHECK_MSG(
            static_cast<int>(c.pieces().size()) == n * n * n && vis == visible[n] && same && c.solved(),
            "NxN cube: n^3 pieces, only those on the surface are visible, n^2 stickers per color and it starts solved");
    }
    CHECK_MSG(Cube(1).n() == MIN_SIZE && Cube(9).n() == MAX_SIZE, "NxN cube: the size is clamped to 2..5");

    // Group properties on all layers of all sizes
    std::mt19937 gen(99);
    bool four = true, halves = true, inverses = true, wholeCube = true, oneLayer = true, invariant = true,
         randomOk = true;
    for (int n = MIN_SIZE; n <= MAX_SIZE; ++n)
        for (int axis = 0; axis < 3; ++axis)
            for (int layer = 0; layer < n; ++layer) {
                Cube c(n);
                for (int i = 0; i < 4; ++i) c.turn(Turn{axis, layer, 1});
                if (!(c == Cube(n))) four = false;
                Cube m(n);
                m.turn(Turn{axis, layer, 2});
                m.turn(Turn{axis, layer, 2});
                if (!(m == Cube(n))) halves = false;
                Cube q(n);
                q.turn(Turn{axis, layer, 1});
                q.turn(Turn{axis, layer, 1}.inverse());
                if (!(q == Cube(n))) inverses = false;
                Cube u(n);
                u.turn(Turn{axis, layer, 1});
                if (u.solved()) oneLayer = false;
                if (u.valid(Turn{axis, layer, 0}) || u.valid(Turn{axis, layer, 4}) || !u.valid(Turn{axis, layer, 3}))
                    invariant = false;
            }
    for (int n = MIN_SIZE; n <= MAX_SIZE; ++n)
        for (int axis = 0; axis < 3; ++axis) {   // turning all layers of an axis = turning the whole cube: it stays
                                                 // "solved" but in another orientation
            Cube c(n);
            for (int layer = 0; layer < n; ++layer) c.turn(Turn{axis, layer, 1});
            if (!c.solved() || c == Cube(n)) wholeCube = false;
        }
    for (int n = MIN_SIZE; n <= MAX_SIZE; ++n)
        for (int trial = 0; trial < 40; ++trial) {
            Cube c(n);
            const std::vector<Turn> scrambleMoves = random_scramble(n, 30, gen);
            for (const Turn& g : scrambleMoves) c.turn(g);
            for (const Piece& p : c.pieces())   // position = orientation * initial position, always
                if (apply_matrix(p.rot, p.pos0) != p.pos) invariant = false;
            for (std::size_t i = scrambleMoves.size(); i-- > 0;) c.turn(scrambleMoves[i].inverse());
            if (!(c == Cube(n)) || !c.solved()) randomOk = false;
        }
    CHECK_MSG(four, "NxN cube: four quarter turns of any layer leave the cube unchanged");
    CHECK_MSG(halves, "NxN cube: two half turns of any layer leave the cube unchanged");
    CHECK_MSG(inverses, "NxN cube: a turn and its inverse cancel out");
    CHECK_MSG(oneLayer, "NxN cube: a quarter turn of a single layer is no longer solved");
    CHECK_MSG(wholeCube,
              "NxN cube: turning all layers of an axis (the whole cube) stays solved but in another orientation");
    CHECK_MSG(
        invariant,
        "NxN cube: a turn with quarters 0 or 4 is not valid and position = orientation * initial position always");
    CHECK_MSG(randomOk, "NxN cube: 40 scrambles of 30 turns per size are undone with the inverses in reverse order");

    // Known orders in the 3x3 (the model has to be a true Rubik group): (R U R' U')^6 = 1 and (R U) has order 105
    {
        const auto sexyMove = parse_notation(3, "R U R' U'");
        const auto ru = parse_notation(3, "R U");
        CHECK_MSG(sexyMove && ru, "NxN cube: the notation of the sequences of known order is interpreted");
        auto repeat = [](const std::vector<Turn>& seq, int times) {
            Cube c(3);
            for (int i = 0; i < times; ++i)
                for (const Turn& g : seq) c.turn(g);
            return c;
        };
        CHECK_MSG(repeat(*sexyMove, 6).solved() && !repeat(*sexyMove, 3).solved() && !repeat(*sexyMove, 2).solved(),
                  "3x3 cube: (R U R' U')^6 is the identity and no smaller power is");
        CHECK_MSG(repeat(*ru, 105).solved() && !repeat(*ru, 35).solved() && !repeat(*ru, 21).solved() &&
                      !repeat(*ru, 15).solved(),
                  "3x3 cube: (R U) has order 105 (the divisors 35, 21 and 15 are not enough)");
    }

    // Notation: the clockwise face is -90 degrees around its outward normal; layer prefix on large sizes
    {
        auto g = [](int n, const char* t) { return turn_of_token(n, t); };
        CHECK_MSG(g(3, "R") && *g(3, "R") == Turn({1, 2, 3}) && *g(3, "R'") == Turn({1, 2, 1}) &&
                      *g(3, "L") == Turn({1, 0, 1}),
                  "notation: R, R' and L of the 3x3");
        CHECK_MSG(*g(3, "U2") == Turn({2, 2, 2}) && *g(3, "F") == Turn({0, 2, 3}) && *g(3, "D") == Turn({2, 0, 1}) &&
                      *g(3, "B") == Turn({0, 0, 1}),
                  "notation: U2, F, D and B of the 3x3");
        CHECK_MSG(*g(4, "2R") == Turn({1, 2, 3}) && *g(4, "3U'") == Turn({2, 1, 1}) && *g(5, "2L") == Turn({1, 1, 1}) &&
                      *g(5, "3F2") == Turn({0, 2, 2}),
                  "notation: the prefix counts layers from the indicated face");
        const char* badTokens[] = {"", "X", "R3", "R''", "RR", "'R", "2", "0R", "R2'", "2 R", "1R3", "Rw"};
        bool rejects = true;
        for (const char* t : badTokens)
            if (g(4, t)) rejects = false;
        CHECK_MSG(rejects, "notation: invalid tokens are rejected");
        CHECK_MSG(!g(2, "3R") && g(2, "2R") && !g(5, "6U") && g(5, "5U"),
                  "notation: the prefix cannot exceed the size");
        CHECK_MSG(!parse_notation(4, "R Q U") && !parse_notation(4, "") && !parse_notation(4, "   ") &&
                      parse_notation(4, "R U R' U2 2R")->size() == 5,
                  "notation: all or nothing and empty sequences are rejected");
        bool roundTrip = true;
        for (int n = MIN_SIZE; n <= MAX_SIZE; ++n)
            for (int axis = 0; axis < 3; ++axis)
                for (int layer = 0; layer < n; ++layer)
                    for (int q = 1; q <= 3; ++q) {
                        const Turn original{axis, layer, q};
                        const auto back = turn_of_token(n, to_notation(n, original));
                        if (!back || !(*back == original)) roundTrip = false;
                    }
        CHECK_MSG(roundTrip, "notation: to_notation and turn_of_token are inverses for all turns of all sizes");
    }

    // 2x2 solver: the breadth-first search reproduces the KNOWN depth distribution (3,674,160 positions, diameter 11)
    {
        const solver2x2::Table& t = solver2x2::table();
        const std::uint32_t expectedCount[12] = {1,     9,      54,     321,     1847,   9992,
                                                 50136, 227536, 870072, 1887748, 623800, 2644};
        bool distribution = t.max == 11;
        for (int d = 0; d < 12; ++d)
            if (t.perDepth[static_cast<std::size_t>(d)] != expectedCount[d]) distribution = false;
        CHECK_MSG(
            t.reached == 3674160 && distribution && solver2x2::is_ready(),
            "2x2 solver: 3,674,160 positions, diameter 11 and the distribution by depth matches the published one");
        bool solves = true, allShortEnough = true, brevity = true;
        std::size_t maxLength = 0;
        for (int trial = 0; trial < 1500; ++trial) {
            Cube c(2);
            for (const Turn& g : random_scramble(2, 4 + trial % 40, gen)) c.turn(g);
            const auto sol = solver2x2::solve(c);
            if (!sol) {
                solves = false;
                continue;
            }
            maxLength = std::max(maxLength, sol->size());
            if (sol->size() > 11) allShortEnough = false;
            for (const Turn& g : *sol) c.turn(g);
            if (!c.solved()) solves = false;
        }
        for (int trial = 0; trial < 300;
             ++trial) {   // optimal: never needs more turns than those of the scramble (up to 4)
            const int k = 1 + trial % 4;
            Cube c(2);
            for (const Turn& g : random_scramble(2, k, gen)) c.turn(g);
            const auto sol = solver2x2::solve(c);
            if (!sol || static_cast<int>(sol->size()) > k) brevity = false;
        }
        CHECK_MSG(solves, "2x2 solver: 1500 random scrambles (with all six faces) are solved with physical face turns");
        CHECK_MSG(allShortEnough && maxLength >= 9,
                  "2x2 solver: no solution exceeds 11 turns and long scrambles reach 9 or more");
        CHECK_MSG(brevity, "2x2 solver: the solution is never longer than a scramble of up to 4 turns (it is optimal)");
        Cube r(2);
        const auto emptyResult = solver2x2::solve(r);
        for (int layer = 0; layer < 2; ++layer) r.turn(Turn{1, layer, 1});   // whole cube turned: it is already solved
        const auto emptyResultRotated = solver2x2::solve(r);
        CHECK_MSG(emptyResult && emptyResult->empty() && emptyResultRotated && emptyResultRotated->empty(),
                  "2x2 solver: a solved cube (also turned as a whole) needs no turns");
        CHECK_MSG(!solver2x2::solve(Cube(3)) && !solver2x2::solve(Cube(4)), "2x2 solver: only valid for the 2x2");
    }

    // Mouse dragging on inner layers: the axis and direction come from the screen, the layer from the touched piece
    {
        const int W = 800, H = 600;
        const glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 8.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::mat4 proj =
            glm::perspective(glm::radians(45.0f), static_cast<float>(W) / static_cast<float>(H), 0.1f, 100.0f);
        bool right = true, up = true, noDrag = true, hits = true;
        for (int n : {2, 4, 5}) {
            const Cube cube(n);
            const float step = 3.6f / static_cast<float>(n);
            std::vector<glm::vec3> centers;
            std::vector<int> pos;   // index in the model
            for (std::size_t i = 0; i < cube.pieces().size(); ++i)
                if (cube.pieces()[i].visible()) {
                    const Vec& v = cube.pieces()[i].pos0;
                    centers.push_back(
                        glm::vec3(static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])) *
                        (step * 0.5f));
                    pos.push_back(static_cast<int>(i));
                }
            // piece of the top face (+Z) in column 1 (x) and row n-2 (y)
            const int cx = 1, cy = n - 2;
            int target = -1;
            for (std::size_t k = 0; k < pos.size(); ++k) {
                const Vec& v = cube.pieces()[static_cast<std::size_t>(pos[k])].pos0;
                if (v[0] == Cube::coordinate(n, cx) && v[1] == Cube::coordinate(n, cy) && v[2] == n - 1)
                    target = static_cast<int>(k);
            }
            if (target < 0) {
                hits = false;
                continue;
            }
            const glm::vec3 over = centers[static_cast<std::size_t>(target)] + glm::vec3(0.0f, 0.0f, step * 0.5f);
            const glm::vec2 px = picking::to_screen(view, proj, over, W, H);
            const picking::Ray r = picking::ray_from_screen(view, proj, px.x, px.y, W, H);
            const picking::Hit g = picking::hit(r, centers, step * 0.5f);
            if (!g.has || g.piece != target || g.normal.z < 0.5f) {
                hits = false;
                continue;
            }
            const auto rightDrag = picking::any_layer_turn_from_drag(g, glm::vec3(0.0f), step, n,
                                                                     glm::vec2(40.0f, 0.0f), centers, view, proj, W, H);
            const auto upDrag = picking::any_layer_turn_from_drag(g, glm::vec3(0.0f), step, n, glm::vec2(0.0f, -40.0f),
                                                                  centers, view, proj, W, H);
            // dragging right on the top face moves the sticker toward +X: it turns the layer (Y axis, that of row cy)
            // +90 degrees
            if (!rightDrag || rightDrag->axis != 1 || rightDrag->layer != cy || rightDrag->quarters != 1) right = false;
            // dragging up the screen moves the sticker toward +Y: it turns the layer (X axis, that of column cx) -90
            // degrees
            if (!upDrag || upDrag->axis != 0 || upDrag->layer != cx || upDrag->quarters != 3) up = false;
            if (picking::any_layer_turn_from_drag(g, glm::vec3(0.0f), step, n, glm::vec2(0.0f, 0.0f), centers, view,
                                                  proj, W, H))
                noDrag = false;
        }
        CHECK_MSG(hits, "NxN drag: the ray from the top sticker touches that piece (2x2, 4x4 and 5x5)");
        CHECK_MSG(right, "NxN drag: right on the top face turns the piece's Y layer, +90 degrees (2x2, 4x4, 5x5)");
        CHECK_MSG(up, "NxN drag: up turns the piece's X layer, -90 degrees (2x2, 4x4, 5x5)");
        CHECK_MSG(noDrag, "NxN drag: without movement there is no turn");
    }
}

// Floor height: drops instantly, rises smoothly and never ends up above what is allowed
TEST_CASE("floor height") {
    begin_case();
    CHECK_MSG(ground::target(-1.0f) == ground::BASE && ground::target(-2.2f) == ground::BASE,
              "floor: with the cube in place (lowest point ~ -2.24) the floor stays at its normal height");
    CHECK_MSG(std::fabs(ground::target(-6.0f) - (-6.0f - ground::MARGIN)) < 1e-6f,
              "floor: if a cube drops to -6 the target ends up MARGIN below");
    CHECK_MSG(ground::update(ground::BASE, -9.0f, 0.016f) == -9.0f && ground::update(-3.0f, -3.0f, 0.016f) == -3.0f,
              "floor: drops instantly (not even one frame of penetration)");
    float h = -9.0f, previous = h;
    bool monotonic = true, noOvershoot = true;
    int frames = 0;
    while (h < ground::BASE && frames < 600) {
        h = ground::update(h, ground::BASE, 1.0f / 60.0f);
        if (h < previous) monotonic = false;
        if (h > ground::BASE + 1e-6f) noOvershoot = false;
        previous = h;
        ++frames;
    }
    CHECK_MSG(monotonic && noOvershoot && h == ground::BASE && frames > 20 && frames < 240,
              "floor: rises smoothly (monotonic, no overshoot) and reaches its normal height in a few seconds");
    CHECK_MSG(ground::update(-5.0f, ground::BASE, 0.0f) == -5.0f, "floor: with no elapsed time it does not move");
    // Property: whatever happens to the lowest point of the cubes, the floor never ends up above the target (minY -
    // MARGIN) or its normal height
    std::mt19937 gen(77);
    std::uniform_real_distribution<float> u(-12.0f, 3.0f), dtD(0.0f, 0.1f);
    float height = ground::BASE;
    bool neverPenetrates = true;
    for (int i = 0; i < 100000; ++i) {
        const float minY = (i % 50 == 0) ? u(gen) : -2.24f;   // abrupt jumps from time to time
        height = ground::update(height, ground::target(minY), dtD(gen));
        if (height > ground::target(minY) + 1e-5f || height > ground::BASE + 1e-6f) neverPenetrates = false;
    }
    CHECK_MSG(neverPenetrates,
              "floor: in 100000 steps with abrupt jumps it never ends up above the target or its normal height");
}

// Key help table and guided tutorial (pure logic: phases, timers, events, key coverage)
TEST_CASE("tutorial logic and key table drift") {
    begin_case();
    using namespace guide;
    // Help table: no empty fields, contiguous categories and unique visible keys
    bool complete = true, contiguous = true, unique = true;
    std::vector<std::string> categories, shown;
    for (const auto& a : SHORTCUTS) {
        if (!a.category[0] || !a.key[0] || !a.text[0]) complete = false;
        if (categories.empty() || categories.back() != a.category) {
            if (std::find(categories.begin(), categories.end(), a.category) != categories.end()) contiguous = false;
            categories.emplace_back(a.category);
        }
        if (std::find(shown.begin(), shown.end(), a.key) != shown.end()) unique = false;
        shown.emplace_back(a.key);
    }
    CHECK_MSG(NUM_SHORTCUTS >= 40 && complete && contiguous && unique,
              "key help: complete table, with contiguous categories and no repeated rows");

    // GLFW name (suffix of GLFW_KEY_*) of each key the tutorial uses, to check that the table documents it
    auto name = [](int t) -> std::string {
        if (t >= 'A' && t <= 'Z') return std::string(1, static_cast<char>(t));
        if (t >= '0' && t <= '9') return std::string(1, static_cast<char>(t));
        switch (t) {
        case k::SPACE:
            return "SPACE";
        case k::EQUAL:
            return "EQUAL";
        case k::MINUS:
            return "MINUS";
        case k::TAB:
            return "TAB";
        case k::SHIFT_LEFT:
            return "LEFT_SHIFT";
        case k::SHIFT_RIGHT:
            return "RIGHT_SHIFT";
        case k::ESC:
            return "ESCAPE";
        case k::RIGHT:
            return "RIGHT";
        case k::LEFT:
            return "LEFT";
        case k::UP:
            return "UP";
        case k::DOWN:
            return "DOWN";
        case k::F1:
            return "F1";
        case k::F2:
            return "F2";
        case k::F3:
            return "F3";
        case k::F12:
            return "F12";
        default:
            return "?";
        }
    };
    auto documented = [&](const std::string& n) {
        for (const auto& i : SHORTCUTS) {
            std::string c = std::string(",") + i.codes + ",";
            if (c.find("," + n + ",") != std::string::npos) return true;
        }
        return false;
    };
    const std::vector<Step>& allSteps = steps();
    bool keysOk = true, demosOk = true, structure = true;
    std::vector<std::size_t> perChapter(chapters().size(), 0);
    for (const Step& p : allSteps) {
        if (p.chapter < 0 || p.chapter >= static_cast<int>(chapters().size())) {
            structure = false;
            continue;
        }
        ++perChapter[static_cast<std::size_t>(p.chapter)];
        if (!p.title[0] || !p.text[0]) structure = false;
        if (p.cond == Condition::Key) {
            if (p.key == 0 || p.keys.empty()) structure = false;
            if (!documented(name(p.key)) || (p.key2 && !documented(name(p.key2)))) keysOk = false;
            if (p.keyUntil > 0)
                for (int t = p.key; t <= p.keyUntil; ++t)
                    if (!documented(name(t))) keysOk = false;
        }
        if (p.cond == Condition::Event && (p.event == Event::None || p.keys.empty())) structure = false;
        for (const Action& a : p.demo) {
            if (a.delay < 0.0f || a.delay > p.durationDemo) demosOk = false;
            if ((a.type == Action::Type::Key || a.type == Action::Type::Keep) && !documented(name(a.key)))
                demosOk = false;
            if (a.type == Action::Type::Keep && a.sec <= 0.0f) demosOk = false;
            if (a.type == Action::Type::Notation && !a.text[0]) demosOk = false;
        }
    }
    bool allWithSteps = true;
    for (std::size_t c : perChapter)
        if (c == 0) allWithSteps = false;
    CHECK_MSG(allSteps.size() >= 40 && structure && allWithSteps,
              "tutorial: at least 40 steps, all with title and text, and every chapter has steps");
    CHECK_MSG(keysOk, "tutorial: every key the tutorial teaches is documented in the help table");
    CHECK_MSG(demosOk,
              "tutorial: the demonstrations use documented keys, with valid timings and within the step duration");
    // all keys of the table of turns, lights, appearance, etc. are taught in some step (nothing documented is left
    // without a tutorial except screen/mouse ones)
    const char* noStep[] = {"C",         "KP_ADD",     "KP_SUBTRACT", "ESCAPE", "ENTER", "KP_ENTER",
                            "BACKSPACE", "LEFT_SHIFT", "RIGHT_SHIFT", "HOME"};   // alternatives or menu keys that
                                                                                 // have no step of their own
    // (HOME = "Fit view", the same as the button of the Animations panel; the animations are not part of the tutorial)
    bool allTaught = true;
    for (const auto& i : SHORTCUTS) {
        std::string codes = i.codes;
        std::size_t startPos = 0;
        while (startPos <= codes.size() && !codes.empty()) {
            std::size_t endPos = codes.find(',', startPos);
            if (endPos == std::string::npos) endPos = codes.size();
            const std::string c = codes.substr(startPos, endPos - startPos);
            startPos = endPos + 1;
            bool exceptionCase = false;
            for (const char* e : noStep)
                if (c == e) exceptionCase = true;
            if (exceptionCase) continue;
            bool taught = false;
            for (const Step& p : allSteps) {
                if (p.cond != Condition::Key) continue;
                if (name(p.key) == c || (p.key2 && name(p.key2) == c)) taught = true;
                if (p.keyUntil > 0 && c.size() == 1 && c[0] >= '0' + (p.key - '0') &&
                    c[0] <= '0' + (p.keyUntil - '0') && c[0] >= '0' && c[0] <= '9')
                    taught = true;
                for (const Action& a : p.demo)
                    if ((a.type == Action::Type::Key || a.type == Action::Type::Keep) && name(a.key) == c)
                        taught = true;
            }
            if (!taught) {
                allTaught = false;
                std::printf("  key without a tutorial step: %s\n", c.c_str());
            }
        }
    }
    CHECK_MSG(allTaught, "tutorial: every key in the help table is taught or demonstrated in some step");

    // Anti-drift: EVERY key that the input code handles (GLFW_KEY_*) is documented in the table. If someone adds a key
    // and forgets to document it, this test fails. The input code is spread over these files of src/app.
#ifdef CUBE_APP_DIR_STR
    {
        const char* const inputSources[] = {"keyboard.cpp", "mouse_input.cpp", "camera_keys.cpp", "main_loop.cpp",
                                            "verify.cpp"};
        std::vector<std::string> used;
        bool readable = true;
        const std::string pref = "GLFW_KEY_";
        for (const char* file : inputSources) {
            std::ifstream f(fs::path(CUBE_APP_DIR_STR) / file, std::ios::binary);
            readable = readable && static_cast<bool>(f);
            std::string source((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            for (std::size_t pos = source.find(pref); pos != std::string::npos; pos = source.find(pref, pos + 1)) {
                std::size_t endPos = pos + pref.size();
                while (endPos < source.size() &&
                       (std::isupper(static_cast<unsigned char>(source[endPos])) ||
                        std::isdigit(static_cast<unsigned char>(source[endPos])) || source[endPos] == '_'))
                    ++endPos;
                const std::string n = source.substr(pos + pref.size(), endPos - pos - pref.size());
                if (!n.empty() && std::find(used.begin(), used.end(), n) == used.end()) used.push_back(n);
            }
        }
        bool allKeys = !used.empty();
        for (const std::string& n : used)
            if (!documented(n)) {
                allKeys = false;
                std::printf("  input key not documented in key_help.h: GLFW_KEY_%s\n", n.c_str());
            }
        CHECK_MSG(readable && used.size() >= 40 && allKeys,
                  "key help: all the keys the input code handles are documented in the table");
    }
#endif

    // Chapter filter: the sum of the chapters is the complete tutorial
    {
        Tutorial t;
        std::size_t sum = 0;
        for (int c = 0; c < static_cast<int>(chapters().size()); ++c) {
            t.start(c);
            sum += t.total();
            t.quit();
        }
        t.start(-1);
        CHECK_MSG(sum == t.total() && t.total() == allSteps.size() && t.active() && t.index() == 0,
                  "tutorial: the chapters add up to the complete tutorial");
        t.start(99);
        CHECK_MSG(!t.active() && t.total() == 0, "tutorial: a chapter that does not exist does not start");
    }

    // State machine with simulated time
    auto advanceUntil = [](Tutorial& t, Tutorial::Phase f, bool spare = true, float limit = 60.0f) {
        float time = 0.0f;
        while (t.phase() != f && time < limit) {
            t.advance(0.05f, spare);
            time += 0.05f;
        }
        return t.phase() == f;
    };
    {
        Tutorial t;
        t.start(0);
        t.advance(0.01f, true);
        CHECK_MSG(t.phase() == Tutorial::Phase::Preparing && t.takePreparation() == 0,
                  "tutorial: it starts by preparing the scene, without requesting anything yet");
        // a busy scene blocks the preparation
        for (int i = 0; i < 100; ++i) t.advance(0.05f, false);
        CHECK_MSG(t.phase() == Tutorial::Phase::Preparing && t.takePreparation() == 0,
                  "tutorial: with the cube busy it neither prepares nor demonstrates");
        t.advance(0.3f, true);
        const unsigned prep = t.takePreparation();
        CHECK_MSG((prep & P_BASE) && (prep & P_CUBE_SOLVED) && (prep & P_SIZE_3) && t.takePreparation() == 0,
                  "tutorial: the preparation is requested only once and always includes the base");
        CHECK_MSG(advanceUntil(t, Tutorial::Phase::Demonstrating),
                  "tutorial: after preparing it moves on to demonstrating");
        // informational step: no actions; practicing = waiting for the button
        CHECK_MSG(advanceUntil(t, Tutorial::Phase::Practicing) && t.step()->cond == Condition::Button,
                  "tutorial: an informational step reaches 'practice' and waits for the button");
        CHECK_MSG(!t.key(k::Q, 0) && !t.event(Event::Zoom),
                  "tutorial: an informational step is not completed with keys");
        t.next();
        CHECK_MSG(t.index() == 1 && t.phase() == Tutorial::Phase::Preparing,
                  "tutorial: Next moves to step 2 and prepares again");
        t.previous();
        CHECK_MSG(t.index() == 0, "tutorial: Previous goes back to the first one");
        t.previous();
        CHECK_MSG(t.index() == 0 && t.phase() == Tutorial::Phase::Preparing,
                  "tutorial: Previous on the first one restarts it");
    }
    {   // key step (Q): demonstration with its delay, the user's key only counts in 'practice'
        Tutorial t;
        t.start(0);
        while (t.index() < 2) t.next();   // step 2 = key Q
        const Step* p = t.step();
        CHECK_MSG(p && p->cond == Condition::Key && p->key == k::Q, "tutorial: step 3 is the one for the Q key");
        CHECK_MSG(advanceUntil(t, Tutorial::Phase::Demonstrating), "tutorial: it reaches the demonstration");
        t.takePreparation();
        t.takeActions();
        t.advance(0.1f, true);
        CHECK_MSG(t.takeActions().empty(), "tutorial: the demonstration action waits for its delay");
        CHECK_MSG(!t.key(k::Q, 0), "tutorial: the user's key does not count during the demonstration");
        std::vector<Action> done;
        for (int i = 0; i < 40 && t.phase() == Tutorial::Phase::Demonstrating; ++i) {
            t.advance(0.05f, true);
            for (const Action& a : t.takeActions()) done.push_back(a);
        }
        CHECK_MSG(done.size() == 1 && done[0].type == Action::Type::Key && done[0].key == k::Q &&
                      t.phase() == Tutorial::Phase::Practicing,
                  "tutorial: the demonstration presses the Q key once and then it is the user's turn");
        CHECK_MSG(!t.key(k::W, 0) && t.phase() == Tutorial::Phase::Practicing,
                  "tutorial: another key does not complete the step");
        CHECK_MSG(t.key(k::Q, 0) && t.phase() == Tutorial::Phase::Done, "tutorial: the right key completes the step");
        CHECK_MSG(!t.key(k::Q, 0), "tutorial: once completed, another key press does not count");
        for (int i = 0; i < 20; ++i) t.advance(0.05f, true);
        CHECK_MSG(t.index() == 2, "tutorial: it does not advance to the next step before the congratulation");
        for (int i = 0; i < 20; ++i) t.advance(0.05f, true);
        CHECK_MSG(t.index() == 3 && t.phase() == Tutorial::Phase::Preparing,
                  "tutorial: after the congratulation it moves on to the next step by itself");
        t.repeatDemo();
        CHECK_MSG(t.index() == 3 && t.phase() == Tutorial::Phase::Preparing,
                  "tutorial: repeating the demonstration restarts the same step");
    }
    {   // modifiers, key range, numeric keypad and events
        Tutorial t;
        t.start(0);
        auto goTo = [&](const char* title) {
            t.start(0);
            for (int i = 0; i < 200 && std::string(t.step()->title) != title; ++i) t.next();
            return std::string(t.step()->title) == title;
        };
        CHECK_MSG(goTo("Undo: Ctrl + Z") && advanceUntil(t, Tutorial::Phase::Practicing),
                  "tutorial: it reaches the undo step");
        CHECK_MSG(!t.key(k::Z, 0) && t.key(k::Z, k::CTRL_MOD), "tutorial: Ctrl + Z is only completed with Ctrl held");
        CHECK_MSG(goTo("Turn a layer with the mouse") && advanceUntil(t, Tutorial::Phase::Practicing),
                  "tutorial: it reaches the mouse step");
        CHECK_MSG(!t.event(Event::Zoom) && !t.key(k::Q, 0) && t.event(Event::MouseTurn),
                  "tutorial: the mouse turn is only completed by its event");
        t.start(1);
        while (std::string(t.step()->title) != "Speed: + and -") t.next();
        CHECK_MSG(advanceUntil(t, Tutorial::Phase::Practicing) && t.key(k::KP_ADD, 0),
                  "tutorial: the + of the numeric keypad counts the same as the one on the letter row");
        t.start(1);
        while (std::string(t.step()->title) != "Speed: + and -") t.next();
        CHECK_MSG(advanceUntil(t, Tutorial::Phase::Practicing) && t.key(k::MINUS, 0),
                  "tutorial: the - also completes the speed step");
        t.start(2);
        while (std::string(t.step()->title) != "Preset views: 4 5 6 7") t.next();
        CHECK_MSG(advanceUntil(t, Tutorial::Phase::Practicing) && !t.key(k::N3, 0) && !t.key(k::N8, 0) &&
                      t.key(k::N6, 0),
                  "tutorial: the views accept any key from 4 to 7");
        t.start(0);
        while (std::string(t.step()->title) != "Type a sequence") t.next();
        CHECK_MSG(advanceUntil(t, Tutorial::Phase::Practicing) && t.event(Event::NotationExecuted),
                  "tutorial: executing a notation completes its step");
    }
    {   // full walkthrough: each step is completed with its key or event and the end is reached; preparations and
        // actions come out right
        Tutorial t;
        t.start(-1);
        std::size_t stepsDone = 0, actionsSeen = 0, preparations = 0;
        bool scrambledBeforeS = false;
        for (int iter = 0; iter < 200000 && !t.finished(); ++iter) {
            t.advance(0.05f, true);
            actionsSeen += t.takeActions().size();
            const unsigned prep = t.takePreparation();
            if (prep) {
                ++preparations;
                if (t.step() && std::string(t.step()->title) == "Step by step: S" && (prep & P_CUBE_SCRAMBLED))
                    scrambledBeforeS = true;
            }
            if (t.phase() != Tutorial::Phase::Practicing) continue;
            const Step* p = t.step();
            ++stepsDone;
            if (p->cond == Condition::Key) {
                if (!t.key(p->key, p->mods)) {
                    CHECK_MSG(false, "tutorial: the expected key completes its step");
                    break;
                }
            } else if (p->cond == Condition::Event) {
                if (!t.event(p->event)) {
                    CHECK_MSG(false, "tutorial: the expected event completes its step");
                    break;
                }
            } else
                t.next();
        }
        CHECK_MSG(t.finished() && stepsDone == steps().size(),
                  "tutorial: the full walkthrough goes through all the steps and finishes");
        CHECK_MSG(
            actionsSeen > 60 && preparations >= steps().size() && scrambledBeforeS,
            "tutorial: the demonstrations and preparations are emitted (the step-by-step asks for the scrambled cube)");
        CHECK_MSG(t.step() == nullptr && t.progress() == 1.0f,
                  "tutorial: when finished there is no step and the progress is 1");
        t.previous();
        CHECK_MSG(t.active() && !t.finished() && t.index() == t.total() - 1,
                  "tutorial: from the end you can go back to the last step");
        t.quit();
        CHECK_MSG(!t.active() && t.step() == nullptr && t.takeActions().empty(),
                  "tutorial: quitting leaves it inactive");
    }
    {   // preparation after the demonstration (solve: the demo solves it and it must be scrambled again before
        // practicing)
        Tutorial t;
        t.start(1);
        while (std::string(t.step()->title) != "Solve: Z or C") t.next();
        unsigned after = 0;
        for (int i = 0; i < 400 && t.phase() != Tutorial::Phase::Practicing; ++i) {
            t.advance(0.05f, true);
            const unsigned prep = t.takePreparation();
            if (t.phase() == Tutorial::Phase::Demonstrating && prep) after = prep;
            t.takeActions();
        }
        CHECK_MSG(t.phase() == Tutorial::Phase::Practicing && (after & P_CUBE_SCRAMBLED),
                  "tutorial: after the solve demonstration the cube is scrambled again before practicing");
    }
}

// Saved settings (settings.startPos): round trip, limits and tolerance to damaged files
TEST_CASE("settings persistence") {
    begin_case();
    const fs::path& work = g_work;
    SavedSettings a;
    a.shading.ambient = 0.3f;
    a.shading.diffuse = 1.25f;
    a.shading.specular = 0.8f;
    a.shading.brightness = 96.0f;
    a.shading.exposure = 1.5f;
    a.shading.tonemap = false;
    a.shading.shadowsSoft = false;
    a.shadows = false;
    a.bevel = true;
    a.attenuation = false;
    a.speed = 9;
    a.hud = false;
    a.size = 4;
    a.hasCamera = true;
    a.camX = 1.5f;
    a.camY = -2.0f;
    a.camZ = 7.25f;
    a.yaw = -80.0f;
    a.pitch = 12.0f;
    a.zoom = 30.0f;
    const SavedSettings b = parse_settings(serialize_settings(a));
    CHECK_MSG(b.shading.ambient == 0.3f && b.shading.diffuse == 1.25f && b.shading.brightness == 96.0f &&
                  b.shading.exposure == 1.5f && !b.shading.tonemap && !b.shading.shadowsSoft,
              "settings: the shading survives saving and loading");
    CHECK_MSG(!b.shadows && b.bevel && !b.attenuation && b.speed == 9 && !b.hud,
              "settings: options, speed and HUD survive");
    CHECK_MSG(b.size == 4 && parse_settings("size=9\n").size == 5 && parse_settings("size=0\n").size == 2 &&
                  parse_settings("size=abc\n").size == 3 && parse_settings("").size == 3,
              "settings: the cube size is saved, clamped to 2..5 and defaults to 3");
    CHECK_MSG(b.hasCamera && b.camX == 1.5f && b.camY == -2.0f && b.camZ == 7.25f && b.yaw == -80.0f &&
                  b.pitch == 12.0f && b.zoom == 30.0f,
              "settings: the camera survives");
    const fs::path f = work / "settings_test.startPos";
    CHECK_MSG(save_settings(f, a) && load_settings(f).speed == 9, "settings: round trip through a file");
    CHECK_MSG(!load_settings(work / "does_not_exist.startPos").hasCamera,
              "settings: a file that does not exist gives the default values");
    const SavedSettings m = parse_settings(
        "ambient=abc\ndiffuse=99\nbrightness=-5\ngarbage\n=3\nspeed=nan\npitch=1000\nzoom=5\n# comment\n");
    CHECK_MSG(m.shading.ambient == 0.45f, "settings: a non-numeric value is discarded");
    CHECK_MSG(m.shading.diffuse == 2.0f && m.shading.brightness == 2.0f, "settings: values are clamped");
    CHECK_MSG(m.speed == 15 && !m.hasCamera, "settings: NaN and an incomplete camera are ignored");
    const SavedSettings c = parse_settings("cam_x=0\ncam_y=0\ncam_z=8\nyaw=-90\npitch=1000\nzoom=500\n");
    CHECK_MSG(c.hasCamera && c.pitch == 89.0f && c.zoom == 45.0f, "settings: the camera pitch and zoom are clamped");
    CHECK_MSG(c.shading.tonemap && c.shadows, "settings: what is not specified keeps its default value");
    // Appearance: reflection, sky, corners, skin and bloom (round trip, limits and default values)
    SavedSettings e;
    e.shading.reflection = 0.6f;
    e.shading.sky = false;
    e.shading.corners = 0.3f;
    e.shading.skin = 2;
    e.shading.bloom = 0.9f;
    const SavedSettings e2 = parse_settings(serialize_settings(e));
    CHECK_MSG(e2.shading.reflection == 0.6f && !e2.shading.sky && e2.shading.corners == 0.3f && e2.shading.skin == 2 &&
                  e2.shading.bloom == 0.9f,
              "settings: the appearance (reflection, sky, corners, skin, bloom) survives");
    const SavedSettings e3 = parse_settings("reflection=9\ncorners=-2\nskin=99\nbloom=50\n");
    CHECK_MSG(e3.shading.reflection == 1.0f && e3.shading.corners == 0.0f &&
                  e3.shading.skin == Lighting::NUM_SKINS - 1 && e3.shading.bloom == 1.5f,
              "settings: the appearance is clamped");
    const SavedSettings e4 = parse_settings("skin=-3\n");
    CHECK_MSG(e4.shading.skin == 0 && e4.shading.sky && e4.shading.reflection == 0.35f && e4.shading.corners == 0.15f &&
                  e4.shading.bloom == 0.35f,
              "settings: a negative skin is clamped and the rest keep their default values");
    Lighting il;
    for (int i = 0; i < Lighting::NUM_SKINS; ++i) il.nextSkin();
    CHECK_MSG(il.settings().skin == 0, "settings: nextSkin wraps around completely");
    il.toggleBloom();
    CHECK_MSG(il.settings().bloom == 0.0f, "settings: toggleBloom turns the bloom off");
    il.toggleBloom();
    CHECK_MSG(il.settings().bloom == 0.35f, "settings: toggleBloom turns it back on");
}

TEST_CASE("logical state, typed moves and solver cycle") {
    begin_case();
    const std::string R = solved_cube();
    std::mt19937& gen = g_gen;
    using cube::CubeState;
    using cube::Face;
    using cube::Move;

    // --- Move: strict parser, unique notation, inverses ---
    const char* validInputs[] = {"U", "U'", "U2", "R", "R'", "R2", "F", "F'", "F2",
                                 "D", "D'", "D2", "L", "L'", "L2", "B", "B'", "B2"};
    for (const char* t : validInputs) {
        auto m = Move::parse(t);
        CHECK_MSG(m.has_value() && m->notation() == t, (std::string("notation round trip: ") + t).c_str());
        CHECK_MSG(m && m->inverse().inverse() == *m, "the inverse of the inverse is the same move");
    }
    const char* invalidInputs[] = {"", "X", "R3", "R'2", "RR", "r", " R", "R ", "R2'", "U0", "2", "'", "UU"};
    for (const char* t : invalidInputs)
        CHECK_MSG(!Move::parse(t).has_value(), (std::string("rejects: '") + t + "'").c_str());
    CHECK_MSG(!Move::parse(std::string_view("R\0", 2)).has_value(), "rejects R followed by NUL");
    CHECK_MSG(Move::parse("R'")->quarters == 3 && Move::parse("R2")->quarters == 2 && Move::parse("R")->quarters == 1,
              "typed quarter turns");
    bool threw = false;
    try {
        Move m(Face::R, 0);
        (void)m;
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK_MSG(threw, "Move(face, 0) throws invalid_argument");
    threw = false;
    try {
        Move m(Face::R, 4);
        (void)m;
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK_MSG(threw, "Move(face, 4) throws invalid_argument");
    CHECK_MSG(!cube::parse_sequence({"R", "U", "Z"}).has_value(),
              "a sequence with an invalid move is rejected as a whole");
    CHECK_MSG(cube::to_notation(*cube::parse_sequence({"R", "U'", "F2"})) ==
                  std::vector<std::string>({"R", "U'", "F2"}),
              "sequence: round trip");

    // --- Solved state, identity and double turn ---
    CubeState s0;
    CHECK_MSG(s0.solved() && s0.legal() && s0.facelets() == R, "the initial state is the solved cube");
    for (const char* t : validInputs) {
        Move m = *Move::parse(t);
        CubeState s;
        s.apply(m);
        CHECK_MSG(s.generation() == 1, "each move increments the generation by exactly 1");
        CHECK_MSG(s.legal(), "a legal turn gives a legal state");
        CHECK_MSG(s.facelets() == to_cube_not({t}),
                  (std::string("equivalence with the previous model for ") + t).c_str());
        s.apply(m.inverse());
        CHECK_MSG(s.solved() && s.facelets() == R && s.generation() == 2, "a move followed by its inverse: identity");
    }
    for (int c = 0; c < 6; ++c) {
        CubeState a, b;
        a.apply(Move(static_cast<Face>(c), 2));
        b.apply(Move(static_cast<Face>(c), 1));
        b.apply(Move(static_cast<Face>(c), 1));
        CHECK_MSG(a == b, "X2 is equivalent to X X");
        for (int k = 0; k < 4; ++k) a.apply(Move(static_cast<Face>(c), 1));
        CHECK_MSG(a == b, "four quarter turns do not change the state");
    }

    // --- Equivalence with the previous model on deterministic and random sequences ---
    {
        const std::vector<std::string> fixed = {"R", "U",  "R'", "U'", "F", "D2", "L'",
                                                "B", "U2", "F'", "R2", "D", "L",  "B'"};
        CubeState s;
        s.apply(*cube::parse_sequence(fixed));
        CHECK_MSG(s.facelets() == to_cube_not(fixed), "fixed sequence: same as the sticker model");
        CHECK_MSG(s.generation() == fixed.size(), "the generation counts the applied moves");
    }
    std::uniform_int_distribution<int> dc(0, 5), dq(1, 3), dl(1, 40);
    for (int trial = 0; trial < 200; ++trial) {
        std::vector<Move> moves;
        const int n = dl(gen);
        for (int i = 0; i < n; ++i) moves.emplace_back(static_cast<Face>(dc(gen)), dq(gen));
        CubeState s;
        s.apply(moves);
        CHECK_MSG(s.legal(), "a random sequence gives a legal state");
        CHECK_MSG(s.facelets() == to_cube_not(cube::to_notation(moves)), "random sequence: same as the sticker model");
        // inverse of the whole sequence
        for (size_t i = moves.size(); i-- > 0;) s.apply(moves[i].inverse());
        CHECK_MSG(s.solved(), "applying the inverse sequence returns to solved");
        // serialization: facelets -> state -> facelets
        CubeState t;
        t.apply(moves);
        auto readBack = CubeState::from_facelets(t.facelets());
        CHECK_MSG(readBack.has_value() && *readBack == t, "from_facelets(facelets()) reproduces the state");
    }

    // --- from_facelets rejects impossible configurations ---
    CHECK_MSG(CubeState::from_facelets(R).has_value(), "the solved cube is a valid input");
    CHECK_MSG(!CubeState::from_facelets(R.substr(0, 53)).has_value(), "53 characters: rejected");
    CHECK_MSG(!CubeState::from_facelets(R + "U").has_value(), "55 characters: rejected");
    {
        std::string x = R;
        x[0] = 'X';
        CHECK_MSG(!CubeState::from_facelets(x).has_value(), "foreign character: rejected");
    }
    {
        std::string x = R;
        x[0] = 'R';
        CHECK_MSG(!CubeState::from_facelets(x).has_value(), "wrong color count: rejected");
    }
    {
        std::string x = R;
        std::swap(x[4], x[13]);
        CHECK_MSG(!CubeState::from_facelets(x).has_value(), "swapped centers: rejected");
    }
    {
        std::string x = R;
        std::swap(x[8], x[9]);
        CHECK_MSG(!CubeState::from_facelets(x).has_value(), "swapped corner stickers: rejected");
    }

    // --- Full cycle with the solver: scramble -> snapshot -> solution -> solved state ---
    for (int trial = 0; trial < 5; ++trial) {
        CubeState s;
        std::vector<std::string> scrambleMoves = scramble(20);
        s.apply(*cube::parse_sequence(scrambleMoves));
        const CubeState snapshot = s;   // what is sent to the solver
        SolveResult r = solve_cube(snapshot.facelets());
        CHECK_MSG(r.status == SolutionStatus::Success, "the solver solves the state snapshot");
        auto sol = cube::parse_sequence(r.moves);
        CHECK_MSG(sol.has_value(), "the solver solution is parsed with the strict parser");
        if (!sol) continue;
        CHECK_MSG(r.typed_moves.size() == r.moves.size() && r.typed_moves == *sol,
                  "'typed_moves' (typed) matches 'moves' (text) exactly");
        CHECK_MSG(cube::to_notation(r.typed_moves) == r.moves, "serializing 'typed_moves' reproduces the solver text");
        CubeState target = snapshot;
        target.apply(*sol);
        CHECK_MSG(target.solved(), "applying the solution to the SAME snapshot solves the cube");
        // a result computed for another snapshot does NOT solve a state that changed afterwards (stale result)
        CubeState differentState = snapshot;
        differentState.apply(Move(Face::R, 1));
        differentState.apply(*sol);
        CHECK_MSG(
            !differentState.solved(),
            "applying the solution to a different state does not solve it (that is why the generation is compared)");
        CHECK_MSG(differentState.generation() != snapshot.generation(),
                  "the generation distinguishes a stale snapshot");
    }
    {
        SolveResult r = solve_cube(CubeState().facelets());
        CHECK_MSG(r.status == SolutionStatus::Solved, "the solved state is reported as Solved");
        CHECK_MSG(r.typed_moves.empty() && r.moves.empty(), "Solved: no moves");
    }
    // facelets() allocates memory (toFaceCube): with a failure at ANY allocation it either throws std::bad_alloc
    // without leaving leaks, or returns exactly the right string; never a partial or corrupt string.
    {
        CubeState s;
        s.apply(*cube::parse_sequence(scramble(15)));
        cc_inject_failure(0);
        const std::string expectedString = s.facelets();
        const long base = cc_live_allocations();
        const long attempts0 = cc_allocation_attempts();
        (void)s.facelets();
        const long allocations = cc_allocation_attempts() - attempts0;
        CHECK_MSG(allocations >= 1, "facelets() makes at least one allocation (there is something to inject)");
        bool throwsOrCorrect = true, noLeaks = true;
        int thrown = 0;
        for (long k = 1; k <= allocations; ++k) {
            cc_inject_failure(k);
            try {
                if (s.facelets() != expectedString) throwsOrCorrect = false;
            } catch (const std::bad_alloc&) { ++thrown; } catch (...) {
                throwsOrCorrect = false;
            }
            cc_inject_failure(0);
            if (cc_live_allocations() != base) noLeaks = false;
        }
        cc_inject_failure(0);
        CHECK_MSG(thrown >= 1, "an allocation failure in facelets() shows up as std::bad_alloc");
        CHECK_MSG(throwsOrCorrect,
                  "facelets() with an allocation failure: bad_alloc or correct result, never a corrupt string");
        CHECK_MSG(noLeaks, "facelets() with an allocation failure leaves no live allocations");
        CHECK_MSG(s.facelets() == expectedString, "after the failures, facelets() gives the correct string again");
    }
}
