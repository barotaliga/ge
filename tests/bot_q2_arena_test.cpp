// Rocket Arena 2's menus as a bot's client meets them (bot/q2/arena_q2.hpp), and the status bar's
// slots read as one text (the menu's carrier).
//
// ge:summary Tests for Rocket Arena 2's menus: read off the status bar, the lines taken, the keys
// ge:keywords q2 rocket-arena ra2 menu status-bar invnext invuse configstring test
// ge:skill bots
#include <cstdint>
#include <string>
#include <vector>

#include "bot/q2/arena_q2.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"

namespace {

using shooters_edge::net::ra2_line_to_take;
using shooters_edge::net::ra2_menu_of;
using shooters_edge::net::Ra2Door;
using shooters_edge::net::Ra2Menu;

// A line as the server sends one it does not point at: in the green characters.
std::string green(std::string text) {
  for (char& ch : text) ch = static_cast<char>(static_cast<unsigned char>(ch) | 0x80);
  return text;
}

// A menu drawn as the server draws it into the status bar, `chosen` sent plain.
std::string menu_bar(const std::string& title, const std::vector<std::string>& lines,
                     size_t chosen) {
  std::string bar =
      "xv 32 yv 8 picn inventory xv 202 yv 12 string2 \"Menu\" xv 0 yv 24 cstring2 \"" + title +
      "\" xv 50 yv 40";
  for (size_t i = 0; i < lines.size(); i++)
    bar += std::string(i > 0 ? " yv " + std::to_string(40 + 8 * i) : "") + " string2 \"" +
           (i == chosen ? lines[i] : green(" " + lines[i])) + "\"";
  return bar + " ";
}

const std::vector<std::string> kTeams = {"Start New Team",
                                         "#7 Pickup Red Players: 0",
                                         "#7 Pickup Blue Players: 0",
                                         "Refresh List",
                                         " ",
                                         "Confused? try /cmd menuhelp"};
const std::vector<std::string> kArenas = {"Stadium Cargo Hold T:0", "Alcatraz T:1",
                                          "The WareHouse (PT)", " ", "Leave Team"};

TEST(a_menu_is_read_off_the_bar_with_its_chosen_line) {
  Ra2Menu m;
  CHECK(ra2_menu_of(menu_bar("Choose your team", kTeams, 1), m));
  CHECK(m.title == "Choose your team");
  CHECK(m.lines.size() == kTeams.size());
  CHECK(m.lines[2] == " #7 Pickup Blue Players: 0");
  CHECK(m.chosen == 1);
  CHECK(!ra2_menu_of("yb -24 xv 0 hnum xv 50 pic 0 if 2 xv 100 anum endif", m));  // the bar
}

TEST(a_bot_takes_continue_a_new_team_and_the_first_duel_arena) {
  Ra2Menu m;
  ra2_menu_of(menu_bar("Message of the Day", {"---Continue---", "Welcome"}, 0), m);
  CHECK(ra2_line_to_take(m) == 0);
  ra2_menu_of(menu_bar("Choose your team", kTeams, 2), m);
  CHECK(ra2_line_to_take(m) == 0);
  ra2_menu_of(menu_bar("Choose Your Arena", {"The WareHouse (PT)", "Alcatraz T:1"}, 0), m);
  CHECK(ra2_line_to_take(m) == 1);
  ra2_menu_of(menu_bar("Observer Options", {"Change Arena Settings", "Leave Team"}, 0), m);
  CHECK(ra2_line_to_take(m) == -1);
}

TEST(the_door_presses_one_key_and_waits_for_the_menu_to_change) {
  Ra2Door d;
  const std::string teams = menu_bar("Choose your team", kTeams, 2);
  CHECK(d.next(teams, 0).empty());  // not a Rocket Arena 2 server
  d.on = true;
  CHECK(d.next(teams, 0) == "invprev");
  CHECK(d.next(teams, 500).empty());        // the same menu: the key not yet heard
  CHECK(d.next(teams, 3100) == "invprev");  // never heard: pressed again
  const std::string arenas = menu_bar("Choose Your Arena", kArenas, 0);
  CHECK(d.next(arenas, 3200).empty());  // too soon after a key
  CHECK(d.next(arenas, 3600) == "invuse");
  d.level();
  CHECK(d.on);
  CHECK(d.next(menu_bar("Choose Your Arena", kArenas, 4), 0) == "invprev");
}

// The status bar's slots run on: a long text at the first slot fills the next ones, and a later
// slot written alone changes the text from there (how the server redraws a menu's lines).
TEST(the_status_bar_slots_read_as_one_text) {
  namespace cl = shooters_edge::client;
  cl::Demo d;
  const auto block = [&d](uint16_t index, const std::string& text) {
    std::vector<uint8_t> m = {13, static_cast<uint8_t>(index & 0xff),
                              static_cast<uint8_t>(index >> 8)};
    m.insert(m.end(), text.begin(), text.end());
    m.push_back(0);
    const auto n = static_cast<uint32_t>(m.size());
    for (int k = 0; k < 4; k++) d.bytes.push_back(static_cast<uint8_t>(n >> (8 * k)));
    d.bytes.insert(d.bytes.end(), m.begin(), m.end());
  };
  const std::string long_text(100, 'a');
  block(5, long_text);
  block(6, "b");  // from byte 64 on
  std::string error;
  while (cl::next_q2(d, error) != cl::DemoRead::end) {
  }
  CHECK_MSG(error.empty(), error);
  CHECK(d.state.status_bar == std::string(64, 'a') + "b");
  block(5, "short");
  while (cl::next_q2(d, error) != cl::DemoRead::end) {
  }
  CHECK(d.state.status_bar == "short");
}

}  // namespace
