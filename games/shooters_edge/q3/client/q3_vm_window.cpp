// `vminfo` and `vmprofile` IN QUAKE III ARENA'S WINDOW: the two modules the window may host (a
// mod's client game, q3_game_screen.hpp, and its menus, q3_hosted_menus.hpp), listed with their
// sizes or named as ours built in, and profiled as the server's game module is
// (q3/server/q3_vm_words.hpp).
//
// ge:summary Quake III Arena's vminfo and vmprofile in the window, over the hosted cgame and ui
// ge:keywords q3 vminfo vmprofile cgame ui hosted-module window module-profile
// ge:skill progs console shooter
// ge:test tests/shooters_edge_q3_vm_words_test.cpp
#include <string>
#include <vector>

#include "shooters_edge/q3/client/q3_cvars.hpp"
#include "shooters_edge/q3/client/q3_hosted_menus.hpp"
#include "shooters_edge/q3/server/q3_vm_words.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_q3_vm_words(con::Console& c, Q3GameScreen* screen) {
  const auto print = [](con::Console& k, const std::vector<std::string>& lines) {
    for (const std::string& line : lines) k.print(line);
  };
  c.add_command(
      "vminfo", "vminfo: Lists the modules this window runs: a mod's own HUD and menus, or ours.",
      [screen, print](con::Console& k, const con::Args&) {
        print(k, server::q3_window_vm_info(screen != nullptr ? screen->hosted_core() : nullptr,
                                           q3_hosted_menus_core()));
      });
  c.add_command(
      "vmprofile",
      "vmprofile [cgame|ui]: Starts counting where a mod's HUD or menus spend their "
      "time; typed again, prints it by function, heaviest first.",
      [screen, print](con::Console& k, const con::Args& a) {
        print(k, server::q3_window_vm_profile(
                     a.size() > 1 ? std::string_view(a[1]) : std::string_view{},
                     screen != nullptr ? screen->hosted_core() : nullptr, q3_hosted_menus_core()));
      });
}

}  // namespace shooters_edge::client
