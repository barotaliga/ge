// LOAD and SAVE opened by a console command (games/shooters_edge/menu/game_menu.hpp): the page
// says it is coming before the frame that opens it, so the window reads the slots' lines first.
//
// ge:summary Tests LOAD opened by a command: the slots' lines read before the page shows
// ge:keywords test menu load-game save-slots menu_load pushmenu toggling
// ge:skill ui testing
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/q2/menu/q2_pages.hpp"

namespace sm = shooters_edge::menu;

// A page a command opens (`menu_load`, `pushmenu loadgame`) says so before the frame that opens
// it, so the window reads the slots' lines first and a save made since shows.
TEST(a_command_opening_load_lets_the_window_read_the_slots_first) {
  ge::console::Console con;
  sm::GameMenu g;
  g.add_cvars(con);
  g.set_table(sm::q2_menu());
  sm::Host host{.console = &con, .table = &sm::q2_menu()};
  host.saves.assign(sm::slot_names(sm::q2_menu()).size(), {});
  CHECK(!g.toggling());
  for (const char* line : {"menu_load", "pushmenu loadgame"}) {
    con.execute(line);
    CHECK_MSG(g.toggling(), line);
    host.saves[3] = "the outer base";  // what the window reads when it is told
    g.update({}, false, host, 0.016);
    CHECK(!g.toggling() && g.open() && g.main().top().id == "load");
    const ge::ui::Page* load = g.main().page("load");
    const ge::ui::Item* slot = load != nullptr ? load->find("save3") : nullptr;
    CHECK(slot != nullptr && slot->text == "the outer base");
    g.hide();
    host.saves[3].clear();
  }
}
