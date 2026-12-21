// QUAKE II'S ROCKET ARENA AS ITS CLIENT IS SENT IT: how a bot walks a Rocket Arena 2 server's menu
// from the door into an arena's line. The rounds themselves are read by the shared arena reader
// (bot/brain/arena.hpp) off the server's prints and centre prints.
//
// - **The menu is the status bar**: the server writes each player's menu into the status bar's
//   program (the bar's slots), as a help-computer screen: `string2 "Menu"`, the title in a
//   `cstring2`, then one `string2` per line. Every line but the chosen one is sent in the second
//   (green) character set, so the chosen line is the one whose bytes are all plain text.
// - **The keys**: the inventory's commands walk it: `invnext` and `invprev` move the choice,
//   `invuse` takes it. A bot presses one key, then waits for the menu to come back changed.
// - **The way in**: the message of the day (`Continue`), then the team menu (`Start New Team`: a
//   bot plays alone, so a line of one-player teams forms as in the arenas' duels), then the
//   arena menu (`Choose Your Arena`: the first arena's line, `<name> T:<teams in it>`; a pickup
//   arena's `(PT)` takes pickup teams only), then the note naming the arena (`Continue`). After
//   that the server's observer menu stays up, which a bot leaves alone.
//
// ge:summary Rocket Arena 2 as its client is sent it: the menu read off the status bar, walked in
// ge:keywords q2 rocket-arena ra2 arena menu status-bar invnext invprev invuse team
// ge:skill bots net
// ge:test tests/bot_q2_arena_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::net {

// A menu as the server drew it into the status bar.
struct Ra2Menu {
  std::string title;               // "Choose your team"
  std::vector<std::string> lines;  // plain text, the green set's high bit taken off
  int chosen = -1;                 // the line the choice is on (-1: none shown)
};

// The menu in a status bar's program, or false when the bar is the ordinary one.
bool ra2_menu_of(std::string_view bar, Ra2Menu& out);

// The line a bot takes on `menu`: the message of the day's `Continue`, the team menu's
// `Start New Team`, the arena menu's first arena (`<name> T:<teams>`); -1 when it takes none.
int ra2_line_to_take(const Ra2Menu& menu);

// One bot's walk through the menus: asked each frame with the bar as it stands, it answers the
// key to press ("" none), one key and then a pause for the server to draw the menu again.
struct Ra2Door {
  bool on = false;  // the server plays Rocket Arena 2 (its game folder is `arena`)
  int32_t pressed_ms = -1000000;
  std::string pressed_on;  // the bar the last key was pressed on

  void level() {
    const bool was = on;
    *this = Ra2Door{};
    on = was;
  }
  std::string next(std::string_view bar, int32_t now_ms);
};

}  // namespace shooters_edge::net
