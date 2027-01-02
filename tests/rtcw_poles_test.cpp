// The flags of a Return to Castle Wolfenstein match as they are drawn.
//
// ge:summary RtCW's flagpoles: each movement's frames, its start remembered, the pole in the scene
// ge:keywords rtcw rtcw_poles flagpole flag checkpoint frames rises flies scene test
// ge:skill shooter morph
#include "shooters_edge/games/rtcw/client/rtcw_poles.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr int32_t kBare = 0, kRises = 1, kFlies = 3, kLongMs = 60000;

gc::RtcwEntityState pole(int32_t number, int32_t does) {
  gc::RtcwEntityState s{};
  s.number = number;
  s.type = gc::rtcw_mp_type(18);
  s.model = 1;
  s.frame = does;
  return s;
}

}  // namespace

TEST(a_bare_pole_stands_still_and_a_flag_goes_up_once) {
  CHECK(cl::rtcw_pole_posed(kBare, kLongMs).frame == 0);
  CHECK(cl::rtcw_pole_posed(kBare, kLongMs).part == 0);
  const cl::RtcwPosed first = cl::rtcw_pole_posed(kRises, 0);
  CHECK(first.before == 0 && first.frame == 1 && first.part == 1);
  const cl::RtcwPosed up = cl::rtcw_pole_posed(kRises, kLongMs);
  CHECK(up.frame == 14 && up.before == 14 && up.part == 0);
  CHECK(cl::rtcw_pole_posed(99, 500).frame == 0);  // no such movement
}

TEST(a_flag_that_flies_never_stops) {
  bool moved = true, inside = true;
  for (int32_t at = 0; at < kLongMs; at += 66) {
    const cl::RtcwPosed p = cl::rtcw_pole_posed(kFlies, at);
    moved = moved && p.frame != p.before;
    inside = inside && p.frame >= 20 && p.frame < 231;
  }
  CHECK(moved);
  CHECK(inside);
}

TEST(a_movement_counts_from_when_it_was_first_seen) {
  std::vector<cl::RtcwPole> poles;
  cl::rtcw_poles_seen(std::vector{pole(70, kBare)}, 1000, poles);
  cl::rtcw_poles_seen(std::vector{pole(70, kRises)}, 2000, poles);
  cl::rtcw_poles_seen(std::vector{pole(70, kRises)}, 2500, poles);
  CHECK(poles.size() == 1);
  CHECK(cl::rtcw_pole_from(poles, 70) == 2000);
  CHECK(cl::rtcw_pole_from(poles, 71) == 0);
  cl::rtcw_poles_seen(std::vector{pole(70, kRises)}, 400, poles);  // a recording wound back
  CHECK(cl::rtcw_pole_from(poles, 70) == 400);
}

TEST(a_matchs_pole_is_drawn_at_its_frame) {
  cl::RtcwSceneBook book =
      cl::rtcw_scene_book(std::vector<std::string>(2048), gc::RtcwRelease::kMulti, 1);
  book.models[1] = "models/a_pole.md3";
  const std::vector all{pole(70, kRises)};
  const std::vector<cl::RtcwPole> poles{{.entity = 70, .movement = kRises, .from_ms = 1000}};
  cl::RtcwSceneIn in;
  in.entities = all, in.poles = poles;
  in.time_ms = 1000 + 66 * 4, in.wire = true;
  cl::RtcwScene s;
  cl::rtcw_scene(book, in, &s);
  CHECK(s.models.size() == 1);
  if (s.models.size() != 1) return;
  CHECK(s.models[0].before == 4 && s.models[0].frame == 5);
}
