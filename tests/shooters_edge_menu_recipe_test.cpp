// Shooter's Edge's main menu driven by a recipe (games/shooters_edge/menu, docs/console.md §
// Recipes): the recipe's commands exist only in a window started for recipes; `menu_press`,
// `menu_select` and `menu_list` open, press and read the page up, classic enhance's own rows
// (the enhancing page's PLAY) among them.
//
// ge:summary Tests the main menu driven by a recipe: menu_press, menu_select, menu_bind, menu_list
// ge:keywords test menu recipe menu_press menu_select menu_list menu_bind window-recipes enhancing
// ge:keywords play rebind customize-controls
// ge:skill ui testing
#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/binds.hpp"
#include "console/console.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace sm = shooters_edge::menu;

namespace {

// A console like the window's: the commands the menu's rows need.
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

}  // namespace

TEST(a_recipe_drives_the_menu_only_in_a_window_started_for_recipes) {
  World plain;  // a player's window: none of a recipe's commands
  sm::GameMenu p;
  p.add_cvars(plain.con);
  for (const char* word : {"menu_press", "menu_select", "menu_list", "sleep"})
    CHECK_MSG(plain.con.commands().count(word) == 0, word);
  World w;  // -recipes
  sm::GameMenu g;
  g.add_cvars(w.con, true);
  sm::Host host{.console = &w.con, .maps = {"start"}};
  w.con.execute("menu_press down");  // a closed menu with nothing opening it: refused
  CHECK(!w.con.problems().empty());
  w.con.clear_problems();
  g.update({}, false, host, 0.016);
  CHECK(!g.open());
  w.con.execute("menu_list");
  CHECK(w.con.output().back() == "menu closed");
  w.con.execute("menu_press escape");  // a closed menu opened, as the key does
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.main().top().id == "main");
  w.con.execute("menu_select options");
  g.update({}, false, host, 0.016);
  CHECK(g.main().top().id == "options");
  w.con.execute("menu_press down down");  // one key a frame
  g.update({}, false, host, 0.016);
  g.update({}, false, host, 0.016);
  CHECK(g.main().focused() != nullptr);
  const std::string focused = g.main().focused()->id;
  w.con.execute("menu_list");
  CHECK(w.con.output().back().find("\n> " + focused + " ") != std::string::npos);
  w.con.execute("menu_select nowhere");
  CHECK(!w.con.problems().empty());
}

#if SE_CLASSIC_ENHANCE  // classic enhance's settings and pages exist only when it is built in
TEST(a_recipe_reads_and_presses_classic_enhances_own_rows) {
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con, true);  // -recipes
  sm::Host host{.console = &w.con, .maps = {"start"}};
  g.set_game((std::filesystem::temp_directory_path() / "ge_se_menu_recipe_enhance").string());
  g.show(host, "enhanced");
  w.con.execute("menu_select enhance");
  g.update({}, false, host, 0.016);
  CHECK(g.in_enhance());
  // The enhancing page is read as rows, as any page is, and its rows are pressed by id.
  w.con.execute("menu_list");
  CHECK(w.con.output().back().starts_with("page enhancing \"ENHANCING\""));
  CHECK(w.con.output().back().find(" play \"PLAY\"") != std::string::npos);
  w.con.execute("menu_select back");
  CHECK(w.con.problems().empty());
  g.update({}, false, host, 0.016);
  CHECK(!g.in_enhance());
  CHECK(g.main().top().id == "enhanced");
}
#endif

// CUSTOMIZE CONTROLS rebound by a recipe: `menu_select` presses a row, which waits for a key, and
// `menu_bind` gives it one the next frame, as a key pressed in the window would; escape leaves
// the row as it was, backspace clears it, and with no row waiting the command is refused.
TEST(a_recipe_rebinds_a_move_on_customize_controls) {
  World w;
  w.con.add_button("speed", "");  // the move WALK / RUN binds: a row is live only with it
  sm::GameMenu g;
  g.add_cvars(w.con, true);  // -recipes
  sm::Host host{.console = &w.con, .maps = {"start"}};
  w.con.execute("menu_bind shift");  // nothing waiting
  CHECK(!w.con.problems().empty());
  w.con.clear_problems();
  g.show(host, "controls");
  const auto bound = [&w](const char* key) {
    return w.con.binds().get(ge::console::BindMode::game, key);
  };
  w.con.execute("menu_select c6");  // WALK / RUN
  g.update({}, false, host, 0.016);
  CHECK(g.waiting_key());
  w.con.execute("menu_bind nosuchkey");
  CHECK(!w.con.problems().empty());
  w.con.clear_problems();
  w.con.execute("menu_bind SHIFT");
  CHECK(w.con.problems().empty());
  g.update({}, false, host, 0.016);
  CHECK(!g.waiting_key());
  CHECK(bound("shift") == "+speed");
  w.con.execute("menu_list");
  CHECK(w.con.output().back().find("c6 \"WALK / RUN\" = SHIFT") != std::string::npos);
  w.con.execute("menu_select c6");  // escape: the row as it was
  g.update({}, false, host, 0.016);
  w.con.execute("menu_bind escape");
  g.update({}, false, host, 0.016);
  CHECK(!g.waiting_key() && bound("shift") == "+speed");
  w.con.execute("menu_select c6");  // backspace: cleared
  g.update({}, false, host, 0.016);
  w.con.execute("menu_bind backspace");
  g.update({}, false, host, 0.016);
  CHECK(!g.waiting_key() && bound("shift").empty());
  CHECK(w.con.problems().empty());
}
