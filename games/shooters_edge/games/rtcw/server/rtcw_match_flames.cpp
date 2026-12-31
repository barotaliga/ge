// Return to Castle Wolfenstein's multiplayer flamethrower (rtcw_match_flames.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer gouts slowed, turned, swelling and burning
// ge:keywords rtcw match flamethrower flame gout burning on-fire afterburn self-burn
// ge:skill shooter
// ge:test tests/rtcw_match_flames_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_flames.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kFirstFrameMs = 50, kBurnsEveryMs = 100;
constexpr int32_t kHeadUnder = 3;

// A gout's numbers: slowed from the middle of its first frame on, and 200 units wider each second
// from the start.
sh::FlameLaw gout_law() {
  constexpr float kWidens = 200;
  sh::FlameLaw law;
  law.launch = 1200;
  law.drag = 2400;
  law.drag_after = 0.025f;
  law.life = 1.975f;
  law.widest = 100;
  law.throat = 0;
  law.swell = law.widest / (law.life * kWidens);
  law.turn = 2;
  return law;
}

RtcwTrace swept(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  constexpr float kHalf = 4;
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
  constexpr int32_t kAlightMs = 2000;
  const int32_t now = r.game.level_time;
  RtcwAlight& a = r.match.flames.alight[size_t(slot)];
  RtcwEnt& e = r.game.ents[size_t(slot)];
  if (a.hurt_ms != now)
    rtcw_match_harm(r, {.target = slot,
                        .attacker = gout ? gout->shooter : gc::kRtcwEntityWorld,
                        .at = gout ? gout->flame.at : e.r.origin,
                        .damage = kRtcwGoutTakes,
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
  if (sh::length(eye - g.flame.at) >= (slot == g.shooter ? g.size / 2 : g.size)) return;
  // Not through a wall, nor through another body.
  const RtcwTrace open = ge::gen3::space_trace(r.space, r.game.ents.data(), g.flame.at, {}, {}, eye,
                                               slot, gc::rtcw_mask_shot(false));
  if (open.fraction >= 1) set_alight(r, slot, &g);
}

void burn_thing(RtcwGameRules& r, const RtcwGout& g, int32_t entity) {
  constexpr int32_t kTakes = 2;
  const RtcwShared& body = r.game.ents[size_t(entity)].r;
  sh::Vec3f nearest = body.origin;
  if (body.brush_model)
    for (int k = 0; k < 3; ++k)
      nearest[k] = std::clamp(g.flame.at[k], body.absmin[k], body.absmax[k]);
  if (sh::length(nearest - g.flame.at) >= g.size) return;
  rtcw_break_harm(r, entity, g.shooter, kTakes, gc::kRtcwDeathFlamethrower);
}

void burn_round(RtcwGameRules& r, const RtcwGout& g) {
  constexpr float kCorner = 1.41421356f;
  const float far = g.size * kCorner;
  const sh::Vec3f out{far, far, far};
  std::vector<int32_t> near(r.game.ents.size());
  const int count =
      ge::gen3::space_entities_in_box(r.space, r.game.ents.data(), g.flame.at - out,
                                      g.flame.at + out, near.data(), int(near.size()));
  near.resize(size_t(count));
  for (const int32_t entity : near) {
    if (rtcw_is_body(r, entity))
      burn_body(r, g, entity);
    else if (entity >= kRtcwGameClients)
      burn_thing(r, g, entity);
  }
}

void fly(const RtcwGameRules& r, const sh::FlameLaw& law, RtcwGout& g) {
  sh::fly_flame(law, g.flame, r.game.level_time / 1000.0, 0,
                [&](sh::Vec3f from, sh::Vec3f to, float) -> sh::FlameHit {
                  const RtcwTrace met = swept(r, from, to, g.shooter);
                  if (met.start_solid)
                    return {.share = 0, .normal = {}};  // it burns on where it is
                  if ((met.surface_flags & kRtcwSurfaceSwallows) != 0) return {};
                  return {.share = met.fraction, .normal = met.normal};
                });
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
  const int32_t now = r.game.level_time;
  const sh::Vec3f mouth = eye - look.forward * kBack + look.right * kAside - look.up * kUnder;
  f.gouts.push_back(
      {.number = ++f.sent,
       .shooter = slot,
       .flame = sh::light_flame(gout_law(), mouth, look.forward, look.forward, 1, now / 1000.0),
       .burns_ms = now + kFirstFrameMs});
}

void rtcw_match_flames_frame(RtcwGameRules& r) {
  RtcwMatchFlames& f = r.match.flames;
  const int32_t now = r.game.level_time;
  const sh::FlameLaw law = gout_law();
  for (size_t slot = 0; slot < r.seats.size(); ++slot)
    if ((r.seats[slot].last.buttons & gc::kRtcwButtonAttack) == 0) f.alight[slot].rests = false;
  for (size_t n = 0; n < f.gouts.size(); ++n) {
    fly(r, law, f.gouts[n]);
    if (f.gouts[n].burns_ms <= now) {
      f.gouts[n].burns_ms = now + kBurnsEveryMs;
      burn_round(r, RtcwGout(f.gouts[n]));
    }
    f.gouts[n].size = std::round(sh::flame_width(law, f.gouts[n].flame));  // in whole units
  }
  std::erase_if(f.gouts, [&law](const RtcwGout& g) { return sh::flame_over(law, g.flame); });
}

void rtcw_match_burn(RtcwGameRules& r, int32_t slot) {
  const int32_t now = r.game.level_time, out_ms = r.game.ents[size_t(slot)].s.fire_end;
  RtcwAlight& a = r.match.flames.alight[size_t(slot)];
  if (out_ms == 0 || now - a.ate_ms < kRtcwAlightEveryMs) return;
  a.ate_ms = now;
  const bool alive = r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] > 0;
  if (out_ms <= now || !alive || r.perils[size_t(slot)].depth >= kHeadUnder) return;
  const RtcwGout* by = gout_numbered(r.match.flames, a.lit_by);
  rtcw_match_harm(r, {.target = slot,
                      .attacker = by ? by->shooter : gc::kRtcwEntityWorld,
                      .damage = kRtcwAlightTakes,
                      .cause = gc::kRtcwDeathFlamethrower});
}

}  // namespace shooters_edge::server
