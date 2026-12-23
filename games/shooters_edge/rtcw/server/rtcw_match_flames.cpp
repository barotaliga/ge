// Return to Castle Wolfenstein's multiplayer flamethrower (rtcw_match_flames.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer gouts slowed, turned, swelling and burning
// ge:keywords rtcw match flamethrower flame gout burning on-fire afterburn self-burn
// ge:skill shooter
// ge:test tests/rtcw_match_flames_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_flames.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr float kLeaves = 1200, kCrawls = 60;  // units a second
constexpr float kSlowed = 120;                 // of that, each frame
constexpr float kFrame = 0.05f;                // seconds
constexpr float kSwells = 10, kWidest = 100, kHalf = 4;
constexpr int32_t kFirstFrameMs = 50, kBurnsEveryMs = 100, kLastsMs = 1975;
constexpr int32_t kHeadUnder = 3;

RtcwTrace swept(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  const sh::Vec3f half{kHalf, kHalf, kHalf};
  return ge::gen3::space_trace(r.space, r.game.ents.data(), from, half * -1, half, to, past,
                               gc::rtcw_mask_shot(false) | gc::kRtcwMaskWater);
}

const RtcwGout* gout_numbered(const RtcwMatchFlames& f, int32_t number) {
  const auto found = std::ranges::find(f.gouts, number, &RtcwGout::number);
  return found == f.gouts.end() ? nullptr : &*found;
}

// The body takes what a gout does and is alight; `gout` is null when it burns itself.
void set_alight(RtcwGameRules& r, int32_t slot, const RtcwGout* gout) {
  constexpr int32_t kTakes = 5, kAlightMs = 2000;
  const int32_t now = r.game.level_time;
  RtcwAlight& a = r.match.flames.alight[size_t(slot)];
  RtcwEnt& e = r.game.ents[size_t(slot)];
  if (a.hurt_ms != now)
    rtcw_match_harm(r, {.target = slot,
                        .attacker = gout ? gout->shooter : gc::kRtcwEntityWorld,
                        .at = gout ? gout->at : e.r.origin,
                        .damage = kTakes,
                        .cause = gc::kRtcwDeathFlamethrower,
                        .staggers = true});
  a.hurt_ms = now;
  a.lit_by = gout ? gout->number : 0;
  if (e.s.fire_end < now) e.s.fire_start = now;
  e.s.fire_end = now + kAlightMs;
  r.game.clients[size_t(slot)].fire_start = now;
}

// Water over the head, or the guard of a body just given, puts it out.
bool put_out(RtcwGameRules& r, int32_t slot) {
  const int32_t guarded = r.game.clients[size_t(slot)].powerups[gc::kRtcwPowerInvulnerable];
  if (guarded < r.game.level_time && r.perils[size_t(slot)].depth < kHeadUnder) return false;
  r.game.ents[size_t(slot)].s.fire_end = r.game.level_time - 1;
  return true;
}

void burn_body(RtcwGameRules& r, const RtcwGout& g, int32_t slot) {
  const bool friends = r.seats[size_t(slot)].team == r.seats[size_t(g.shooter)].team;
  if (put_out(r, slot) || (friends && !r.set.friendly_fire)) return;
  const sh::Vec3f eye = r.game.ents[size_t(slot)].r.origin +
                        sh::Vec3f{0, 0, float(r.game.clients[size_t(slot)].view_height)};
  if (sh::length(eye - g.at) >= (slot == g.shooter ? g.size / 2 : g.size)) return;
  // Not through a wall, nor through another body.
  const RtcwTrace open = ge::gen3::space_trace(r.space, r.game.ents.data(), g.at, {}, {}, eye, slot,
                                               gc::rtcw_mask_shot(false));
  if (open.fraction >= 1) set_alight(r, slot, &g);
}

void burn_thing(RtcwGameRules& r, const RtcwGout& g, int32_t entity) {
  constexpr int32_t kTakes = 2;
  const RtcwShared& body = r.game.ents[size_t(entity)].r;
  sh::Vec3f nearest = body.origin;
  if (body.brush_model)
    for (int k = 0; k < 3; ++k) nearest[k] = std::clamp(g.at[k], body.absmin[k], body.absmax[k]);
  if (sh::length(nearest - g.at) >= g.size) return;
  rtcw_break_harm(r, entity, g.shooter, kTakes, gc::kRtcwDeathFlamethrower);
}

void burn_round(RtcwGameRules& r, const RtcwGout& g) {
  constexpr float kCorner = 1.41421356f;
  const float far = g.size * kCorner;
  const sh::Vec3f out{far, far, far};
  std::vector<int32_t> near(r.game.ents.size());
  const int count = ge::gen3::space_entities_in_box(r.space, r.game.ents.data(), g.at - out,
                                                    g.at + out, near.data(), int(near.size()));
  near.resize(size_t(count));
  for (const int32_t entity : near) {
    if (rtcw_is_body(r, entity))
      burn_body(r, g, entity);
    else if (entity >= kRtcwGameClients)
      burn_thing(r, g, entity);
  }
}

void fly(const RtcwGameRules& r, RtcwGout& g) {
  sh::Vec3f way = g.speed;
  float pace = sh::normalize(way);
  if (r.game.level_time - g.left_ms > kFirstFrameMs) pace = std::max(pace - kSlowed, kCrawls);
  g.speed = way * pace;
  const sh::Vec3f to = g.at + g.speed * kFrame;
  const RtcwTrace met = swept(r, g.at, to, g.shooter);
  if (met.start_solid) {
    g.speed = {};
  } else if (met.fraction >= 1 || (met.surface_flags & kRtcwSurfaceSwallows) != 0) {
    g.at = to;
  } else {
    // Head on it all but stops; along a wall it keeps a third.
    g.at = met.end;
    const float into = sh::dot(way, met.normal);
    way = way - met.normal * (2 * into);
    sh::normalize(way);
    g.speed = way * (pace * (0.3125f + 0.1875f * into));
  }
}

// Fire sent at the ground one stands on comes back up.
bool at_own_feet(const RtcwGameRules& r, int32_t slot, sh::Vec3f eye, sh::Vec3f way) {
  constexpr float kReaches = 77, kBelow = 8, kRound = 21;
  const RtcwTrace met = swept(r, eye, eye + way * kReaches, slot);
  const RtcwShared& body = r.game.ents[size_t(slot)].r;
  const bool low = met.end.z < body.origin.z && met.end.z > body.origin.z + body.mins.z - kBelow;
  const sh::Vec3f off{eye.x - met.end.x, eye.y - met.end.y, 0};
  return met.fraction < 1 && low && sh::dot(off, off) < kRound * kRound;
}

}  // namespace

void rtcw_match_flames_fire(RtcwGameRules& r, int32_t slot) {
  constexpr float kBack = 8, kAside = 10, kUnder = 6;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::ViewAxes look =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  const sh::Vec3f eye = r.game.ents[size_t(slot)].r.origin + sh::Vec3f{0, 0, float(ps.view_height)};
  if (at_own_feet(r, slot, eye, look.forward)) set_alight(r, slot, nullptr);

  RtcwMatchFlames& f = r.match.flames;
  bool& rests = f.alight[size_t(slot)].rests;
  rests = !rests;
  if (!rests) return;
  const sh::Vec3f speed = look.forward * kLeaves;
  const int32_t now = r.game.level_time;
  f.gouts.push_back({.number = ++f.sent,
                     .shooter = slot,
                     .at = eye - look.forward * kBack + look.right * kAside - look.up * kUnder,
                     .speed = {std::trunc(speed.x), std::trunc(speed.y), std::trunc(speed.z)},
                     .left_ms = now,
                     .burns_ms = now + kFirstFrameMs});
}

void rtcw_match_flames_frame(RtcwGameRules& r) {
  RtcwMatchFlames& f = r.match.flames;
  const int32_t now = r.game.level_time;
  for (size_t slot = 0; slot < r.seats.size(); ++slot)
    if ((r.seats[slot].last.buttons & gc::kRtcwButtonAttack) == 0) f.alight[slot].rests = false;
  for (size_t n = 0; n < f.gouts.size(); ++n) {
    fly(r, f.gouts[n]);
    if (f.gouts[n].burns_ms <= now) {
      f.gouts[n].burns_ms = now + kBurnsEveryMs;
      burn_round(r, RtcwGout(f.gouts[n]));
    }
    f.gouts[n].size = std::min(f.gouts[n].size + kSwells, kWidest);
  }
  std::erase_if(f.gouts, [now](const RtcwGout& g) { return now - g.left_ms > kLastsMs; });
}

void rtcw_match_burn(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kTakes = 5, kEveryMs = 399;
  const int32_t now = r.game.level_time, out_ms = r.game.ents[size_t(slot)].s.fire_end;
  RtcwAlight& a = r.match.flames.alight[size_t(slot)];
  if (out_ms == 0 || now - a.ate_ms < kEveryMs) return;
  a.ate_ms = now;
  const bool alive = r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] > 0;
  if (out_ms <= now || !alive || r.perils[size_t(slot)].depth >= kHeadUnder) return;
  const RtcwGout* by = gout_numbered(r.match.flames, a.lit_by);
  rtcw_match_harm(r, {.target = slot,
                      .attacker = by ? by->shooter : gc::kRtcwEntityWorld,
                      .damage = kTakes,
                      .cause = gc::kRtcwDeathFlamethrower});
}

}  // namespace shooters_edge::server
