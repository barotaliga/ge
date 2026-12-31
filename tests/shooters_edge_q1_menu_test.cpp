// Quake's menu (games/shooters_edge/games/q1/menu): its episodes and levels follow the maps the
// packs hold, the host page keeps EPISODE, LEVEL and MAP together over them, and its quit box holds
// its eight jokes, which the shell's classic pages do not.
//
// ge:summary Tests Quake's menu: its episodes and levels, the host page's rows, its quit jokes
// ge:keywords test q1 menu q1_menu episodes level host-page quit-box quit-joke
// ge:skill ui testing
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q1/menu/q1_episodes.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "ui/menu.hpp"

namespace sm = shooters_edge::menu;
using ge::ui::Item;
using ge::ui::Menu;
using ge::ui::MenuEvent;
using ge::ui::MenuInput;

namespace {

struct World {
  ge::console::Console con;
  std::vector<std::string> ran;
  World() {
    for (const char* c : {"map", "sv", "quit", "toggleconsole"})
      con.add_command(c, "", [this, c](ge::console::Console&, const ge::console::Args& a) {
        ran.push_back(std::string(c) + (a.size() > 1 ? " " + a.rest(0) : ""));
      });
  }
};

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const ge::ui::Page* p = m.page(page);
  return p ? p->find(id) : nullptr;
}

}  // namespace

TEST(quakes_episodes_follow_the_maps_the_packs_hold) {
  std::vector<std::string> shareware = {"start"};
  for (int i = 1; i <= 8; i++) shareware.push_back("e1m" + std::to_string(i));
  std::vector<sm::Episode> eps = sm::q1_episodes(shareware);
  CHECK(eps.size() == 2 && eps[0].name == "Welcome to Quake" && eps[1].name == "Doomed Dimension");
  CHECK(eps[1].levels.size() == 8 && eps[1].levels[0].name == "Slipgate Complex");
  std::vector<std::string> full = shareware;
  for (const char* m : {"e2m1", "e3m1", "e4m1", "end", "dm1"}) full.emplace_back(m);
  eps = sm::q1_episodes(full);
  CHECK(eps.size() == 7 && eps[6].name == "Deathmatch Arena" && eps[6].levels.size() == 6);
  int e = -1, l = -1;
  CHECK(sm::level_of(eps, "e3m4", &e, &l) && e == 3 && l == 3);
  CHECK(eps[3].levels[3].name == "Satan's Dark Delight");
  CHECK(!sm::level_of(eps, "aerowalk", &e, &l));
  eps = sm::q1_episodes(std::vector<std::string>{"start", "hip1m1", "hip2m1", "hipdm1"});
  CHECK(eps.size() == 4 && eps[0].name == "Scourge of Armagon" &&
        eps[0].levels[0].name == "Command HQ");
  eps = sm::q1_episodes(std::vector<std::string>{"start", "r1m1", "ctf1"});
  CHECK(eps.size() == 3 && eps[2].levels[0].map == "ctf1");
  CHECK(sm::q1_episodes(std::vector<std::string>{"q2dm1"}).empty());
}

TEST(the_host_page_keeps_episode_level_and_map_together) {
  World w;
  Menu m = sm::build_menu(sm::q1_menu());
  sm::Host host{.console = &w.con,
                .maps = {"start", "e1m1", "e1m2", "e2m1", "aerowalk"},
                .table = &sm::q1_menu()};
  sm::refresh(m, host);
  CHECK(!item(m, "host", "episode")->disabled);
  CHECK(item(m, "host", "episode")->choices.size() == 3);  // its first three episodes
  m.open("host");
  CHECK(m.focus("episode"));
  MenuInput right;
  right.right = true;
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  const Item* map = item(m, "host", "map");
  CHECK(map->choices[static_cast<size_t>(map->choice)] == "e1m1");
  CHECK(item(m, "host", "level")->choices[0] == "Slipgate Complex");
  CHECK(m.focus("level"));
  for (const MenuEvent& e : m.input(right)) sm::apply_event(e, m, host);
  CHECK(map->choices[static_cast<size_t>(map->choice)] == "e1m2");
  // A map picked that a list holds sets its episode and level; another keeps them.
  CHECK(m.focus("map"));
  MenuInput left;
  left.left = true;
  for (const MenuEvent& e : m.input(left)) sm::apply_event(e, m, host);
  CHECK(map->choices[static_cast<size_t>(map->choice)] == "e1m1");
  CHECK(item(m, "host", "level")->choice == 0);
}

TEST(quakes_quit_box_holds_eight_jokes_of_four_lines_of_24) {
  const std::span<const sm::QuitJoke> jokes = sm::q1_quit_jokes();
  CHECK(jokes.size() == 8);
  for (const sm::QuitJoke& joke : jokes)
    for (const std::string_view line : joke) CHECK(line.size() == 24);
  CHECK(jokes[4][0] == " Press Y to quit like a ");
  CHECK(sm::q1_menu().quit_jokes.size() == 8 && sm::classic_menu().quit_jokes.empty());
}
