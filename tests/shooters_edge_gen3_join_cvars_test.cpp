// The third generation's join settings (games/shooters_edge/client/join/gen3_join_cvars.hpp) as a
// game other than the first on it registers them: its default handed in, the ranges, the spellings,
// and what only the window writes.
//
// ge:summary Tests: the join settings a game of the third generation registers
// ge:keywords test gen3 cvars join-settings add_gen3_join_cvars snaps handicap cl_maxpackets
// ge:skill console net testing
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/join/gen3_join_cvars.hpp"

namespace con = ge::console;
namespace client = shooters_edge::client;

namespace {

std::string value(const con::Console& c, const char* name) {
  const con::Cvar* v = c.cvars().find(name);
  return v != nullptr ? v->value : std::string("(none)");
}

}  // namespace

TEST(a_game_hands_in_its_default_and_the_rest_is_the_generations) {
  con::Console c{false};
  c.execute("seta handicap 70");  // a config read before the game was loaded
  client::add_gen3_join_cvars(c);
  CHECK(value(c, "snaps") == "20" && value(c, "handicap") == "70" && value(c, "sex") == "male");
  CHECK(c.cvars().find("snaps")->values == "1..125: that many a second (20 the default)");
  CHECK(value(c, "cl_maxpackets") == "30" || value(c, "cl_c2spps") == "30");
  CHECK(value(c, "cl_packetdup") == "1" && value(c, "cl_maxping") == "800");
  con::Console more{false};
  client::add_gen3_join_cvars(more, {.snaps = 40});
  CHECK(value(more, "snaps") == "40");
}

TEST(the_ranges_hold_and_the_windows_own_are_not_the_players) {
  con::Console c{false};
  client::add_gen3_join_cvars(c);
  c.execute("cl_timenudge 90\nhandicap 1\nsnaps 500\ncl_maxpackets 60\n");
  CHECK(value(c, "cl_timenudge") == "30" && value(c, "handicap") == "5");
  CHECK(value(c, "snaps") == "125" && value(c, "cl_c2spps") == "60");
  c.execute("sv_running 1\ncl_downloadname a.pk3\ncl_downloadsize 9\n");
  CHECK(value(c, "sv_running") == "0" && value(c, "cl_running") == "1");
  CHECK(value(c, "cl_downloadname").empty() && value(c, "cl_downloadsize") == "0");
}
