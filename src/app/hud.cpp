// HUD with Dear ImGui (see hud.h).
#include "hud.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include "controller.h"
#include "controller_n.h"
#include "guide_ui.h"

namespace {

const ImVec4 COLOR_OK(0.4f, 1.0f, 0.5f, 1.0f);
const ImVec4 COLOR_BUSY(1.0f, 0.8f, 0.3f, 1.0f);

constexpr ImGuiWindowFlags PANEL_FLAGS = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove;   // fixed layout
constexpr float BASE_WIDTH = 1100.0f, BASE_HEIGHT = 720.0f;   // the window the interface was designed for
constexpr float MAX_SCALE = 1.8f;

float g_scale = 1.0f;   // interface scale of the frame being built (the HUD is a single instance)
float px(float v) { return std::round(v * g_scale); }   // a size designed at 1100x720, scaled

void selectorSize(const HudState& e, HudRequests& requests) {
    ImGui::TextUnformatted("Size:");
    for (int t = 2; t <= 5; ++t) {
        ImGui::SameLine();
        char et[8];
        std::snprintf(et, sizeof(et), "%dx%d", t, t);
        if (ImGui::RadioButton(et, e.size == t) && e.size != t) requests.size = t;
    }
}

// "Moves: N" and the stopwatch (same for the 3x3 controller and the NxN one)
template <class Controller> void movesAndTime(const Controller& c) {
    ImGui::Text("Moves: %d", c.movesMade());
    const float t = c.timeStopwatch();
    ImGui::SameLine(px(170));
    ImGui::Text("Time: %d:%05.2f", (int)(t / 60.0f), t - 60.0f * (int)(t / 60.0f));
    if (c.stopwatchActive()) {
        ImGui::SameLine();
        ImGui::TextColored(COLOR_OK, "*");
    }
}

// Undo / Redo buttons; "Reset" is handled by the caller through 'reset'
template <class Controller, class Reset> void undoRedoReset(Controller& c, Reset reset) {
    if (ImGui::Button("Undo")) c.undo();
    ImGui::SameLine();
    if (ImGui::Button("Redo")) c.redo();
    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        if (c.idle()) reset();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("Ctrl+Z / Ctrl+Y");
}

// Notation box, speed slider and footer
template <class Controller>
void notationSpeedFooter(Controller& c, char* notation, std::size_t notationSize, const char* hint, const HudState& e,
                         HudRequests& requests) {
    ImGui::SetNextItemWidth(px(170));
    const bool enter = ImGui::InputText("##notation", notation, notationSize, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Run") || enter) {
        if (c.runNotation(notation)) {
            notation[0] = '\0';
            requests.notation = true;
        }
    }
    ImGui::TextDisabled("%s", hint);

    float factor = 15.0f / (float)c.speed();
    ImGui::SetNextItemWidth(px(170));
    if (ImGui::SliderFloat("Speed", &factor, 0.33f, 3.75f, "x%.2f")) c.setSpeed((int)std::lround(15.0f / factor));
    ImGui::Text("%.0f fps", e.fps);
    ImGui::SameLine(px(170));
    ImGui::TextDisabled("F1 help  F2 hide");
}

bool lightingSliders(Lighting::Settings& a) {
    bool change = false;
    change |= ImGui::SliderFloat("Ambient", &a.ambient, 0.0f, 1.0f);
    change |= ImGui::SliderFloat("Diffuse", &a.diffuse, 0.0f, 2.0f);
    change |= ImGui::SliderFloat("Specular", &a.specular, 0.0f, 2.0f);
    change |= ImGui::SliderFloat("Shininess", &a.brightness, 2.0f, 256.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
    change |= ImGui::SliderFloat("Exposure", &a.exposure, 0.2f, 3.0f);
    change |= ImGui::Checkbox("HDR + gamma", &a.tonemap);
    ImGui::SameLine();
    change |= ImGui::Checkbox("Soft shadows", &a.shadowsSoft);
    ImGui::SeparatorText("Appearance");
    change |= ImGui::SliderFloat("Reflection (sky)", &a.reflection, 0.0f, 1.0f);
    change |= ImGui::SliderFloat("Corners", &a.corners, 0.0f, 0.5f);
    change |= ImGui::SliderFloat("Bloom", &a.bloom, 0.0f, 1.5f);
    change |= ImGui::Checkbox("Sky", &a.sky);
    ImGui::SameLine();
    static const char* skins[] = {"Classic", "Bright", "Pastel", "Dark"};
    ImGui::SetNextItemWidth(px(130));
    change |= ImGui::Combo("Colors", &a.skin, skins, Lighting::NUM_SKINS);
    return change;
}

void lightRows(Lighting& il) {
    static const char* modes[] = {"Orbit", "Fix", "Flashlight", "Manual"};
    for (int i = 0; i < Lighting::MAX_LIGHTS; ++i) {
        Light& l = il.light(i);
        ImGui::PushID(i);
        ImGui::Text("Light %d", i + 1);
        bool on = l.on();
        ImGui::SameLine(px(60));
        if (ImGui::Checkbox("##on", &on)) l.toggleOn();
        ImGui::SameLine();
        if (ImGui::Button(modes[(int)l.mode()], ImVec2(px(80), 0))) l.nextMode();
        ImGui::SameLine();
        const glm::vec3 col = l.color();
        if (ImGui::ColorButton("##color", ImVec4(col.x, col.y, col.z, 1.0f), 0, ImVec2(px(24), px(20)))) l.nextColor();
        ImGui::PopID();
    }
}

}   // namespace

bool Hud::start(GLFWwindow* window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;   // no imgui.ini: the layout is fixed
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 6.0f;
    st.FrameRounding = 4.0f;
    st.GrabRounding = 4.0f;
    st.WindowBorderSize = 0.0f;
    st.Colors[ImGuiCol_WindowBg] = ImVec4(0.08f, 0.09f, 0.11f, 0.92f);   // more opaque: legible over the bright sky
    // Secondary text (hints, disabled items): the default grey is ~4.4:1 on this background, this one is above 7:1
    st.Colors[ImGuiCol_TextDisabled] = ImVec4(0.72f, 0.75f, 0.80f, 1.0f);
    baseStyle_ = st;
    window_ = window;
    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
        ImGui::DestroyContext();
        return false;
    }
    if (!ImGui_ImplOpenGL3_Init("#version 330 core")) {
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        return false;
    }
    active_ = true;
    return true;
}

void Hud::close() {
    if (!active_) return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    active_ = false;
}

void Hud::record(const std::string& m) {
    std::lock_guard<std::mutex> g(mtx_);
    messages_.push_back({m, 8.0f});
    while (messages_.size() > 6) messages_.pop_front();
}

HudRequests Hud::frame(CubeController& c, ControllerN* n, HudState& e, guide::Guide& g, float dt) {
    HudRequests requests;
    if (!active_) return requests;
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    // IMPORTANT: the lock is held only while the messages are copied. Drawing the UI must NOT be done with the lock
    // held: a panel button (Solve, Step...) calls the controller, which reports through record(), and record() takes
    // the same lock -> deadlock (the window "stops responding"). New messages show up in the next frame.
    std::vector<Message> copy;
    {
        std::lock_guard<std::mutex> lock(mtx_);
        for (auto& m : messages_) m.life -= dt;
        while (!messages_.empty() && messages_.front().life <= 0.0f) messages_.pop_front();
        copy.assign(messages_.begin(), messages_.end());
    }
    if (inTests) inTests();   // test hook: runs something under the SAME conditions as button code

    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    updateScale(screen);
    stackY_ = px(10);
    nextInsetLeft_ = nextInsetRight_ = 0.0f;
    const bool playing = g.screen == guide::Screen::Game || g.screen == guide::Screen::Tutorial;
    if (playing && e.visible) {
        if (n)
            panelN(*n, e, requests);
        else
            panelCube(c, e, requests);
        panelAnimations(n ? nullptr : &c, e, requests);
        panelLights(c);
        panelView(e, requests);
        record(copy);
    } else if (g.screen == guide::Screen::Menu || g.screen == guide::Screen::Keys) {
        record(copy);   // notices (size, captures...) are also visible with the menu open
    }
    switch (g.screen) {
    case guide::Screen::Menu:
        guide::ui::menu(g, screen);
        break;
    case guide::Screen::Keys:
        guide::ui::screenKeys(g, screen);
        break;
    case guide::Screen::Tutorial:
        guide::ui::panelTutorial(g, screen);
        break;
    case guide::Screen::Game:
        break;
    }
    if (playing && e.help) guide::ui::windowHelp(e.help, g.filter, sizeof(g.filter));
    insetLeft_ = nextInsetLeft_;
    insetRight_ = nextInsetRight_;
    ImGui::Render();
    return requests;
}

void Hud::draw() const {
    if (active_) ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool Hud::beginColumnPanel(const char* name, bool collapsed, ImGuiWindowFlags flags) const {
    ImGui::SetNextWindowPos(ImVec2(px(10), stackY_), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(px(330), 0), ImGuiCond_Always);
    if (collapsed) ImGui::SetNextWindowCollapsed(true, ImGuiCond_FirstUseEver);
    // false for a collapsed panel; the caller still calls endColumnPanel()
    return ImGui::Begin(name, nullptr, PANEL_FLAGS | flags);
}

void Hud::endColumnPanel() {
    const ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
    const float width = ImGui::GetIO().DisplaySize.x;
    stackY_ = pos.y + size.y + px(6);
    if (width > 0.0f) nextInsetLeft_ = std::max(nextInsetLeft_, (pos.x + size.x + px(10)) / width);
    ImGui::End();
}

// Interface scale: grows with the window (a maximized window would otherwise show tiny text) and with the display scale
void Hud::updateScale(const ImVec2& display) {
    const float dpi = window_ ? std::max(1.0f, ImGui_ImplGlfw_GetContentScaleForWindow(window_)) : 1.0f;
    const float sizeFactor =
        std::clamp(std::min(display.x / dpi / BASE_WIDTH, display.y / dpi / BASE_HEIGHT), 1.0f, MAX_SCALE);
    scale_ = std::round(sizeFactor * dpi * 20.0f) / 20.0f;   // steps of 0.05: the style is rebuilt only when it changes
    g_scale = scale_;
    if (scale_ == appliedScale_) return;
    appliedScale_ = scale_;
    ImGuiStyle& st = ImGui::GetStyle();
    st = baseStyle_;
    st.ScaleAllSizes(scale_);
    st.FontScaleMain = scale_;
}

void Hud::panelCube(CubeController& c, HudState& e, HudRequests& requests) {
    if (!beginColumnPanel("Cube", false)) {
        endColumnPanel();
        return;
    }
    selectorSize(e, requests);
    movesAndTime(c);
    if (c.solverActive())
        ImGui::TextColored(COLOR_BUSY, "Computing solution...");
    else if (auto p = c.hint())
        ImGui::Text("Next move: %s  (%d left)", p->notation().c_str(), (int)c.stepsRemaining());
    else
        ImGui::TextDisabled("No solution plan (S computes it)");
    ImGui::Separator();
    if (ImGui::Button("Scramble (X)")) requests.scramble = true;
    ImGui::SameLine();
    if (ImGui::Button("Solve (Z)")) c.solve();
    ImGui::SameLine();
    if (ImGui::Button("Step (S)")) c.nextStep();
    undoRedoReset(c, [&c]() { c.resetAll(c.separation()); });
    notationSpeedFooter(c, notation_, sizeof(notation_), "Notation: R U R' U2 ...", e, requests);
    endColumnPanel();
}

void Hud::panelAnimations(const CubeController* c, HudState& e, HudRequests& requests) {
    if (!beginColumnPanel("Animations", false)) {
        endColumnPanel();
        return;
    }
    const bool available = c != nullptr;
    const Choreographies* choreo = available ? &c->choreographies() : nullptr;
    const bool running[3] = {choreo && choreo->snake(), choreo && choreo->breathing(), choreo && choreo->expansion()};
    static const char* const names[3] = {"Snake (1)", "Breathing (2)", "Expansion (3)"};
    static const char* const shortNames[3] = {"Snake", "Breathing", "Expansion"};
    ImGui::BeginDisabled(!available);
    const float width = (ImGui::GetContentRegionAvail().x - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        if (i > 0) ImGui::SameLine();
        if (running[i]) {   // running: the button is lit and the next click stops it
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.52f, 0.26f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.18f, 0.62f, 0.31f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.11f, 0.44f, 0.22f, 1.0f));
        }
        if (ImGui::Button(names[i], ImVec2(width, 0))) requests.animation = i;
        if (running[i]) ImGui::PopStyleColor(3);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
            ImGui::SetTooltip(running[i] ? "Click to stop" : "Click to start");
    }
    ImGui::EndDisabled();
    if (!available) {
        ImGui::TextDisabled("Animations are available on the 3x3 cube");
    } else if (!(running[0] || running[1] || running[2])) {
        ImGui::TextDisabled("Click or press 1 / 2 / 3; click again to stop");
    } else {
        std::string text = "Running:";
        for (int i = 0; i < 3; ++i)
            if (running[i]) text += std::string(text.back() == ':' ? " " : ", ") + shortNames[i];
        ImGui::TextColored(COLOR_OK, "%s", text.c_str());
    }
    if (ImGui::Button("Fit view (Home)")) requests.fitView = true;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
        ImGui::SetTooltip("Frames the cube (or the running animation). The puzzle is not changed.");
    ImGui::SameLine();
    if (e.autoFraming)
        ImGui::TextColored(COLOR_OK, "Auto framing");
    else if (e.manualDuringAnimation)
        ImGui::TextColored(COLOR_BUSY, "Manual camera");
    else
        ImGui::TextDisabled("Cube is not reset");
    endColumnPanel();
}

void Hud::panelN(ControllerN& c, HudState& e, HudRequests& requests) {
    if (!beginColumnPanel("Cube", false)) {
        endColumnPanel();
        return;
    }
    selectorSize(e, requests);
    movesAndTime(c);
    if (c.hasSolver()) {
        if (!c.solverReady())
            ImGui::TextColored(COLOR_BUSY, "Preparing the 2x2 solver...");
        else if (auto p = c.hint())
            ImGui::Text("Next move: %s  (%d left)", cube_n::to_notation(c.size(), *p).c_str(), (int)c.stepsRemaining());
        else
            ImGui::TextDisabled("No solution plan (S computes it)");
    } else {
        ImGui::TextDisabled("No solver for this size: free mode");
    }
    if (c.solved()) ImGui::TextColored(COLOR_OK, "Solved");
    ImGui::Separator();
    if (ImGui::Button("Scramble (X)")) requests.scramble = true;
    ImGui::SameLine();
    ImGui::BeginDisabled(!c.hasSolver());
    if (ImGui::Button("Solve (Z)")) c.solve();
    ImGui::SameLine();
    if (ImGui::Button("Step (S)")) c.nextStep();
    ImGui::EndDisabled();
    undoRedoReset(c, [&c]() { c.reset(c.size()); });
    notationSpeedFooter(c, notation_, sizeof(notation_),
                        c.size() > 3 ? "Notation: R U R' U2 2R 3U' ..." : "Notation: R U R' U2 ...", e, requests);
    endColumnPanel();
}

void Hud::panelLights(CubeController& c) {
    if (!beginColumnPanel("Lighting", true)) {
        endColumnPanel();
        return;
    }
    Lighting& il = c.lighting();
    Lighting::Settings a = il.settings();
    if (lightingSliders(a)) il.setSettings(a);
    bool shadows = il.shadows(), bevel = il.bevel(), attenuation = il.attenuation();
    bool op = ImGui::Checkbox("Shadows", &shadows);
    ImGui::SameLine();
    op |= ImGui::Checkbox("Relief", &bevel);
    ImGui::SameLine();
    op |= ImGui::Checkbox("Attenuation", &attenuation);
    if (op) il.setOptions(shadows, bevel, attenuation);
    ImGui::Separator();
    lightRows(il);
    endColumnPanel();
}

void Hud::panelView(HudState& e, HudRequests& requests) {
    if (!beginColumnPanel("View", true)) {
        endColumnPanel();
        return;
    }
    static const char* names[] = {"Front (4)", "Isometric (5)", "Top (6)", "Back (7)"};
    for (int i = 0; i < 4; ++i) {
        if (i % 2 == 1) ImGui::SameLine();
        if (ImGui::Button(names[i], ImVec2(px(130), 0))) requests.view = i;
    }
    ImGui::Checkbox("Auto orbit (F)", &e.autoOrbit);
    if (ImGui::Button("Screenshot (F12)")) requests.capture = true;
    ImGui::SameLine();
    if (ImGui::Button("Save settings")) requests.saveSettings = true;
    ImGui::TextDisabled("Drag on the background: orbit. On the cube: turn a layer.");
    endColumnPanel();
}

void Hud::record(const std::vector<Message>& messages) {
    if (messages.empty()) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(10, vp->Size.y - 10), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.45f);
    ImGui::Begin("##log", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
    for (const Message& m : messages) ImGui::TextUnformatted(m.text.c_str());
    ImGui::End();
}
