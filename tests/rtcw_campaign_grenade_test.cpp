// Characters and grenades (rtcw_campaign_grenade.hpp), in five rooms with a wall no look passes
// that a high throw clears: a sentry that lost its enemy lobs a grenade after it, not at its
// friends nor again at once; another kicks a grenade back at who threw it.
//
// ge:summary Test: a campaign character flushes out its enemy with a grenade and kicks one back
// ge:keywords test rtcw cast grenade-flush grenade-kick throw-back campaign-frame
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_campaign_grenade.hpp"

#include "check.hpp"
#include "rtcw_campaign_rooms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using rtcw_rooms::A;
using rtcw_rooms::F;
using rtcw_rooms::middle;
using rtcw_rooms::Rooms;
using rtcw_rooms::Walled;

namespace {

constexpr int32_t kGrenade = 200;

// The wall between rooms 2 and 3 is 100 high, over a floor under everyone's feet.
struct Yard {
  static constexpr float kFloor = -24, kTop = 100;
  static sv::RtcwTrace sweep(void* ctx, sh::Vec3f a, sh::Vec3f b, sh::Vec3f mins, sh::Vec3f maxs,
                             int32_t model, sh::Vec3f at, sh::Vec3f angles, int32_t mask) {
    sv::RtcwTrace t = Walled::clear(ctx, a, b, mins, maxs, model, at, angles, mask);
    if (t.fraction < 1 && t.end.z > kTop) t = {.end = b, .normal = {}};
    if (const float low = kFloor - mins.z; t.fraction == 1 && b.z < low && a.z >= low) {
      t.fraction = (a.z - low) / (a.z - b.z);
      t.end = a + (b - a) * t.fraction;
      t.end.z = low;
      t.normal = {0, 0, 1};
      t.entity = gc::kRtcwEntityWorld;
    } else if (t.fraction < 1) {
      t.normal = {a.x < b.x ? -1.0F : 1.0F, 0, 0};
    }
    return t;
  }
};

struct Yarded : Rooms {
  explicit Yarded(const char* script = "") : Rooms(script) {
    space->map.sweep = &Yard::sweep;
    attribute(A::kAggression) = 1;
    attribute(A::kTactical) = 0.1F;
    attribute(A::kCamper) = 0;
    for (const int32_t w : {gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwWeaponGrenadePineapple})
      game.clients[1].weapons[w / 32] &= ~(1 << (w % 32));
  }
  void bag(int32_t weapon, int32_t count) {
    gc::RtcwPlayerState& ps = game.clients[1];
    ps.weapons[weapon / 32] |= 1 << (weapon % 32);
    ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)] = count;
  }
  // Its body follows its view, as the game's move has it.
  void live(int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end;) {
      run(50);
      const sh::Vec3f v = c.drives[1].view;
      float* to = game.clients[1].view_angles;
      to[0] = v.x;
      to[1] = v.y;
    }
  }
  bool live_until(F f, int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end && func() != f;) live(50);
    return func() == f;
  }
};

}  // namespace

TEST(it_lobs_a_grenade_after_an_enemy_out_of_sight) {
  Yarded y;
  CHECK_MSG(y.live_until(F::kBattle, 2000), y.now());
  y.live(6000);
  y.bag(gc::kRtcwWeaponGrenadeLauncher, 3);
  y.place(0, {middle(2), 0, 0});
  CHECK_MSG(y.live_until(F::kFlush, 3000), y.now());
  const auto throws = [&y] { return y.c.tosses[1].throws != 0; };
  for (int i = 0; i < 80 && !throws() && y.func() == F::kFlush; ++i) y.live(50);
  CHECK_MSG(throws(), y.now());
  CHECK(y.c.arms[1].weapon == gc::kRtcwWeaponGrenadeLauncher);
  y.live(50);
  CHECK((y.c.cast_commands[1].buttons & gc::kRtcwButtonAttack) != 0);
  sv::rtcw_campaign_fired(y.game, y.c, 1, gc::kRtcwWeaponGrenadeLauncher);
  y.live(50);
  CHECK_MSG(y.func() != F::kFlush, y.now());
  CHECK(y.c.arms[1].weapon != gc::kRtcwWeaponGrenadeLauncher);
  // it rests from it
  CHECK_MSG(!y.live_until(F::kFlush, 4000), y.now());
}

TEST(with_no_grenade_it_does_not) {
  Yarded bare;
  CHECK_MSG(bare.live_until(F::kBattle, 2000), bare.now());
  bare.live(6000);
  bare.place(0, {middle(2), 0, 0});
  CHECK_MSG(!bare.live_until(F::kFlush, 2000), bare.now());
}

namespace {

// A grenade of `owner` lying at `at`, its fuse ending at `bursts`, reported as the game does.
void grenade(Yarded& y, sh::Vec3f at, int32_t owner, int32_t bursts) {
  sv::RtcwEnt& e = y.game.ents[kGrenade];
  e.r.linked = true;
  e.r.origin = at;
  e.r.owner = owner;
  e.s.weapon = gc::kRtcwWeaponGrenadeLauncher;
  e.s.flags = sv::kRtcwMissileBouncesHalf;
  e.s.pos.kind = gc::kRtcwTrGravity;
  e.s.pos.time = y.game.level_time;
  e.s.pos.base[0] = at.x;
  e.s.pos.base[1] = at.y;
  e.s.pos.base[2] = at.z;
  sv::rtcw_campaign_missile(y.game, y.c, {kGrenade, at, at, bursts, 150, "grenade"});
}

}  // namespace

TEST(it_kicks_an_enemys_grenade_back) {
  Yarded y;
  y.attribute(A::kTactical) = 0.7F;
  y.attribute(A::kAggression) = 0.5F;
  CHECK_MSG(y.live_until(F::kBattle, 2000), y.now());
  const sh::Vec3f by{middle(3) + 60, 0, -20};
  grenade(y, by, 0, y.game.level_time + 3900);
  CHECK_MSG(y.live_until(F::kKick, 200), y.now());
  CHECK(y.c.tosses[1].grenade == kGrenade);
  y.live(100);
  CHECK(y.c.cast_commands[1].forward_move != 0 || y.c.cast_commands[1].right_move != 0);
  y.place(1, {by.x - 30, 0, 0});
  y.live(150);
  const sv::RtcwEnt& e = y.game.ents[kGrenade];
  CHECK(e.r.owner == 1);
  CHECK_MSG(e.s.pos.delta[0] > 100 && e.s.pos.delta[2] > 50, std::to_string(e.s.pos.delta[0]));
  y.live(100);
  CHECK_MSG(y.func() != F::kKick, y.now());
}

TEST(it_leaves_a_friends_grenade_and_one_about_to_burst) {
  struct Step {
    int32_t owner, fuse_ms;
    bool trained;
  };
  for (const Step& s : {Step{1, 3900, true}, Step{0, 1200, true}, Step{0, 3900, false}}) {
    Yarded y;
    y.attribute(A::kTactical) = 0.7F;
    y.attribute(A::kAggression) = 0.5F;
    if (!s.trained) y.c.casts[0].setup.flags &= ~gc::kRtcwCastCatchesGrenades;
    CHECK_MSG(y.live_until(F::kBattle, 2000), y.now());
    grenade(y, {middle(3) - 60, 0, -20}, s.owner, y.game.level_time + s.fuse_ms);
    CHECK_MSG(y.live_until(F::kAvoidDanger, 200), y.now());
    CHECK_MSG(!y.live_until(F::kKick, 500), y.now());
  }
}
