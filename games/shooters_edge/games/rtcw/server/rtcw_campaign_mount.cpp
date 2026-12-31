// A single player character at a mounted gun (rtcw_campaign_mount.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters at mounted guns: walk up, aim, fire, leave
// ge:keywords rtcw campaign mount unmount mounted-gun mg42 dismount gunner arc
// ge:skill shooter
// ge:test tests/rtcw_campaign_mount_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_mount.hpp"

#include <algorithm>
#include <cmath>

#include "gen3/angles.hpp"
#include "gen3/bot_hands.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;
namespace sh = ge::shooter;

constexpr float kFaces = 10;  // degrees: near enough to use what it faces

// How far apart two angles are, either way.
float apart(float a, float b) { return std::abs(std::remainder(a - b, g3::kTurn)); }

bool& leaving(const RtcwThinker& t) { return t.c.dismounting[t.at()]; }

sh::Vec3f place_of(const RtcwThinker& t, const RtcwGunPost& gun) {
  return t.game.ents[static_cast<size_t>(gun.entity)].r.origin;
}

// The angles from the gun to `at`.
sh::Vec3f angles_to(const RtcwThinker& t, const RtcwGunPost& gun, sh::Vec3f at) {
  sh::Vec3f a = g3::to_angles(at - place_of(t, gun));
  a.x = std::remainder(a.x, g3::kTurn);
  return a;
}

constexpr int32_t kFreshMs = 5000;  // it goes by what it saw this long ago

bool saw_itself(const RtcwThinker& t, const RtcwSeen& s) {
  return s.direct_at != 0 && s.direct_at > t.now() - kFreshMs;
}

// The angles to its enemy as it last saw it; how the gun rests, for one long out of sight.
sh::Vec3f to_enemy(const RtcwThinker& t, const RtcwGunPost& gun) {
  const RtcwSeen& s = t.seen(t.mood().enemy);
  if (saw_itself(t, s)) return angles_to(t, gun, s.direct_pos);
  if (s.seen_at != 0 && s.seen_at > t.now() - kFreshMs) return angles_to(t, gun, s.seen_pos);
  return {std::remainder(gun.rest.x, g3::kTurn), gun.rest.y, 0};
}

// Whether the gun turns to `to`, with some leave up and down.
bool within(const RtcwGunPost& gun, sh::Vec3f to) {
  constexpr float kLeave = 5, kDown = 5;
  return apart(to.y, gun.rest.y) <= gun.arc_h && to.x + kLeave >= -gun.arc_v &&
         to.x - kLeave <= kDown;
}

// Whether it would take a new enemy in that direction. As the original has it, the leave up and
// down is held against the turn across, so that all but a few directions count as out of reach.
bool takes(const RtcwGunPost& gun, sh::Vec3f to) {
  constexpr float kLeave = 2, kMost = 5;
  return apart(to.y, gun.rest.y) <= gun.arc_h && to.y - kLeave <= kMost;
}

enum class Pick : uint8_t {
  kNobody,  // it knows of no enemy
  kOut,     // all are out of the gun's reach
  kHeld,    // one is in reach, though not to be hit
  kFound,   // it has one to fire at, in `aim`
};

// Looks round for an enemy to fire at: its enemy is then that one, or the nearest.
Pick look_round(const RtcwThinker& t, const RtcwGunPost& gun, sh::Vec3f& aim) {
  const RtcwLook look = t.ear.look(t.ear.ctx, t.slot);
  if (look.out != RtcwLookOut::kEnemies || look.count == 0) return Pick::kNobody;
  t.mood().enemy = look.who[0];
  Pick pick = Pick::kOut;
  for (int32_t i = 0; i < look.count; ++i) {
    const int32_t enemy = look.who[static_cast<size_t>(i)];
    const RtcwSeen& s = t.seen(enemy);
    // where the last one looked at is, is where it aims, taken or not
    aim = angles_to(t, gun, saw_itself(t, s) ? s.direct_pos : s.seen_pos);
    if (!takes(gun, aim)) continue;
    const bool clear = rtcw_campaign_gun_hits(t, gun, enemy, false);
    if (!clear && !rtcw_campaign_gun_hits(t, gun, enemy, true)) {
      pick = std::max(pick, Pick::kHeld);
      continue;
    }
    t.mood().enemy = enemy;
    pick = Pick::kFound;
    if (clear) break;
  }
  return pick;
}

// Whether its enemy, seen of late, would be hit but for what stands between.
bool fires_through(const RtcwThinker& t, const RtcwGunPost& gun) {
  constexpr int32_t kLatelyMs = 2000;
  const int32_t enemy = t.mood().enemy;
  if (enemy < 0 || !rtcw_campaign_gun_hits(t, gun, enemy, true)) return false;
  const int32_t seen = t.seen(enemy).direct_at;
  return seen != 0 && seen >= t.now() - kLatelyMs;
}

// Its script may keep it at the gun: true when it is to go.
bool sets_out_to_leave(const RtcwThinker& t) {
  if (t.ear.event(t.ear.ctx, t.slot, RtcwCastEvent::kForcedMg42Unmount, "").denied) return false;
  leaving(t) = true;
  return true;
}

// Turns the gun back, and lets go near its rest.
void turns_back(const RtcwThinker& t, const RtcwGunPost& gun) {
  t.drive().ideal = gun.rest;
  if (apart(gun.rest.y, t.drive().view.y) < kFaces) t.c.presses.push_back(t.slot);
}

void fires(const RtcwThinker& t) {
  constexpr int32_t kBurstMs = 3000, kRestMs = 700, kRestSpreadMs = 699;
  RtcwFight& f = t.fight();
  if (f.released_until >= t.now()) return;
  f.attacks = true;
  if (f.released_until < t.now() - kBurstMs)
    f.released_until = t.now() + kRestMs + ge::core::int_in(t.c.rng, 0, kRestSpreadMs);
}

// Towards the gun and on to it: whether the order is done.
bool mounts(const RtcwThinker& t, const RtcwGunPost& gun) {
  constexpr float kNear = 40, kPace = 80;
  sh::Vec3f way = place_of(t, gun) - t.origin();
  const float off = sh::normalize(way);
  t.drive().ideal = g3::to_angles(way);
  if (off > kNear) {
    if (const RtcwBotWorld& w = t.bots(); w.lib != nullptr)
      g3::bot_move(w.lib->hands[t.at()], way, kPace);
    return false;
  }
  if (gun.wrecked) return true;
  if (const RtcwGunPost* held = rtcw_gun_of(t.game.guns, t.slot); held == &gun) {
    leaving(t) = false;
    rtcw_campaign_turn_to(t, RtcwCastFunc::kMountedGun);
    return true;
  }
  if (apart(t.drive().ideal.y, t.drive().view.y) < kFaces) t.c.presses.push_back(t.slot);
  return false;
}

}  // namespace

bool rtcw_campaign_mount_order(const RtcwOrder& o, bool& done, std::string& fault) {
  const auto act = static_cast<RtcwCastAction>(o.action.op);
  if (act != RtcwCastAction::kMount && act != RtcwCastAction::kUnmount) return false;
  done = true;
  const int32_t cast = o.c.cast_in[static_cast<size_t>(o.slot)];
  if (cast < 0) return true;
  const int32_t named = act == RtcwCastAction::kMount && !o.action.text.empty()
                            ? rtcw_campaign_named(o.game, o.c, o.action.text)
                            : -1;
  const RtcwGunPost* gun = act == RtcwCastAction::kUnmount ? rtcw_gun_of(o.game.guns, o.slot)
                                                           : rtcw_gun_at(o.game.guns, named);
  if (gun == nullptr) {
    if (act == RtcwCastAction::kMount) fault = "no mounted gun is named " + o.action.text;
    return true;
  }
  done = false;
  if (o.ear == nullptr) return true;  // it sets out with its next think
  const RtcwThinker t{o.game, o.c, o.c.casts[static_cast<size_t>(cast)], o.slot, *o.ear};
  if (act == RtcwCastAction::kMount)
    done = mounts(t, *gun);
  else
    turns_back(t, *gun);
  return true;
}

void rtcw_campaign_mounted(const RtcwThinker& t) {
  const RtcwGunPost* gun = rtcw_gun_of(t.game.guns, t.slot);
  if (gun == nullptr) return rtcw_campaign_fight_or_idle(t);
  if (leaving(t)) return turns_back(t, *gun);
  int32_t& enemy = t.mood().enemy;
  if (enemy >= 0 && t.game.clients[static_cast<size_t>(enemy)].stats[gc::kRtcwStatHealth] <= 0)
    enemy = -1;
  sh::Vec3f aim = enemy >= 0 ? to_enemy(t, *gun) : gun->rest;
  if (enemy < 0 || !rtcw_campaign_gun_hits(t, *gun, enemy, false) || !within(*gun, aim)) {
    const Pick pick = look_round(t, *gun, aim);
    if (pick != Pick::kFound && !fires_through(t, *gun)) {
      t.drive().ideal.x = 0;
      return;
    }
    if (pick == Pick::kOut && sets_out_to_leave(t)) return;
  }
  t.drive().ideal = aim;
  fires(t);
}

}  // namespace shooters_edge::server
