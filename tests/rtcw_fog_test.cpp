// Return to Castle Wolfenstein's view fog (games/rtcw/defs/rtcw_fog.hpp): what a map, its water and
// its fog changers ask for, the server's words there and back, and one fog turning into another.
//
// ge:summary Tests of Return to Castle Wolfenstein's view fog: its sources, its words, its turns
// ge:keywords test rtcw rtcw_fog fog-fade target_fog fog-words underwater-fog
// ge:skill testing classic
#include "shooters_edge/games/rtcw/defs/rtcw_fog.hpp"

#include "check.hpp"

namespace {

using namespace ge::classic;
using To = RtcwFogTurn::To;
constexpr RtcwRelease kSingle = RtcwRelease::kSingle;
constexpr RtcwRelease kMulti = RtcwRelease::kMulti;
constexpr float kGrey[3] = {0.25f, 0.25f, 0.5f};

RtcwNamedFog named(bool by_distance, float value) {
  return {.set = true, .by_distance = by_distance, .value = value, .colour = {0.25f, 0.25f, 0.5f}};
}

TEST(a_map_names_a_fog_by_distance_or_by_density) {
  const RtcwFogTurn far = rtcw_map_fog(named(true, 2700.75f));
  CHECK(far.to == To::kFog && far.ms == 0);
  CHECK(far.fog.by_distance && far.fog.clears && far.fog.end == 2700);  // whole units
  const RtcwFogTurn thick = rtcw_map_fog(named(false, 0.001f));
  CHECK(!thick.fog.by_distance && !thick.fog.clears && thick.fog.density == 0.001f);
  CHECK(rtcw_map_fog({}).to == To::kNone);
}

TEST(water_with_a_density_of_nothing_leaves_the_fog_alone) {
  bool changes = false;
  CHECK(rtcw_water_fog(named(true, 300), changes).ms == 200 && changes);
  CHECK(rtcw_water_fog({}, changes).to == To::kNone && changes);
  rtcw_water_fog(named(false, 0), changes);
  CHECK(!changes);
}

TEST(the_words_say_the_same_fog_back) {
  const RtcwFogTurn thick = rtcw_map_fog(named(false, 0.000095f));
  CHECK(rtcw_fog_words(thick) == "0.000000 5.000000 0.000095 0.250000 0.250000 0.500000 0");
  const RtcwFogTurn back = rtcw_read_fog(rtcw_fog_words(thick), kSingle);
  CHECK(back.to == To::kFog && back.fog.density == thick.fog.density && back.fog.end == 5);
  CHECK(rtcw_fog_words(RtcwFogTurn{}) == "0");
  CHECK(rtcw_read_fog("0", kSingle).to == To::kNone);
  CHECK(rtcw_read_fog("", kSingle).to == To::kNone);
  // Multiplayer's "no far distance" is the map's own fog, over the time asked.
  const RtcwFogTurn home = rtcw_read_fog("1 0 1 0 0 0 750", kMulti);
  CHECK(home.to == To::kMap && home.ms == 750);
}

TEST(a_fog_changer_reads_its_keys_as_its_release_does) {
  const RtcwTargetFog one = rtcw_target_fog(kSingle, "2200", "", ".5", kGrey);
  CHECK(rtcw_fog_words(one) == "1.000000 2200.000000 1.000000 0.250000 0.250000 0.500000 500");
  CHECK(rtcw_target_fog(kSingle, "20000", "64", "", kGrey).ms == 500);
  CHECK(rtcw_target_fog(kSingle, "20000", "64", "", kGrey).start == 64);
  CHECK(rtcw_target_fog(kMulti, "20000", "64", "", kGrey).ms == 0);
  CHECK(rtcw_target_fog(kMulti, "20000", "64", "", kGrey).start == 1);
}

TEST(a_turn_moves_the_distances_and_the_colour_evenly) {
  RtcwFogFade fade;
  CHECK(!fade.at(0).on);
  fade.turn(rtcw_read_fog("0 1000 1 0 0 0 400", kSingle), {}, 100);
  CHECK(fade.at(100).end == 1000);  // out of no fog, at once
  fade.turn(rtcw_read_fog("0 3000 1 1 0 0 400", kSingle), {}, 200);
  CHECK(fade.at(300).end == 1500 && fade.at(300).colour[0] == 0.25f);
  // Turned again half way: from what is seen.
  CHECK(fade.at(400).end == 2000);
  fade.turn(rtcw_read_fog("0 1000 1 1 0 0 400", kSingle), {}, 400);
  CHECK(fade.at(600).end == 1500);
  CHECK(fade.at(800).end == 1000 && fade.at(5000).end == 1000);
}

TEST(a_change_of_kind_and_no_fog_come_at_once) {
  RtcwFogFade fade;
  fade.turn(rtcw_map_fog(named(false, 0.001f)), {}, 0);
  fade.at(0);
  fade.turn(rtcw_read_fog("0 300 1 0 0 0 200", kSingle), {}, 10);
  CHECK(fade.at(10).by_distance && fade.at(10).end == 300);
  fade.turn(rtcw_read_fog("0", kSingle), {}, 20);
  CHECK(!fade.at(20).on);
}

TEST(multiplayer_goes_back_to_the_maps_fog_when_it_has_one) {
  RtcwFogFade fade;
  fade.turn(rtcw_read_fog("0 300 1 0 0 0 0", kMulti), {}, 0);
  CHECK(fade.at(0).end == 300);
  const RtcwFogTurn home = rtcw_read_fog("1 0 1 0 0 0 0", kMulti);
  fade.turn(home, {}, 10);
  CHECK(fade.at(10).end == 300);
  fade.turn(home, rtcw_map_fog(named(true, 8000)).fog, 20);
  CHECK(fade.at(20).end == 8000);
}

}  // namespace
