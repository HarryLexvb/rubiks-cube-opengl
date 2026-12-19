// Dear ImGui screens of the guide (see guide_ui.h).
#include "guide_ui.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include "key_help.h"

namespace guide {
namespace ui {

bool contains(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    return lower(haystack).find(lower(needle)) != std::string::npos;
}

void drawKey(const char* text, int state, float time) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 ts = ImGui::CalcTextSize(text);
    const ImVec2 size(std::max(34.0f, ts.x + 20.0f), 30.0f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float pulse = 0.5f + 0.5f * std::sin(time * 6.0f);
    ImU32 background = IM_COL32(60, 64, 74, 255), border = IM_COL32(150, 155, 170, 255);
    if (state == 1) {
        background = IM_COL32(int(150 + 90 * pulse), int(90 + 40 * pulse), 20, 255);
        border = IM_COL32(255, 200, 90, 255);
    } else if (state == 2) {
        background = IM_COL32(40, int(80 + 50 * pulse), int(150 + 70 * pulse), 255);
        border = IM_COL32(130, 200, 255, 255);
    } else if (state == 3) {
        background = IM_COL32(30, 130, 60, 255);
        border = IM_COL32(120, 255, 150, 255);
    }
    dl->AddRectFilled(ImVec2(p.x, p.y + 3), ImVec2(p.x + size.x, p.y + size.y + 3), IM_COL32(0, 0, 0, 150),
                      6.0f);   // shadow
    dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), background, 6.0f);
    dl->AddRect(p, ImVec2(p.x + size.x, p.y + size.y), border, 6.0f,
                1.5f);   // rounding, thickness (ImGui >= 1.92.8 order: thickness before flags)
    dl->AddText(ImVec2(p.x + (size.x - ts.x) * 0.5f, p.y + (size.y - ts.y) * 0.5f), IM_COL32(255, 255, 255, 255), text);
    ImGui::Dummy(ImVec2(size.x, size.y + 4));
}

void listKeys(char* filter, std::size_t filterSize, float heightTable) {
    ImGui::SetNextItemWidth(260);
    ImGui::InputTextWithHint("##filter", "Search for a key or an action...", filter, filterSize);
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear")) filter[0] = '\0';
    ImGui::Separator();
    ImGui::BeginChild("##list", ImVec2(0, heightTable), false);
    const char* currentCategory = "";
    bool headerOpen = true;
    bool any = false;
    for (const auto& a : SHORTCUTS) {
        if (!contains(std::string(a.key) + " " + a.text + " " + a.category, filter)) continue;
        any = true;
        if (std::string(a.category) != currentCategory) {
            if (headerOpen && currentCategory[0] != '\0') ImGui::EndTable();
            currentCategory = a.category;
            ImGui::SetNextItemOpen(true, filter[0] ? ImGuiCond_Always : ImGuiCond_Once);
            headerOpen = ImGui::CollapsingHeader(a.category);
            if (headerOpen) {
                ImGui::BeginTable(a.category, 2,
                                  ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                      ImGuiTableFlags_SizingFixedFit);
                ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthFixed, 230.0f);
                ImGui::TableSetupColumn("What it does", ImGuiTableColumnFlags_WidthStretch);
            }
        }
        if (!headerOpen) continue;
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", a.key);
        ImGui::TableSetColumnIndex(1);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(a.text);
        ImGui::PopTextWrapPos();
    }
    if (headerOpen && currentCategory[0] != '\0') ImGui::EndTable();
    if (!any) ImGui::TextDisabled("Nothing matches the search.");
    ImGui::EndChild();
}

void dimBackground(const ImVec2& screen, int alpha) {
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), screen, IM_COL32(8, 10, 16, alpha));
}

namespace {

void startTutorial(Guide& g, int chapter) {
    g.tutorial.start(chapter);
    g.screen = Screen::Tutorial;
    g.choosingChapter = false;
    g.gameInProgress = true;
}

// Tutorial submenu: full tutorial or a single chapter
void menuChapters(Guide& g) {
    ImGui::TextUnformatted("What do you want to learn?");
    ImGui::Spacing();
    const float width = ImGui::GetContentRegionAvail().x;
    if (ImGui::Button("Full tutorial", ImVec2(width, 38))) startTutorial(g, -1);
    ImGui::TextDisabled("Or pick a single chapter:");
    for (int c = 0; c < static_cast<int>(chapters().size()); ++c) {
        std::size_t n = 0;
        for (const Step& p : steps())
            if (p.chapter == c) ++n;
        char label[160];
        std::snprintf(label, sizeof(label), "%d. %s   (%d steps)", c + 1, chapters()[static_cast<std::size_t>(c)],
                      static_cast<int>(n));
        if (ImGui::Button(label, ImVec2(width, 30))) startTutorial(g, c);
    }
    ImGui::Spacing();
    if (ImGui::Button("Back", ImVec2(120, 30))) g.choosingChapter = false;
}

void menuMain(Guide& g) {
    const float width = (ImGui::GetContentRegionAvail().x - 2 * ImGui::GetStyle().ItemSpacing.x) / 3.0f;
    const ImVec2 size(width, 64);
    if (ImGui::Button(g.gameInProgress ? "1  Continue" : "1  Play", size)) {
        g.screen = Screen::Game;
        g.gameInProgress = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("2  Keys and shortcuts", size)) { g.screen = Screen::Keys; }
    ImGui::SameLine();
    if (ImGui::Button("3  View tutorial", size)) { g.choosingChapter = true; }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::Spacing();
    ImGui::TextDisabled("Play: play freely with all the keys and the mouse.");
    ImGui::TextDisabled("Keys and shortcuts: the list of everything you can do, with descriptions.");
    ImGui::TextDisabled(
        "View tutorial: the program shows you each key by pressing it itself, and then it is your turn.");
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (ImGui::Button("4  Quit", ImVec2(120, 30))) g.quitRequest = true;
    ImGui::SameLine();
    ImGui::TextDisabled("  Press 1, 2, 3 or 4 on the keyboard");
}

// Tutorial panel when every step has been completed (or there is none)
void panelTutorialEnd(Guide& g) {
    Tutorial& t = g.tutorial;
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.5f);
    ImGui::TextColored(ImVec4(0.45f, 1.0f, 0.55f, 1.0f), "Tutorial complete!");
    ImGui::PopFont();
    ImGui::TextWrapped(
        "You now know every key. Go back to the menu to play freely, repeat a chapter or check the key list.");
    ImGui::Spacing();
    if (ImGui::Button("Back to menu", ImVec2(160, 32))) {
        t.quit();
        g.screen = Screen::Menu;
    }
    ImGui::SameLine();
    if (ImGui::Button("Previous", ImVec2(110, 32))) t.previous();
}

// Keys of the step drawn as buttons ("Ctrl" + "Z" are joined with a plus sign)
void tutorialKeys(const Step& p, int state, float time) {
    if (p.keys.empty()) return;
    const bool combination = std::string(p.keys[0]) == "Ctrl" || std::string(p.keys[0]) == "Shift";
    for (std::size_t i = 0; i < p.keys.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
            if (combination) {
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted("+");
                ImGui::SameLine();
            }
        }
        drawKey(p.keys[i], state, time);
        if (i + 1 < p.keys.size()) ImGui::SameLine();
    }
}

}   // namespace

// Start (and pause) menu. It changes g.screen / g.tutorial / g.quitRequest.
void menu(Guide& g, const ImVec2& screen) {
    dimBackground(screen, 120);
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(760.0f, screen.x - 30.0f), 0), ImGuiCond_Always);
    ImGui::Begin("##menu", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 2.2f);
    const char* title = "Rubik's Cube";
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(title).x) * 0.5f);
    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.35f, 1.0f), "%s", title);
    ImGui::PopFont();
    const char* sub = "OpenGL";
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ImGui::CalcTextSize(sub).x) * 0.5f);
    ImGui::TextDisabled("%s", sub);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (g.choosingChapter)
        menuChapters(g);
    else
        menuMain(g);
    ImGui::End();
}

// "Keys and shortcuts" screen (from the menu)
void screenKeys(Guide& g, const ImVec2& screen) {
    dimBackground(screen, 170);
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(820.0f, screen.x - 30.0f), std::min(620.0f, screen.y - 30.0f)),
                             ImGuiCond_Always);
    ImGui::Begin("Keys and shortcuts", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    listKeys(g.filter, sizeof(g.filter), ImGui::GetContentRegionAvail().y - 52.0f);
    if (ImGui::Button("Back to menu  (Esc)", ImVec2(180, 30))) g.screen = Screen::Menu;
    ImGui::End();
}

// Key list as a floating window (F1 during the game)
void windowHelp(bool& open, char* filter, std::size_t filterSize) {
    ImGui::SetNextWindowPos(ImVec2(360, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 460), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Keys and shortcuts (F1)", &open, ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        return;
    }
    listKeys(filter, filterSize, ImGui::GetContentRegionAvail().y);
    ImGui::End();
}

// Tutorial panel (bottom, centered)
void panelTutorial(Guide& g, const ImVec2& screen) {
    Tutorial& t = g.tutorial;
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y - 16.0f), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(std::min(700.0f, screen.x - 20.0f), 0), ImGuiCond_Always);
    ImGui::Begin("##tutorial", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_AlwaysAutoResize);
    const Step* p = t.step();
    const float time = static_cast<float>(ImGui::GetTime());
    if (t.finished() || !p) {
        panelTutorialEnd(g);
        ImGui::End();
        return;
    }
    const char* chapterName = chapters()[static_cast<std::size_t>(p->chapter)];
    ImGui::TextDisabled("%s   -   Step %d of %d", chapterName, static_cast<int>(t.index()) + 1,
                        static_cast<int>(t.total()));
    ImGui::ProgressBar(t.progress(), ImVec2(-1, 5), "");
    ImGui::Spacing();
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.35f, 1.0f), "%s", p->title);
    ImGui::PopFont();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(p->text);
    ImGui::PopTextWrapPos();
    ImGui::Spacing();

    int state = 0;
    const char* message = "";
    ImVec4 messageColor(0.7f, 0.7f, 0.7f, 1.0f);
    switch (t.phase()) {
    case Tutorial::Phase::Preparing:
        message = "Preparing the scene...";
        break;
    case Tutorial::Phase::Demonstrating:
        state = 1;
        message = "Watch how I do it...";
        messageColor = ImVec4(1.0f, 0.75f, 0.3f, 1.0f);
        break;
    case Tutorial::Phase::Practicing:
        if (p->cond == Condition::Button)
            message = "Press Enter or the Next button to continue.";
        else {
            state = 2;
            message = p->cond == Condition::Key ? "Your turn: press the key."
                                                : "Your turn: do it with the mouse (or in the indicated box).";
            messageColor = ImVec4(0.5f, 0.85f, 1.0f, 1.0f);
        }
        break;
    case Tutorial::Phase::Done:
        state = 3;
        message = "Well done!";
        messageColor = ImVec4(0.45f, 1.0f, 0.55f, 1.0f);
        break;
    default:
        break;
    }
    tutorialKeys(*p, state, time);
    ImGui::TextColored(messageColor, "%s", message);
    ImGui::Spacing();
    if (ImGui::Button("< Previous (Backspace)")) t.previous();
    ImGui::SameLine();
    if (ImGui::Button("Repeat demo")) t.repeatDemo();
    ImGui::SameLine();
    if (ImGui::Button(p->cond == Condition::Button ? "Next (Enter)" : "Skip (Enter)")) t.next();
    ImGui::SameLine();
    if (ImGui::Button("Menu (Esc)")) { g.screen = Screen::Menu; }
    ImGui::End();
}

}   // namespace ui
}   // namespace guide
