// THE MODERN MENU'S ROWS: short spellings of `Entry` for its tables, so a page's table reads as the
// page does: name, values, setting. `advanced(...)` keeps a row for the Advanced menu,
// `also(..., "words")` gives a search more words to find it by.
//
// A name is at most 22 letters and a value 14 (docs/menu-modern.md § 1), which `kLongestName` and
// `kLongestValue` hold in the test.
//
// ge:summary Helpers that spell the modern menu's rows: door, toggle, pick, dial, percent, typed
// ge:keywords modern-menu menu_modern row-helpers entry door toggle pick pairs dial percent typed
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::menu::modern {

using ge::ui::ItemKind;

inline constexpr size_t kLongestName = 20;
inline constexpr size_t kLongestValue = 14;

inline constexpr Choice kOffOn[] = {{"Off", "0"}, {"On", "1"}};
// How a hit of yours is told (cl_hit_markers).
inline constexpr Choice kShotTold[] = {{"Off", "0"}, {"Mark", "1"}, {"Mark and Sound", "2"}};

// A row that opens `to`.
constexpr Entry door(std::string_view page, std::string_view id, std::string_view text,
                     std::string_view to, std::string_view hint, std::string_view needs = {}) {
  return {.page = page, .id = id, .text = text, .hint = hint, .opens = to, .needs = needs};
}
// A row that runs `line`; the menu closes after it unless `stays`.
constexpr Entry order(std::string_view page, std::string_view id, std::string_view text,
                      std::string_view line, std::string_view needs, std::string_view hint,
                      bool stays = false) {
  return {.page = page,
          .id = id,
          .text = text,
          .hint = hint,
          .line = line,
          .needs = needs,
          .closes = !stays};
}
constexpr Entry toggle(std::string_view page, std::string_view cvar, std::string_view text,
                       std::string_view hint) {
  return {.page = page,
          .id = cvar,
          .text = text,
          .kind = ItemKind::toggle,
          .hint = hint,
          .needs = cvar,
          .target = Target::client};
}
constexpr Entry pick(std::string_view page, std::string_view cvar, std::string_view text,
                     std::span<const Choice> choices, std::string_view hint) {
  return {.page = page,
          .id = cvar,
          .text = text,
          .kind = ItemKind::choice,
          .hint = hint,
          .needs = cvar,
          .target = Target::client,
          .choices = choices};
}
// A pick whose setting may hold a value of the player's own, shown as it is (`Entry::open`).
constexpr Entry offer(std::string_view page, std::string_view cvar, std::string_view text,
                      std::span<const Choice> choices, std::string_view hint) {
  Entry e = pick(page, cvar, text, choices, hint);
  e.open = true;
  return e;
}
// One row over several settings (`Entry::pairs`); `first` is the one that holds and dims it.
constexpr Entry pairs(std::string_view page, std::string_view id, std::string_view text,
                      std::string_view first, std::span<const Choice> choices,
                      std::string_view hint) {
  Entry e = pick(page, id, text, choices, hint);
  e.needs = first;
  e.pairs = true;
  return e;
}
constexpr Entry dial(std::string_view page, std::string_view cvar, std::string_view text,
                     double min, double max, double step, std::string_view hint,
                     std::string_view unit = {}) {
  return {.page = page,
          .id = cvar,
          .text = text,
          .kind = ItemKind::slider,
          .hint = hint,
          .needs = cvar,
          .target = Target::client,
          .min = min,
          .max = max,
          .step = step,
          .unit = unit};
}
// A slider whose setting's 1 is 100 %.
constexpr Entry percent(std::string_view page, std::string_view cvar, std::string_view text,
                        double min, double max, double step, std::string_view hint) {
  Entry e = dial(page, cvar, text, min, max, step, hint, "%");
  e.shows = 100;
  return e;
}
// A slider of a setting that falls as what it is called rises: 0 to 100 %, `max` at the left.
constexpr Entry falling(std::string_view page, std::string_view cvar, std::string_view text,
                        double min, double max, double step, std::string_view hint) {
  Entry e = dial(page, cvar, text, min, max, step, hint);
  e.reversed = true;
  return e;
}
constexpr Entry typed(std::string_view page, std::string_view cvar, std::string_view text,
                      std::string_view hint) {
  return {.page = page,
          .id = cvar,
          .text = text,
          .kind = ItemKind::text,
          .hint = hint,
          .needs = cvar,
          .target = Target::client};
}
constexpr Entry heading(std::string_view page, std::string_view id, std::string_view text) {
  return {.page = page, .id = id, .text = text, .kind = ItemKind::label};
}
constexpr Entry leave(std::string_view page, std::string_view text = "Back") {
  return {.page = page, .id = "back", .text = text, .kind = ItemKind::back};
}

constexpr Entry advanced(Entry e) {
  e.advanced = true;
  return e;
}
constexpr Entry also(Entry e, std::string_view words) {
  e.words = words;
  return e;
}

// The shared pages' rows, a table a subject, in the order the menu has the pages.
std::span<const Entry> root_rows();  // main, in-game, single, multi, ranked, host (root_pages.cpp)
std::span<const Entry> player_rows();  // Settings' own page and Player (player_pages.cpp)
std::span<const Entry> video_rows();   // Video, Graphics, Effects (video_pages.cpp)
std::span<const Entry> audio_rows();   // Audio, Controls' mouse (audio_controls_pages.cpp)
std::span<const Entry> game_rows();    // Game (game_pages.cpp)
std::span<const Entry> hud_rows();     // HUD, Crosshair, Online (hud_pages.cpp)
std::span<const Entry> remix_rows();   // Remix (remix_pages.cpp)
std::span<const std::string_view> key_headings();  // the Keys page's headings, in their order
std::span<const Control> shared_keys();  // the keys every game has (audio_controls_pages.cpp)

}  // namespace shooters_edge::menu::modern
