// NEW GAME's hosting settings (games/shooters_edge/menu/main_menu.hpp, `Target::host`): the bots,
// the lobby, the name and the password START sets on the window, or hands to the dedicated server
// program under the same names, the password never shown on the screen.
//
// ge:summary Tests NEW GAME's hosting rows: bots, lobby, name and password set by START
// ge:keywords test menu host-page new-game sebot cl_bots sv_lobby sv_hostname sv_password
// ge:keywords hostdedicated
// ge:skill ui testing
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/menu/main_menu.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

// A console like the window's: the commands the host page's rows need.
struct World {
  ge::console::Console con;
  std::vector<std::string> ran;
  World() {
    for (const char* c : {"map", "sv", "toggleconsole", "hostdedicated"})
      con.add_command(c, "", [this, c](ge::console::Console&, const ge::console::Args& a) {
        ran.push_back(std::string(c) + (a.size() > 1 ? " " + a.rest(0) : ""));
      });
  }
};

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const Page* p = m.page(page);
  return p ? p->find(id) : nullptr;
}

std::vector<MenuEvent> press(Menu& m, std::string_view id) {
  CHECK_MSG(m.focus(id), std::string(id) + " is not a stop on page " + m.top().id);
  MenuInput in;
  in.accept = true;
  return m.input(in);
}

}  // namespace

// The window's hosting settings on NEW GAME: the bots, the lobby, the name and the password set
// on the window by START (or handed to the dedicated server program), the password never shown.
TEST(new_game_sets_the_bots_lobby_name_and_password_for_the_hosted_match) {
  World w;
  int bots = 0;
  bool lobby = false;
  std::string name = "Shooter's Edge", password;
  w.con.cvars().bind({.name = "cl_bots", .fallback = "0", .kind = ge::console::CvarKind::integer},
                     &bots);
  w.con.cvars().bind({.name = "sv_lobby", .fallback = "0", .kind = ge::console::CvarKind::boolean},
                     &lobby);
  w.con.cvars().bind({.name = "sv_hostname", .fallback = name, .kind = ge::console::CvarKind::text},
                     &name);
  w.con.cvars().bind({.name = "sv_password", .fallback = "", .kind = ge::console::CvarKind::text},
                     &password);
  Menu m = sm::build_menu();
  ge::console::Cvars server(true);
  for (const char* c : {"deathmatch", "fraglimit", "timelimit", "teamplay"})
    server.add({.name = c, .fallback = "0"});
  sm::Host host{.console = &w.con, .server = &server, .maps = {"start", "dm6"}};
  w.con.execute("sv_hostname \"Friday night\"");
  w.con.execute("sv_password moon");
  sm::refresh(m, host);
  CHECK(!item(m, "host", "cl_bots")->disabled && !item(m, "host", "sv_lobby")->disabled);
  CHECK_MSG(item(m, "host", "sv_hostname")->entry == "Friday night",
            item(m, "host", "sv_hostname")->entry);
  CHECK_MSG(item(m, "host", "sv_password")->text == "PASSWORD  SET",
            item(m, "host", "sv_password")->text);
  m.open("multi");
  for (const MenuEvent& e : press(m, "host")) sm::apply_event(e, m, host);
  MenuInput right;
  right.right = true;
  CHECK(m.focus("map"));
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(m.focus("cl_bots"));
  for (int i = 0; i < 3; i++)
    for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(m.focus("sv_lobby"));
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(bots == 0 && !lobby);  // START sets them, not the turn of a row
  for (const MenuEvent& e : press(m, "start")) sm::apply_event(e, m, host);
  CHECK(bots == 3 && lobby && name == "Friday night" && password == "moon");
  CHECK_MSG(!w.ran.empty() && w.ran.back() == "map dm6", w.ran.back());
  // DEDICATED: the same settings handed to the server program under the same names.
  w.ran.clear();
  m.open("multi");
  for (const MenuEvent& e : press(m, "host")) sm::apply_event(e, m, host);
  CHECK(m.focus("server"));
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  for (const MenuEvent& e : press(m, "start")) sm::apply_event(e, m, host);
  CHECK(!w.ran.empty());
  const std::string line = w.ran.empty() ? std::string() : w.ran.back();
  for (const char* want : {"hostdedicated dm6", " cl_bots \"3\"", " sv_lobby \"1\"",
                           " sv_hostname \"Friday night\"", " sv_password \"moon\""})
    CHECK_MSG(line.find(want) != std::string::npos, line + " lacks" + want);
}

// The bots are sebot's (client/listen/bot_children.hpp): where no `sebot` sits beside the game, the
// host page's BOTS row is dimmed and the other hosting rows stay.
TEST(the_bots_row_is_dimmed_without_sebot) {
  World w;
  int bots = 0;
  bool lobby = false;
  w.con.cvars().bind({.name = "cl_bots", .fallback = "0", .kind = ge::console::CvarKind::integer},
                     &bots);
  w.con.cvars().bind({.name = "sv_lobby", .fallback = "0", .kind = ge::console::CvarKind::boolean},
                     &lobby);
  Menu m = sm::build_menu();
  ge::console::Cvars server(true);
  for (const char* c : {"deathmatch", "fraglimit", "timelimit", "teamplay"})
    server.add({.name = c, .fallback = "0"});
  sm::Host host{.console = &w.con, .server = &server, .maps = {"dm6"}};
  host.sebot = false;
  sm::refresh(m, host);
  CHECK(item(m, "host", "cl_bots")->disabled);
  CHECK(!item(m, "host", "sv_lobby")->disabled);
  host.sebot = true;
  sm::refresh(m, host);
  CHECK(!item(m, "host", "cl_bots")->disabled);
}
