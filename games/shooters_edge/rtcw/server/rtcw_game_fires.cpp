// Single player's fire and lightning on bodies (rtcw_game_fires.hpp).
//
// ge:summary Nozzles of a level, licks against bodies, and the foes a tesla strikes
// ge:keywords rtcw rtcw_fires flamethrower tesla lightning fire-trap flame harm nozzle foe reach
// ge:skill shooter
// ge:test tests/rtcw_game_fires_test.cpp
#include "shooters_edge/rtcw/server/rtcw_game_fires.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

using C = gc::RtcwCastCharacter;
using V3 = std::array<float, 3>;

constexpr int32_t kShot = gc::rtcw_mask_shot(true);

sh::Vec3f vec(const V3& v) { return {v[0], v[1], v[2]}; }
V3 three(sh::Vec3f v) { return {v.x, v.y, v.z}; }

struct Body {
  int32_t slot = 0;
  C who = C::kNone;
  bool dead = false;
  sh::Vec3f at;
};

std::vector<Body> bodies(const RtcwGameRules& r) {
  std::vector<Body> out;
  for (int32_t slot = 0; slot < kRtcwGameClients; ++slot) {
    if (!rtcw_is_body(r, slot)) continue;
    Body& b = out.emplace_back(Body{.slot = slot, .at = r.game.ents[size_t(slot)].r.origin});
    b.dead = r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] <= 0;
    const int32_t n = slot < kRtcwWatchSlots ? r.campaign.cast_in[size_t(slot)] : -1;
    if (n >= 0) b.who = r.campaign.casts[size_t(n)].setup.character;
  }
  return out;
}

struct Stance {
  sh::Vec3f eye, muzzle;
  sh::ViewAxes look;
};

Stance stance_of(const RtcwGameRules& r, const Body& b) {
  constexpr float kAhead = 30, kAside = 8, kUnder = 10;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(b.slot)];
  Stance s;
  s.eye = b.at + sh::Vec3f{0, 0, float(ps.view_height)};
  s.look = sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  s.muzzle = s.eye + s.look.forward * kAhead + s.look.right * kAside - s.look.up * kUnder;
  return s;
}

bool fires(const RtcwGameRules& r, const Body& b, int32_t weapon) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(b.slot)];
  return !b.dead && ps.weapon == weapon && (ps.entity_flags & gc::kRtcwFlagBurns) != 0;
}

// What a body burns with: its gun, or its breath.
void add_nozzle(const RtcwGameRules& r, const Body& b, std::vector<gc::RtcwNozzle>& out) {
  constexpr float kLips = 8, kChin = 4;
  if (b.dead) return;
  const bool gun = fires(r, b, gc::kRtcwWeaponFlamethrower);
  const gc::RtcwBreath breath =
      b.who == C::kZombie ? gc::rtcw_zombie_breath(r.game.ents[size_t(b.slot)].s, r.game.level_time)
                          : gc::RtcwBreath{};
  if (!gun && !breath.burns) return;
  const Stance s = stance_of(r, b);
  const sh::Vec3f lips = s.eye + s.look.forward * kLips - sh::Vec3f{0, 0, kChin};
  const V3 ahead = three(s.look.forward);
  out.push_back({.entity = b.slot,
                 .burns = true,
                 .at = three(gun ? s.muzzle : lips),
                 .way = ahead,
                 .facing = ahead,
                 .force = gun ? 1 : breath.force});
}

void gather(RtcwGameRules& r, std::span<const Body> all) {
  std::vector<gc::RtcwNozzle>& out = r.fires.nozzles;
  out.clear();
  for (const Body& b : all) add_nozzle(r, b, out);
  for (int32_t n = kRtcwGameClients; n < r.entity_count; ++n) {
    const RtcwEnt& e = r.game.ents[size_t(n)];
    if (e.s.type != gc::kRtcwTypeFireTrap && e.s.type != gc::kRtcwTypeFireEmitter) continue;
    gc::RtcwNozzle level;
    if (e.r.linked && gc::rtcw_level_fire(e.s, three(e.r.angles), level)) out.push_back(level);
  }
  std::erase_if(out, [&r](const gc::RtcwNozzle& n) {
    return (ge::gen3::space_point_contents(r.space, r.game.ents.data(), vec(n.at), -1) &
            gc::kRtcwMaskWater) != 0;
  });
}

bool open_to(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past, int32_t mask) {
  const RtcwTrace met =
      ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past, mask);
  return met.fraction >= 1 || met.entity == past;
}

void heat(RtcwGameRules& r, const gc::RtcwLick& lick, int32_t by, std::span<const Body> all) {
  constexpr float kLeast = 24, kOwn = 0.1f;
  constexpr int32_t kEveryMs = 100;
  const int32_t now = r.game.level_time;
  const sh::Vec3f at = vec(lick.at);
  for (const Body& b : all) {
    const bool own = b.slot == by;
    if (b.who == C::kVenom || (own && b.who != C::kNone)) continue;
    int32_t& last = r.fires.heated_ms[size_t(b.slot)];
    const float reach = std::max(lick.size, kLeast) * (own ? kOwn : 1);
    if (now - last < kEveryMs || sh::length(b.at - at) >= reach) continue;
    const RtcwTrace met = ge::gen3::space_trace(r.space, r.game.ents.data(), at, {}, {}, b.at,
                                                gc::kRtcwEntityNone, kShot);
    if (met.fraction < 1 && met.entity != b.slot) continue;
    last = now;
    rtcw_peril_met(r, b.slot, by, RtcwPerilTold::kFlame);
  }
}

void burn_all(RtcwGameRules& r, std::span<const Body> all) {
  RtcwFires& f = r.fires;
  if (f.nozzles.empty() && f.fire.streams.empty()) return;
  const auto sweep = [&r](const V3& from, const V3& to, int32_t entity) {
    constexpr float kH = gc::kRtcwLickHalf;
    const RtcwTrace met =
        ge::gen3::space_trace(r.space, r.game.ents.data(), vec(from), {-kH, -kH, -kH}, {kH, kH, kH},
                              vec(to), entity, kShot);
    return gc::RtcwFlameMet{
        .part = met.fraction,
        .normal = three(met.normal),
        .stuck = met.start_solid,
        .sky = met.fraction < 1 && (met.surface_flags & kRtcwSurfaceSwallows) != 0};
  };
  gc::rtcw_fire_step(f.fire, f.nozzles, r.game.level_time, f.dice, sweep);
  for (const gc::RtcwFireStream& s : f.fire.streams)
    for (const gc::RtcwLick& l : s.licks) heat(r, l, s.entity, all);
}

// Seen from the bearer, or for the player also from the gun: the head, then the middle.
bool struck(const RtcwGameRules& r, const Body& by, sh::Vec3f muzzle, const Body& foe) {
  constexpr int32_t kNoBodies = kShot & ~gc::kRtcwBody;
  if (open_to(r, by.at, foe.at, foe.slot, kNoBodies)) return true;
  if (foe.who != C::kNone) return false;
  const float head = float(r.game.clients[size_t(foe.slot)].view_height);
  return open_to(r, muzzle, foe.at + sh::Vec3f{0, 0, head}, foe.slot, kNoBodies) ||
         open_to(r, muzzle, foe.at, foe.slot, kNoBodies);
}

void strike_foes(RtcwGameRules& r, const Body& by, std::span<const Body> all) {
  constexpr int32_t kLooksMs = 200;
  constexpr float kReach = 800, kGiantsReach = 2000, kAhead = 0.8f;
  constexpr size_t kBolts = 4;
  int32_t& looked = r.fires.looked_ms[size_t(by.slot)];
  if (r.game.level_time - looked < kLooksMs) return;
  looked = r.game.level_time;
  const Stance s = stance_of(r, by);
  const float reach = by.who == C::kSuperSoldier ? kGiantsReach : kReach;
  const int32_t side = r.game.ents[size_t(by.slot)].s.team;
  std::vector<std::pair<float, int32_t>> foes;
  for (const Body& b : all) {
    const float far = sh::length(b.at - s.muzzle);
    sh::Vec3f way = b.at - by.at;
    sh::normalize(way);
    if (b.slot == by.slot || b.dead || r.game.ents[size_t(b.slot)].s.team == side || far >= reach ||
        sh::dot(s.look.forward, way) <= kAhead || !struck(r, by, s.muzzle, b))
      continue;
    foes.emplace_back(far, b.slot);
  }
  std::ranges::sort(foes);
  if (foes.size() > kBolts) foes.resize(kBolts);
  for (const auto& [far, slot] : foes) rtcw_peril_met(r, slot, by.slot, RtcwPerilTold::kTesla);
}

}  // namespace

void rtcw_fires_frame(RtcwGameRules& r) {
  const std::vector<Body> all = bodies(r);
  gather(r, all);
  burn_all(r, all);
  for (const Body& b : all)
    if (fires(r, b, gc::kRtcwWeaponTesla)) strike_foes(r, b, all);
}

}  // namespace shooters_edge::server
