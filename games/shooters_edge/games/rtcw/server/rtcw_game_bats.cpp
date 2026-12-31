// Return to Castle Wolfenstein's bats and spirits' gates (rtcw_game_bats.hpp).
//
// ge:summary Return to Castle Wolfenstein's swarms: the leader's path, each bat's chase, the gates
// ge:keywords rtcw func_bats bat path_corner leader wander spirit heinrich
// ge:skill shooter
// ge:test tests/rtcw_game_bats_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_bats.hpp"

#include <algorithm>
#include <string>
#include <string_view>

#include "gen3/angles.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_wake.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kSettleMs = 100;

sh::Vec3f spot_of(const RtcwSpEntity& e) { return {e.origin[0], e.origin[1], e.origin[2]}; }

float either_way(RtcwGameRules& r) { return float(ge::core::range(r.dice, -1, 1)); }

const RtcwSpEntity* named(const RtcwGameRules& r, std::string_view name, bool corner) {
  if (name.empty()) return nullptr;
  for (const RtcwSpEntity& e : r.game.sp)
    if (e.number >= 0 && (!corner || e.spawn == kRtcwSpawnPathCorner) &&
        g3::same_word(e.target_name, name))
      return &e;
  return nullptr;
}

sh::Vec3f leader_at(const RtcwSwarm& s, int32_t ms) {
  if (s.takes_ms <= 0) return s.from;
  const float gone = float(ms - s.since_ms) / float(s.takes_ms);
  return s.from + (s.to - s.from) * std::clamp(gone, 0.0f, 1.0f);
}

// The leader at the corner ahead of it: what that names is used, and it sets out for the next.
// Its entity is copied out, since what is used may be anything.
void set_out(RtcwGameRules& r, RtcwSwarm& s) {
  if (s.corner < 0) return;
  const RtcwSpEntity here = r.game.sp[size_t(s.corner)];
  const RtcwSpEntity* next = named(r, here.target, true);
  if (next == nullptr) return;
  s.corner = next->number;
  s.from = spot_of(here);
  s.to = spot_of(*next);
  if (here.radius != 0) s.radius = float(here.radius);
  const float own = r.game.sp[size_t(s.entity)].speed;
  constexpr float kUsual = 300;
  const float speed = std::max(here.speed != 0 ? here.speed : own != 0 ? own : kUsual, 1.0f);
  s.since_ms = r.game.level_time;
  s.takes_ms = std::max(int32_t(sh::length(s.to - s.from) * 1000 / speed), 1);
  rtcw_use_named(r, here.target, here.number, -1);
}

// On to the next corner; one that names nothing is never flown to: the bats go first.
void fly_on(RtcwGameRules& r, int32_t entity) {
  const auto at =
      size_t(std::ranges::find(r.swarms, entity, &RtcwSwarm::entity) - r.swarms.begin());
  set_out(r, r.swarms[at]);
  RtcwSwarm& s = r.swarms[at];
  if (s.corner < 0 || r.game.sp[size_t(s.corner)].target.empty()) s.over = true;
}

void let_out(RtcwGameRules& r, RtcwSwarm& s, const RtcwSpEntity& e) {
  constexpr int32_t kUsual = 10;
  const sh::Vec3f middle = leader_at(s, r.game.level_time);
  for (int32_t n = e.count != 0 ? e.count : kUsual; n > 0; --n) {
    RtcwEnt& bat = rtcw_borrow(r);
    bat.s.type = rtcw_type_of(r, kRtcwTypeBat);
    bat.r.owner = s.entity;
    sh::Vec3f off{either_way(r), either_way(r), either_way(r)};
    sh::normalize(off);
    off = off * (float(ge::core::next(r.dice)) * s.radius);
    const sh::Vec3f at = middle + off;
    const float base[3] = {at.x, at.y, at.z};
    std::copy_n(base, 3, bat.s.pos.base);
    bat.s.pos.time = r.game.level_time;
    bat.r.origin = at;
    g3::space_link(r.space, bat);
    s.bats.push_back({.entity = bat.s.number, .off = off});
  }
}

void flutter(RtcwGameRules& r, const RtcwSwarm& s, RtcwBat& b) {
  constexpr float kDrift = 0.1f, kLag = 64, kStep = 0.05f, kTurns = 20;
  RtcwEnt& e = r.game.ents[size_t(b.entity)];
  b.off = b.off + sh::Vec3f{either_way(r), either_way(r), either_way(r)} * (s.radius * kDrift);
  if (sh::length(b.off) > s.radius) {
    sh::normalize(b.off);
    b.off = b.off * s.radius;
  }
  const sh::Vec3f way = leader_at(s, r.game.level_time) + b.off - e.r.origin;
  const float far = sh::length(way);
  const float speed = far / kLag;
  const sh::Vec3f at = e.r.origin + way * (kStep * speed);
  const float base[3] = {at.x, at.y, at.z};
  std::copy_n(base, 3, e.s.pos.base);
  e.s.pos.time = r.game.level_time;
  e.r.origin = at;
  if (far * speed > kTurns) {
    const sh::Vec3f turned = g3::to_angles(way);
    const float angles[3] = {turned.x, turned.y, turned.z};
    std::copy_n(angles, 3, e.s.angles);
  }
  g3::space_link(r.space, e);
}

// Whether Heinrich is up and fighting, and the player there to see it.
bool he_fights(const RtcwGameRules& r) {
  const int32_t slot = rtcw_campaign_slot_named(r.campaign, "heinrich");
  if (slot < 0) return false;
  for (const RtcwCampaignCast& c : r.campaign.casts)
    if (c.slot == slot && c.setup.inactive) return false;
  const gc::RtcwPlayerState& his = r.game.clients[size_t(slot)];
  return his.stats[gc::kRtcwStatHealth] > 0 && his.ai_state >= gc::kRtcwCombat &&
         (r.game.clients[0].entity_flags & gc::kRtcwFlagViewingCamera) == 0;
}

void open_gate(RtcwGameRules& r, RtcwSwarm& s) {
  const RtcwSpEntity& e = r.game.sp[size_t(s.entity)];
  const float often = 1.5f + 2 * float(ge::core::next(r.dice));
  s.due_ms = r.game.level_time + int32_t(often * e.wait * 1000);
  if (!r.campaign.heinrich.spirits_loose || !he_fights(r)) return;
  const RtcwSpEntity* arena = named(r, e.target, false);
  if (arena == nullptr) return;
  const float(&o)[3] = r.game.clients[0].origin;
  const sh::Vec3f player{o[0], o[1], o[2]}, gate = spot_of(e), middle = spot_of(*arena);
  const bool strays = sh::length(player - middle) > s.radius &&
                      sh::length(player - gate) < sh::length(middle - gate);
  if (!strays) {
    s.waited = false;
  } else if (!s.waited) {
    s.waited = true;
    s.due_ms = r.game.level_time + int32_t(e.delay * 1000);
  } else {
    rtcw_tell_on(r, r.game.ents[size_t(s.entity)], kRtcwSpEventSpirit, 0);
  }
}

}  // namespace

bool rtcw_swarm_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kGate = 4;
  constexpr float kUsual = 32;
  if (e.spawn != kRtcwSpawnFuncBats) return false;
  RtcwSwarm s;
  s.entity = e.number;
  s.radius = e.radius != 0 ? float(e.radius) : kUsual;
  s.due_ms = r.game.level_time + kSettleMs;
  if ((e.spawnflags & kGate) != 0) {
    s.gate = true;
    s.due_ms = r.game.level_time + int32_t(e.wait * 1000);
    RtcwEnt& ent = r.game.ents[size_t(e.number)];
    ent.s.type = rtcw_type_of(r, kRtcwTypeSpiritGate);
    ent.s.time = int32_t(e.delay * 1000);
    ent.r.sv_flags |= kRtcwSvBroadcast;
    g3::space_link(r.space, ent);
  }
  r.swarms.push_back(std::move(s));
  return true;
}

bool rtcw_swarm_use(RtcwGameRules& r, int32_t entity) {
  const auto s = std::ranges::find(r.swarms, entity, &RtcwSwarm::entity);
  if (s == r.swarms.end()) return false;
  if (s->gate || s->due_ms >= 0) return true;
  if (s->out) {
    s->over = true;
    return true;
  }
  s->out = true;
  let_out(r, *s, r.game.sp[size_t(entity)]);
  fly_on(r, entity);
  return true;
}

void rtcw_swarms_frame(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  for (RtcwSwarm& s : r.swarms) {
    if (s.gate) {
      rtcw_hush(r, r.game.ents[size_t(s.entity)]);
      if (now >= s.due_ms) open_gate(r, s);
      continue;
    }
    if (s.due_ms >= 0 && now >= s.due_ms) {
      s.due_ms = -1;
      const RtcwSpEntity* first = named(r, r.game.sp[size_t(s.entity)].target, true);
      if (first != nullptr) s.corner = first->number;
      set_out(r, s);  // it stands at the first corner, facing the second, until it is used
    }
    if (!s.out) continue;
    if (!s.over && now >= s.since_ms + s.takes_ms) fly_on(r, s.entity);
    for (RtcwBat& b : s.bats) {
      if (s.over)
        rtcw_give_back(r, b.entity);
      else
        flutter(r, s, b);
    }
    if (s.over) s.bats.clear();
  }
}

}  // namespace shooters_edge::server
