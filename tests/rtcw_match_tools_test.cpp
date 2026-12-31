// What a multiplayer medic's syringe and an engineer's pliers do in Return to Castle Wolfenstein
// (rtcw_match_tools.hpp), and the ground round an objective (rtcw_match_grounds.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's syringe, pliers and objective grounds
// ge:keywords test rtcw match medic-syringe revive engineer pliers dynamite objective-ground
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_tools.hpp"

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// The Axis' ground, 200 units ahead: whoever blows it up has 10.
constexpr std::string_view kMap = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_bluespawn"
"spawnflags" "3"
"origin" "-500 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "trigger_objective_info"
"model" "*1"
"spawnflags" "1"
"track" "the Radar"
"score" "10"
"target" "radar"
}
)";

struct Field : rtcw_test::RtcwMatchField {
  Field(std::string_view first, std::string_view second) : RtcwMatchField(kMap, first, second) {}
};

}  // namespace

TEST(a_syringe_brings_a_teammate_back_where_they_lie) {
  Field f("r", "r");
  f.stand(1, 40, 0);
  f.player(1).ammo[gc::kRtcwMpWeaponMp40] = 77;
  const int32_t full = f.player(1).stats[gc::kRtcwStatMaxHealth];
  sv::rtcw_harm(*f.rules, {.target = 1, .damage = full + 20, .cause = gc::kRtcwMpDeathFalling});
  CHECK(f.player(1).move_type == gc::kRtcwMoveDead);
  f.stand(0, 0, 0);
  f.fire(0, gc::kRtcwMpWeaponMedicSyringe, 60);
  CHECK(f.player(1).move_type == gc::kRtcwMoveNormal);
  CHECK(f.player(1).stats[gc::kRtcwStatHealth] == full / 2);
  CHECK(f.player(1).ammo[gc::kRtcwMpWeaponMp40] == 77);
  CHECK(f.player(1).origin[0] == 40);
  CHECK(f.score(0) == 2);
  CHECK(f.told(1, "revived by [lof]Otto"));
}

TEST(a_syringe_that_finds_nobody_is_not_used_up) {
  Field f("r", "r");
  const int32_t clip = gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMedicSyringe).clip_of;
  f.player(0).ammo_clip[clip] = 4;
  f.stand(1, 40, 0);
  f.fire(0, gc::kRtcwMpWeaponMedicSyringe, 0);  // one who is well
  CHECK(f.player(0).ammo_clip[clip] == 5);
  CHECK(f.score(0) == 0);
}

TEST(an_objectives_ground_is_named_and_marked) {
  const Field f("r", "b");
  CHECK(f.rules->match.grounds.size() == 1);
  const sv::RtcwGround& g = f.rules->match.grounds[0];
  CHECK(f.rules->texts[848] == "the Radar");
  CHECK(f.rules->game.ents[size_t(g.entity)].s.type == 13);
  const sv::RtcwEnt& mark = f.rules->game.ents[size_t(g.mark)];
  CHECK(mark.s.type == 14);
  CHECK(mark.s.team == sv::kRtcwTeamAxis);
  CHECK(mark.s.pos.base[0] == 200);
}

// Dynamite of the Allies laid in the Axis' ground, at the engineer's feet.
static int32_t lay(Field& f) {
  f.stand(1, 200, 0);
  f.fire(1, gc::kRtcwMpWeaponDynamite, 89);
  f.frames(1000);
  f.stand(1, 200, 0);
  CHECK(!f.rules->missiles.empty());
  return f.rules->missiles.back().entity;
}

// `slot` works away with the pliers over the dynamite `entity` until `done` or 200 strokes.
template <typename Done>
static int work_at(Field& f, int slot, int32_t entity, const Done& done) {
  const sh::Vec3f at = f.rules->game.ents[size_t(entity)].r.origin;
  f.stand(slot, at.x - 30, at.y);
  int strokes = 0;
  for (; strokes < 200 && !done(); ++strokes) f.fire(slot, gc::kRtcwMpWeaponPliers, 60);
  return strokes;
}

TEST(pliers_arm_dynamite_and_it_takes_the_objective) {
  Field f("r", "b");
  const int32_t entity = lay(f);
  const auto armed = [&] { return !sv::rtcw_missile_at(*f.rules, entity)->unarmed; };
  // The other side cannot arm it.
  CHECK(work_at(f, 0, entity, armed) == 200);
  f.stand(0, -1500, 0);
  CHECK(work_at(f, 1, entity, armed) == 35);
  CHECK(f.told(1, "armed with a 30 second timer"));
  CHECK(f.told(-1, "Dynamite planted near the Radar!"));
  CHECK(f.score(1) == 5);
  f.stand(1, -1500, 200);
  f.frames(29900);
  CHECK(!f.rules->match.grounds[0].gone);
  f.frames(200);
  CHECK(f.rules->match.grounds[0].gone);
  CHECK(f.score(1) == 15);
}

TEST(pliers_defuse_the_enemys_dynamite) {
  Field f("r", "b");
  const int32_t entity = lay(f);
  const auto armed = [&] { return !sv::rtcw_missile_at(*f.rules, entity)->unarmed; };
  const auto gone = [&] { return sv::rtcw_missile_at(*f.rules, entity) == nullptr; };
  work_at(f, 1, entity, armed);
  f.stand(1, -1500, 200);
  CHECK(work_at(f, 0, entity, gone) == 200);  // not for the first second
  f.frames(1100);
  const int32_t clip = gc::rtcw_mp_weapon(gc::kRtcwMpWeaponDynamite).clip_of;
  f.player(0).ammo_clip[clip] = 0;
  CHECK(work_at(f, 0, entity, gone) == 81);
  CHECK(f.player(0).ammo_clip[clip] == 1);
  CHECK(f.score(0) == 5);
  CHECK(f.told(-1, "Axis engineer disarmed the Dynamite!"));
  f.frames(30000);
  CHECK(!f.rules->match.grounds[0].gone);
}
