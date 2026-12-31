// Quake III Arena's flags read off what a bot's client is sent (bot/q3/ctf_q3.hpp).
//
// ge:summary Tests for Quake III Arena's flag reader: match, bases, states, carriers, dropped flags
// ge:keywords q3 ctf capture-the-flag flag-status carrier dropped-flag test
// ge:skill bots
#include <array>
#include <cstdint>
#include <string>

#include "bot/q3/ctf_q3.hpp"
#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_config_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace {

namespace gc = ge::classic;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using shooters_edge::net::q3_ctf_bases;
using shooters_edge::net::q3_read_ctf;
using shooters_edge::net::Q3ServerStream;

const std::array<sh::Vec3f, 2> kBases = {sh::Vec3f{-1000, 0, 0}, sh::Vec3f{1000, 0, 0}};

int32_t flag_row(const char* name) {
  const auto items = gc::q3_items();
  for (size_t i = 1; i < items.size(); i++)
    if (items[i].class_name == name) return static_cast<int32_t>(i);
  return -1;
}

// A stream as a client of slot 2 on `team` holds it, the flags at `status`, in `gametype`.
Q3ServerStream stream(int gametype, int team, const char* status) {
  Q3ServerStream st;
  st.has_game = true;
  st.game.client = 2;
  st.game.strings[sv::kQ3CsServerInfo] = "\\g_gametype\\" + std::to_string(gametype);
  st.game.strings[static_cast<size_t>(sv::kQ3CsPlayers) + 2] = "n\\bot\\t\\" + std::to_string(team);
  st.game.strings[sv::kQ3CsFlagStatus] = status;
  st.newest.valid = true;
  return st;
}

gc::Q3EntityState& add(Q3ServerStream& st, int32_t number, int32_t type, sh::Vec3f at) {
  gc::Q3EntityState& e = st.entities[static_cast<size_t>(st.newest.entity_count++)];
  e = {};
  e.number = number;
  e.type = type;
  e.pos.base[0] = at.x;
  e.pos.base[1] = at.y;
  e.pos.base[2] = at.z;
  return e;
}

}  // namespace

TEST(the_bases_are_read_off_the_maps_flag_entities) {
  ge::bsp::Map map;
  map.entities.push_back({{{"classname", "team_CTF_blueflag"}, {"origin", "1000 8 -16"}}});
  map.entities.push_back({{{"classname", "team_CTF_redflag"}, {"origin", "-1000 0 24"}}});
  std::array<sh::Vec3f, 2> bases{};
  CHECK(q3_ctf_bases(map, bases));
  CHECK(bases[0].x == -1000 && bases[0].z == 24);
  CHECK(bases[1].x == 1000 && bases[1].y == 8);
  map.entities.pop_back();
  CHECK(!q3_ctf_bases(map, bases));
}

TEST(no_view_outside_capture_the_flag_or_without_a_side) {
  sb::CtfView v;
  q3_read_ctf(stream(gc::kQ3GameTeam, gc::kQ3TeamRed, "00"), 0, kBases, true, v);
  CHECK(!v.on);
  q3_read_ctf(stream(gc::kQ3GameCaptureTheFlag, gc::kQ3TeamFree, "00"), 0, kBases, true, v);
  CHECK(!v.on);
  q3_read_ctf(stream(gc::kQ3GameCaptureTheFlag, gc::kQ3TeamRed, "00"), 0, kBases, false, v);
  CHECK(!v.on);
}

TEST(both_flags_home_sit_at_their_bases_by_side) {
  sb::CtfView v;
  q3_read_ctf(stream(gc::kQ3GameCaptureTheFlag, gc::kQ3TeamBlue, "00"), 0, kBases, true, v);
  CHECK(v.on);
  CHECK(v.ours.state == sb::CtfFlagState::home && v.ours.base.x == 1000);
  CHECK(v.theirs.state == sb::CtfFlagState::home && v.theirs.at.x == -1000);
}

TEST(a_carrier_is_found_by_the_flags_power_its_own_player_too) {
  // Red's flag carried by blue's player 5 in sight; blue's flag carried by the bot itself.
  Q3ServerStream st = stream(gc::kQ3GameCaptureTheFlag, gc::kQ3TeamRed, "11");
  st.newest.player.powerups[gc::kQ3PowerBlueFlag] = 9000;
  st.newest.player.origin[0] = 300;
  add(st, 5, gc::kQ3KindPlayer, {-400, 50, 0}).powerups = 1 << gc::kQ3PowerRedFlag;
  sb::CtfView v;
  q3_read_ctf(st, 0, kBases, true, v);
  CHECK(v.ours.state == sb::CtfFlagState::carried && v.ours.carrier == 6 && v.ours.at_known);
  CHECK(v.ours.at.x == -400);
  CHECK(v.theirs.carrier == 3 && v.theirs.at.x == 300);
}

TEST(a_carried_flag_out_of_sight_is_not_known) {
  sb::CtfView v;
  q3_read_ctf(stream(gc::kQ3GameCaptureTheFlag, gc::kQ3TeamRed, "10"), 0, kBases, true, v);
  CHECK(v.ours.state == sb::CtfFlagState::carried && !v.ours.at_known);
}

TEST(a_dropped_flag_lies_where_its_item_is_and_is_kept_out_of_sight) {
  Q3ServerStream st = stream(gc::kQ3GameCaptureTheFlag, gc::kQ3TeamRed, "02");
  add(st, 40, gc::kQ3KindItem, {200, -60, 0}).model = flag_row("team_CTF_blueflag");
  sb::CtfView v;
  q3_read_ctf(st, 0, kBases, true, v);
  CHECK(v.theirs.state == sb::CtfFlagState::dropped && v.theirs.at_known);
  CHECK(v.theirs.at.x == 200 && v.theirs.at.y == -60);
  st.newest.entity_count = 0;  // gone from sight: kept where last seen
  q3_read_ctf(st, 100, kBases, true, v);
  CHECK(!v.theirs.at_known && v.theirs.at.x == 200);
}
