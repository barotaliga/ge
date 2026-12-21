// Rocket Arena 2's menu read off the status bar and walked into an arena (arena_q2.hpp).
//
// ge:summary Rocket Arena 2 as its client is sent it: the menu read off the status bar, walked in
// ge:keywords q2 rocket-arena ra2 arena menu status-bar invnext invprev invuse team
// ge:skill bots net
// ge:test tests/bot_q2_arena_test.cpp
#include "bot/q2/arena_q2.hpp"

namespace shooters_edge::net {

namespace {

constexpr int32_t kWaitMs = 400;      // at least this between two keys
constexpr int32_t kUnheardMs = 3000;  // a key whose menu never came back is pressed again

// The quoted text after `word` (a whole word) from `from` on; `at` moves past it. False at the end.
bool quoted_after(std::string_view bar, std::string_view word, size_t& at, std::string_view& out) {
  for (;;) {
    const size_t w = bar.find(word, at);
    if (w == std::string_view::npos) return false;
    at = w + word.size();
    const bool starts = w == 0 || bar[w - 1] == ' ' || bar[w - 1] == '\t';
    if (!starts || at + 1 >= bar.size() || bar[at] != ' ' || bar[at + 1] != '"') continue;
    const size_t open = at + 2, close = bar.find('"', open);
    if (close == std::string_view::npos) return false;
    out = bar.substr(open, close - open);
    at = close + 1;
    return true;
  }
}

bool plain(std::string_view text) {
  for (const char ch : text)
    if ((static_cast<unsigned char>(ch) & 0x80) != 0) return false;
  return true;
}

std::string unshifted(std::string_view text) {
  std::string out(text);
  for (char& ch : out) ch = static_cast<char>(static_cast<unsigned char>(ch) & 0x7f);
  return out;
}

bool blank(std::string_view text) { return text.find_first_not_of(' ') == std::string_view::npos; }

// An arena's line on the arena menu: its name, then " T:" and the teams in it. The pickup
// arenas (" (PT)") are entered only by joining a pickup team.
bool counts_teams(std::string_view line) {
  const size_t t = line.rfind(" T:");
  if (t == std::string_view::npos || t + 3 >= line.size()) return false;
  return line.find_first_not_of("0123456789", t + 3) == std::string_view::npos;
}

}  // namespace

bool ra2_menu_of(std::string_view bar, Ra2Menu& out) {
  out = Ra2Menu{};
  size_t at = 0;
  std::string_view text;
  if (!quoted_after(bar, "string2", at, text) || text != "Menu") return false;
  if (!quoted_after(bar, "cstring2", at, text)) return false;
  out.title = unshifted(text);
  while (quoted_after(bar, "string2", at, text)) {
    if (out.chosen < 0 && plain(text) && !blank(text))
      out.chosen = static_cast<int>(out.lines.size());
    out.lines.push_back(unshifted(text));
  }
  return !out.lines.empty();
}

int ra2_line_to_take(const Ra2Menu& menu) {
  for (const std::string_view want : {"Continue", "Start New Team"})
    for (size_t i = 0; i < menu.lines.size(); i++)
      if (menu.lines[i].find(want) != std::string::npos) return static_cast<int>(i);
  for (size_t i = 0; i < menu.lines.size(); i++)  // an arena: "<name> T:<teams in it>"
    if (counts_teams(menu.lines[i])) return static_cast<int>(i);
  return -1;
}

std::string Ra2Door::next(std::string_view bar, int32_t now_ms) {
  if (!on) return {};
  Ra2Menu menu;
  if (!ra2_menu_of(bar, menu)) return {};
  const int take = ra2_line_to_take(menu);
  if (take < 0) return {};
  const int32_t since = now_ms - pressed_ms;
  if (since < kWaitMs || (bar == pressed_on && since < kUnheardMs)) return {};
  pressed_ms = now_ms;
  pressed_on = std::string(bar);
  if (menu.chosen == take) return "invuse";
  return menu.chosen >= 0 && menu.chosen > take ? "invprev" : "invnext";
}

}  // namespace shooters_edge::net
