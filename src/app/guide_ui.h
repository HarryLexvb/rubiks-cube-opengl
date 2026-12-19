#pragma once
// Dear ImGui interface for the start menu, the key list and the tutorial panel. It only draws the guide::Guide state
// and changes the screen according to clicks; whatever has to happen in the scene (preparations, demonstrations) is
// handled by Session (screens.cpp). Implemented in guide_ui.cpp.
#include <cstddef>
#include <string>
#include "tutorial.h"

struct ImVec2;

namespace guide {
namespace ui {

bool contains(const std::string& haystack,
              const std::string& needle);   // case-insensitive; an empty needle matches everything

// A key drawn as a rounded button. state: 0 normal, 1 demonstrating (orange), 2 your turn (blue), 3 done (green)
void drawKey(const char* text, int state, float time);

// Key list content: search box and one table per category
void listKeys(char* filter, std::size_t filterSize, float heightTable);

// Dimmed background so the menu and lists stand out over the cube
void dimBackground(const ImVec2& screen, int alpha);

// Start (and pause) menu. It changes g.screen / g.tutorial / g.quitRequest.
void menu(Guide& g, const ImVec2& screen);

// "Keys and shortcuts" screen (from the menu)
void screenKeys(Guide& g, const ImVec2& screen);

// Key list as a floating window (F1 during the game)
void windowHelp(bool& open, char* filter, std::size_t filterSize);

// Tutorial panel (bottom, centered)
void panelTutorial(Guide& g, const ImVec2& screen);

}   // namespace ui
}   // namespace guide
