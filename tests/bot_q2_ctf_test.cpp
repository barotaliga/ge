// Quake II's flags read off what a bot's client is sent (bot/q2/ctf_q2.hpp).
//
// ge:summary Tests for Quake II's flag reader: match, side, flag pictures, carriers, dropped flags
// ge:keywords q2 ctf capture-the-flag flag-stat carrier dropped-flag test
// ge:skill bots
#include <array>
#include <string>

#include "bot/q2/ctf_q2.hpp"
#include "brush/map.hpp"
#include "check.hpp"

namespace {

namespace dc = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
using shooters_edge::net::q2_ctf_bases;
using shooters_edge::net::q2_ctf_side_of_look;
using shooters_edge::net::q2_read_ctf;

const std::array<sh::Vec3f, 2> kBases = {sh::Vec3f{-1000, 0, 0}, sh::Vec3f{1000, 0, 0}};

// A client's state on a capture the flag server: pictures 1..6 the flags', models 1..3.
dc::DemoState state(int joined_stat, int red_picture, int blue_picture) {
  dc::DemoState st;
  st.images = {"", "i_ctf1", "i_ctf1d", "i_ctf1t", "i_ctf2", "i_ctf2d", "i_ctf2t", "i_ctfj"};
  st.models = {"", "players/male/tris.md2", "players/male/flag1.md2", "players/male/flag2.md2"};
  if (joined_stat != 0) st.q2_stats[static_cast<size_t>(joined_stat)] = 7;
  st.q2_stats[17] = static_cast<int16_t>(red_picture);
  st.q2_stats[19] = static_cast<int16_t>(blue_picture);
  st.entities.resize(64);
  return st;
}

dc::DemoEntity& put(dc::DemoState& st, int n, int model, sh::Vec3f at) {
  dc::DemoEntity& e = st.entities[static_cast<size_t>(n)];
  e.present = true;
  e.model = model;
  e.origin = at;
  return e;
}

}  // namespace

TEST(the_bases_are_the_maps_flag_items) {
  ge::brush::Map map;
  map.entities.push_back({{{"classname", "item_flag_team2"}, {"origin", "1000 0 24"}}});
  map.entities.push_back({{{"classname", "item_flag_team1"}, {"origin", "-1000 16 24"}}});
  std::array<sh::Vec3f, 2> b{};
  CHECK(q2_ctf_bases(map, b));
  CHECK(b[0].x == -1000 && b[0].y == 16 && b[1].x == 1000);
}

TEST(no_view_before_a_side_or_off_the_mod) {
  sb::CtfView v;
  q2_read_ctf(state(0, 1, 4), kBases, true, v);
  CHECK(!v.on);
  dc::DemoState st = state(22, 1, 4);
  st.images = {"", "i_health"};  // no flag pictures: not the mod
  q2_read_ctf(st, kBases, true, v);
  CHECK(!v.on);
}

TEST(the_pictures_give_each_flags_state_by_side) {
  sb::CtfView v;
  q2_read_ctf(state(23, 3, 5), kBases, true, v);  // blue: red's flag taken, its own dropped
  CHECK(v.on);
  CHECK(v.ours.state == sb::CtfFlagState::dropped && v.ours.base.x == 1000);
  CHECK(v.theirs.state == sb::CtfFlagState::carried && !v.theirs.at_known);
}

TEST(a_carrier_by_the_flags_effect_and_a_dropped_flag_by_its_model) {
  dc::DemoState st = state(22, 2, 6);  // red: its flag dropped, blue's taken
  put(st, 4, 1, {300, 20, 0}).effects = 0x00080000;
  put(st, 40, 2, {-500, 90, 0});
  sb::CtfView v;
  q2_read_ctf(st, kBases, true, v);
  CHECK(v.theirs.carrier == 4 && v.theirs.at.x == 300 && v.theirs.at_known);
  CHECK(v.ours.at.x == -500 && v.ours.at_known);
}

TEST(a_blinking_picture_keeps_the_state_last_read) {
  sb::CtfView v;
  q2_read_ctf(state(22, 1, 6), kBases, true, v);
  CHECK(v.theirs.state == sb::CtfFlagState::carried);
  q2_read_ctf(state(22, 1, 0), kBases, true, v);
  CHECK(v.theirs.state == sb::CtfFlagState::carried);
}

TEST(a_side_by_its_skin) {
  CHECK(q2_ctf_side_of_look("male/ctf_r") == 1);
  CHECK(q2_ctf_side_of_look("female/ctf_b") == 2);
  CHECK(q2_ctf_side_of_look("male/grunt") == 0);
}

TEST(the_bots_own_carrying_is_read_off_its_blinking_flag_and_kept) {
  sb::CtfView v;
  dc::DemoState st = state(22, 1, 6);  // red: blue's flag taken
  st.player = 4;
  q2_read_ctf(st, kBases, true, v);
  CHECK(v.theirs.state == sb::CtfFlagState::carried && v.theirs.carrier == -1);
  st.q2_stats[21] = 4;  // the status bar shows blue's flag: the bot holds it
  q2_read_ctf(st, kBases, true, v);
  CHECK(v.theirs.carrier == 5);
  st.q2_stats[21] = 0;  // the blink's dark half: still its own
  q2_read_ctf(st, kBases, true, v);
  CHECK(v.theirs.carrier == 5);
  st.q2_stats[19] = 4;  // home again: no carrier
  q2_read_ctf(st, kBases, true, v);
  CHECK(v.theirs.state == sb::CtfFlagState::home && v.theirs.carrier == -1);
}
