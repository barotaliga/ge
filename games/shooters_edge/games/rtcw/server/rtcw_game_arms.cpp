// Return to Castle Wolfenstein's shots in single player (rtcw_game_arms.hpp).
//
// ge:summary Return to Castle Wolfenstein's rounds and blades: aim, trace, mark, blow
// ge:keywords rtcw arms fire bullet knife trace impact stray
// ge:skill shooter
// ge:test tests/rtcw_game_harm_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_hints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_worn_shots.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kNoMarks = 0x10;  // a surface that shows no hits (the sky)

struct Shooter {
  int32_t slot;
  const RtcwCampaignCast* cast;  // null: the player
  sh::Vec3f eye;
  sh::ViewAxes way;
  float shake = 0;
  float astray = 0;  // a character's: how much of the worst shot it adds
};

// The accuracy of the character in `slot` now, facing the enemy it holds.
float accuracy_of(const RtcwGameRules& r, int32_t slot, const RtcwCampaignCast& cast) {
  constexpr float kHardest = 3;
  static constexpr RtcwWatchBody kSomeone{};
  const RtcwCampaign& c = r.campaign;
  const int32_t enemy = c.moods[size_t(slot)].enemy;
  RtcwFighter f;
  f.attributes = &cast.setup.attributes;
  f.now = r.game.level_time;
  f.skill = float(r.game.skill) / kHardest;
  if (enemy >= 0) {
    f.enemy = &kSomeone;
    f.seen = &c.minds[size_t(slot)].seen[size_t(enemy)];
  }
  return rtcw_cast_accuracy(f);
}

Shooter shooter_of(const RtcwGameRules& r, int32_t slot, const gc::RtcwGun& gun) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t n = slot < kRtcwWatchSlots ? r.campaign.cast_in[size_t(slot)] : -1;
  const RtcwCampaignCast* cast = n < 0 ? nullptr : &r.campaign.casts[size_t(n)];
  sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  if (!cast && gun.scoped)
    view = gc::rtcw_sp_sway(view, r.aim_was[size_t(slot)], r.game.level_time);
  const float(&at)[3] = r.game.ents[size_t(slot)].s.pos.base;
  Shooter s{.slot = slot, .cast = cast, .eye = {}, .way = sh::angle_vectors(view)};
  const sh::ViewAxes held =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  s.eye = sh::Vec3f{at[0], at[1], at[2] + float(ps.view_height)} + held.right * ps.lean;
  if (cast) {
    const float accuracy = accuracy_of(r, slot, *cast);
    s.shake = gc::rtcw_sp_cast_shake(accuracy);
    s.astray = 1 - accuracy;
  } else {
    s.shake = gun.scoped ? 0 : gc::rtcw_sp_shake(gun.weapon, r.aim_was[size_t(slot)]);
  }
  return s;
}

RtcwTrace shot_trace(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  return ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                               gc::rtcw_mask_shot(true));
}

int32_t byte_of(sh::Vec3f way) {
  const float d[3] = {way.x, way.y, way.z};
  return gc::protocol::direction_index(d);
}

// The round's mark: blood on a body, a spark thrown back off anything else, a raised shield among
// it (`glanced`).
void mark(RtcwGameRules& r, const Shooter& s, const RtcwTrace& met, sh::Vec3f from, bool glanced) {
  constexpr float kShieldOut = 15;  // from its bearer's middle
  sh::Vec3f at = gc::rtcw_shot_mark(met.end, from);
  if (glanced) {
    const sh::Vec3f& middle = r.game.ents[size_t(met.entity)].r.origin;
    sh::Vec3f out = at - middle;
    sh::normalize(out);
    at = middle + out * kShieldOut;
  } else if (rtcw_is_body(r, met.entity)) {
    RtcwEnt& told = rtcw_tell(r, at, kRtcwSpEventFleshHit);
    told.s.event_parm = met.entity;
    told.s.other_entity = s.slot;
    return;
  }
  sh::Vec3f back = s.way.forward - met.normal * (2 * sh::dot(s.way.forward, met.normal));
  sh::normalize(back);
  RtcwEnt& told = rtcw_tell(r, at, kRtcwSpEventWallHit);
  told.s.event_parm = byte_of(back);
  told.s.other_entity = s.slot;
  told.s.other_entity2 = glanced ? met.entity : gc::kRtcwEntityNone;
}

// Whether the shooter spares the body: a character does those of its own side.
bool spares(const RtcwGameRules& r, const Shooter& s, int32_t body) {
  const int32_t n = body < kRtcwWatchSlots ? r.campaign.cast_in[size_t(body)] : -1;
  return s.cast && n >= 0 && r.campaign.casts[size_t(n)].setup.team == s.cast->setup.team;
}

// Where a round aimed from `s` ends, `stray` units off at most at its reach.
sh::Vec3f aimed_at(RtcwGameRules& r, const Shooter& s, float reach, float stray) {
  // The gun's stray across and up, then the character's own: four throws, in this order.
  float thrown[4];
  for (float& t : thrown) t = float(ge::core::range(r.dice, -1, 1));
  const float across = thrown[0] * stray + thrown[2] * gc::kRtcwCastStray * s.astray;
  const float up = thrown[1] * stray + thrown[3] * gc::kRtcwCastStrayUp * s.astray;
  return s.eye + s.way.forward * reach + s.way.right * across + s.way.up * up;
}

void fly(RtcwGameRules& r, const Shooter& s, const gc::RtcwGun& gun) {
  constexpr int kMostBodies = 13;
  const float reach = !s.cast && gun.scoped ? 2 * gc::kRtcwShotReach : gc::kRtcwShotReach;
  sh::Vec3f end = aimed_at(r, s, reach, gun.stray * s.shake);
  const int32_t cause = gc::rtcw_sp_weapon(gun.weapon).death;

  RtcwBlow blow{.attacker = s.slot,
                .way = s.way.forward,
                .damage = gc::rtcw_sp_round_damage(gun, s.cast != nullptr),
                .cause = cause};
  sh::Vec3f from = s.eye;
  int32_t past = s.slot;  // what the round just came out of
  for (int body = 0; body < kMostBodies; ++body) {
    const RtcwTrace met = shot_trace(r, from, end, past);
    rtcw_campaign_bullet(r.game, r.campaign, {.from = s.slot, .start = from, .end = met.end});
    // The mark, and the next leg, start from the round's place in whole units.
    const sh::Vec3f at = gc::rtcw_shot_mark(met.end, from);
    const bool glanced = rtcw_glances(r, met.entity);
    rtcw_dressing_shot(r, met);
    mark(r, s, met, from, glanced);
    if (rtcw_missile_shot(r, met.entity, blow.damage)) return;
    if (rtcw_break_harm(r, met.entity, s.slot, blow.damage, cause)) {
      if (!rtcw_is_broken(r, met.entity)) return;
      // On through the pieces, none the weaker.
      past = met.entity;
      from = at;
      continue;
    }
    if (!rtcw_is_body(r, met.entity)) return;
    if (glanced) {
      // A shield turned to the round sends it back the way its bearer looks, still the shooter's.
      constexpr float kTurnedAway = 0.6f, kGlanceStray = 2800;
      const Shooter guard = shooter_of(r, met.entity, gun);
      if (sh::dot(blow.way, guard.way.forward) < kTurnedAway) {
        rtcw_tell_player(r, met.entity, kRtcwSpEventSound,
                         rtcw_file_number(r, kRtcwSpTextSounds, "bulletRicochet"));
        blow.way = guard.way.forward;
        end = aimed_at(r, guard, gc::kRtcwShotReach, kGlanceStray);
        from = guard.eye;
        past = met.entity;
        continue;
      }
    }
    if (spares(r, s, met.entity)) return;
    blow.target = met.entity;
    blow.at = at;
    rtcw_harm(r, blow);
    if (r.game.clients[size_t(met.entity)].stats[gc::kRtcwStatHealth] > 0) return;
    blow.through = true;
    blow.damage /= 2;
    past = met.entity;
    from = at;
  }
}

void stab(RtcwGameRules& r, const Shooter& s, const gc::RtcwGun& gun) {
  constexpr float kAside = 6, kBelow = 4;
  const sh::Vec3f& at = r.game.ents[size_t(s.slot)].r.origin;
  const float height = float(r.game.clients[size_t(s.slot)].view_height);
  const sh::Vec3f hand = at + sh::Vec3f{0, 0, height} + s.way.right * kAside - s.way.up * kBelow;
  const sh::Vec3f from{std::trunc(hand.x), std::trunc(hand.y), std::trunc(hand.z)};
  const RtcwTrace met = shot_trace(r, from, from + s.way.forward * gc::kRtcwKnifeReach, s.slot);
  if (met.fraction >= 1 || (met.surface_flags & kNoMarks) != 0) return;
  const bool body = rtcw_is_body(r, met.entity);
  RtcwEnt& told = rtcw_tell(r, met.end, body ? kRtcwSpEventBladeHit : kRtcwSpEventBladeMiss);
  told.s.other_entity = met.entity;
  told.s.event_parm = byte_of(met.normal);
  told.s.weapon = gun.weapon;
  // The player at a man's back, shown the knife under the crosshair, kills him at a stroke.
  constexpr int32_t kFromBehind = 100;
  const bool unseen =
      body && r.game.clients[size_t(s.slot)].cursor_hint == int32_t(gc::RtcwHint::kKnife);
  const int32_t damage =
      (unseen ? kFromBehind : gun.damage) + ge::core::int_in(r.dice, 0, gc::kRtcwBladeLuck - 1);
  if (!body) {
    rtcw_break_harm(r, met.entity, s.slot, damage, gc::kRtcwDeathKnife);
    return;
  }
  const int32_t n = met.entity < kRtcwWatchSlots ? r.campaign.cast_in[size_t(met.entity)] : -1;
  if (n >= 0 && gc::rtcw_sp_blade_proof(r.campaign.casts[size_t(n)].setup.character)) return;
  rtcw_harm(r, {.target = met.entity,
                .attacker = s.slot,
                .way = {},
                .at = met.end,
                .damage = damage,
                .cause = unseen ? gc::kRtcwDeathKnifeStealth : gc::kRtcwDeathKnife});
}

// The tesla gun drives the player who fires it back, along the ground however they aim.
void drive_back(RtcwGameRules& r, int32_t slot) {
  constexpr float kStanding = 100, kInAir = 32;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const bool in_air = ps.ground_entity == gc::kRtcwEntityNone;
  const sh::Vec3f ahead = sh::angle_vectors({0, ps.view_angles[1], ps.view_angles[2]}).forward;
  ps.velocity[0] -= ahead.x * (in_air ? kInAir : kStanding);
  ps.velocity[1] -= ahead.y * (in_air ? kInAir : kStanding);
}

// `said`: the shot event's own word.
void fire(RtcwGameRules& r, int32_t slot, int32_t said) {
  rtcw_flag_fired(r, slot);
  if (rtcw_worn_fire(r, slot, said)) return;
  if (!r.game.single()) {
    rtcw_match_fire(r, slot);
    return;
  }
  const int32_t weapon = r.game.clients[size_t(slot)].weapon;
  const gc::RtcwGun* gun = gc::rtcw_sp_gun(weapon);
  if (gun) {
    const Shooter s = shooter_of(r, slot, *gun);
    if (weapon == gc::kRtcwWeaponKnife) {
      stab(r, s, *gun);
    } else {
      if (weapon == gc::kRtcwWeaponVenom) {
        constexpr float kStreak = 4096;
        RtcwEnt& told = rtcw_tell(r, s.eye, kRtcwSpEventVenom);
        const sh::Vec3f far = s.way.forward * kStreak;
        for (int i = 0; i < 3; ++i) told.s.origin2[i] = std::trunc(far[i]);
        told.s.event_parm = ge::core::int_in(r.dice, 0, 255);
        told.s.other_entity = slot;
      }
      fly(r, s, *gun);
    }
  }
  if (const gc::RtcwCharge* charge = gc::rtcw_sp_charge(weapon)) rtcw_launch(r, slot, *charge);
  const bool cast = (r.game.ents[size_t(slot)].r.sv_flags & kRtcwSvCast) != 0;
  if (weapon == gc::kRtcwWeaponTesla && !cast) drive_back(r, slot);
  if (const gc::RtcwRecoil kick = gc::rtcw_sp_recoil(weapon); kick.up > 0 && !cast) {
    RtcwSeat& seat = r.seats[size_t(slot)];
    seat.recoil = {kick.up, float(ge::core::range(r.dice, -kick.aside, kick.aside))};
    seat.recoil_until = r.game.level_time + gc::kRtcwRecoilMs;
  }
  rtcw_campaign_fired(r.game, r.campaign, slot, weapon);
}

int32_t event_at(const RtcwGameRules& r, int32_t slot, int32_t n) {
  return r.game.clients[size_t(slot)].events[size_t(n & (gc::kRtcwMaxEvents - 1))] & 0xff;
}

// Multiplayer numbers the same three events one higher.
bool is_shot(const RtcwGameRules& r, int32_t event) {
  const int32_t shot = event - (r.game.single() ? 0 : 1);
  return shot == gc::kRtcwSpEventFire || shot == gc::kRtcwSpEventFireLeft ||
         shot == gc::kRtcwSpEventFireLast;
}

}  // namespace

void rtcw_round_marked(RtcwGameRules& r, int32_t slot, sh::Vec3f along, const RtcwTrace& met,
                       sh::Vec3f at) {
  const bool body = rtcw_is_body(r, met.entity);
  RtcwEnt& told = rtcw_tell(r, at, body ? kRtcwSpEventFleshHit : kRtcwSpEventWallHit);
  told.s.other_entity = slot;
  if (body) {
    told.s.event_parm = met.entity;
    return;
  }
  sh::Vec3f thrown = along - met.normal * (2 * sh::dot(along, met.normal));
  sh::normalize(thrown);
  told.s.event_parm = byte_of(thrown);
  told.s.other_entity2 = gc::kRtcwEntityNone;
}

bool rtcw_glances(RtcwGameRules& r, int32_t body) {
  if (body < 0 || size_t(body) >= r.campaign.guards.size()) return false;
  switch (r.campaign.guards[size_t(body)]) {
    case RtcwGuard::kNone:
      return false;
    case RtcwGuard::kMost:
      return ge::core::int_in(r.dice, 0, 2) < 2;
    case RtcwGuard::kWhole:
      return true;
  }
  return false;
}

void rtcw_fire_events(RtcwGameRules& r, int32_t slot, int32_t events_before) {
  // By number, not by address: a shot can add events to the shooter's own state.
  const int32_t last = r.game.clients[size_t(slot)].event_sequence;
  for (int32_t n = std::max(events_before, last - gc::kRtcwMaxEvents); n < last; ++n) {
    const int32_t event = event_at(r, slot, n);
    if (is_shot(r, event))
      fire(r, slot, r.game.clients[size_t(slot)].event_parms[size_t(n & (gc::kRtcwMaxEvents - 1))]);
    else if (!r.game.single() && event == gc::kRtcwMpEventFireMountedGun)
      rtcw_match_gun_fire(r, slot);
    else if (r.game.single() && event == gc::kRtcwSpEventGrenadeSuicide)
      rtcw_kill(r, slot, gc::kRtcwDeathSuicide);
  }
}

bool rtcw_fired_since(const RtcwGameRules& r, int32_t slot, int32_t events_before) {
  const int32_t last = r.game.clients[size_t(slot)].event_sequence;
  for (int32_t n = std::max(events_before, last - gc::kRtcwMaxEvents); n < last; ++n)
    if (is_shot(r, event_at(r, slot, n))) return true;
  return false;
}

void rtcw_recoil(RtcwGameRules& r, int32_t slot, const gc::RtcwCommand& cmd) {
  if (!r.game.single()) {
    rtcw_match_recoil(r, slot, cmd);
    return;
  }
  const RtcwSeat& seat = r.seats[size_t(slot)];
  const int32_t left = seat.recoil_until - r.game.level_time;
  if (left < 0 || seat.recoil_until == 0) return;
  const auto up = float(ge::core::range(r.dice, 0, 1));
  const auto side = float(ge::core::range(r.dice, -1, 1));
  const sh::Vec3f thrown = gc::rtcw_sp_recoil_step(seat.recoil, gc::kRtcwRecoilMs - left, up, side);
  // Off the view the last move left: what the hand turned by since is lost to it.
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  for (int i = 0; i < 3; ++i) {
    ps.view_angles[i] += thrown[i];
    ps.delta_angles[i] = (gc::rtcw_angle_to_short(ps.view_angles[i]) - cmd.angles[i]) & 65535;
  }
}

}  // namespace shooters_edge::server
