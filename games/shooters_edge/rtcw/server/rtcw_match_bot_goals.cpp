// What a multiplayer bot of Return to Castle Wolfenstein goes for (rtcw_match_bots.hpp).
//
// ge:summary Return to Castle Wolfenstein's bot goals: what a match offers, weighed by worth and
// ge:summary way
// ge:keywords rtcw match bots bot-goal rtcw_bot_wish objective weigh route-time guard
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

#include "gen3/aas_route.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_bot_map.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_bot_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_bots.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/rtcw/server/rtcw_mounted_gun.hpp"

namespace shooters_edge::server {

namespace {

// What each deed is worth, against a point for each `kWayPerPoint` of the way there (a hundredth
// of a second each).
constexpr double kDeliver = 1000, kDefuse = 700, kLeave = 690, kReturn = 600, kBlow = 450,
                 kRevive = 420, kSteal = 320, kCapture = 260, kGuard = 60, kMan = 50;
constexpr double kGuardsByNature = 330;      // more, to one of the guards
constexpr double kClear = 0.9, kOpen = 0.7;  // of the worth of what lies behind
constexpr double kHeld = 40;                 // more, to what it goes for already
constexpr double kWayPerPoint = 20;

sh::Vec3f place_of(const RtcwGameRules& r, int32_t slot) {
  const float(&o)[3] = r.game.clients[size_t(slot)].origin;
  return {o[0], o[1], o[2]};
}

// Ground that dynamite is about to tear up.
struct Hot {
  sh::Vec3f at;
  float reach;
};

std::vector<Hot> hot_ground(const RtcwGameRules& r) {
  constexpr int32_t kSoonMs = 8000;
  constexpr float kMore = 1.2f;
  std::vector<Hot> all;
  for (const RtcwMissileInAir& m : r.missiles)
    if (m.charge->laid && !m.unarmed && m.burst_at < 0 && m.bursts_ms - r.game.level_time < kSoonMs)
      all.push_back({r.game.ents[size_t(m.entity)].r.origin, m.charge->reach * kMore});
  return all;
}

struct Weigh {
  const RtcwGameRules& r;
  RtcwMatchBots& bots;
  int32_t slot;
  ge::ai::Why* why;
  const RtcwBot& bot = bots.all[size_t(slot)];
  int32_t team = r.seats[size_t(slot)].team;
  sh::Vec3f from = place_of(r, slot);
  int32_t area = bots.lib ? rtcw_cast_point_area(*bots.aas, from) : 0;
  std::vector<Hot> hot = hot_ground(r);
  double best = 0;
  RtcwBotGoal goal{};
  double cut_off = 0;  // the worth of the best thing there is no way to
};

// The places on the bot map in and round the box from `lo` to `hi`, one an area.
std::vector<RtcwBotSpot> spots_in(const ge::gen3::Aas& aas, sh::Vec3f lo, sh::Vec3f hi) {
  constexpr int kAcross = 5, kHigh = 4;
  constexpr float kFeet = 48;  // what a body reaches down to from its middle, and what it steps up
  std::vector<RtcwBotSpot> spots;
  const sh::Vec3f size = hi - lo;
  for (int i = 0; i < kAcross * kAcross * kHigh; ++i) {
    // From the middle out, so that an area is known by its place nearest the middle.
    static constexpr float kFrom[kAcross] = {0.5f, 0.3f, 0.7f, 0.08f, 0.92f};
    static constexpr float kUp[kHigh] = {0.3f, 0.5f, 0.1f, 0.8f};
    const sh::Vec3f at{lo.x + size.x * kFrom[i % kAcross],
                       lo.y + size.y * kFrom[(i / kAcross) % kAcross],
                       lo.z + size.z * kUp[i / (kAcross * kAcross)]};
    const RtcwBotSpot spot = rtcw_bot_ground(aas, at);
    const bool below = spot.at.z < lo.z - kFeet;
    if (spot.area == 0 || below ||
        std::ranges::find(spots, spot.area, &RtcwBotSpot::area) != spots.end())
      continue;
    spots.push_back(spot);
  }
  return spots;
}

// The time to `area` (hundredths of a second); nothing when there is no way.
std::optional<int32_t> way_between(RtcwMatchBots& bots, int32_t start, sh::Vec3f from,
                                   int32_t area) {
  if (start == 0 || area == 0) return std::nullopt;
  if (start == area) return 1;
  int32_t time = 0, way = 0;
  if (!ge::gen3::aas_route(bots.lib->routes, start, &from, area, rtcw_cast_ways(), time, way))
    return std::nullopt;
  return time;
}
std::optional<int32_t> way_to(Weigh& w, int32_t area) {
  return way_between(w.bots, w.area, w.from, area);
}

// The places of a thing of the map, found once: a field's or a ground's box is its brush model's,
// wherever that stands; `round` further about where the box holds none.
const std::vector<RtcwBotSpot>& spots_of(const RtcwGameRules& r, RtcwMatchBots& bots,
                                         int32_t entity, float round) {
  const auto known = std::ranges::find(bots.known, entity, &RtcwBotSpots::entity);
  if (known != bots.known.end()) return known->spots;
  const RtcwEnt& e = r.game.ents[size_t(entity)];
  const sh::Vec3f lo = e.r.origin + e.r.mins, hi = e.r.origin + e.r.maxs, wide{round, round, round};
  std::vector<RtcwBotSpot> spots = spots_in(*bots.aas, lo, hi);
  if (spots.empty()) spots = spots_in(*bots.aas, lo - wide, hi + wide);
  return bots.known.emplace_back(entity, std::move(spots)).spots;
}

bool shut(const Weigh& w, int32_t entity) {
  return std::ranges::any_of(w.bot.shut, [&](const RtcwBotShut& s) {
    return s.entity == entity && s.until_ms > w.r.game.level_time;
  });
}

const Hot* hot_at(const Weigh& w, sh::Vec3f at) {
  const auto it =
      std::ranges::find_if(w.hot, [&](const Hot& h) { return sh::length(h.at - at) < h.reach; });
  return it == w.hot.end() ? nullptr : &*it;
}

// Whether a bot goes about `deed` even where a blast is due.
bool dares(RtcwBotDeed deed) {
  return deed == RtcwBotDeed::kDefuse || deed == RtcwBotDeed::kDeliver;
}

// `deed` at `entity`, reached at one of `spots`, weighed against the best so far.
void weigh(Weigh& w, RtcwBotDeed deed, double worth, int32_t entity, sh::Vec3f middle,
           const std::vector<RtcwBotSpot>& spots) {
  int32_t shortest = 0;
  bool reached = false;
  const RtcwBotSpot* nearest = nullptr;
  if (!shut(w, entity)) {
    for (const RtcwBotSpot& s : spots) {
      const std::optional<int32_t> time = way_to(w, s.area);
      reached = reached || time;
      if (!time || (!dares(deed) && hot_at(w, s.at)) || (nearest && *time >= shortest)) continue;
      shortest = *time;
      nearest = &s;
    }
  }
  if (w.why) w.why->option(rtcw_bot_deed_name(deed).data(), worth - shortest / kWayPerPoint);
  if (!nearest) {
    if (!shut(w, entity) && !spots.empty() && !reached) w.cut_off = std::max(w.cut_off, worth);
    if (w.why) w.why->bar(shut(w, entity) ? "given up on" : reached ? "about to blow" : "no way");
    return;
  }
  const bool goes_there = w.bot.goal.deed == deed && w.bot.goal.entity == entity;
  // What a bot may do never falls to nothing: a long way still beats standing about.
  const double score = std::max(worth - shortest / kWayPerPoint + (goes_there ? kHeld : 0), 1.0);
  if (score <= w.best) return;
  w.best = score;
  w.goal = {deed, entity, nearest->at, nearest->area, middle};
}

// A thing of the map.
void weigh_still(Weigh& w, RtcwBotDeed deed, double worth, int32_t entity, float round) {
  const RtcwEnt& e = w.r.game.ents[size_t(entity)];
  weigh(w, deed, worth, entity, e.r.origin + (e.r.mins + e.r.maxs) * 0.5f,
        spots_of(w.r, w.bots, entity, round));
}

// A thing that lies where it fell, or a body.
void weigh_loose(Weigh& w, RtcwBotDeed deed, double worth, int32_t entity, sh::Vec3f at) {
  weigh(w, deed, worth, entity, at, {rtcw_bot_ground(*w.bots.aas, at)});
}

// Whose objective the item is; 0: it is none.
int32_t objective_of(const RtcwItemOut& i) {
  const ge::classic::RtcwSpItem& row = ge::classic::rtcw_mp_items()[size_t(i.item)];
  if (row.kind != ge::classic::kRtcwItemTeam) return 0;
  return row.tag == ge::classic::kRtcwMpPowerRedflag ? kRtcwTeamAxis : kRtcwTeamAllies;
}

void weigh_charges(Weigh& w) {
  if (w.r.match.players[size_t(w.slot)].play_as != ge::classic::kRtcwMpEngineer) return;
  std::vector<int32_t> lit;  // the grounds that dynamite burns in already
  for (const RtcwMissileInAir& m : w.r.missiles) {
    if (!m.charge->laid || m.unarmed || m.burst_at >= 0) continue;
    const RtcwEnt& e = w.r.game.ents[size_t(m.entity)];
    for (const size_t i : rtcw_grounds_in(w.r, e.r.origin + e.r.mins, e.r.origin + e.r.maxs)) {
      const RtcwGround& g = w.r.match.grounds[i];
      if (g.side != w.team) {
        lit.push_back(g.entity);
      } else if (e.s.team != w.team) {
        weigh_loose(w, RtcwBotDeed::kDefuse, kDefuse, m.entity, e.r.origin);
      }
    }
  }
  for (const RtcwGround& g : w.r.match.grounds) {
    if (g.gone || g.side == 0 || g.side == w.team || g.target.empty()) continue;
    if (std::ranges::find(lit, g.entity) != lit.end()) continue;
    weigh_still(w, RtcwBotDeed::kBlow, kBlow, g.entity, 24);
  }
}

void weigh_fallen(Weigh& w) {
  constexpr float kNear = 1200;
  if (w.r.match.players[size_t(w.slot)].play_as != ge::classic::kRtcwMpMedic) return;
  for (int32_t mate = 0; mate < int32_t(w.r.seats.size()); ++mate) {
    if (mate == w.slot || w.r.seats[size_t(mate)].team != w.team || !rtcw_is_body(w.r, mate))
      continue;
    const ge::classic::RtcwPlayerState& ps = w.r.game.clients[size_t(mate)];
    if (ps.move_type != ge::classic::kRtcwMoveDead || rtcw_match_in_limbo(w.r, mate)) continue;
    const sh::Vec3f lies = place_of(w.r, mate);
    if (sh::length(lies - w.from) < kNear)
      weigh_loose(w, RtcwBotDeed::kRevive, kRevive, mate, lies);
  }
}

void weigh_objectives(Weigh& w) {
  for (const RtcwItemOut& i : w.r.items.all) {
    const int32_t side = i.there ? objective_of(i) : 0;
    if (side == 0) continue;
    const sh::Vec3f at = w.r.game.ents[size_t(i.entity)].r.origin;
    if (side != w.team)
      weigh_loose(w, RtcwBotDeed::kSteal, kSteal, i.entity, at);
    else if (i.dropped)
      weigh_loose(w, RtcwBotDeed::kReturn, kReturn, i.entity, at);
  }
}

void weigh_flags(Weigh& w) {
  constexpr int32_t kAxisAlone = 4, kAlliesAlone = 8;
  for (const RtcwFlag& f : w.r.match.flags) {
    const int32_t others = w.team == kRtcwTeamAxis ? kAlliesAlone : kAxisAlone;
    const bool nothing_to_pull = f.side == 0 && (f.spawnflags & others) != 0;
    if (f.side == w.team || nothing_to_pull || !w.r.game.ents[size_t(f.entity)].r.linked) continue;
    weigh_still(w, RtcwBotDeed::kCapture, kCapture, f.entity, 24);
  }
}

// A mounted gun nobody holds, near what its side has to lose: for one bot in three.
void weigh_guns(Weigh& w, const std::vector<int32_t>& own) {
  constexpr float kNear = 1600, kBehind = 38;
  constexpr int32_t kGunners = 3;
  const bool by_nature = w.slot % kGunners == 1;
  for (const RtcwGunPost& g : w.r.game.guns) {
    if (g.wrecked || (g.user >= 0 && g.user != w.slot)) continue;
    if (std::ranges::find(w.bots.vain, g.entity) != w.bots.vain.end()) continue;
    const sh::Vec3f gun = w.r.game.ents[size_t(g.entity)].r.origin;
    const bool near = std::ranges::any_of(own, [&](int32_t entity) {
      const RtcwEnt& e = w.r.game.ents[size_t(entity)];
      return sh::length((e.r.absmin + e.r.absmax) * 0.5f - gun) < kNear;
    });
    if (!near) continue;
    const sh::Vec3f behind = gun - sh::angle_vectors({0, g.rest.y, 0}).forward * kBehind;
    weigh_loose(w, RtcwBotDeed::kMan, kMan + (by_nature ? kGuardsByNature : 0), g.entity, behind);
  }
}

// Where a blast is thrown from at the walls that one brings down: places about each that see it.
void find_targets(const Weigh& w) {
  if (!w.bots.targets.empty()) return;
  static constexpr std::array<float, 3> kFrom{380, 450, 520};
  constexpr int kWays = 12;
  constexpr float kEyes = 40, kStoreys = 120;
  for (const RtcwBreakable& b : w.r.breaks.all) {
    if (b.by != RtcwBreakBy::kExplosives || b.tough) continue;
    const RtcwEnt& e = w.r.game.ents[size_t(b.entity)];
    RtcwBotTarget& t = w.bots.targets.emplace_back();
    t.entity = b.entity;
    t.middle = (e.r.absmin + e.r.absmax) * 0.5f;
    for (int i = 0; i < kWays * int(kFrom.size()); ++i) {
      const float yaw = 360.0f / kWays * float(i % kWays);
      const sh::Vec3f at =
          t.middle + sh::angle_vectors({0, yaw, 0}).forward * kFrom[size_t(i / kWays)];
      const RtcwBotSpot spot = rtcw_bot_ground(*w.bots.aas, at);
      if (spot.area == 0 || std::abs(spot.at.z - t.middle.z) > kStoreys) continue;
      const RtcwTrace sees = ge::gen3::space_trace(
          w.r.space, w.r.game.ents.data(), spot.at + sh::Vec3f{0, 0, kEyes}, {}, {}, t.middle,
          ge::classic::kRtcwEntityNone, ge::classic::kRtcwMaskSolid);
      if (sees.fraction == 1 || sees.entity == b.entity) t.spots.push_back(spot);
    }
  }
  if (w.bots.targets.empty()) w.bots.targets.emplace_back();  // looked for, and none
}

// What may stand in the way of the things there is no way to.
void weigh_ways(Weigh& w) {
  if (w.cut_off == 0) return;
  const double behind = w.cut_off;
  if (rtcw_bot_grenade(w.r.game.clients[size_t(w.slot)]) != 0) {
    find_targets(w);
    for (const RtcwBotTarget& t : w.bots.targets) {
      const auto wall = std::ranges::find(w.r.breaks.all, t.entity, &RtcwBreakable::entity);
      if (wall == w.r.breaks.all.end() || wall->state != RtcwBreakState::kWhole) continue;
      weigh(w, RtcwBotDeed::kClear, behind * kClear, t.entity, t.middle, t.spots);
    }
  }
  for (size_t i = 0; i < w.r.game.sp.size(); ++i) {
    if (w.r.game.sp[i].class_name != "func_invisible_user") continue;
    const bool rests = std::ranges::any_of(w.bots.pulled, [&](const RtcwBotShut& s) {
      return s.entity == int32_t(i) && s.until_ms > w.r.game.level_time;
    });
    if (!rests && w.r.game.ents[i].r.linked)
      weigh_still(w, RtcwBotDeed::kOpen, behind * kOpen, int32_t(i), 48);
  }
}

// Out of the reach of a blast that is due.
void weigh_leaving(Weigh& w) {
  const Hot* h = hot_at(w, w.from);
  if (!h) return;
  static constexpr std::array<float, 2> kOut{1.1f, 1.6f};  // of its reach
  constexpr int kWays = 12;
  std::vector<RtcwBotSpot> spots;
  for (const float out : kOut) {
    for (int i = 0; i < kWays; ++i) {
      const float yaw = 360.0f / kWays * float(i);
      const RtcwBotSpot spot = rtcw_bot_ground(
          *w.bots.aas, h->at + sh::angle_vectors({0, yaw, 0}).forward * (h->reach * out));
      if (spot.area != 0) spots.push_back(spot);
    }
  }
  const double cut_off = w.cut_off;
  weigh(w, RtcwBotDeed::kLeave, kLeave, ge::classic::kRtcwEntityNone, h->at, spots);
  w.cut_off = cut_off;
}

// Something of its side's to stand by, or, for a side with nothing to lose, to press on towards.
void weigh_guard(Weigh& w) {
  std::vector<int32_t> own, others;
  for (const RtcwGround& g : w.r.match.grounds)
    if (!g.gone && g.side != 0) (g.side == w.team ? own : others).push_back(g.entity);
  for (const RtcwItemOut& i : w.r.items.all) {
    if (i.dropped || objective_of(i) == 0) continue;
    (objective_of(i) == w.team ? own : others).push_back(i.entity);
  }
  for (const RtcwFlag& f : w.r.match.flags)
    if (w.r.game.ents[size_t(f.entity)].r.linked)
      (f.side == w.team ? own : others).push_back(f.entity);
  const bool by_nature = !own.empty() && w.slot % 3 == 0;
  const std::vector<int32_t>& from = own.empty() ? others : own;
  if (from.empty()) return;
  // The post it is on its way to or stands at, until it has stood there long enough.
  int32_t post = w.bot.goal.deed == RtcwBotDeed::kGuard ? w.bot.goal.entity : -1;
  if (std::ranges::find(from, post) == from.end())
    post = from[size_t(ge::core::int_in(w.bots.dice, 0, int32_t(from.size()) - 1))];
  const double cut_off = w.cut_off;
  weigh_still(w, RtcwBotDeed::kGuard, kGuard + (by_nature ? kGuardsByNature : 0), post, 96);
  w.cut_off = cut_off;  // nobody opens a way only to stand guard
  if (!own.empty()) weigh_guns(w, own);
}

void weigh_delivery(Weigh& w) {
  constexpr int32_t kAxis = 1, kAllies = 2;
  const ge::classic::RtcwPlayerState& ps = w.r.game.clients[size_t(w.slot)];
  const int32_t wanted = (ps.powerups[ge::classic::kRtcwMpPowerRedflag] != 0 ? kAxis : 0) |
                         (ps.powerups[ge::classic::kRtcwMpPowerBlueflag] != 0 ? kAllies : 0);
  if (wanted == 0) return;
  for (size_t i = 0; i < w.r.game.sp.size(); ++i) {
    const RtcwSpEntity& e = w.r.game.sp[i];
    if (e.spawn != kRtcwSpawnTriggerFlagonly || (e.spawnflags & wanted) == 0) continue;
    if (w.r.game.ents[i].r.linked) weigh_still(w, RtcwBotDeed::kDeliver, kDeliver, int32_t(i), 24);
  }
}

}  // namespace

int32_t rtcw_bot_way(const RtcwGameRules& r, RtcwMatchBots& bots, sh::Vec3f from, int32_t entity) {
  if (!bots.lib) return -1;
  const int32_t start = rtcw_bot_ground(*bots.aas, from).area;
  int32_t least = -1;
  for (const RtcwBotSpot& s : spots_of(r, bots, entity, 96)) {
    const std::optional<int32_t> time = way_between(bots, start, from, s.area);
    if (time && (least < 0 || *time < least)) least = *time;
  }
  return least;
}

std::string_view rtcw_bot_deed_name(RtcwBotDeed deed) {
  static constexpr std::string_view kNames[] = {"none",   "deliver", "return",  "defuse", "blow",
                                                "revive", "steal",   "capture", "clear",  "open",
                                                "man",    "leave",   "guard"};
  return kNames[size_t(deed)];
}

RtcwBotGoal rtcw_bot_wish(const RtcwGameRules& r, RtcwMatchBots& bots, int32_t slot,
                          ge::ai::Why* why) {
  Weigh w{r, bots, slot, why};
  if (!bots.lib) return {};
  if (why) {
    why->decide("goal");
    why->fact("area", w.area);
    why->fact("class", r.match.players[size_t(slot)].play_as);
  }
  weigh_delivery(w);
  weigh_objectives(w);
  weigh_charges(w);
  weigh_fallen(w);
  weigh_flags(w);
  weigh_guard(w);
  weigh_leaving(w);
  weigh_ways(w);
  if (why) why->choose(rtcw_bot_deed_name(w.goal.deed).data(), "worth less the way");
  return w.goal;
}

}  // namespace shooters_edge::server
