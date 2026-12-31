// What a character is afraid of (rtcw_cast_danger.hpp): which weapons in whose hands, along which
// line and how far, who fears them, how long it lasts, and running about on fire.
//
// ge:summary Test: which weapons and missiles frighten a campaign character, and which characters
// ge:keywords test rtcw cast avoiddanger danger flamethrower grenade panzerfaust on-fire
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_danger.hpp"

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using Who = gc::RtcwCastCharacter;
using Mood = gc::RtcwCastState;

namespace {

constexpr int32_t kNow = 10000;

// A flamethrower at the origin pointed along x, and one 500 ahead of it who looks at it.
sv::RtcwThreat flames() {
  sv::RtcwThreat t;
  CHECK(sv::rtcw_cast_carried({.weapon = gc::kRtcwWeaponFlamethrower}, t));
  t.aim = {1, 0, 0};
  t.until = kNow + 1000;
  return t;
}

sv::RtcwWary guard() {
  sv::RtcwWary w;
  w.origin = {500, 0, 0};
  w.view = {0, 180, 0};
  w.fov = 90;
  w.tactical = w.aggression = 0.7F;
  w.seen_at = kNow;
  w.of_client = true;
  return w;
}

bool fears(const sv::RtcwThreat& t, const sv::RtcwWary& w) {
  return sv::rtcw_cast_fears(t, w, {}, kNow);
}

}  // namespace

TEST(some_weapons_are_feared_and_not_in_every_hand) {
  struct Case {
    sv::RtcwCarried held;
    float range;  // 0: not feared
    bool by_friends;
  };
  const Case cases[]{
      {{.weapon = gc::kRtcwWeaponMp40, .trigger = true}, 0, false},
      {{.weapon = gc::kRtcwWeaponTesla}, 950, false},
      {{.weapon = gc::kRtcwWeaponTesla, .trigger = true}, 950, true},
      {{.weapon = gc::kRtcwWeaponPanzerfaust}, 1000, false},
      {{.weapon = gc::kRtcwWeaponGrenadeLauncher}, 0, false},
      {{.weapon = gc::kRtcwWeaponGrenadePineapple, .fuse_ms = 2500}, 1000, true},
      {{.weapon = gc::kRtcwWeaponGrenadePineapple, .fuse_ms = 3500}, 0, false},
      {{.weapon = gc::kRtcwWeaponMonsterAttack1, .character = Who::kZombie}, 1400, true},
      {{.weapon = gc::kRtcwWeaponMonsterAttack1, .character = Who::kLoper}, 0, false},
      {{.weapon = gc::kRtcwWeaponMonsterAttack2, .character = Who::kZombie}, 0, false},
      {{.weapon = gc::kRtcwWeaponMonsterAttack2, .effect = true, .character = Who::kZombie},
       4000,
       true},
      {{.weapon = gc::kRtcwWeaponMonsterAttack3, .character = Who::kLoper}, 300, true},
  };
  for (const Case& k : cases) {
    sv::RtcwThreat t;
    const bool any = sv::rtcw_cast_carried(k.held, t);
    CHECK_MSG(any == (k.range > 0), std::to_string(k.held.weapon));
    if (any) CHECK(t.range == k.range && t.hurts_friends == k.by_friends);
  }
}

TEST(it_is_feared_along_its_aim_and_within_its_reach) {
  sv::RtcwWary w = guard();
  CHECK(fears(flames(), w));
  w.origin = {0, 500, 0};  // beside it
  CHECK(!fears(flames(), w));
  w.origin = {0, 90, 0};  // beside it, but close
  w.view = {0, -90, 0};
  CHECK(fears(flames(), w));
  w = guard();
  w.origin = {1400, 0, 0};
  CHECK(!fears(flames(), w));
}

TEST(not_everyone_fears_it) {
  sv::RtcwWary w = guard();
  w.tactical = 0.4F;
  CHECK(!fears(flames(), w));
  w = guard();
  w.flame_proof = true;
  CHECK(!fears(flames(), w));
  w = guard();
  w.state = Mood::kCombat;
  CHECK(fears(flames(), w));
  w.aggression = 0.9F;
  CHECK(!fears(flames(), w));
  w = guard();
  w.friends = true;
  CHECK(!fears(flames(), w));
  sv::RtcwThreat burning = flames();
  burning.hurts_friends = true;
  CHECK(fears(burning, w));
}

TEST(it_must_know_of_it) {
  sv::RtcwWary w = guard();
  w.view = {};  // its back to it
  CHECK(!fears(flames(), w));
  w.state = Mood::kAlert;
  CHECK(fears(flames(), w));
  w.seen_at = kNow - 3001;
  CHECK(!fears(flames(), w));
  w.of_client = false;  // a missile needs no seeing
  CHECK(fears(flames(), w));
}

TEST(one_danger_at_a_time) {
  sv::RtcwDanger d;
  CHECK(!d.on(kNow));
  sv::rtcw_cast_danger_of(flames(), d);
  CHECK(d.on(kNow + 1050) && !d.on(kNow + 1051));
  CHECK(d.keep_away == 2100);
  CHECK(!sv::rtcw_cast_fears(flames(), guard(), d, kNow + 1000));
  CHECK(sv::rtcw_cast_fears(flames(), guard(), d, kNow + 1001));
}

TEST(on_fire_it_runs_from_the_player_above_all) {
  sv::RtcwDanger d;
  CHECK(sv::rtcw_cast_burning(d, 3, {1, 0, 0}, kNow));
  CHECK(d.entity == 3 && d.until == kNow + 5000);
  CHECK(!sv::rtcw_cast_burning(d, 4, {2, 0, 0}, kNow + 100));
  CHECK(sv::rtcw_cast_burning(d, 0, {3, 0, 0}, kNow + 100));
  CHECK(d.entity == 0);
  CHECK(sv::rtcw_cast_burning(d, 4, {2, 0, 0}, kNow + 3200));
}
