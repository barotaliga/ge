// What a multiplayer bot of Return to Castle Wolfenstein goes for (rtcw_match_bots.hpp).
//
// ge:summary Return to Castle Wolfenstein's bot goals: what a match offers, weighed by worth and
// ge:summary way
// ge:keywords rtcw match bots bot-goal rtcw_bot_wish objective weigh route-time guard
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#include <algorithm>
#include <optional>

#include "gen3/aas_route.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_bots.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_grounds.hpp"

namespace shooters_edge::server {

namespace {

// What each deed is worth, against a point for each `kWayPerPoint` of the way there (a hundredth
// of a second each).
constexpr double kDeliver = 1000, kReturn = 600, kDefuse = 700, kBlow = 450, kRevive = 420,
                 kSteal = 320, kCapture = 260, kGuard = 60;
constexpr double kGuardsByNature = 330;  // more, to one of the guards
constexpr double kHeld = 40;             // more, to what it goes for already
constexpr double kWayPerPoint = 20;

sh::Vec3f place_of(const RtcwGameRules& r, int32_t slot) {
  const float(&o)[3] = r.game.clients[size_t(slot)].origin;
  return {o[0], o[1], o[2]};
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
  double best = 0;
  RtcwBotGoal goal{};
};

// The places on the bot map in and round the box from `lo` to `hi`, one an area.
std::vector<RtcwBotSpot> spots_in(const ge::gen3::Aas& aas, sh::Vec3f lo, sh::Vec3f hi) {
  constexpr int kAcross = 5, kHigh = 4;
  std::vector<RtcwBotSpot> spots;
  const sh::Vec3f size = hi - lo;
  for (int i = 0; i < kAcross * kAcross * kHigh; ++i) {
    // From the middle out, so that an area is known by its place nearest the middle.
    static constexpr float kFrom[kAcross] = {0.5f, 0.3f, 0.7f, 0.08f, 0.92f};
    static constexpr float kUp[kHigh] = {0.3f, 0.5f, 0.1f, 0.8f};
    const sh::Vec3f at{lo.x + size.x * kFrom[i % kAcross],
                       lo.y + size.y * kFrom[(i / kAcross) % kAcross],
                       lo.z + size.z * kUp[i / (kAcross * kAcross)]};
    const int32_t area = ge::gen3::aas_area_at(aas, at);
    if (area == 0 || std::ranges::find(spots, area, &RtcwBotSpot::area) != spots.end()) continue;
    spots.push_back({at, area});
  }
  return spots;
}

// The time to `area` (hundredths of a second); nothing when there is no way.
std::optional<int32_t> way_to(Weigh& w, int32_t area) {
  if (w.area == 0 || area == 0) return std::nullopt;
  if (w.area == area) return 1;
  int32_t time = 0, way = 0;
  if (!ge::gen3::aas_route(w.bots.lib->routes, w.area, &w.from, area, rtcw_cast_ways(), time, way))
    return std::nullopt;
  return time;
}

bool shut(const Weigh& w, int32_t entity) {
  return std::ranges::any_of(w.bot.shut, [&](const RtcwBotShut& s) {
    return s.entity == entity && s.until_ms > w.r.game.level_time;
  });
}

// `deed` at `entity`, reached at one of `spots`, weighed against the best so far.
void weigh(Weigh& w, RtcwBotDeed deed, double worth, int32_t entity, sh::Vec3f middle,
           const std::vector<RtcwBotSpot>& spots) {
  int32_t shortest = 0;
  const RtcwBotSpot* nearest = nullptr;
  if (!shut(w, entity)) {
    for (const RtcwBotSpot& s : spots) {
      const std::optional<int32_t> time = way_to(w, s.area);
      if (!time || (nearest && *time >= shortest)) continue;
      shortest = *time;
      nearest = &s;
    }
  }
  if (w.why) w.why->option(rtcw_bot_deed_name(deed).data(), worth - shortest / kWayPerPoint);
  if (!nearest) {
    if (w.why) w.why->bar(shut(w, entity) ? "given up on" : "no way");
    return;
  }
  const bool goes_there = w.bot.goal.deed == deed && w.bot.goal.entity == entity;
  // What a bot may do never falls to nothing: a long way still beats standing about.
  const double score = std::max(worth - shortest / kWayPerPoint + (goes_there ? kHeld : 0), 1.0);
  if (score <= w.best) return;
  w.best = score;
  w.goal = {deed, entity, nearest->at, nearest->area, middle};
}

// A thing of the map, whose places are found once.
void weigh_still(Weigh& w, RtcwBotDeed deed, double worth, int32_t entity, float round) {
  auto known = std::ranges::find(w.bots.known, entity, &RtcwBotSpots::entity);
  const RtcwEnt& e = w.r.game.ents[size_t(entity)];
  // A field or a ground's box is its brush model's, wherever that stands.
  const sh::Vec3f lo = e.r.origin + e.r.mins, hi = e.r.origin + e.r.maxs;
  if (known == w.bots.known.end()) {
    const sh::Vec3f wide{round, round, round};
    std::vector<RtcwBotSpot> spots = spots_in(*w.bots.aas, lo, hi);
    if (spots.empty()) spots = spots_in(*w.bots.aas, lo - wide, hi + wide);
    known = w.bots.known.insert(known, {entity, std::move(spots)});
  }
  weigh(w, deed, worth, entity, (lo + hi) * 0.5f, known->spots);
}

// A thing that lies where it fell, or a body.
void weigh_loose(Weigh& w, RtcwBotDeed deed, double worth, int32_t entity, sh::Vec3f at) {
  // The bot map's areas are where a body's middle fits: what lies on a floor is below them.
  constexpr float kMiddle = 25;
  sh::Vec3f reach = at;
  int32_t area = rtcw_cast_point_area(*w.bots.aas, reach);
  if (area == 0) {
    reach.z += kMiddle;
    area = rtcw_cast_point_area(*w.bots.aas, reach);
  }
  weigh(w, deed, worth, entity, at, {{reach, area}});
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
  const bool stays = w.bot.goal.deed == RtcwBotDeed::kGuard && w.bot.stays_ms != 0 &&
                     w.bot.stays_ms > w.r.game.level_time;
  const bool by_nature = !own.empty() && w.slot % 3 == 0;
  const std::vector<int32_t>& from = own.empty() ? others : own;
  if (from.empty()) return;
  int32_t post = stays ? w.bot.goal.entity : -1;
  if (std::ranges::find(from, post) == from.end())
    post = from[size_t(ge::core::int_in(w.bots.dice, 0, int32_t(from.size()) - 1))];
  weigh_still(w, RtcwBotDeed::kGuard, kGuard + (by_nature ? kGuardsByNature : 0), post, 96);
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

std::string_view rtcw_bot_deed_name(RtcwBotDeed deed) {
  static constexpr std::string_view kNames[] = {"none",   "deliver", "return",  "defuse", "blow",
                                                "revive", "steal",   "capture", "guard"};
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
  if (why) why->choose(rtcw_bot_deed_name(w.goal.deed).data(), "worth less the way");
  return w.goal;
}

}  // namespace shooters_edge::server
