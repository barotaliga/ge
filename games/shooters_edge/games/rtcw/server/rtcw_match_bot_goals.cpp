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
#include "shooterbots/blast_spots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_bot_map.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bot_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_mounted_gun.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;
namespace sb = ge::shooterbots;

// What each deed is worth; kRtcwBotGoals says what the way there takes off it.
constexpr float kDeliver = 1000, kDefuse = 700, kLeave = 690, kReturn = 600, kBlow = 450,
                kRevive = 420, kSteal = 320, kCapture = 260, kGuard = 60, kMan = 50, kRoam = 60;
constexpr float kGuardsByNature = 330;        // more, to one of the guards
constexpr float kClear = 0.9f, kOpen = 0.7f;  // of the worth of what lies behind
constexpr float kSoon = 8;  // seconds within which a blast makes its ground none to go to

sh::Vec3f place_of(const RtcwGameRules& r, int32_t slot) {
  const float(&o)[3] = r.game.clients[size_t(slot)].origin;
  return {o[0], o[1], o[2]};
}

// Where dynamite is about to tear up the ground, on a clock that begins now.
std::vector<sb::BlastSpot> hot_ground(const RtcwGameRules& r) {
  constexpr float kMore = 1.2f;
  std::vector<sb::BlastSpot> all;
  for (const RtcwMissileInAir& m : r.missiles) {
    const float left = float(m.bursts_ms - r.game.level_time) / 1000;
    if (m.charge->laid && !m.unarmed && m.burst_at < 0 && left < kSoon)
      all.push_back(
          {m.entity, r.game.ents[size_t(m.entity)].r.origin, m.charge->reach * kMore, left});
  }
  return all;
}

struct Weigh {
  const RtcwGameRules& r;
  RtcwMatchBots& bots;
  int32_t slot;
  ge::ai::Why* why;
  RtcwBot& bot = bots.all[size_t(slot)];
  float now = float(r.game.level_time) / 1000;
  int32_t team = r.seats[size_t(slot)].team;
  sh::Vec3f from = place_of(r, slot);
  int32_t area = bots.lib ? rtcw_cast_point_area(*bots.aas, from) : 0;
  std::vector<sb::BlastSpot> hot = hot_ground(r);
  std::vector<RtcwBotGoal> offered{};
  bool cut_off = false;  // there is something to want and no way to it
};

// The time to `area` (hundredths of a second); nothing when there is no way.
std::optional<int32_t> way_between(const RtcwGameRules& r, RtcwMatchBots& bots, int32_t start,
                                   sh::Vec3f from, int32_t area) {
  if (start == 0 || area == 0) return std::nullopt;
  if (start == area) return 1;
  int32_t time = 0, way = 0;
  if (!ge::gen3::aas_route(bots.lib->routes, start, &from, area, rtcw_match_ways(r), time, way))
    return std::nullopt;
  return time;
}
std::optional<int32_t> way_to(Weigh& w, int32_t area) {
  return way_between(w.r, w.bots, w.area, w.from, area);
}

// The places of a thing of the map, found once: a field's or a ground's box is its brush model's,
// wherever that stands; `round` further about where the box holds none.
const std::vector<g3::BotPlace>& spots_of(const RtcwGameRules& r, RtcwMatchBots& bots,
                                          int32_t entity, float round) {
  const auto known = std::ranges::find(bots.known, entity, &RtcwBotSpots::entity);
  if (known != bots.known.end()) return known->spots;
  const RtcwEnt& e = r.game.ents[size_t(entity)];
  std::vector<g3::BotPlace> spots =
      g3::bot_places_in(*bots.aas, e.r.origin + e.r.mins, e.r.origin + e.r.maxs,
                        {.place = rtcw_bot_place_ask(), .wider = round});
  return bots.known.emplace_back(entity, std::move(spots)).spots;
}

// A deed at a thing as the weigher knows it. What is given up on it knows by the thing alone,
// whatever a bot was to do there: those numbers lie below all of these.
int32_t id_of(RtcwBotDeed deed, int32_t entity) {
  static_assert(ge::classic::kRtcwEntityNone < 1024);
  return int32_t(deed) * 1024 + entity;
}

bool is_hot(const Weigh& w, sh::Vec3f at) { return sb::blast_reaching(w.hot, at, 0, kSoon) >= 0; }

// Whether a bot goes about `deed` even where a blast is due.
bool dares(RtcwBotDeed deed) {
  return deed == RtcwBotDeed::kDefuse || deed == RtcwBotDeed::kDeliver;
}
// Whether it opens a way rather than being worth one, and whether it is worth opening one for.
bool opens(RtcwBotDeed deed) { return deed == RtcwBotDeed::kClear || deed == RtcwBotDeed::kOpen; }
bool worth_a_way(RtcwBotDeed deed) { return deed != RtcwBotDeed::kGuard && !opens(deed); }

// `deed` at `entity`, reached at one of `spots`, put to the weigher. What opens a way is given its
// `worth` as a share of what lies behind.
void weigh(Weigh& w, RtcwBotDeed deed, float worth, int32_t entity, sh::Vec3f middle,
           const std::vector<g3::BotPlace>& spots) {
  int32_t shortest = 0;
  bool reached = false;
  const g3::BotPlace* nearest = nullptr;
  const bool left = w.bot.goals.goal_left(entity, w.now);
  if (!left) {
    for (const g3::BotPlace& s : spots) {
      const std::optional<int32_t> time = way_to(w, s.area);
      reached = reached || time;
      if (!time || (!dares(deed) && is_hot(w, s.at)) || (nearest && *time >= shortest)) continue;
      shortest = *time;
      nearest = &s;
    }
  }
  const float seconds = float(shortest) / 100;
  if (w.why)
    w.why->option(rtcw_bot_deed_name(deed).data(),
                  double(worth) - double(seconds * kRtcwBotGoals.per_second));
  const int32_t id = id_of(deed, entity);
  if (!nearest) {
    if (w.why) w.why->bar(left ? "given up on" : reached ? "about to blow" : "no way");
    if (left || spots.empty() || reached || !worth_a_way(deed)) return;
    w.bot.goals.offer({.id = id, .worth = worth, .bar = 0});  // which wall it is, nobody knows
    w.cut_off = true;
    return;
  }
  if (opens(deed))
    w.bot.goals.opener({.id = id, .bar = -1, .seconds = seconds, .share = worth});
  else
    w.bot.goals.offer({.id = id, .worth = worth, .seconds = seconds});
  w.offered.push_back({deed, entity, nearest->at, nearest->area, middle});
}

// A thing of the map.
void weigh_still(Weigh& w, RtcwBotDeed deed, float worth, int32_t entity, float round) {
  const RtcwEnt& e = w.r.game.ents[size_t(entity)];
  weigh(w, deed, worth, entity, e.r.origin + (e.r.mins + e.r.maxs) * 0.5f,
        spots_of(w.r, w.bots, entity, round));
}

// A thing that lies where it fell, or a body.
void weigh_loose(Weigh& w, RtcwBotDeed deed, float worth, int32_t entity, sh::Vec3f at) {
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
      const g3::BotPlace spot = rtcw_bot_ground(*w.bots.aas, at);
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
  if (!w.cut_off) return;
  if (rtcw_bot_grenade(w.r.game.clients[size_t(w.slot)]) != 0) {
    find_targets(w);
    for (const RtcwBotTarget& t : w.bots.targets) {
      const auto wall = std::ranges::find(w.r.breaks.all, t.entity, &RtcwBreakable::entity);
      if (wall == w.r.breaks.all.end() || wall->state != RtcwBreakState::kWhole) continue;
      weigh(w, RtcwBotDeed::kClear, kClear, t.entity, t.middle, t.spots);
    }
  }
  for (size_t i = 0; i < w.r.game.sp.size(); ++i) {
    if (w.r.game.sp[i].class_name != "func_invisible_user") continue;
    const bool rests = std::ranges::any_of(w.bots.pulled, [&](const RtcwBotRest& s) {
      return s.entity == int32_t(i) && s.until_ms > w.r.game.level_time;
    });
    if (!rests && w.r.game.ents[i].r.linked)
      weigh_still(w, RtcwBotDeed::kOpen, kOpen, int32_t(i), 48);
  }
}

// Out of the reach of a blast that is due, whichever way is the shortest.
void weigh_leaving(Weigh& w) {
  const int32_t from = sb::blast_reaching(w.hot, w.from, 0, kSoon);
  if (from < 0) return;
  std::vector<g3::BotPlace> places;
  const sb::Refuge refuge =
      sb::blast_refuge({.spots = w.hot,
                        .from = from,
                        .soon = kSoon,
                        .in_time = false,
                        .ground =
                            [&](sh::Vec3f& at) {
                              places.push_back(rtcw_bot_ground(*w.bots.aas, at));
                              at = places.back().at;
                              return places.back().area != 0;
                            },
                        .way =
                            [&](sh::Vec3f) {
                              const std::optional<int32_t> time = way_to(w, places.back().area);
                              return time ? float(*time) / 100 : -1.0f;
                            }});
  if (!refuge.found) return;
  std::erase_if(places, [&](const g3::BotPlace& p) {
    return p.area == 0 || sh::length(p.at - refuge.at) > 0;
  });
  weigh(w, RtcwBotDeed::kLeave, kLeave, ge::classic::kRtcwEntityNone, w.hot[size_t(from)].at,
        places);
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
  weigh_still(w, RtcwBotDeed::kGuard, kGuard + (by_nature ? kGuardsByNature : 0), post, 96);
  if (!own.empty()) weigh_guns(w, own);
}

// On another game's map there is nothing to blow up or carry: it goes from one thing that lies
// there to another, to what heals it first when it is hurt, and now and then to where the enemy
// sets out.
void weigh_roaming(Weigh& w) {
  constexpr int32_t kHurt = 60, kOneIn = 4;  // to the enemy's starts
  if (!w.r.set.foreign) return;
  const std::string_view theirs =
      w.team == kRtcwTeamAxis ? "team_CTF_bluespawn" : "team_CTF_redspawn";
  const auto place = [&](int32_t entity) {
    const RtcwSpEntity& e = w.r.game.sp[size_t(entity)];
    if (e.class_name != theirs) return w.r.game.ents[size_t(entity)].r.origin;
    return sh::Vec3f{e.origin[0], e.origin[1], e.origin[2]};
  };
  const auto offer = [&](int32_t entity) {
    weigh_loose(w, RtcwBotDeed::kRoam, kRoam, entity, place(entity));
  };
  const bool hurt = w.r.game.clients[size_t(w.slot)].stats[ge::classic::kRtcwStatHealth] < kHurt;
  std::vector<int32_t> lies, heals, starts;
  for (const RtcwItemOut& i : w.r.items.all) {
    if (!i.there) continue;
    lies.push_back(i.entity);
    if (ge::classic::rtcw_mp_items()[size_t(i.item)].kind == ge::classic::kRtcwItemHealth)
      heals.push_back(i.entity);
  }
  for (size_t i = 0; i < w.r.game.sp.size(); ++i)
    if (w.r.game.sp[i].class_name == theirs) starts.push_back(int32_t(i));
  // What it is on its way to, until it comes there or somebody else takes it.
  if (w.bot.goal.deed == RtcwBotDeed::kRoam) {
    const int32_t on = w.bot.goal.entity;
    const std::vector<int32_t>& still = hurt && !heals.empty() ? heals : lies;
    if (std::ranges::find(still, on) != still.end() ||
        (!hurt && std::ranges::find(starts, on) != starts.end()))
      return offer(on);
  }
  const bool visits = lies.empty() || ge::core::int_in(w.bots.dice, 1, kOneIn) == 1;
  const std::vector<int32_t>& from = hurt && !heals.empty()      ? heals
                                     : visits && !starts.empty() ? starts
                                                                 : lies;
  constexpr int kTries = 6;  // many a thing is out of reach: on a ledge, behind a secret door
  for (int i = 0; i < kTries && !from.empty(); ++i) {
    const int32_t entity = from[size_t(ge::core::int_in(w.bots.dice, 0, int32_t(from.size()) - 1))];
    const bool last = i + 1 == kTries;
    if (last || (!w.bot.goals.goal_left(entity, w.now) &&
                 way_to(w, rtcw_bot_ground(*w.bots.aas, place(entity)).area)))
      return offer(entity);
  }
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

int32_t rtcw_match_ways(const RtcwGameRules& r) {
  if (!r.set.foreign) return rtcw_cast_ways();
  return (rtcw_cast_ways() | g3::tfl::kJumpPad) & ~g3::tfl::kSlime;  // slime burns there
}

int32_t rtcw_bot_way(const RtcwGameRules& r, RtcwMatchBots& bots, sh::Vec3f from, int32_t entity) {
  if (!bots.lib) return -1;
  const int32_t start = rtcw_bot_ground(*bots.aas, from).area;
  int32_t least = -1;
  for (const g3::BotPlace& s : spots_of(r, bots, entity, 96)) {
    const std::optional<int32_t> time = way_between(r, bots, start, from, s.area);
    if (time && (least < 0 || *time < least)) least = *time;
  }
  return least;
}

std::string_view rtcw_bot_deed_name(RtcwBotDeed deed) {
  static constexpr std::string_view kNames[] = {"none",   "deliver", "return",  "defuse", "blow",
                                                "revive", "steal",   "capture", "clear",  "open",
                                                "man",    "leave",   "guard",   "roam"};
  return kNames[size_t(deed)];
}

RtcwBotGoal rtcw_bot_wish(const RtcwGameRules& r, RtcwMatchBots& bots, int32_t slot,
                          ge::ai::Why* why) {
  if (!bots.lib) return {};
  Weigh w{r, bots, slot, why};
  w.bot.goals.begin();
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
  weigh_roaming(w);
  weigh_leaving(w);
  weigh_ways(w);
  const sb::GoalChoice choice = w.bot.goals.choose(w.now);
  const int32_t chosen = choice.opener >= 0 ? choice.opener : choice.goal;
  const auto goal = std::ranges::find_if(
      w.offered, [chosen](const RtcwBotGoal& g) { return id_of(g.deed, g.entity) == chosen; });
  const RtcwBotGoal wish = goal != w.offered.end() ? *goal : RtcwBotGoal{};
  if (why) why->choose(rtcw_bot_deed_name(wish.deed).data(), "worth less the way");
  return wish;
}

}  // namespace shooters_edge::server
