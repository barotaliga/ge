// What another game's map does on a match's rules (games/rtcw/server/rtcw_foreign_parts.hpp): doors
// and lifts that open to who comes near, teleporters that kill who stands at the far end, trains
// from corner to corner, and a start for everyone where a map has too few.
//
// ge:summary Tests of approach doors, lifts, teleporters, trains and starts on another game's map
// ge:keywords rtcw foreign-map remix approach lift trigger_teleport telefrag func_train test
// ge:skill shooter classic
#include <cmath>
#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_foreign_parts.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

// The two sides' starts far from brush model 1, the box at 150..250 along x and 100 high.
constexpr std::string_view kSides = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "-1000 0 24"
}
{
"classname" "team_CTF_redspawn"
"spawnflags" "3"
"origin" "-1000 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-1000 600 24"
}
{
"classname" "team_CTF_bluespawn"
"spawnflags" "3"
"origin" "-1000 600 24"
}
)";

RtcwMatchField on(std::string_view things, bool foreign = true) {
  return {std::string(kSides) + std::string(things), "red", "blue",
          [foreign](sv::RtcwRulesSettings& s) { s.foreign = foreign; }};
}

// The entity of brush model 1, and how far it has moved from where it is drawn.
float moved(const RtcwMatchField& f, int axis) {
  for (size_t n = 0; n < f.rules->game.sp.size(); ++n)
    if (f.rules->game.sp[n].number >= 0 && f.rules->game.sp[n].model == "*1") {
      const auto& at = f.rules->game.ents[n].r.origin;
      return axis == 0 ? at.x : axis == 1 ? at.y : at.z;
    }
  CHECK_MSG(false, "no entity has brush model 1");
  return 0;
}

constexpr std::string_view kDoor = R"({
"classname" "func_door"
"model" "*1"
"angle" "-1"
"speed" "400"
"wait" "1"
"approach" "near"
}
)";

// Slot 0 lives through a move: what a body does as it moves is what sets these off.
void step(RtcwMatchField& f, int32_t ms) {
  for (int32_t t = 0; t < ms; t += 50) {
    sv::rtcw_foreign_moved(*f.rules, 0);
    f.frames(50);
  }
}

}  // namespace

TEST(a_door_opens_to_who_comes_near_and_shuts_behind_him) {
  RtcwMatchField f = on(kDoor);
  CHECK(f.rules->foreign.approaches.size() == 1);
  f.stand(0, 0, 0);  // 150 from it
  step(f, 500);
  CHECK(moved(f, 2) == 0);
  f.stand(0, 110, 0);
  step(f, 2500);  // it stays open while he is there
  CHECK_MSG(moved(f, 2) > 50, std::to_string(moved(f, 2)));
  f.stand(0, -500, 0);
  step(f, 3000);
  CHECK_MSG(moved(f, 2) == 0, std::to_string(moved(f, 2)));
}

TEST(the_games_own_levels_have_none_of_it) {
  const RtcwMatchField f = on(kDoor, false);
  CHECK(f.rules->foreign.approaches.empty() && f.rules->foreign.gates.empty());
}

TEST(a_teleporter_sends_who_enters_and_kills_who_stands_there) {
  RtcwMatchField f = on(R"({
"classname" "trigger_teleport"
"mins" "-520 -520 0"
"maxs" "-480 -480 60"
"target" "far"
}
{
"classname" "misc_teleporter_dest"
"targetname" "far"
"origin" "-1000 -1000 24"
"angle" "90"
}
)");
  f.stand(1, -1000, -1000);
  f.stand(0, -500, -300);
  sv::rtcw_foreign_moved(*f.rules, 0);
  CHECK(f.rules->foreign.teleported == 0);
  f.stand(0, -500, -500);
  sv::rtcw_foreign_moved(*f.rules, 0);
  CHECK(f.rules->foreign.teleported == 1);
  const gc::RtcwPlayerState& me = f.player(0);
  CHECK(me.origin[0] == -1000 && me.origin[1] == -1000);
  CHECK_MSG(std::fabs(me.view_angles[1] - 90) < 1, std::to_string(me.view_angles[1]));
  CHECK(me.velocity[1] > 399 && std::fabs(me.velocity[0]) < 1);
  CHECK(f.player(1).stats[gc::kRtcwStatHealth] <= 0);
}

TEST(a_train_goes_from_corner_to_corner) {
  RtcwMatchField f = on(R"({
"classname" "func_train"
"model" "*1"
"speed" "100"
"corner" "150 -100 0"
"target" "a"
}
{
"classname" "path_corner"
"targetname" "a"
"target" "b"
"origin" "150 -100 0"
}
{
"classname" "path_corner"
"targetname" "b"
"target" "a"
"wait" "-1"
"origin" "150 100 0"
}
)");
  f.frames(1000);
  const float half = moved(f, 1);
  CHECK_MSG(half > 60 && half < 140, std::to_string(half));  // 200 apart, 100 a second
  f.frames(3000);
  CHECK_MSG(moved(f, 1) == 200, std::to_string(moved(f, 1)));  // and waits there to be used
}

TEST(two_who_appear_at_once_stand_apart) {
  RtcwMatchField f = on("");
  const sv::RtcwSpot* full = nullptr;
  for (const sv::RtcwSpot& s : f.rules->spots)
    if (s.class_name == "team_CTF_redspawn") full = &s;
  CHECK(full != nullptr);
  if (full == nullptr) return;
  f.stand(0, -1000, 0);
  f.stand(1, -1000, 600);  // every start of both sides is taken
  const sv::RtcwSpot* other = sv::rtcw_foreign_spot(*f.rules, full);
  CHECK(other != nullptr && other != full);
  CHECK(!sv::rtcw_spot_taken(*f.rules, other->origin));
  CHECK(std::fabs(other->origin.x + 1000) + std::fabs(other->origin.y) >= 36);
}
