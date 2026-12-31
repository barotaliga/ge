// Tests: how a Return to Castle Wolfenstein character fights
// (games/shooters_edge/games/rtcw/server/rtcw_cast_fight.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's character fight: boldness, aim, hits, trigger
// ge:keywords rtcw cast fight aggression cover aim can-hit trigger
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_fight.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
namespace sh = ge::shooter;
using A = gc::RtcwCastAttribute;
using C = gc::RtcwCastCharacter;

// A soldier at the origin with an MP40, its enemy 800 units along x, both in full health.
struct Duel {
  gc::RtcwPlayerState ps;
  gc::RtcwCastAttributes attributes{};
  sv::RtcwFight fight;
  sv::RtcwSeen seen;
  sv::RtcwWatchBody foe;
  sv::RtcwFighter f;

  Duel() {
    ps.stats[gc::kRtcwStatHealth] = 100;
    ps.team = static_cast<int32_t>(gc::RtcwCastTeam::kNazi);
    ps.view_height = 40;
    ps.ammo_clip[gc::rtcw_sp_clip_slot(gc::kRtcwWeaponMp40)] = 32;
    set(A::kAggression, 0.7F);
    set(A::kAimAccuracy, 0.5F);
    foe.body = {.number = 0,
                .origin = {800, 0, 0},
                .mins = {-18, -18, -24},
                .maxs = {18, 18, 48},
                .view_height = 40};
    foe.health = 100;
    seen.seen_at = seen.checked_at = seen.direct_at = seen.direct_checked_at = 20000;
    f.ps = &ps;
    f.attributes = &attributes;
    f.fight = &fight;
    f.seen = &seen;
    f.enemy = &foe;
    f.weapon = gc::kRtcwWeaponMp40;
    f.slot = 1;
    f.now = 20000;
    f.own_seen_at = 20000;
    f.character = C::kSoldier;
  }
  void set(A a, float to) { attributes[static_cast<size_t>(a)] = to; }
};

}  // namespace

TEST(boldness_follows_health_and_fright) {
  Duel d;
  const float whole = sv::rtcw_cast_boldness(d.f);
  CHECK(whole == 0.7F);  // 800 away, unhurt: its aggression
  CHECK(sv::rtcw_cast_chases(d.f) && !sv::rtcw_cast_hides(d.f, false));
  d.fight.pain_at = d.f.now;
  const float hurt = sv::rtcw_cast_boldness(d.f);
  CHECK(hurt < whole && sv::rtcw_cast_hides(d.f, true));
  d.fight.pain_at = d.f.now - 3000;
  CHECK(sv::rtcw_cast_hides(d.f, true));
  d.f.led = true;  // beside a leader it holds out longer
  CHECK(!sv::rtcw_cast_hides(d.f, true));
  d.f.led = false;
  d.fight.pain_at = 0;
  d.ps.stats[gc::kRtcwStatHealth] = 10;
  CHECK(sv::rtcw_cast_boldness(d.f) < whole);
  d.set(A::kAggression, 1);  // wholly aggressive: nothing frightens it
  CHECK(sv::rtcw_cast_boldness(d.f) == 1.0F && !sv::rtcw_cast_hides(d.f, true));
  d.ps.ammo_clip[gc::rtcw_sp_clip_slot(gc::kRtcwWeaponMp40)] = 0;  // out of rounds
  CHECK(sv::rtcw_cast_boldness(d.f) == 0.0F && sv::rtcw_cast_hides(d.f, false));
  CHECK(!sv::rtcw_cast_chases(d.f));
}

TEST(short_weapons_press_on) {
  Duel d;
  CHECK(sv::rtcw_cast_stands(d.f));
  d.f.weapon = gc::kRtcwWeaponVenom;
  d.f.enemy_pain_at = d.f.now;
  CHECK(!sv::rtcw_cast_stands(d.f));  // past 300
  d.foe.body.origin.x = 200;
  CHECK(sv::rtcw_cast_stands(d.f));
  d.f.enemy_pain_at = d.f.now - 3001;
  CHECK(!sv::rtcw_cast_stands(d.f));
}

TEST(aims_at_the_eyes_where_it_last_saw_them) {
  Duel d;
  CHECK(sv::rtcw_cast_aim(d.f).y == 0.0F && sv::rtcw_cast_aim(d.f).x == 0.0F);
  d.seen.checked_at = d.f.now + 1;  // missed since: at the place it saw
  d.seen.direct_at = 0;
  d.seen.seen_pos = {0, 500, 0};
  CHECK(sv::rtcw_cast_aim(d.f).y == 90.0F);
}

namespace {

// A wall that stops what is swept below `top` at the enemy's side of it.
struct Wall {
  float top = 0;
  int32_t entity = gc::kRtcwEntityWorld;
};

sv::RtcwHitWorld behind(const Wall& wall) {
  sv::RtcwHitWorld w;
  w.ctx = &wall;
  w.box = [](const void* ctx, sh::Vec3f, sh::Vec3f, sh::Vec3f, sh::Vec3f to, int32_t, int32_t) {
    const auto& stop = *static_cast<const Wall*>(ctx);
    sv::RtcwTrace t{.end = to, .normal = {}};
    if (to.z < stop.top) {
      t.fraction = 0.5F;
      t.entity = stop.entity;
    }
    return t;
  };
  w.joined = [](const void*, sh::Vec3f, sh::Vec3f) { return true; };
  w.live_prop = [](const void*, int32_t entity) { return entity == 70; };
  return w;
}

}  // namespace

TEST(can_hit_what_a_sweep_reaches) {
  Duel d;
  d.ps.ground_entity = gc::kRtcwEntityWorld;
  const sv::RtcwHitFrom from{.origin = {}, .view_height = 40, .range = 3000};
  const Wall open{.top = -1000}, low{.top = 41}, high{.top = 500}, prop{.top = 500, .entity = 70},
      foe{.top = 500, .entity = 0};
  CHECK(sv::rtcw_cast_can_hit(d.f, from, behind(open)));
  CHECK(sv::rtcw_cast_can_hit(d.f, from, behind(low)));  // over it, at the head
  CHECK(!sv::rtcw_cast_can_hit(d.f, from, behind(high)));
  CHECK(sv::rtcw_cast_can_hit(d.f, from, behind(prop)));
  CHECK(sv::rtcw_cast_can_hit(d.f, from, behind(foe)));
  CHECK(!sv::rtcw_cast_can_hit(d.f, {.origin = {}, .view_height = 40, .range = 700}, behind(open)));
  d.ps.ground_entity = gc::kRtcwEntityNone;  // in the air
  CHECK(!sv::rtcw_cast_can_hit(d.f, from, behind(open)));
  d.ps.ground_entity = gc::kRtcwEntityWorld;
  d.seen.direct_checked_at = 20050;  // out of sight at the last look
  CHECK(!sv::rtcw_cast_can_hit(d.f, from, behind(open)));
}

TEST(trigger_lets_go_now_and_then) {
  Duel d;
  ge::core::Rng rng = ge::core::make_rng(3);
  int held = 0, frames = 0;
  for (; frames < 400; ++frames, d.f.now += 50) held += sv::rtcw_cast_trigger(d.fight, d.f, rng);
  CHECK_MSG(held > frames / 2 && held < frames, std::to_string(held));
  d.f.weapon = gc::kRtcwWeaponMauser;  // not an automatic
  d.fight.released_until = 0;
  for (int i = 0; i < 100; ++i) CHECK(sv::rtcw_cast_trigger(d.fight, d.f, rng));
}

// A mounted gun shoots from its own place, in the air or not, and through what hides an enemy when
// that will do, but not through one of its own side.
TEST(can_hit_with_a_mounted_gun) {
  Duel d;
  d.ps.ground_entity = gc::kRtcwEntityNone;
  sv::RtcwHitFrom from{.origin = {}, .range = 8192, .stands_on = 90};
  const auto over = [](const Wall& wall) {
    sv::RtcwHitWorld w = behind(wall);
    w.own_side = [](const void*, int32_t entity) { return entity == 5; };
    return w;
  };
  const Wall open{.top = -1000}, high{.top = 500}, friendly{.top = 500, .entity = 5};
  CHECK(sv::rtcw_cast_can_hit(d.f, from, over(open)));
  CHECK(!sv::rtcw_cast_can_hit(d.f, from, over(high)));
  d.seen.direct_checked_at = 20050;
  CHECK(!sv::rtcw_cast_can_hit(d.f, from, over(open)));
  from.through = true;
  CHECK(sv::rtcw_cast_can_hit(d.f, from, over(high)));
  CHECK(!sv::rtcw_cast_can_hit(d.f, from, over(friendly)));
}
