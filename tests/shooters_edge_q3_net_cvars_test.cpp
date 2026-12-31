// Quake III Arena's join settings as the console holds them: the game's names, defaults and
// ranges, its spelling of the shared packet rate, and its two buttons.
//
// ge:summary Tests: Quake III Arena's join settings' defaults, synonyms and buttons
// ge:keywords test q3 cvars add_q3_net_cvars cl_maxpackets cl_timenudge cl_allowdownload snaps
// ge:skill console testing
// ge:test tests/shooters_edge_q3_net_cvars_test.cpp
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q3/client/q3_net_cvars.hpp"

namespace {

namespace con = ge::console;

std::string value(const con::Console& c, const char* name) {
  const con::Cvar* v = c.cvars().find(name);
  return v != nullptr ? v->value : std::string("(none)");
}

TEST(the_join_settings_start_as_the_game_ships_them) {
  con::Console c{false};
  shooters_edge::client::add_q3_net_cvars(c);
  CHECK(value(c, "cl_c2spps") == "30" && value(c, "cl_timenudge") == "0");
  CHECK(value(c, "cl_allowdownload") == "0");
  CHECK(value(c, "cl_packetdup") == "1" && value(c, "cl_nodelta") == "0");
  CHECK(value(c, "cl_timeout") == "200" && value(c, "cl_shownet") == "0");
  CHECK(value(c, "cl_showsend") == "0" && value(c, "cl_showtimedelta") == "0");
  CHECK(value(c, "cl_maxping") == "800");
  CHECK(value(c, "activeAction").empty() && value(c, "cl_anonymous") == "0");
  CHECK(value(c, "cl_serverStatusResendTime") == "750");  // the game's spellings found
  // The player's info as the game sends it.
  CHECK(value(c, "name") == "UnnamedPlayer" && value(c, "rate") == "3000");
  CHECK(value(c, "headmodel").empty() && value(c, "cg_predictItems") == "1");
  CHECK(value(c, "team_model") == "james" && value(c, "team_headmodel") == "*james");
  CHECK(value(c, "teamtask") == "0" && value(c, "sex") == "male");
  // The window's state: running, nothing paused or hosted, and a player's line moves none.
  c.execute("cl_paused 1");
  CHECK(value(c, "cl_running") == "1" && value(c, "cl_paused") == "0");
  CHECK(value(c, "sv_running") == "0" && value(c, "sv_paused") == "0");
  // What only the window writes: a player's line does not move it.
  c.execute("cl_downloadname pak9.pk3");
  CHECK(value(c, "cl_downloadname").empty() && value(c, "cl_downloadsize") == "0");
  CHECK(value(c, "cl_currentserveraddress").empty() && value(c, "cl_downloadcount") == "0");
}

TEST(the_games_packet_setting_is_the_shared_one_and_the_nudge_is_held_to_its_range) {
  con::Console c{false};
  shooters_edge::client::add_q3_net_cvars(c);
  c.execute("cl_maxpackets 60");
  CHECK_MSG(value(c, "cl_c2spps") == "60", value(c, "cl_c2spps"));
  c.execute("cl_timenudge -80");
  CHECK_MSG(value(c, "cl_timenudge") == "-30", value(c, "cl_timenudge"));
}

TEST(the_remote_consoles_address_is_spelt_the_games_way_only_where_the_window_has_it) {
  con::Console c{false};
  shooters_edge::client::add_q3_net_cvars(c);
  CHECK(c.cvars().find("rconaddress") == nullptr);
  con::Console w{false};
  w.cvars().add({.name = "rcon_address", .fallback = "", .kind = con::CvarKind::text});
  shooters_edge::client::add_q3_net_cvars(w);
  w.execute("rconaddress 10.0.0.1");
  CHECK_MSG(value(w, "rcon_address") == "10.0.0.1", value(w, "rcon_address"));
}

}  // namespace
