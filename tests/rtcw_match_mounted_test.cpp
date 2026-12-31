// The mounted guns of a Return to Castle Wolfenstein match (rtcw_match_mounted.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's match guns: taken, held, fired, broken, mended
// ge:keywords test rtcw match mounted-gun misc_mg42 mount fire-arc repair pliers
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// A gun at the middle of the floor that points along +x, on its base or (`flags` 2) without one.
std::string map_with(std::string_view flags) {
  return R"({ "classname" "worldspawn" }
{ "classname" "team_CTF_redplayer" "origin" "-400 0 24" }
{ "classname" "team_CTF_bluespawn" "spawnflags" "3" "origin" "-500 300 24" }
{ "classname" "team_CTF_blueplayer" "origin" "-500 300 24" }
{ "classname" "misc_mg42" "origin" "0 0 24" "harc" "50" "varc" "20" "spawnflags" ")" +
         std::string(flags) + "\" }\n";
}

bool near(float got, float want, float by) { return std::abs(got - want) < by; }

struct Field : rtcw_test::RtcwMatchField {
  explicit Field(std::string_view flags = "0") : RtcwMatchField(map_with(flags), "blue", "red") {}

  sv::RtcwGunPost& gun() { return rules->game.guns.at(0); }
  sv::RtcwEnt& gun_ent() { return rules->game.ents[size_t(gun().entity)]; }
  int32_t kept(int slot) { return player(slot).persistant[sv::kRtcwMpKeptMountedGun]; }
  void send(int slot, float yaw, int32_t buttons, int32_t activate) {
    gc::RtcwCommand c;
    c.server_time = now;
    const float to[3] = {0, yaw, 0};
    for (int i = 0; i < 3; ++i)
      c.angles[i] = (gc::rtcw_angle_to_short(to[i]) - player(slot).delta_angles[i]) & 65535;
    c.buttons = static_cast<uint8_t>(buttons | activate);
    c.weapon = static_cast<decltype(c.weapon)>(player(slot).weapon);
    sv::rtcw_rules_move(*rules, slot, c);
  }
  // `ms` of play with `slot` looking along `yaw`.
  void play(int slot, int32_t ms, float yaw, int32_t buttons = 0) {
    for (const int32_t until = now + ms; now < until;) {
      frames(50);
      send(slot, yaw, buttons, 0);
      keep();
    }
  }
  void press(int slot) {
    send(slot, player(slot).view_angles[1], 0, 0);
    frames(50);
    send(slot, player(slot).view_angles[1], gc::kRtcwButtonActivate, 0);
    frames(50);
    send(slot, player(slot).view_angles[1], 0, 0);
  }
  // `slot` stands behind the gun and takes it.
  void man(int slot) {
    stand(slot, -40, 0);
    player(slot).view_angles[0] = player(slot).view_angles[1] = 0;
    press(slot);
  }
  size_t marks(int32_t event) {
    return size_t(std::ranges::count_if(rules->game.ents, [&](const sv::RtcwEnt& e) {
      return e.s.type == sv::kRtcwTypeEvents + event;
    }));
  }
};

}  // namespace

TEST(a_match_gun_tells_its_arcs_and_who_holds_it) {
  Field f;
  CHECK(f.gun_ent().s.type == sv::kRtcwMpTypeMountedGun);
  CHECK(f.gun_ent().s.origin2[0] == 50 && f.gun_ent().s.origin2[1] == 20);
  CHECK(f.gun().base > 0 && f.gun().base_health == 350);
  CHECK(f.gun_ent().s.other_entity == f.gun().entity);
  f.man(0);
  CHECK(f.gun().user == 0 && f.kept(0) == 1);
  CHECK(f.gun_ent().s.other_entity == 0);
  CHECK(f.player(0).view_locked == 3 && f.player(0).view_locked_entity == f.gun().entity);
  CHECK(near(f.player(0).origin[0], -36, 1));
}

TEST(the_view_and_the_gun_stay_within_its_arcs) {
  Field f;
  f.man(0);
  f.play(0, 1000, 90);
  CHECK(near(f.player(0).view_angles[1], 50, 0.5f));
  CHECK(near(f.gun_ent().r.angles.y, 50, 2));
  // Let go of, it swings back to where it pointed.
  f.press(0);
  CHECK(f.gun().user == -1 && f.kept(0) == 0 && f.player(0).view_locked == 0);
  f.frames(1000);
  CHECK(near(f.gun_ent().r.angles.y, 0, 2));
}

TEST(only_one_standing_behind_it_takes_it) {
  Field f;
  f.stand(0, 40, 0);
  f.player(0).view_angles[1] = 180;
  f.press(0);
  CHECK(f.gun().user == -1);
  f.player(0).weapon = gc::kRtcwMpWeaponSniperrifle;
  f.man(0);
  CHECK(f.gun().user == -1);
}

TEST(its_rounds_hurt_and_tell_their_stray) {
  Field f;
  f.man(0);
  f.stand(1, 500, 0);
  const int32_t health = f.player(1).stats[gc::kRtcwStatHealth];
  f.play(0, 150, 0, gc::kRtcwButtonAttack);
  CHECK(f.player(1).stats[gc::kRtcwStatHealth] < health);
  CHECK(f.marks(141) > 0);
  const auto told = std::ranges::find_if(f.rules->game.ents, [](const sv::RtcwEnt& e) {
    return e.s.type == sv::kRtcwTypeEvents + 141;
  });
  CHECK(told->s.other_entity == f.gun().entity && told->s.other_entity2 == 0);
}

TEST(one_who_dies_or_goes_has_let_go) {
  Field f;
  f.man(0);
  f.player(0).stats[gc::kRtcwStatHealth] = 0;
  f.frames(50);
  CHECK(f.gun().user == -1 && f.kept(0) == 0);
}

TEST(one_struck_down_at_it_walks_in_the_next_life) {
  Field f;
  f.man(0);
  f.play(0, 4000, 0);  // past the guard of a fresh spawn
  CHECK(f.kept(0) == 1);
  const int32_t health = f.player(0).stats[gc::kRtcwStatHealth];
  // Two blows in one frame: the second finds it dead, with no frame between to let go of the gun.
  for (const int32_t damage : {health + 40, 115})
    sv::rtcw_match_harm(*f.rules, {.target = 0, .attacker = 1, .damage = damage});
  CHECK(sv::rtcw_match_in_limbo(*f.rules, 0));
  CHECK(f.kept(0) == 0);
  for (int i = 0; i < 1200 && f.player(0).stats[gc::kRtcwStatHealth] <= 0; ++i) f.frames(50);
  f.frames(100);
  CHECK(f.player(0).stats[gc::kRtcwStatHealth] > 0 && f.kept(0) == 0);
}

TEST(an_engineer_mends_a_broken_gun) {
  Field f;
  f.man(0);
  sv::rtcw_break_harm(*f.rules, f.gun().base, 1, 349, gc::kRtcwDeathMachinegun);
  CHECK(!f.gun().wrecked);
  sv::rtcw_break_harm(*f.rules, f.gun().base, 1, 1, gc::kRtcwDeathMachinegun);
  CHECK(f.gun().wrecked && f.gun().user == -1);
  CHECK(f.gun_ent().s.frame == 2 && f.gun_ent().s.flags == gc::kRtcwMpFlagSmokes);
  f.press(0);
  CHECK(f.gun().user == -1);

  const int32_t score = f.score(0);
  f.stand(0, -50, 0);
  int strokes = 0;
  for (; strokes < 200 && f.gun().wrecked; ++strokes) {
    f.player(0).class_weapon_time = -100000;
    f.fire(0, gc::kRtcwMpWeaponPliers, 0);
  }
  CHECK(strokes == 86);
  CHECK(f.score(0) == score + 2 && f.told(0, "You have repaired the MG42!"));
  CHECK(f.gun_ent().s.frame == 0 && f.gun_ent().s.flags == 0);
  CHECK(f.gun().base_health == 350);
  f.man(0);
  CHECK(f.gun().user == 0);
}

TEST(mending_waits_on_the_charge) {
  Field f("2");
  CHECK(f.gun().base < 0);
  sv::rtcw_break_harm(*f.rules, f.gun().entity, 1, 350, gc::kRtcwDeathMachinegun);
  CHECK(f.gun().wrecked);
  f.stand(0, -50, 0);
  f.player(0).class_weapon_time = f.now - 200;
  for (int i = 0; i < 3; ++i) f.fire(0, gc::kRtcwMpWeaponPliers, 0);
  CHECK(f.gun().health == 3);
  CHECK(f.player(0).class_weapon_time == f.now);
}
