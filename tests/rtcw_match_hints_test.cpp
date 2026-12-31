// What a player is told it looks at in a match of Return to Castle Wolfenstein
// (rtcw_match_hints.hpp), and the numbers those hints are sent by (rtcw_mp_hints.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's cursor hints in a match, by class and side
// ge:keywords test rtcw match cursor-hint revive disarm dynamite build item use-area
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_hints.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_hints.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using gc::RtcwHint;

// The two sides' places, and whatever `more` puts in the box ahead.
std::string map_with(std::string_view more) {
  std::string map = "{\n\"classname\" \"worldspawn\"\n}\n";
  for (const std::string_view at :
       {"team_CTF_redplayer\"\n\"origin\" \"0 0 24",
        "team_CTF_blueplayer\"\n\"origin\" \"-500 0 24",
        "team_CTF_bluespawn\"\n\"spawnflags\" \"3\"\n\"origin\" \"-500 0 24"})
    map += "{\n\"classname\" \"" + std::string(at) + "\"\n}\n";
  return map + std::string(more);
}

struct Field : rtcw_test::RtcwMatchField {
  explicit Field(std::string_view more, std::string_view second = "b")
      : RtcwMatchField(map_with(more), "r", second) {}

  void is(int32_t play_as) { rules->match.players[0].play_as = play_as; }
  // What the first player is told, from where it stands, looking along +x and down by `pitch`.
  RtcwHint sees(float pitch = 0) {
    player(0).view_angles[0] = pitch;
    player(0).view_angles[1] = 0;
    rules->seats[0].hint_due = 0;
    sv::rtcw_match_hints_look(*rules, 0);
    return gc::rtcw_mp_hint_of(player(0).cursor_hint);
  }
  int32_t value() { return player(0).cursor_hint_value; }
};

constexpr std::string_view kDoor = "{\n\"classname\" \"func_door\"\n\"model\" \"*1\"\n}\n";
constexpr std::string_view kWall =
    "{\n\"classname\" \"func_explosive\"\n\"model\" \"*1\"\n\"health\" \"40\"\n}\n";

}  // namespace

TEST(a_matchs_hints_have_numbers_of_their_own) {
  CHECK(gc::rtcw_mp_hint_number(RtcwHint::kActivate) == 3);
  CHECK(gc::rtcw_mp_hint_number(RtcwHint::kDoor) == 4);
  CHECK(gc::rtcw_mp_hint_number(RtcwHint::kDynamiteOnly) == 10);
  CHECK(gc::rtcw_mp_hint_number(RtcwHint::kExit) == 32);
  CHECK(gc::rtcw_mp_hint_number(RtcwHint::kBuild) == 37);
  CHECK(gc::rtcw_mp_hint_number(RtcwHint::kRevive) == 39);
  CHECK(gc::rtcw_mp_hint_number(RtcwHint::kNoExit) == 0);
  for (int32_t n = 1; n <= 41; ++n)
    CHECK_MSG(gc::rtcw_mp_hint_number(gc::rtcw_mp_hint_of(n)) == n, std::to_string(n));
  CHECK(gc::rtcw_mp_hint_of(200) == RtcwHint::kNone);
  CHECK(gc::rtcw_mp_hint_named("HINT_DISARM") == RtcwHint::kDisarm);
  CHECK(gc::rtcw_mp_hint_named("hint_door") == RtcwHint::kDoor);
}

TEST(a_door_is_told_within_a_hands_reach) {
  Field f(kDoor);
  f.stand(0, 80, 0);
  CHECK(f.sees() == RtcwHint::kDoor);
  f.stand(0, 40, 0);
  CHECK(f.sees() == RtcwHint::kNone);
}

TEST(what_breaks_is_told_with_what_it_has_left) {
  Field f(kWall);
  f.stand(0, 100, 0);
  CHECK(f.sees() == RtcwHint::kBreakable && f.value() == 40);
}

TEST(a_use_areas_own_word_comes_first) {
  const std::string area =
      "{\n\"classname\" \"func_invisible_user\"\n\"model\" \"*1\"\n\"target\" \"x\"\n";
  Field said(area + "\"cursorhint\" \"HINT_BUTTON\"\n}\n");
  said.stand(0, 80, 0);
  CHECK(said.sees() == RtcwHint::kButton);
  Field lost(area + "}\n");
  lost.stand(0, 80, 0);
  CHECK(lost.sees() == RtcwHint::kBadUser);
}

TEST(a_medic_is_told_of_a_teammate_to_revive) {
  Field f("", "r");
  f.stand(1, 40, 0);
  f.stand(0, 0, 0);
  f.is(gc::kRtcwMpMedic);
  CHECK(f.sees(60) == RtcwHint::kNone);
  sv::rtcw_harm(*f.rules, {.target = 1,
                           .damage = f.player(1).stats[gc::kRtcwStatMaxHealth] + 20,
                           .cause = gc::kRtcwMpDeathFalling});
  CHECK(f.sees(60) == RtcwHint::kRevive);
  f.is(gc::kRtcwMpSoldier);
  CHECK(f.sees(60) == RtcwHint::kNone);
}

TEST(an_engineer_is_told_of_dynamite_and_the_work_put_into_it) {
  Field f("");
  f.stand(1, 200, 0);
  f.fire(1, gc::kRtcwMpWeaponDynamite, 89);
  f.frames(1000);
  f.stand(1, -900, 0);
  CHECK(!f.rules->missiles.empty());
  sv::RtcwMissileInAir& m = f.rules->missiles.back();
  const auto at = f.rules->game.ents[size_t(m.entity)].r.origin;
  f.stand(0, at.x - 30, at.y);
  m.work = 90;
  f.is(gc::kRtcwMpEngineer);
  CHECK(f.sees(60) == RtcwHint::kDisarm && f.value() == 90);
  f.is(gc::kRtcwMpMedic);
  CHECK(f.sees(60) == RtcwHint::kNone);
}

TEST(what_dynamite_alone_breaks_is_told_in_the_enemys_ground) {
  // The wall is the box; the ground is another's box moved over the player.
  const auto with = [](std::string_view side) {
    return "{\n\"classname\" \"func_explosive\"\n\"model\" \"*1\"\n\"spawnflags\" \"64\"\n}\n"
           "{\n\"classname\" \"trigger_objective_info\"\n\"model\" \"*1\"\n\"origin\" \"-140 0 "
           "0\"\n"
           "\"track\" \"the Gate\"\n\"spawnflags\" \"" +
           std::string(side) + "\"\n}\n";
  };
  Field theirs(with("2"));
  theirs.stand(0, 60, 0);
  CHECK(theirs.sees() == RtcwHint::kDynamiteOnly);
  Field ours(with("1"));
  ours.stand(0, 60, 0);
  CHECK(ours.sees() == RtcwHint::kForcedNone);
}

TEST(a_weapon_on_the_ground_is_told_to_who_takes_it) {
  Field f("{\n\"classname\" \"weapon_mauserRifle\"\n\"origin\" \"40 0 20\"\n}\n");
  f.frames(500);
  f.stand(0, 0, 0);
  f.is(gc::kRtcwMpSoldier);
  CHECK(f.sees(50) == RtcwHint::kWeapon);
  f.is(gc::kRtcwMpLieutenant);
  CHECK(f.sees(50) == RtcwHint::kNone);
}
