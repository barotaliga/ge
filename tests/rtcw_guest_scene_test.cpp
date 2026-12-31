// The older games' monsters as the campaign's picture is told them (rtcw_guest_scene.hpp).
//
// ge:summary Test: a guest is read off its body, eased between frames, and its lines laid once
// ge:keywords test rtcw classic-remix sv_monsters guest scene frame-between rail bolt
// ge:skill classic render testing
#include "shooters_edge/games/rtcw/client/rtcw_guest_scene.hpp"

#include <cmath>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_guest_gibs.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

TEST(a_line_is_told_once_and_stays_where_it_was) {
  gc::RtcwEntityState s;
  s.type = 40 + gc::kRtcwEventGuestLine;
  s.origin2[0] = 10, s.pos.base[0] = 500;
  s.number = 700, s.other_entity = 4, s.frame = 1;
  std::vector<cl::RtcwGuestLine> told;
  cl::rtcw_guest_line(s, &told);
  CHECK(told.size() == 1 && told[0].strand == 1 && told[0].owner == 4 && told[0].from[0] == 10 &&
        told[0].to[0] == 500);
  cl::RtcwWornLines lines;
  cl::rtcw_lay_guest_lines(lines, told, 1000);
  cl::rtcw_lay_guest_lines(lines, told, 1050);
  CHECK(lines.strands.size() == 1 && lines.strands[0].made_ms == 1000);
  ge::core::Rng dice(1);
  const auto all = [](const auto&, const auto&) { return 1.0F; };
  cl::step_rtcw_worn_lines(lines, {}, 1050, dice, all);
  // 490 units in seventeen pieces of thirty, the last ending where the line does.
  CHECK(lines.pieces.size() == 17 && lines.pieces[0].strand == 1 && lines.pieces[0].at[0] == 10);
  CHECK(std::fabs(lines.pieces.back().at[0] - 470) < 0.01F);
  told[0].entity = 701, told[0].to[0] = 100;  // its next takes the last one's place
  cl::rtcw_lay_guest_lines(lines, told, 1100);
  CHECK(lines.strands.size() == 1 && lines.strands[0].to[0] == 100);
  cl::rtcw_lay_guest_lines(lines, told, 1300);  // still told, and out of sight
  cl::step_rtcw_worn_lines(lines, {}, 1300, dice, all);
  CHECK(lines.pieces.empty());
  lines.strands.clear();
  told[0].strand = 0;  // a rail is Quake II's own, thrown elsewhere
  cl::rtcw_lay_guest_lines(lines, told, 1300);
  CHECK(lines.strands.empty());
}

#if SE_BUILT_Q1 && SE_BUILT_Q2

TEST(only_a_body_wears_a_guest) {
  gc::RtcwEntityState s;
  s.number = 5;
  s.type = gc::kRtcwTypePlayer;
  CHECK(cl::rtcw_told_guest(s) == 0);
  s.model2 = gc::rtcw_guest_named("monster_ogre");
  CHECK(s.model2 > 0 && cl::rtcw_told_guest(s) == s.model2);
  s.type = gc::kRtcwTypePlayer + 1;
  CHECK(cl::rtcw_told_guest(s) == 0);
}

TEST(a_guest_moves_between_its_frames_over_a_tenth_of_a_second) {
  cl::RtcwGuestPaces paces;
  cl::RtcwSceneFigure f;
  f.entity = 3;
  f.guest = gc::rtcw_guest_named("monster_ogre");
  f.guest_frame = 10;
  f.origin[2] = 100;
  f.angles[0] = 40;  // it looks down, and stands upright
  cl::RtcwSceneModel m = paces.place(f, 1000);
  CHECK(m.frame == 10 && m.before == 10 && m.axes[2][2] == 1);
  CHECK(m.origin[2] == 100 - 24 - gc::rtcw_guest(f.guest).floor);
  f.guest_frame = 11;
  m = paces.place(f, 1100);
  CHECK(m.frame == 11 && m.before == 10 && m.back == 1);
  m = paces.place(f, 1150);
  CHECK(std::fabs(m.back - 0.5F) < 0.01F);
  CHECK(paces.place(f, 1300).back == 0);
}

TEST(a_guest_flies_apart_into_its_own_games_pieces) {
  ge::core::Rng dice{7};
  const auto apart = [&dice](std::string_view name, int32_t hard) {
    return cl::rtcw_guest_gibs(gc::rtcw_guest_named(name), {0, 0, 100}, hard, dice);
  };
  // Quake's: three pieces and the head, twice as fast from far under no health.
  const auto grunt = apart("monster_army", 40), hard = apart("monster_army", 90);
  CHECK(grunt.size() == 4 && hard.size() == 4);
  for (const auto& g : grunt) CHECK(g.way.z >= 140 && g.way.z <= 210);
  for (const auto& g : hard) CHECK(g.way.z >= 400 && g.way.z <= 600);
  // Quake II's: a guard's three bits of meat, chest and head; a tank's metal.
  CHECK(apart("monster_soldier", 60).size() == 5);
  CHECK(apart("monster_tank", 200).size() == 7);
  for (const auto& g : apart("monster_gunner", 60)) CHECK(g.lasts_s >= 10 && g.lasts_s <= 20);
  CHECK(cl::rtcw_guest_gibs(0, {}, 50, dice).empty());
}

#endif
