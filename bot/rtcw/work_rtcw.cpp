// ge:summary A standalone bot's part in a Return to Castle Wolfenstein match: the objectives read
// ge:summary off the map, weighed, worked at
// ge:keywords sebot-rtcw rtcwwork rtcw_work_learn rtcw_work_choose rtcw_work_hands objective-places
// ge:keywords lay-dynamite arm-dynamite burning-ground papers
// ge:skill bots shooter
// ge:test tests/rtcw_sebot_test.cpp
#include "bot/rtcw/work_rtcw.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>

#include "bot/rtcw/arsenal_rtcw.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_grounds.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::net {

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;

using Kind = RtcwJobKind;
using Places = std::vector<sh::Vec3f>;

// The entity types a match adds.
constexpr int32_t kTypeItem = 2, kTypeBreakable = 12, kTypeMark = 14, kTypePole = 21;
constexpr int32_t kTextPlayers = 544;  // the first player's line in a match's texts
constexpr float kFeet = 24;            // the soles under a body's origin
constexpr float kHalf = 18;            // a body's half width
constexpr int32_t kFuseMs = 30000;
constexpr int32_t kWithstandsShots = 32 | 64;  // a brush only explosives or dynamite break
constexpr float kBlast = 420;

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

float flat(sh::Vec3f a, sh::Vec3f b) { return sh::length({a.x - b.x, a.y - b.y, 0}); }

sh::Vec3f place_in(const std::string& text) {
  sh::Vec3f p;
  std::sscanf(text.c_str(), "%f %f %f", &p.x, &p.y, &p.z);
  return p;
}

int32_t number_in(const br::Entity& e, const char* key) { return std::atoi(e.get(key).c_str()); }

struct Box {
  sh::Vec3f lo, hi;
  sh::Vec3f middle() const { return (lo + hi) * 0.5f; }
  bool holds(sh::Vec3f p, float spare) const {
    for (int i = 0; i < 3; ++i)
      if (p[i] < lo[i] - spare || p[i] > hi[i] + spare) return false;
    return true;
  }
};

std::optional<Box> box_of(const br::Map& map, const br::Entity& e) {
  const std::string& part = e.get("model");
  const int m = part.starts_with('*') ? std::atoi(part.c_str() + 1) : 0;
  if (m < 1 || size_t(m) >= map.models.size()) return std::nullopt;
  const br::Model& model = map.models[size_t(m)];
  return Box{{model.mins[0], model.mins[1], model.mins[2]},
             {model.maxs[0], model.maxs[1], model.maxs[2]}};
}

// The parts of the map that stand in it as the level begins, beside the world itself.
std::vector<uint32_t> standing_parts(const br::Map& map) {
  std::vector<uint32_t> parts;
  for (const br::Entity& e : map.entities) {
    const std::string& kind = e.get("classname");
    if (!kind.starts_with("func_") || kind == "func_invisible_user") continue;
    const std::string& part = e.get("model");
    if (part.starts_with('*')) parts.push_back(uint32_t(std::atoi(part.c_str() + 1)));
  }
  return parts;
}

struct Surveyor {
  br::BrushTracer& tracer;
  std::vector<uint32_t> parts;

  // The body let down at `from`: where it comes to stand, nothing when it is stuck or falls on.
  std::optional<sh::Vec3f> stands(sh::Vec3f from) const {
    constexpr float kDown = 160, kLow = 24;  // it may stoop
    const float mins[3] = {-kHalf, -kHalf, -kFeet}, maxs[3] = {kHalf, kHalf, kLow};
    const float to[3] = {from.x, from.y, from.z - kDown};
    float end[3];
    const br::Trace fall = tracer.trace(&from.x, to, mins, maxs, gc::kRtcwMaskPlayerSolid);
    if (fall.start_solid || fall.fraction == 1) return std::nullopt;
    std::copy_n(fall.end, 3, end);
    for (const uint32_t part : parts)
      if (tracer.trace(end, end, mins, maxs, gc::kRtcwMaskPlayerSolid, part).start_solid)
        return std::nullopt;
    return sh::Vec3f{end[0], end[1], end[2]};
  }

  // The places in and within `round` of `box`, the nearest its middle first.
  Places about(const Box& box, float round) const {
    constexpr int kAcross = 7;
    constexpr size_t kMost = 6;
    constexpr float kApart = 40;
    const sh::Vec3f lo = box.lo - sh::Vec3f{round, round, 0};
    const sh::Vec3f hi = box.hi + sh::Vec3f{round, round, 0};
    Places found;
    for (const float up : {box.lo.z + kFeet + 1, box.middle().z, box.hi.z + kFeet + 1})
      for (int i = 0; i < kAcross * kAcross; ++i) {
        const int column = i % kAcross, row = i / kAcross;
        const float x = float(column) / (kAcross - 1), y = float(row) / (kAcross - 1);
        const auto at = stands({lo.x + (hi.x - lo.x) * x, lo.y + (hi.y - lo.y) * y, up});
        if (at && at->z - kFeet > box.lo.z - 40 && at->z - kFeet < box.hi.z + 40)
          found.push_back(*at);
      }
    const sh::Vec3f middle = box.middle();
    std::ranges::stable_sort(found, {}, [&](sh::Vec3f p) { return sh::length(p - middle); });
    Places kept;
    for (const sh::Vec3f& p : found)
      if (kept.size() < kMost &&
          std::ranges::none_of(kept, [&](sh::Vec3f k) { return sh::length(p - k) < kApart; }))
        kept.push_back(p);
    if (kept.empty()) kept.push_back(middle);
    return kept;
  }
};

const gc::RtcwSpItem* thing_of(const gc::RtcwEntityState& e) {
  const auto rows = gc::rtcw_mp_items();
  return e.type == kTypeItem && e.model > 0 && size_t(e.model) < rows.size()
             ? &rows[size_t(e.model)]
             : nullptr;
}

// Whose documents a power or an item's tag stands for: 0 the Axis's, 1 the Allies', -1 none.
int papers_of(int32_t power) {
  if (power == gc::kRtcwMpPowerRedflag) return 0;
  return power == gc::kRtcwMpPowerBlueflag ? 1 : -1;
}

bool is_dynamite(const gc::RtcwEntityState& e) {
  return e.type == server::kRtcwTypeMissile && e.weapon == gc::kRtcwMpWeaponDynamite;
}

int32_t side_told(const RtcwMpClientEnd& end, int32_t slot) {
  const std::string& line = end.stream.game.strings[size_t(kTextPlayers) + size_t(slot)];
  return ge::gen3::read_int(ge::gen3::info_get("\\" + line, "t"));
}

struct Dynamite {
  int32_t entity = 0;
  int32_t side = 0;
  bool armed = false;
  sh::Vec3f at;
};

struct Tick {
  RtcwWork& w;
  const RtcwWorkView& v;
  int32_t side = rtcw_side_of(*v.me);
  int32_t play_as = v.me->stats[gc::kRtcwStatPlayerClass];
  sh::Vec3f from = vec(v.me->origin);
  std::vector<Dynamite> dynamite{};
  RtcwJob best{};
  float worth = 0;

  template <class F>
  void each(F&& f) const {
    const auto& snap = v.end->stream.newest;
    for (int i = 0; i < snap.entity_count; ++i) f(v.end->stream.entity(snap, i));
  }
  sh::Vec3f place(const gc::RtcwEntityState& e) const {
    float at[3];
    server::rtcw_path_at(e.pos, v.now, at);
    return vec(at);
  }
  bool rests(Kind kind, int32_t thing) const {
    return std::ranges::any_of(w.rests, [&](const RtcwWork::Rest& r) {
      return r.kind == kind && r.thing == thing && r.until > v.now;
    });
  }
  bool on(Kind kind, int32_t thing) const { return w.job.kind == kind && w.job.thing == thing; }

  void offer(Kind kind, float value, int32_t thing, sh::Vec3f at, sh::Vec3f middle) {
    constexpr float kPerUnit = 0.03f, kStays = 40;
    if (rests(kind, thing)) return;
    const float score = value - sh::length(at - from) * kPerUnit + (on(kind, thing) ? kStays : 0);
    if (best.kind != Kind::none && score <= worth) return;
    worth = score;
    best = {kind, thing, at, middle};
  }
  void offer(Kind kind, float value, int32_t thing, const Places& places, sh::Vec3f middle) {
    if (places.empty()) return;
    offer(kind, value, thing, places[on(kind, thing) ? w.place % places.size() : 0], middle);
  }
};

// What this snapshot shows of the objectives.
void look(Tick& t) {
  RtcwWork& w = t.w;
  for (RtcwGroundSeen& g : w.grounds) g.stands = false;
  const auto pole = [&](const gc::RtcwEntityState& e) {
    constexpr int32_t kHolder[] = {0, 1, 2, 1, 2, 2, 1, 0, 0};
    const sh::Vec3f at = t.place(e);
    for (RtcwPole& p : w.poles)
      if (sh::length(p.at - at) < 32 && e.frame >= 0 && size_t(e.frame) < std::size(kHolder)) {
        p.side = kHolder[e.frame];
        p.stands = true;
      }
  };
  if (!std::exchange(w.poles_told, true))
    for (const gc::RtcwEntityState& e : t.v.end->stream.game.baselines)
      if (e.type == kTypePole) pole(e);
  std::array<bool, 2> lies{};
  t.each([&](const gc::RtcwEntityState& e) {
    if (e.type == kTypeMark) {
      const sh::Vec3f mark = vec(e.pos.base);
      for (RtcwGroundSeen& g : w.grounds) {
        const sh::Vec3f off = Box{g.lo, g.hi}.middle() - mark;
        if (g.side == e.team && std::max({std::abs(off.x), std::abs(off.y), std::abs(off.z)}) < 2)
          g.stands = true;
      }
    } else if (e.type == kTypePole) {
      pole(e);
    } else if (is_dynamite(e)) {
      const bool armed = e.team < server::kRtcwUnarmedTeam;
      const Dynamite d{.entity = e.number,
                       .side = armed ? e.team : e.team - server::kRtcwUnarmedTeam,
                       .armed = armed,
                       .at = t.place(e)};
      t.dynamite.push_back(d);
      for (RtcwGroundSeen& g : w.grounds)
        if (armed && g.side != d.side && Box{g.lo, g.hi}.holds(d.at, 16) && g.burns_until < t.v.now)
          g.burns_until = t.v.now + kFuseMs;
    } else if (const gc::RtcwSpItem* item = thing_of(e);
               item != nullptr && item->kind == gc::kRtcwItemTeam) {
      const int whose = papers_of(item->tag);
      if (whose < 0 || (e.flags & gc::kRtcwFlagNoDraw) != 0) return;
      RtcwPapers& p = w.papers[size_t(whose)];
      p.at = t.place(e);
      p.on_map = lies[size_t(whose)] = true;
      p.dropped = sh::length(p.at - p.home) > 64;
      p.gone_until = 0;
    }
  });
  // Not where they were last seen: somebody has them, or they are home again.
  constexpr float kWouldSee = 200;
  constexpr int32_t kAwayMs = 20000;
  for (size_t side = 0; side < 2; ++side) {
    RtcwPapers& p = w.papers[side];
    if (!p.on_map || lies[side] || sh::length(p.at - t.from) > kWouldSee) continue;
    p.gone_until = t.v.now + kAwayMs;
    p.at = p.home;
    p.dropped = false;
  }
}

void weigh_dynamite(Tick& t) {
  const bool engineer = t.play_as == gc::kRtcwMpEngineer;
  const RtcwWork& w = t.w;
  for (const Dynamite& d : t.dynamite) {
    if (!d.armed) continue;
    const bool ours = std::ranges::any_of(w.grounds, [&](const RtcwGroundSeen& g) {
      return g.stands && g.side == t.side && Box{g.lo, g.hi}.holds(d.at, 16);
    });
    if (engineer && ours && d.side != t.side) {
      t.offer(Kind::defuse, 700, d.entity, d.at + sh::Vec3f{0, 0, kFeet}, d.at);
    } else if (sh::length(d.at - t.from) < kBlast) {
      sh::Vec3f away = t.from - d.at;
      away.z = 0;
      const float far = std::max(sh::length(away), 1.f);
      t.offer(Kind::leave, 690, d.entity, t.from + away * (kBlast * 1.3f / far), d.at);
    }
  }
  if (!engineer) return;
  for (size_t i = 0; i < w.grounds.size(); ++i) {
    const RtcwGroundSeen& g = w.grounds[i];
    if (g.stands && g.blows && g.side != t.side && g.burns_until < t.v.now)
      t.offer(Kind::blow, 450, int32_t(i), g.places, Box{g.lo, g.hi}.middle());
  }
}

void weigh_fallen(Tick& t) {
  constexpr float kNear = 1200;
  if (t.play_as != gc::kRtcwMpMedic ||
      shooters_edge::bots::rtcw_bot_rounds(*t.v.me, gc::kRtcwMpWeaponMedicSyringe, 0) == 0)
    return;
  t.each([&](const gc::RtcwEntityState& e) {
    if (e.type != gc::kRtcwTypePlayer || (e.flags & gc::kRtcwFlagDead) == 0) return;
    if (e.number >= kRtcwMaxClients || e.number == t.v.end->stream.game.client) return;
    const sh::Vec3f at = t.place(e);
    if (side_told(*t.v.end, e.number) == t.side && sh::length(at - t.from) < kNear)
      t.offer(Kind::revive, 420, e.number, at, at - sh::Vec3f{0, 0, 16});
  });
}

void weigh_papers(Tick& t) {
  for (size_t side = 0; side < 2; ++side) {
    const bool own = int32_t(side) + 1 == t.side;
    const bool carries =
        t.v.me->powerups[side == 0 ? gc::kRtcwMpPowerRedflag : gc::kRtcwMpPowerBlueflag] != 0;
    for (size_t i = 0; carries && i < t.w.drops.size(); ++i)
      if ((t.w.drops[i].wants & (1 << side)) != 0)
        t.offer(Kind::carry, 1000, int32_t(i), t.w.drops[i].places, t.w.drops[i].middle);
    const RtcwPapers& p = t.w.papers[side];
    if (carries || !p.on_map || p.gone_until > t.v.now) continue;
    if (!own)
      t.offer(Kind::steal, 320, int32_t(side), p.at, p.at);
    else if (p.dropped)
      t.offer(Kind::give_back, 600, int32_t(side), p.at, p.at);
  }
}

void weigh_poles(Tick& t) {
  const int32_t others_alone = t.side == kRtcwSideAxis ? 8 : 4;
  for (size_t i = 0; i < t.w.poles.size(); ++i) {
    const RtcwPole& p = t.w.poles[i];
    if (!p.stands || p.side == t.side || (p.side == 0 && (p.flags & others_alone) != 0)) continue;
    t.offer(Kind::checkpoint, 260, int32_t(i), p.places, p.at);
  }
}

// The rest: by the slot, so a side's players part.
void weigh_standing(Tick& t) {
  constexpr int32_t kOneIn = 3;
  constexpr float kPost = 60, kByNature = 330;
  const int32_t slot = t.v.end->stream.game.client;
  const bool guards = slot % kOneIn == 0 && t.play_as != gc::kRtcwMpEngineer;
  const auto stand = [&](bool own, int32_t thing, const Places& places, sh::Vec3f middle) {
    // Spread over its side's things: each slot likes another one a little better.
    const float taste = float((thing * 7 + slot * 5) % 11);
    if (own)
      t.offer(Kind::guard, kPost + taste + (guards ? kByNature : 0), thing, places, middle);
    else
      t.offer(Kind::press, kPost + 20 + taste, thing, places, middle);
  };
  for (size_t i = 0; i < t.w.grounds.size(); ++i) {
    const RtcwGroundSeen& g = t.w.grounds[i];
    if (g.stands && g.side != 0 && g.burns_until < t.v.now)
      stand(g.side == t.side, int32_t(i), g.places, Box{g.lo, g.hi}.middle());
  }
  constexpr int32_t kPapersFrom = 100, kPolesFrom = 200;
  for (int32_t side = 0; side < 2; ++side)
    if (const RtcwPapers& p = t.w.papers[size_t(side)]; p.on_map)
      stand(side + 1 == t.side, kPapersFrom + side, {p.home}, p.home);
  for (size_t i = 0; i < t.w.poles.size(); ++i)
    if (t.w.poles[i].side == t.side)
      stand(true, kPolesFrom + int32_t(i), t.w.poles[i].places, t.w.poles[i].at);
}

// The way is barred: the nearest lever, until it has been worked.
void weigh_levers(Tick& t) {
  if (t.w.barred_until <= t.v.now || t.w.pulled < 0) return;
  for (size_t i = 0; i < t.w.levers.size(); ++i)
    t.offer(Kind::lever, 650, int32_t(i), t.w.levers[i].places, t.w.levers[i].middle);
}

// Nothing came of the job at this place: the next one, or something else for a while.
void next_place(RtcwWork& w, size_t places, int32_t now, int32_t rest_ms) {
  w.since = now;
  w.near_ms = 0;
  if (++w.place < places) return;
  w.rests.push_back({w.job.kind, w.job.thing, now + rest_ms});
  w.place = 0;
}

size_t places_of(const RtcwWork& w) {
  const auto n = size_t(std::max(w.job.thing, 0));
  switch (w.job.kind) {
    case Kind::blow:
    case Kind::press:
    case Kind::guard:
      return n < w.grounds.size() ? w.grounds[n].places.size() : 1;
    case Kind::carry:
      return n < w.drops.size() ? w.drops[n].places.size() : 1;
    case Kind::lever:
      return n < w.levers.size() ? w.levers[n].places.size() : 1;
    case Kind::checkpoint:
      return n < w.poles.size() ? w.poles[n].places.size() : 1;
    default:
      return 1;
  }
}

// How long a job may take, and how long it may stand at its place with nothing coming of it.
void time_out(Tick& t) {
  RtcwWork& w = t.w;
  if (w.job.kind == Kind::none) return;
  constexpr float kThere = 48;
  constexpr int32_t kWayMs = 60000, kStandsMs = 12000, kPostMs = 25000, kRestMs = 30000;
  const int32_t gone = std::clamp(t.v.now - w.last, 0, 200);
  const bool there = flat(w.job.at, t.from) < kThere && std::abs(w.job.at.z - t.from.z) < 64;
  if (there) w.near_ms += gone;
  const bool post = w.job.kind == Kind::guard || w.job.kind == Kind::press;
  // One who waits for his charge is not stuck.
  const int32_t stands = w.job.kind == Kind::blow ? t.v.rules->engineer_charge_ms + kStandsMs
                         : post                   ? kPostMs
                                                  : kStandsMs;
  if (t.v.now - w.since > kWayMs || w.near_ms > stands) {
    next_place(w, places_of(w), t.v.now, kRestMs);
    return;
  }
  // Something shut stands in the way: another job for a while (an engineer's: that very thing).
  constexpr float kOnTheSpot = 90, kPostWide = 400;
  constexpr int32_t kNowhereMs = 8000, kOtherMs = 20000;
  if (w.busy || there || w.since > w.got_to_ms || sh::length(t.from - w.got_to) > kOnTheSpot ||
      (post && sh::length(w.job.at - t.from) < kPostWide)) {
    w.got_to = t.from;
    w.got_to_ms = t.v.now;
  } else if (t.v.now - w.got_to_ms > kNowhereMs) {
    w.got_to_ms = t.v.now;
    next_place(w, 0, t.v.now, kOtherMs);
  }
}

bool charged(const RtcwWorkView& v, int32_t takes_ms) {
  return v.now - v.me->class_weapon_time >= takes_ms;
}

// A tool put to `at` from here, when `reach` (from the eyes) allows.
bool put_to(const RtcwWorkView& v, RtcwHands& h, int32_t weapon, sh::Vec3f at, float reach) {
  const sh::Vec3f eyes = vec(v.me->origin) + sh::Vec3f{0, 0, float(v.me->view_height)};
  if (sh::length(at - eyes) > reach) return false;
  h.looks_at = at;
  h.weapon = weapon;
  // Whatever is in its hand is let go of first.
  h.fires = v.me->weapon == weapon && v.me->grenade_time_left == 0;
  return true;
}

// The pliers, from a stoop where a stand is too high.
bool ply(const RtcwWorkView& v, RtcwHands& h, sh::Vec3f lies) {
  constexpr float kReach = 68, kEither = 120;
  const sh::Vec3f o = vec(v.me->origin);
  const auto reaches = [&](float eyes) {
    return sh::length(lies - o - sh::Vec3f{0, 0, eyes}) <= kReach;
  };
  h.ducks = !reaches(gc::kRtcwViewStand);
  if (h.ducks && !reaches(gc::kRtcwViewCrouch)) return false;
  return put_to(v, h, gc::kRtcwMpWeaponPliers, lies, kEither);
}

bool blow(RtcwWork& w, Tick& t, RtcwHands& h) {
  const RtcwGroundSeen& g = w.grounds[size_t(w.job.thing)];
  const Box box{g.lo, g.hi};
  for (const Dynamite& d : t.dynamite) {
    if (d.armed || d.side != t.side || !box.holds(d.at, 12) || sh::length(d.at - t.from) > 160)
      continue;
    if (ply(t.v, h, d.at)) return true;
    w.job.at = d.at + sh::Vec3f{0, 0, kFeet};  // a step nearer
    return false;
  }
  // At its place, or anywhere in the ground: the place may be on the far side of a shut gate.
  constexpr float kAtPlace = 40, kStoreys = 60, kWellIn = -10;
  const bool at_place =
      flat(w.job.at, t.from) < kAtPlace && std::abs(w.job.at.z - t.from.z) < kStoreys;
  if (!at_place && !box.holds(t.from - sh::Vec3f{0, 0, kFeet - 12}, kWellIn)) return false;
  // Laid at its own feet, a little towards the middle: it has to lie in the ground.
  sh::Vec3f in = box.middle() - t.from;
  in.z = 0;
  in = in * std::min(0.3f, 30 / std::max(sh::length(in), 1.f));
  const sh::Vec3f lands = t.from + in - sh::Vec3f{0, 0, kFeet};
  if (!box.holds(lands, 8)) return false;  // `time_out` finds another place
  if (!charged(t.v, t.v.rules->engineer_charge_ms)) return true;
  h.yields = true;
  return put_to(t.v, h, gc::kRtcwMpWeaponDynamite, lands, 96);
}

// A pack for a teammate at hand, when nothing else is on.
bool hand_out(Tick& t, RtcwHands& h) {
  constexpr float kNear = 150;
  const bool medic = t.play_as == gc::kRtcwMpMedic;
  if (!medic && t.play_as != gc::kRtcwMpLieutenant) return false;
  if (!charged(t.v, medic ? t.v.rules->medic_charge_ms : t.v.rules->lieutenant_charge_ms))
    return false;
  bool gives = false;
  t.each([&](const gc::RtcwEntityState& e) {
    if (gives || e.type != gc::kRtcwTypePlayer || (e.flags & gc::kRtcwFlagDead) != 0) return;
    if (e.number >= kRtcwMaxClients || e.number == t.v.end->stream.game.client) return;
    if (side_told(*t.v.end, e.number) != t.side) return;
    gives =
        put_to(t.v, h, medic ? gc::kRtcwMpWeaponMedkit : gc::kRtcwMpWeaponAmmo, t.place(e), kNear);
  });
  h.yields = true;
  return gives;
}

}  // namespace

const char* rtcw_job_name(RtcwJobKind kind) {
  static constexpr const char* kNames[kRtcwJobKinds] = {"none",       "carry",   "defuse", "leave",
                                                        "give back",  "blow up", "revive", "steal",
                                                        "checkpoint", "guard",   "press",  "lever"};
  return kNames[size_t(kind)];
}

int32_t rtcw_side_of(const gc::RtcwPlayerState& ps) {
  constexpr int kKeptSide = 3;
  return ps.persistant[kKeptSide];
}

bool rtcw_plays(const gc::RtcwPlayerState& ps) {
  const int32_t side = rtcw_side_of(ps);
  return (side == kRtcwSideAxis || side == kRtcwSideAllies) &&
         ps.move_type == gc::kRtcwMoveNormal && ps.stats[gc::kRtcwStatHealth] > 0 &&
         (ps.move_flags & (gc::kRtcwFlagLimbo | gc::kRtcwFlagFollow)) == 0;
}

void rtcw_work_learn(RtcwWork& w, const br::Map& map, br::BrushTracer& tracer) {
  w = {};
  const Surveyor survey{tracer, standing_parts(map)};
  for (const br::Entity& e : map.entities) {
    const std::string& kind = e.get("classname");
    const int32_t flags = number_in(e, "spawnflags");
    if (kind == "trigger_objective_info") {
      const auto box = box_of(map, e);
      if (!box || (flags & 3) == 0) continue;
      w.grounds.push_back({.side = (flags & 1) != 0 ? kRtcwSideAxis : kRtcwSideAllies,
                           .blows = !e.get("target").empty(),
                           .lo = box->lo,
                           .hi = box->hi,
                           .places = survey.about(*box, 26)});
    } else if (kind == "func_explosive" && (flags & kWithstandsShots) == 0 &&
               (e.get("health").empty() || number_in(e, "health") != 0)) {  // 0: never
      if (const auto box = box_of(map, e))
        w.panes.push_back(
            {.model = std::atoi(e.get("model").c_str() + 1), .lo = box->lo, .hi = box->hi});
    } else if (kind == "script_mover") {
      if (const auto box = box_of(map, e))
        w.gates.push_back(
            {.model = std::atoi(e.get("model").c_str() + 1), .lo = box->lo, .hi = box->hi});
    } else if (kind == "func_invisible_user" && !e.get("target").empty()) {
      if (const auto box = box_of(map, e))
        w.levers.push_back({.places = survey.about(*box, 40), .middle = box->middle()});
    } else if (kind == "team_CTF_redflag" || kind == "team_CTF_blueflag") {
      RtcwPapers& p = w.papers[kind == "team_CTF_redflag" ? 0 : 1];
      p.on_map = true;
      p.home = place_in(e.get("origin"));
      if (const auto down = survey.stands(p.home + sh::Vec3f{0, 0, kFeet})) p.home = *down;
      p.at = p.home;
    } else if (kind == "trigger_flagonly") {
      if (const auto box = box_of(map, e))
        w.drops.push_back(
            {.wants = flags & 3, .places = survey.about(*box, 0), .middle = box->middle()});
    } else if (kind == "team_WOLF_checkpoint") {
      const sh::Vec3f at = place_in(e.get("origin"));
      constexpr sh::Vec3f kRound{44, 44, 24};
      w.poles.push_back(
          {.at = at, .flags = flags, .places = survey.about({at - kRound, at + kRound}, 0)});
    }
  }
}

void rtcw_work_choose(RtcwWork& w, const RtcwWorkView& v) {
  Tick t{w, v};
  look(t);
  if (!rtcw_plays(*v.me)) {
    w.job = {};
    w.last = v.now;
    return;
  }
  // What it had a hand in, as the snapshots bear it out.
  if (w.job.kind == Kind::blow && size_t(w.job.thing) < w.grounds.size() &&
      w.grounds[size_t(w.job.thing)].burns_until > v.now && w.fuse_lit != w.job.thing) {
    w.fuse_lit = w.job.thing;
    if (v.me->weapon == gc::kRtcwMpWeaponPliers) ++w.armed;
  }
  time_out(t);
  w.last = v.now;
  std::erase_if(w.rests, [&](const RtcwWork::Rest& r) { return r.until <= v.now; });
  weigh_dynamite(t);
  weigh_fallen(t);
  weigh_papers(t);
  weigh_poles(t);
  weigh_standing(t);
  weigh_levers(t);
  if (t.best.kind != w.job.kind || t.best.thing != w.job.thing) {
    if (t.best.kind != Kind::none) ++w.taken_up[size_t(t.best.kind)];
    w.since = v.now;
    w.near_ms = 0;
    w.place = 0;
  }
  w.job = t.best;
}

static bool hands_at_work(RtcwWork& w, const RtcwWorkView& v, RtcwHands& h) {
  h = {};
  if (!rtcw_plays(*v.me)) return false;
  Tick t{w, v};
  t.each([&](const gc::RtcwEntityState& e) {
    if (is_dynamite(e)) {
      const bool armed = e.team < server::kRtcwUnarmedTeam;
      t.dynamite.push_back(
          {e.number, armed ? e.team : e.team - server::kRtcwUnarmedTeam, armed, t.place(e)});
    }
  });
  switch (w.job.kind) {
    case Kind::defuse:
      return ply(v, h, w.job.middle);
    case Kind::blow:
      return blow(w, t, h);
    case Kind::revive:
      return put_to(v, h, gc::kRtcwMpWeaponMedicSyringe, w.job.middle, 62);
    case Kind::checkpoint: {
      constexpr float kArm = 80;
      constexpr int32_t kPressMs = 200;
      const sh::Vec3f eyes = t.from + sh::Vec3f{0, 0, float(v.me->view_height)};
      if (flat(w.job.middle, t.from) > kArm) return false;
      h.looks_at = {w.job.middle.x, w.job.middle.y, eyes.z - 8};
      h.uses = v.now / kPressMs % 2 == 0;
      h.yields = true;
      // A flag taken by touch is walked into; only a pole worked by hand is stood at.
      return (w.poles[size_t(w.job.thing)].flags & 3) == 2;
    }
    case Kind::lever: {
      constexpr float kArm = 90;
      constexpr int32_t kWorksMs = 900;
      const sh::Vec3f eyes = t.from + sh::Vec3f{0, 0, float(v.me->view_height)};
      if (w.pulled < 0 || sh::length(w.job.middle - eyes) > kArm) return false;
      if (w.pulled == 0) w.pulled = v.now;
      h.looks_at = w.job.middle;
      h.uses = v.now / 200 % 2 == 0;
      // Worked once: a second time would shut it again.
      if (v.now - w.pulled > kWorksMs) w.pulled = -1;
      return true;
    }
    case Kind::guard:
    case Kind::press:
    case Kind::none:
      return hand_out(t, h);
    default:
      return false;
  }
}

namespace {

// Where the nearest of `parts` within reach of the body is looked at, as the server has them now.
std::optional<sh::Vec3f> part_at(const std::vector<RtcwPane>& parts, const RtcwWorkView& v,
                                 int32_t type) {
  constexpr float kReach = 64;  // past the body's middle
  const sh::Vec3f from = vec(v.me->origin);
  const sh::Vec3f eyes = from + sh::Vec3f{0, 0, float(v.me->view_height)};
  const auto& stream = v.end->stream;
  std::optional<sh::Vec3f> found;
  float nearest = kReach;
  for (int i = 0; i < stream.newest.entity_count; ++i) {
    const gc::RtcwEntityState& e = stream.entity(stream.newest, i);
    if (type != 0 && e.type != type) continue;
    for (const RtcwPane& p : parts) {
      if (p.model != e.model) continue;
      float at[3];
      server::rtcw_path_at(e.pos, v.now, at);
      const sh::Vec3f lo = p.lo + vec(at), hi = p.hi + vec(at);
      const auto onto = [&](sh::Vec3f q) {
        return sh::Vec3f{std::clamp(q.x, lo.x, hi.x), std::clamp(q.y, lo.y, hi.y),
                         std::clamp(q.z, lo.z, hi.z)};
      };
      if (const float away = sh::length(onto(from) - from); away < nearest) {
        nearest = away;
        found = onto(eyes);
      }
    }
  }
  return found;
}

}  // namespace

bool rtcw_work_hands(RtcwWork& w, const RtcwWorkView& v, RtcwHands& h) {
  return w.busy = hands_at_work(w, v, h);
}

std::optional<sh::Vec3f> rtcw_pane_at(const RtcwWork& w, const RtcwWorkView& v) {
  return part_at(w.panes, v, kTypeBreakable);
}

bool rtcw_work_barred(RtcwWork& w, const RtcwWorkView& v) {
  constexpr int32_t kErrandMs = 30000;
  if (w.levers.empty() || w.barred_until > v.now || !part_at(w.gates, v, 0)) return false;
  w.barred_until = v.now + kErrandMs;
  w.pulled = 0;
  return true;
}

}  // namespace shooters_edge::net
