// The way through a campaign map (way_through.hpp), at the keys: the dive into water the plan
// closed, the reach into a step's box (ducked through a crawl), the shove off a wedge, the touch
// of a trigger beside him and the brake at a pit's lip.
//
// ge:summary The way through a map at the keys: dive, reach in, crawl, unwedge, touch, edge
// ge:keywords way_dive way_reach_in way_touch unwedge way_edge crawl reach-in closing-floor zombie
// ge:keywords way_link_in_box shut-box rim way_hold_on_mover way_ground_mover lift-middle
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "bot/brain/brink.hpp"
#include "bot/brain/dodge.hpp"
#include "bot/brain/launcher_fire.hpp"
#include "bot/brain/way_bosses.hpp"
#include "bot/brain/way_parts.hpp"
#include "bot/brain/way_refuge.hpp"
#include "bot/brain/way_through.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"
#include "shooter/usercmd.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

bool touches(sh::Vec3f p, sh::Vec3f lo, sh::Vec3f hi) {
  return p.x + 16 >= lo.x && p.x - 16 <= hi.x && p.y + 16 >= lo.y && p.y - 16 <= hi.y &&
         p.z + 32 >= lo.z && p.z - 24 <= hi.z;
}

}  // namespace

void way_dive(const WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s, int me,
              sh::MoveCmd& cmd) {
  if (w.out < 0) return;
  const ge::shooter::WorldEntity& self_e = s.world.entities[static_cast<size_t>(me)];
  const sh::Vec3f self = self_e.origin;
  const sb::NavExtraLink& in = nav.entries[static_cast<size_t>(w.dive)];
  const sb::NavExtraLink& out = nav.entries[static_cast<size_t>(w.out)];
  const auto at = [&](int32_t n) { return nav.graph.nodes[static_cast<size_t>(n)].origin; };
  sh::Vec3f to;
  if (self_e.waterlevel == 0) {
    if (dist(self, at(in.from)) > 160) return;  // the pilot takes him near the edge first
    to = at(in.to);
  } else {
    // Swimming: to the far side's water, then up onto its land.
    const sh::Vec3f wet = at(out.to);
    const float dx = wet.x - self.x, dy = wet.y - self.y;
    to = dx * dx + dy * dy > 48 * 48 ? wet : at(out.from);
  }
  const double dx = to.x - self.x, dy = to.y - self.y, dz = to.z - self.z;
  const double flat = std::sqrt(dx * dx + dy * dy);
  cmd.angles.y = static_cast<float>(ge::core::libm::atan2(dy, dx) * (180.0 / ge::core::kPi));
  cmd.angles.x = static_cast<float>(-ge::core::libm::atan2(dz, flat) * (180.0 / ge::core::kPi));
  cmd.forward = sh::quantize_axis(320);
  cmd.side = 0;
  if (self_e.waterlevel > 0 && dz > 8) cmd.buttons |= sh::kButtonJump;
}

void way_fall_steps(WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s,
                    const ge::ai::Search& reach) {
  const sb::NavGraph& g = nav.graph;
  // One hung over the floor (e3m5's in the pit under the top floor, t30 for the second tube):
  // touched only falling through it, so reached from the floor beside the open air over it,
  // walked off and steered into it on the way down.
  for (WayStep& st : w.steps) {
    if ((st.kind != WayKind::trigger && st.kind != WayKind::secret) || st.reach_in ||
        (st.node >= 0 && touches(g.nodes[static_cast<size_t>(st.node)].origin, st.lo, st.hi)))
      continue;
    // One that opens nothing is not worth a fall no one knows the end of (mine1's in the shaft of
    // its rock crusher: he went in after it, and stood under the rollers for good).
    if (st.kind == WayKind::trigger && !st.opens) continue;
    // Under a floor door (e3m7's lid over the pit): the drop through its hole passes it, so it is
    // reached where that drop lands, once the door is open.
    int32_t lands = -1;
    for (const MapNav::Hatch& h : nav.hatches) {
      const sh::Vec3f u = g.nodes[static_cast<size_t>(h.to)].origin;
      if (h.kind == sb::NavKind::drop && lands < 0 && u.z < st.lo.z &&
          g.nodes[static_cast<size_t>(h.from)].origin.z - 24 >= st.hi.z &&
          touches({u.x, u.y, (st.lo.z + st.hi.z) * 0.5f}, st.lo, st.hi))
        lands = h.to;
    }
    if (lands >= 0) {
      st.node = lands;
      continue;
    }
    // Hung: no floor by it within a jump of its bottom (a trigger laid over a walk across a pit,
    // e1m2's, has the walk's nodes beside it; e3m5's in the pit has floors only far under and
    // far over it).
    const sh::Vec3f mid = (st.lo + st.hi) * 0.5f;
    bool hung = true;
    for (size_t a = 0; a < g.nodes.size() && hung; a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      hung = !(o.x > st.lo.x - kWayTouchBy && o.x < st.hi.x + kWayTouchBy &&
               o.y > st.lo.y - kWayTouchBy && o.y < st.hi.y + kWayTouchBy &&
               o.z > st.lo.z - kWayHung && o.z < st.hi.z + kWayHung);
    }
    if (!hung) continue;
    // The open air over it: a fall from there passes through it.
    int32_t best = -1;
    float best_d = 0;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      if (g.nodes[a].swim || o.z - 24 < st.hi.z || o.z - 24 > st.hi.z + kWayFallFrom ||
          o.x < st.lo.x - kWayFallBy || o.x > st.hi.x + kWayFallBy || o.y < st.lo.y - kWayFallBy ||
          o.y > st.hi.y + kWayFallBy)
        continue;
      const sh::Vec3f over{mid.x, mid.y, o.z};
      if (sh::trace_move(s.sv, over, {}, {}, {mid.x, mid.y, st.lo.z}, sh::kTraceNoMonsters, 1)
              .fraction < 1)
        continue;  // a floor over it: walked over, never fallen through
      // One he reaches first (the floor round the pit's top), then the nearest.
      const float d =
          dist(o, over) + (reach.reached(static_cast<int32_t>(a)) ? 0.0f : kWayFallFrom);
      if (best < 0 || d < best_d) {
        best = static_cast<int32_t>(a);
        best_d = d;
      }
    }
    const sh::Vec3f under{mid.x, mid.y,
                          best >= 0 ? g.nodes[static_cast<size_t>(best)].origin.z : 0};
    if (best < 0) continue;
    st.node = best;
    st.crawl = {g.nodes[static_cast<size_t>(best)].origin, under};
    st.reach_in = st.fall = true;
  }
}

// A trigger hung over his head no higher than a jump reaches at the map's gravity (space's four
// over the dish's pads, 300 units up where a jump rises 364: he stood on each pad for a second and
// walked on, the way out shut for good): jumped straight up into from under it, the keys let go.
// From a stand: the air stops nobody, and a jump at a run on space's ledge carried him out over the
// shaft beside it, so the run is braked first.
static bool way_jump_into(const WayStep& st, const ge::shooterbots::BotView& s, int me,
                          sh::MoveCmd& cmd) {
  constexpr float kJumpSpeed = 270, kRise = 0.95f;  // a jump's speed, and as much of it counted on
  constexpr float kStill = 40;                      // slower than this he stands, units/s
  if (st.kind != WayKind::trigger && st.kind != WayKind::secret) return false;
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  const float up = st.lo.z - (e.origin.z + 32), gravity = s.sv.set.move.gravity;
  if (e.health <= 0 || e.waterlevel > 0 || gravity <= 0 || up <= 0 ||
      !touches({e.origin.x, e.origin.y, st.lo.z}, st.lo, st.hi))
    return false;
  const bool stands = (e.flags & sh::kFlagOnGround) != 0;
  if (stands && up > kRise * kJumpSpeed * kJumpSpeed / (2 * gravity)) return false;
  if (!stands && e.velocity.z <= 0) return false;
  const sh::Vec3f top{e.origin.x, e.origin.y, e.origin.z + up};
  if (sh::trace_move(s.sv, e.origin, sh::kPlayerMins, sh::kPlayerMaxs, top, sh::kTraceNoMonsters,
                     me)
          .fraction < 1)
    return false;
  cmd.forward = cmd.side = 0;
  if (!stands) return true;
  const float run = std::sqrt(e.velocity.x * e.velocity.x + e.velocity.y * e.velocity.y);
  if (run < kStill) {
    cmd.buttons |= sh::kButtonJump;
    return true;
  }
  const double yaw = cmd.angles.y * (ge::core::kPi / 180.0);
  const double c = ge::core::libm::cos(yaw), sn = ge::core::libm::sin(yaw);
  const double bx = -e.velocity.x / run, by = -e.velocity.y / run;
  cmd.forward = sh::quantize_axis(static_cast<float>(400 * (c * bx + sn * by)));
  cmd.side = sh::quantize_axis(static_cast<float>(400 * (sn * bx - c * by)));
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  return true;
}

void way_reach_in(WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s, int me,
                  sh::MoveCmd& cmd) {
  const ge::shooter::WorldEntity& self_e = s.world.entities[static_cast<size_t>(me)];
  const sh::Vec3f self = self_e.origin;
  const double t = s.sv.time;
  const auto crawl_to = [&](sh::Vec3f to) {
    const double dx = to.x - self.x, dy = to.y - self.y;
    cmd.angles.y = static_cast<float>(ge::core::libm::atan2(dy, dx) * (180.0 / ge::core::kPi));
    cmd.angles.x = 0;
    cmd.forward = sh::quantize_axis(320);
    cmd.side = 0;
    cmd.up = sh::quantize_axis(-320);  // ducked
  };
  // The nearest of a crawl's points to him, and the next one on.
  const auto next_on = [&](const std::vector<sh::Vec3f>& way, size_t& k) {
    float best = 0;
    for (size_t i = 0; i < way.size(); i++) {
      // In three dimensions: the floor over a nook is not the nook.
      const float dx = way[i].x - self.x, dy = way[i].y - self.y, dz = way[i].z - self.z;
      const float d = dx * dx + dy * dy + dz * dz;
      if (i == 0 || d < best) {
        best = d;
        k = i;
      }
    }
    return best;
  };
  if (!w.crawl_out.empty()) {
    size_t k = 0;
    next_on(w.crawl_out, k);
    if (k + 1 >= w.crawl_out.size() || t - w.crawl_out_at > kWayCrawlOut_s) {
      w.crawl_out.clear();  // out (or given up on: the pilot's own way from here)
    } else {
      crawl_to(w.crawl_out[k + 1]);
      return;
    }
  }
  if (w.step < 0) return;
  const WayStep& st = w.steps[static_cast<size_t>(w.step)];
  if (st.done || st.node < 0) return;
  if (way_jump_into(st, s, me, cmd)) return;
  if (!st.reach_in) return;
  if (!st.crawl.empty()) {
    size_t k = 0;
    const float d = next_on(st.crawl, k);
    const bool by_node =
        dist(self, nav.graph.nodes[static_cast<size_t>(st.node)].origin) <= kWayTouchFrom;
    if (!by_node && d > kWayCrawlNear * kWayCrawlNear) return;
    if (k + 1 < st.crawl.size()) {
      crawl_to(st.crawl[k + 1]);
    } else {
      crawl_to((st.lo + st.hi) * 0.5f);
    }
    return;
  }
  if (dist(self, nav.graph.nodes[static_cast<size_t>(st.node)].origin) > kWayTouchFrom) return;
  // The box's nearest point, his box's middle held to it.
  const sh::Vec3f to{std::clamp(self.x, st.lo.x, st.hi.x), std::clamp(self.y, st.lo.y, st.hi.y),
                     std::clamp(self.z + 4, st.lo.z, st.hi.z) - 4};
  const double dx = to.x - self.x, dy = to.y - self.y, dz = to.z - self.z;
  const double flat = std::sqrt(dx * dx + dy * dy);
  cmd.angles.y = static_cast<float>(ge::core::libm::atan2(dy, dx) * (180.0 / ge::core::kPi));
  cmd.angles.x =
      self_e.waterlevel > 0
          ? static_cast<float>(-ge::core::libm::atan2(dz, flat) * (180.0 / ge::core::kPi))
          : 0.0f;
  cmd.forward = sh::quantize_axis(320);
  cmd.side = 0;
  if (self_e.waterlevel > 0 && dz > 8) cmd.buttons |= sh::kButtonJump;
}

namespace {

// A body that blocks as a box (a monster, a barrel; not a player) alive against him: its box within
// kWayAgainst of his.
constexpr float kWayAgainst = 8;
constexpr double kRests_s = 0.5;     // no key down for longer than this: he waits, s
constexpr double kPinned_s = 4;      // not moved at all this long: long commands (`long_pull`), s
constexpr float kPinnedIn = 1;       // or by less than this, units
constexpr int kPullTicks = 4;        // the time of this many
constexpr int kPullMost = 60;        // and no longer than this, ms
constexpr int kWaysOut = 16;         // the ways a wedge with neither side open is tried
constexpr double kBodyHeld_s = 3;    // held up this long, its place is no way for a while, s
constexpr double kBodyRound_s = 30;  // that while
constexpr double kBodyGap_s = 0.5;   // off it for longer, he is no longer against it
constexpr float kBodySway = 64;      // further than this from where he met it he gets on
constexpr float kBodyMoved = 24;     // a body this far from there has made way, units
constexpr float kBodyLinks = 200;    // links that start further from it do not reach it
bool body_at(const ge::shooterbots::BotView& s, const sh::Edict& e, int k) {
  const sh::Edict& o = s.sv.edicts[static_cast<size_t>(k)];
  if (o.free || o.health <= 0 || (o.solid != sh::kSolidBbox && o.solid != sh::kSolidSlidebox))
    return false;
  const sh::Vec3f lo = o.origin + o.mins, hi = o.origin + o.maxs;
  const sh::Vec3f mlo = e.origin + e.mins, mhi = e.origin + e.maxs;
  return lo.x < mhi.x + kWayAgainst && hi.x > mlo.x - kWayAgainst && lo.y < mhi.y + kWayAgainst &&
         hi.y > mlo.y - kWayAgainst && lo.z < mhi.z + kWayAgainst && hi.z > mlo.z - kWayAgainst;
}
// The body's edict number, a monster's before another's, or -1: none.
int body_against(const ge::shooterbots::BotView& s, int me) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  int any = -1;
  for (int k = s.sv.set.maxclients + 1; k < s.sv.num_edicts; k++) {
    if (!body_at(s, e, k)) continue;
    if ((s.sv.edicts[static_cast<size_t>(k)].flags & sh::kFlagMonster) != 0) return k;
    if (any < 0) any = k;
  }
  return any;
}

// The bodies he is wedged by noted: the way goes round them for a while (`way_closed_floors`).
void bodies_held(WayThrough& w, const ge::shooterbots::BotView& s, int me, double t) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  for (int k = s.sv.set.maxclients + 1; k < s.sv.num_edicts; k++) {
    if (!body_at(s, e, k)) continue;
    const auto same = [&](const WayThrough::Body& b) { return b.ent == k; };
    if (std::none_of(w.bodies.begin(), w.bodies.end(), same))
      w.bodies.push_back({k, s.sv.edicts[static_cast<size_t>(k)].origin, t + kBodyRound_s});
  }
}

// The same body against him for kBodyHeld_s, not a yard won meanwhile: held up by it though never
// still (lab's hanging prisoner in the middle of a corridor: the shoves aside and the walk back at
// him swayed him to and fro before it till the way there was given up).
void body_sways(Wedge& w, WayThrough& way, const Fighter& f, const ge::shooterbots::BotView& s,
                int me, double t) {
  const sh::Vec3f at = s.sv.edicts[static_cast<size_t>(me)].origin;
  const int k = body_against(s, me);
  if (k >= 0 && k != f.bot.target) {
    if (k != w.body || t - w.body_seen > kBodyGap_s || dist(at, w.body_at) > kBodySway) {
      w.body = k;
      w.body_since = t;
      w.body_at = at;
    }
    w.body_seen = t;
    if (t - w.body_since >= kBodyHeld_s) bodies_held(way, s, me, t);
  }
}

// Under a roof too low to take a step up standing, a step there is a wall to him (Quake II's move
// asks for a step's room over his whole box: hangar1's pipe, 2 units up at its mouth, held him
// there for the rest of the map): still for kLowStill_s though he means to move, he goes on ducked.
void under_low_roof(Wedge& w, const ge::shooterbots::BotView& s, int me, double t,
                    sh::MoveCmd& cmd) {
  constexpr float kStepUp = 18, kDuckedTop = 4;
  constexpr double kLowStill_s = 0.6;
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  if (dist(e.origin, w.low_at) > kStepUp) {
    w.low_at = e.origin;
    w.low_since = t;
  }
  if (t - w.low_since < kLowStill_s || (cmd.forward == 0 && cmd.side == 0) ||
      (e.flags & sh::kFlagOnGround) == 0)
    return;
  const sh::Vec3f up{e.origin.x, e.origin.y, e.origin.z + kStepUp};
  const auto roofed = [&](float top) {
    const sh::Vec3f maxs{sh::kPlayerMaxs.x, sh::kPlayerMaxs.y, top};
    return sh::trace_move(s.sv, up, sh::kPlayerMins, maxs, up, sh::kTraceNoMonsters, me).startsolid;
  };
  if (roofed(sh::kPlayerMaxs.z) && !roofed(kDuckedTop)) cmd.up = sh::quantize_axis(-320);
}

}  // namespace

void long_pull(Wedge& w, int phase, sh::MoveCmd& cmd) {
  const double off = (45.0 * (phase % 8) - cmd.angles.y) * (ge::core::kPi / 180.0);
  cmd.forward = static_cast<int16_t>(400 * ge::core::libm::cos(off));
  cmd.side = static_cast<int16_t>(-400 * ge::core::libm::sin(off));
  cmd.up = 0;
  cmd.buttons &= ~sh::kButtonJump;
  w.pull_ms += cmd.msec;
  if (++w.pulls < kPullTicks) {
    cmd.msec = 0;
    return;
  }
  cmd.msec = static_cast<uint8_t>(std::min(w.pull_ms, kPullMost));
  w.pull_ms = w.pulls = 0;
}

void unwedge(Wedge& w, Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
             sh::MoveCmd& cmd, bool held, WayThrough* way) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  if (e.health > 0 && e.waterlevel < 2) under_low_roof(w, s, me, t, cmd);
  if (way != nullptr && !held && e.health > 0) body_sways(w, *way, f, s, me, t);
  if (held || e.health <= 0 || dist(e.origin, w.pinned_at) > kPinnedIn) {
    w.pinned_at = e.origin;
    w.pinned_since = t;
    w.pull_ms = w.pulls = 0;
  }
  // Standing with no key down he waits, and is not stuck (fact1's drawbridge, waited for three
  // seconds: the first step off after it was a jump, past the bridge into the lava).
  const bool rests = cmd.forward == 0 && cmd.side == 0;
  if (!rests)
    w.rests_since = -1;
  else if (w.rests_since < 0)
    w.rests_since = t;
  const bool waits = rests && t - w.rests_since > kRests_s;
  if (held || waits || e.health <= 0 || dist(e.origin, w.still_at) > kWayStuck) {
    w.still_at = e.origin;
    w.still_since = t;
    return;
  }
  if (t - w.still_since < kWayStuck_s || (cmd.forward == 0 && cmd.side == 0)) return;
  if (way != nullptr && t - w.still_since >= kBodyHeld_s) bodies_held(*way, s, me, t);
  const int phase = static_cast<int>(t - w.still_since);  // a side a second
  // Never shoved over a drop or into a liquid: on boss1's walkway between two lava trenches the
  // shove and its jump threw him in, where there is no way out. The other side, else none.
  int side = (phase & 1) ? 1 : -1;
  if (!ge::shooterbots::dodge_clear(s.sv, e.origin, cmd.angles.y, side, me))
    side = ge::shooterbots::dodge_clear(s.sv, e.origin, cmd.angles.y, -side, me) ? -side : 0;
  if (side != 0) {
    w.shoves++;
    cmd.side = static_cast<int16_t>(side * 400);
  } else {
    // Neither side is open: whichever way is, each for a second (mintro, up against the bank under
    // a rock in the shallows: he pressed at the bank for the rest of the map).
    for (int k = 0; k < kWaysOut; k++) {
      // By the map's own directions: out of a corner of slopes there may be one way only.
      const float right = 360.0f / kWaysOut * static_cast<float>((phase + k) % kWaysOut);
      if (!ge::shooterbots::dodge_clear(s.sv, e.origin, right, 1, me, e.waterlevel > 0)) continue;
      const float turn = right - cmd.angles.y;
      const double a = turn * (ge::core::kPi / 180.0);
      cmd.side = static_cast<int16_t>(400 * ge::core::libm::cos(a));
      cmd.forward = static_cast<int16_t>(400 * ge::core::libm::sin(a));
      w.shoves++;
      side = 1;
      break;
    }
  }
  // Two seconds in four, a side open or not: the look aside is from a step over the floor, and
  // over the crack that holds him. Only where nothing moves him: e3m4's shaft was not climbed by
  // one who swayed there with half his commands empty.
  if (t - w.pinned_since >= kPinned_s && phase % 4 >= 2 && body_against(s, me) < 0) {
    long_pull(w, phase / 4 * 2 + phase % 2, cmd);
    return;
  }
  // Held up by a body (a monster, a barrel), he steps round it but never jumps onto it: a jump
  // there left him standing on a pack of soldiers' heads in base1, as no person would.
  const int body = body_against(s, me);
  // Nor off a ledge into the harm under it: the shove's step was looked at, the jump goes further
  // (lab's button over the slime: he lay in a pool no way leads out of for the rest of the map).
  const NavGraph* g = f.bot.pilot.pilot.g;
  if (side != 0 && body < 0 && static_cast<int>((t - w.still_since) * 4) % 4 == 0 &&
      (g == nullptr || !hop_into_harm(s.sv, *g, me, e.origin, e.velocity, cmd)))
    cmd.buttons |= sh::kButtonJump;
  // Held up by a monster that is no fight of his (a zombie walking its beat in e1m3's corridor,
  // never his target): shot down out of the way, as a person would, while he steps round it.
  if (body >= 0 && (s.sv.edicts[static_cast<size_t>(body)].flags & sh::kFlagMonster) != 0) {
    const sh::Edict& b = s.sv.edicts[static_cast<size_t>(body)];
    const double dx = b.origin.x - e.origin.x, dy = b.origin.y - e.origin.y;
    const double dz = (b.origin.z + (b.mins.z + b.maxs.z) * 0.5) - (e.origin.z + 22);
    const double flat = std::sqrt(dx * dx + dy * dy);
    cmd.angles.y = static_cast<float>(ge::core::libm::atan2(dy, dx) * (180.0 / ge::core::kPi));
    cmd.angles.x = static_cast<float>(-ge::core::libm::atan2(dz, flat) * (180.0 / ge::core::kPi));
    cmd.buttons |= sh::kButtonAttack;
    close_blow(f, s, me, t, cmd);
    w.shots++;
  }
}

namespace {

// Straight at the box `lo`..`hi` until his own touches it: from near by, over open floor.
bool walk_in(const BotView& s, int me, sh::Vec3f lo, sh::Vec3f hi, sh::MoveCmd& cmd) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  const sh::Vec3f self = e.origin;
  if (e.health <= 0 || touches(self, lo, hi)) return false;
  if (self.z - 24 > hi.z || self.z + 32 < lo.z) return false;  // above or under it
  const sh::Vec3f p{std::clamp(self.x, lo.x, hi.x), std::clamp(self.y, lo.y, hi.y), self.z};
  const float dx = p.x - self.x, dy = p.y - self.y;
  const float d2 = dx * dx + dy * dy;
  if (d2 < 1 || d2 > kTouchNear * kTouchNear) return false;
  // Past kTouchReach, only straight at it over open floor: a wall between leaves it to the route.
  if (d2 > kTouchReach * kTouchReach &&
      sh::trace_move(s.sv, self, {}, {}, p, sh::kTraceNoMonsters, me).fraction < 1)
    return false;
  // Nearer, only where his box gets to touch it: base2's trigger behind a grate (the soldier on
  // the ledge over the sewer) held him pressed to the grate for good.
  const sh::HullTrace in =
      sh::trace_move(s.sv, self, sh::kPlayerMins, sh::kPlayerMaxs, p, sh::kTraceNoMonsters, me);
  // (A touch is felt a unit round a box: held against a shelf he ends a hair short of what is on
  // it.)
  constexpr sh::Vec3f kFelt{1, 1, 1};
  if (in.fraction < 1 && !touches(in.endpos, lo - kFelt, hi + kFelt)) return false;
  float yaw = 0, pitch = 0;
  sh::aim_angles(self, p, yaw, pitch);
  cmd.angles = {0, yaw, 0};
  cmd.forward = 400;
  cmd.side = 0;
  return true;
}

}  // namespace

bool way_touch(const WayThrough& w, const ge::shooterbots::BotView& s, int me, sh::MoveCmd& cmd) {
  if (w.step < 0) return false;
  const WayStep& st = w.steps[static_cast<size_t>(w.step)];
  // A key on a shelf the same: taken only right up against it (ware1's cube, stood 47 units from
  // at the last node before its nook).
  if (w.out >= 0 || st.done ||
      !(st.kind == WayKind::exit || st.kind == WayKind::trigger || st.kind == WayKind::secret ||
        st.kind == WayKind::key))
    return false;
  return walk_in(s, me, st.lo, st.hi, cmd);
}

bool way_take(const WayThrough& w, const Fighter& f, const BotView& s, int me, sh::MoveCmd& cmd) {
  constexpr float kHalf = 15;  // an item's box round its middle, units
  const int item = w.arm_ent >= 0 ? w.arm_ent : w.tend_ent;
  if (item < 0 || static_cast<size_t>(item) >= s.world.entities.size() ||
      f.bot.pilot.pilot.mode != PilotMode::arrived || (cmd.buttons & sh::kButtonAttack) != 0)
    return false;
  const sh::WorldEntity& lies = s.world.entities[static_cast<size_t>(item)];
  if (lies.free || lies.modelindex <= 0) return false;
  constexpr sh::Vec3f kBox{kHalf, kHalf, kHalf};
  return walk_in(s, me, lies.origin - kBox, lies.origin + kBox, cmd);
}

bool way_edge(const MapNav& nav, const Fighter& f, const ge::shooterbots::BotView& s, int me,
              sh::MoveCmd& cmd) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  if (e.health <= 0 || (e.flags & sh::kFlagOnGround) == 0 || e.waterlevel > 0 ||
      (cmd.forward == 0 && cmd.side == 0))
    return false;
  const sb::NavGraph& g = nav.graph;
  const auto trap = [&](int32_t n) {
    return n >= 0 && static_cast<size_t>(n) < nav.trap.size() && nav.trap[static_cast<size_t>(n)];
  };
  if (trap(sb::nav_nearest(g, e.origin))) return false;  // in it already: the way leads out
  // A route of his own that goes down there (an exit in a pit) is taken.
  const sb::Pilot& p = f.bot.pilot.pilot;
  for (size_t k = p.k; k < p.route.size() && k < p.k + 3; k++)
    if (trap(p.route[k])) return false;
  // Nor the run at a jump the nav proved, while it heads down the jump's line, or off a mover's
  // top, where there is no other way to run: turned back at the end of boss1's ferry, he rode it to
  // and fro over the lava for the rest of the map, the ledge with the button a jump away.
  if (sb::leaping_mode(p.mode) && (!p.off_jump || sb::route_on_mover(p))) return false;
  // The wish's heading under the view, and the floor a stride along it.
  const double yaw = cmd.angles.y * (ge::core::kPi / 180.0);
  const double c = ge::core::libm::cos(yaw), sn = ge::core::libm::sin(yaw);
  const double wx = c * cmd.forward + sn * cmd.side, wy = sn * cmd.forward - c * cmd.side;
  const double len = std::sqrt(wx * wx + wy * wy);
  if (len <= 0) return false;
  const sh::Vec3f dir{static_cast<float>(wx / len), static_cast<float>(wy / len), 0};
  const sh::Vec3f ahead = e.origin + dir * kEdgeLook;
  const sh::HullTrace side = sh::trace_move(s.sv, e.origin, sh::kPlayerMins, sh::kPlayerMaxs, ahead,
                                            sh::kTraceNoMonsters, me);
  if (side.fraction < 1) return false;  // a wall that way, not an edge
  const sh::HullTrace down =
      sh::trace_move(s.sv, ahead, sh::kPlayerMins, sh::kPlayerMaxs,
                     ahead - sh::Vec3f{0, 0, kEdgeDrop}, sh::kTraceNoMonsters, me);
  if (down.fraction < 1 && !trap(sb::nav_nearest(g, down.endpos))) return false;
  // No floor a step down: a drop. Onto a floor with a way back (base2's channel under the ledge
  // its soldier waits on) it is let be; only into the trap, or into no floor at all, braked.
  if (down.fraction >= 1) {
    const sh::HullTrace fall =
        sh::trace_move(s.sv, ahead, sh::kPlayerMins, sh::kPlayerMaxs,
                       ahead - sh::Vec3f{0, 0, kEdgeFall}, sh::kTraceNoMonsters, me);
    // A landing with no node near it is no floor with a way back either (space's shaft under
    // its walkway: the fight's step off it fell 900 units onto the killing floor, where no node
    // stands), unless his route goes down there.
    const int32_t land = sb::nav_nearest(g, fall.endpos);
    if (fall.fraction < 1 && land >= 0 && !trap(land)) return false;
    if (fall.fraction < 1 && land < 0 && p.k + 1 < p.route.size() &&
        g.nodes[static_cast<size_t>(p.route[p.k + 1])].origin.z < e.origin.z - kEdgeDrop)
      return false;
  }
  // Over the lip of a pit he could not climb back out of: the keys let go, and a run into it
  // braked by the wish turned back along it.
  cmd.forward = static_cast<int16_t>(-cmd.forward);
  cmd.side = static_cast<int16_t>(-cmd.side);
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  return true;
}

int way_ground_mover(const ge::shooterbots::BotView& s, int me) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  if ((e.flags & sh::kFlagOnGround) == 0) return -1;
  // The thing his box comes down on: a car's floor lies far below its box's top (lab's elevators).
  const sh::Vec3f under{e.origin.x, e.origin.y, e.origin.z - kGroundMoverGap};
  const sh::HullTrace down = sh::trace_move(s.sv, e.origin, sh::kPlayerMins, sh::kPlayerMaxs, under,
                                            sh::kTraceNoMonsters, me);
  if (down.ent > 0 && !down.startsolid) return down.ent;
  // None met: one with no solid of its own, his feet at its box's top.
  const float feet = e.origin.z + sh::kPlayerMins.z;
  for (size_t k = 1; k < s.sv.edicts.size(); k++) {
    const sh::Edict& m = s.sv.edicts[k];
    // (Quake II's rules leave the mirror's solid and movetype unset: a box is all there is.)
    if (m.free || static_cast<int>(k) == me || m.modelindex <= 0) continue;
    const sh::Vec3f lo = m.absmin, hi = m.absmax;
    if (std::fabs(hi.z - feet) > kGroundMoverGap) continue;
    if (e.origin.x + sh::kPlayerMaxs.x <= lo.x || e.origin.x + sh::kPlayerMins.x >= hi.x ||
        e.origin.y + sh::kPlayerMaxs.y <= lo.y || e.origin.y + sh::kPlayerMins.y >= hi.y)
      continue;
    return static_cast<int>(k);
  }
  return -1;
}

bool way_on_moving(const ge::shooterbots::BotView& s, int me) {
  const int k = way_ground_mover(s, me);
  if (k < 0) return false;
  const sh::Edict& m = s.sv.edicts[static_cast<size_t>(k)];
  return m.velocity.x != 0 || m.velocity.y != 0 || m.velocity.z != 0;
}

bool way_pinned_on_mover(const ge::shooterbots::BotView& s, int me) {
  constexpr float kLiftBy = 2;
  const int k = way_ground_mover(s, me);
  if (k < 0) return false;
  const sh::Edict& m = s.sv.edicts[static_cast<size_t>(k)];
  const sh::Vec3f at = s.sv.edicts[static_cast<size_t>(me)].origin;
  const auto room = [&](float x, float y) {
    const sh::Vec3f p{x, y, at.z + kLiftBy};
    return !sh::trace_move(s.sv, p, sh::kPlayerMins, sh::kPlayerMaxs, p, sh::kTraceNoMonsters, me)
                .startsolid;
  };
  return !room(at.x, at.y) &&
         room((m.absmin.x + m.absmax.x) * 0.5f, (m.absmin.y + m.absmax.y) * 0.5f);
}

bool way_carried_out(const WayThrough& w, const NavGraph& g, const ge::shooterbots::BotView& s,
                     int me) {
  constexpr float kStarted = 1;  // the car lifts him this far over the button's node, units
  if (w.step < 0 || static_cast<size_t>(w.step) >= w.steps.size()) return false;
  const WayStep& st = w.steps[static_cast<size_t>(w.step)];
  if (st.kind != WayKind::button || !st.leaves || st.node < 0) return false;
  const int k = way_ground_mover(s, me);
  if (k < 0) return false;
  const sh::Edict& m = s.sv.edicts[static_cast<size_t>(k)];
  const sh::Vec3f from = g.nodes[static_cast<size_t>(st.node)].origin;
  return m.velocity.z > 0 && s.sv.edicts[static_cast<size_t>(me)].origin.z > from.z + kStarted &&
         from.x > m.absmin.x && from.x < m.absmax.x && from.y > m.absmin.y && from.y < m.absmax.y;
}

bool way_hold_on_mover(const WayThrough& w, const NavGraph& g, const Fighter& f,
                       const ge::shooterbots::BotView& s, int me, sh::MoveCmd& cmd) {
  const bool carried = (f.objective < 0 && way_on_moving(s, me)) || way_carried_out(w, g, s, me);
  if (!carried && !way_pinned_on_mover(s, me)) return false;
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  const sh::Edict& m = s.sv.edicts[static_cast<size_t>(way_ground_mover(s, me))];
  const double dx = (m.absmin.x + m.absmax.x) * 0.5 - e.origin.x;
  const double dy = (m.absmin.y + m.absmax.y) * 0.5 - e.origin.y;
  const double len = std::sqrt(dx * dx + dy * dy);
  // Pinned, he is walked only as far as the middle: held there too, on a platform at rest, he stood
  // against the slope beside it for good (fact2's, 700 s).
  if (!carried && len < kHoldMiddle) return false;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  cmd.up = 0;
  if (len < kHoldMiddle) {
    cmd.forward = 0;
    cmd.side = 0;
    return true;
  }
  // The keys under his view (`way_edge`'s wish turned back): forward along it, side to its right.
  const double yaw = cmd.angles.y * (ge::core::kPi / 180.0);
  const double c = ge::core::libm::cos(yaw), sn = ge::core::libm::sin(yaw);
  const double ux = dx / len, uy = dy / len;
  cmd.forward = static_cast<int16_t>(kHoldKey * (c * ux + sn * uy));
  cmd.side = static_cast<int16_t>(kHoldKey * (sn * ux - c * uy));
  return true;
}

bool way_link_in_box(sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi, bool rim_free) {
  const float len = dist(a, b);
  const int steps = 1 + static_cast<int>(len / 8);
  // The start counts unless it stands at the box's rim, within kWayRim of a side.
  const bool rim = rim_free && std::fmin(std::fmin(a.x - lo.x, hi.x - a.x),
                                         std::fmin(a.y - lo.y, hi.y - a.y)) < kWayRim;
  for (int i = rim ? 1 : 0; i <= steps; i++) {
    const float u = static_cast<float>(i) / static_cast<float>(steps);
    const sh::Vec3f p = a + (b - a) * u;
    if (p.x > lo.x && p.x < hi.x && p.y > lo.y && p.y < hi.y && p.z > lo.z && p.z < hi.z)
      return true;
  }
  return false;
}

bool way_through_floor(sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi) {
  const float mid = (lo.z + hi.z) * 0.5f;
  const sh::Vec3f low = a.z < b.z ? a : b;
  // Off the top of it down to a place where his feet are in it, his middle still over it: the
  // hole under a shallow lid (e4m2's teleporter a trap door covers, stepped about on for minutes).
  const float feet = low.z - 24, from = std::max(a.z, b.z) - 24;
  if (feet < mid && from >= mid && low.x >= lo.x && low.x <= hi.x && low.y >= lo.y && low.y <= hi.y)
    return true;
  if (!((a.z > mid && b.z <= mid) || (a.z < mid && b.z >= mid))) return false;
  const float t = (mid - a.z) / (b.z - a.z);
  const auto over = [&](float x, float y) {
    return x >= lo.x - 16 && x <= hi.x + 16 && y >= lo.y - 16 && y <= hi.y + 16;
  };
  return over(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t) || over(low.x, low.y);
}

// A trigger hung in a shaft is reached by a fall through it onto a node this far under it, units.
constexpr float kUnderShaft = 512;

int32_t way_node_in(const sb::NavGraph& g, sh::Vec3f lo, sh::Vec3f hi, bool key) {
  const sh::Vec3f mid = (lo + hi) * 0.5f;
  constexpr float kOnMover = 1e6f;
  int32_t best = -1;
  float best_d = 0;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f o = g.nodes[n].origin;
    if (!touches(o, lo, hi)) continue;
    // A node off any mover first: one on a door the trigger opens is shut until it is touched
    // (e1m2's exit trigger right before its doors took a node on them and was never reached).
    const float d = dist(o, mid) + (g.nodes[n].mover >= 0 ? kOnMover : 0.0f);
    if (best < 0 || d < best_d) {
      best = static_cast<int32_t>(n);
      best_d = d;
    }
  }
  if (best >= 0 && best_d < kOnMover) return best;
  // None inside (a thin trigger up in a doorway, one over a pit) or only on a mover (e2m6's trigger
  // round the pillar it lowers): the nearest in the box grown by a player's size, a step away
  // (`way_touch` walks him in); none there, no node at all (a step no route leads to).
  // A key in a nook is reached from before it, never from the roof over it (ware1's fourth cube,
  // its nearest node on top of the cupboard it lies in).
  constexpr float kOnRoof = 1e3f;
  const sh::Vec3f grow{32, 32, 56};
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f o = g.nodes[n].origin;
    if (!touches(o, lo - grow, hi + grow)) continue;
    // A node off any mover first: one on a door the trigger opens is shut until it is touched
    // (e1m2's exit trigger right before its doors took a node on them and was never reached).
    const float d = dist(o, mid) + (g.nodes[n].mover >= 0 ? kOnMover : 0.0f) +
                    (key && o.z + sh::kPlayerMins.z > hi.z ? kOnRoof : 0.0f);
    if (best < 0 || d < best_d) {
      best = static_cast<int32_t>(n);
      best_d = d;
    }
  }
  if (best >= 0) return best;
  const int32_t n = sb::nav_nearest(g, mid);
  if (n >= 0 && dist(g.nodes[static_cast<size_t>(n)].origin, mid) < 256) return n;
  // Hung in a shaft (base2's first exit, a trigger halfway down a pit under a hatch): fallen
  // through, at the highest node standing under it.
  for (size_t k = 0; k < g.nodes.size(); k++) {
    const sh::Vec3f o = g.nodes[k].origin;
    if (o.x < lo.x || o.x > hi.x || o.y < lo.y || o.y > hi.y || o.z > lo.z ||
        o.z < lo.z - kUnderShaft)
      continue;
    if (best < 0 || o.z > g.nodes[static_cast<size_t>(best)].origin.z)
      best = static_cast<int32_t>(k);
  }
  if (best >= 0) return best;
  // The nearest node at all within reach (a trigger in a lift's shaft, passed riding it: e1m1's
  // under its hidden plat opens the secret wall at the top; the nav's nearest looks for a floor).
  for (size_t k = 0; k < g.nodes.size(); k++) {
    const float d = dist(g.nodes[k].origin, mid);
    if (d < 256 && (best < 0 || d < best_d)) {
      best = static_cast<int32_t>(k);
      best_d = d;
    }
  }
  return best;
}

bool way_lift_to_strip(const WayThrough& w, const ge::shooterbots::BotView& s, int me,
                       int32_t goal) {
  constexpr float kOverHead = 32;    // the top of his box over his origin, units
  constexpr float kUnderFeet = -32;  // and what lies deeper than his soles
  const int on = goal >= 0 ? way_ground_mover(s, me) : -1;
  if (on <= 0) return false;
  const sh::Edict& m = s.sv.edicts[static_cast<size_t>(on)];
  const float z = s.sv.edicts[static_cast<size_t>(me)].origin.z;
  return m.velocity.z == 0 && std::ranges::any_of(w.steps, [&](const WayStep& st) {
           return !st.done && st.node == goal &&
                  (st.kind == WayKind::exit || st.kind == WayKind::trigger) &&
                  (st.lo.z > z + kOverHead || st.hi.z < z + kUnderFeet) && st.hi.x > m.absmin.x &&
                  st.lo.x < m.absmax.x && st.hi.y > m.absmin.y && st.lo.y < m.absmax.y;
         });
}

void way_note_closer(WayThrough& w, const ge::shooterbots::BotView& s, int e, const char* sf,
                     bool named) {
  if (e < 0 || !sf || (std::atoi(sf) & 1) == 0) return;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
  const sh::Vec3f size = d.absmax - d.absmin;
  const bool flat = size.z < size.x && size.z < size.y;
  if (flat || named) w.closers.push_back({e, d.origin, false, flat, {}, {}});
}

void way_note_leaf(WayThrough& w, const ge::shooterbots::BotView& s, int e, const char* sf,
                   const char* wait) {
  if (e < 0 || !wait || std::atof(wait) >= 0 || (sf && (std::atoi(sf) & 1) != 0)) return;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
  const sh::Vec3f size = d.absmax - d.absmin;
  // A hatch is no wall; a block as high as a person is one, however wide (e1m6's, which fills the
  // room it is pushed into).
  if (size.z < size.x && size.z < size.y && size.z < 56) return;
  w.leaves.push_back({e, d.origin, false, false, {}, {}});
}

void way_note_unstarted(WayThrough& w, int e) {
  if (e >= 0) w.unstarted.push_back({e, {}, false, false, {}, {}});
}

namespace {

// The walks through a train that has not been started, shut while it stands where it stood first.
void shut_unstarted(WayThrough& w, const sb::NavGraph& g, const ge::shooterbots::BotView& s) {
  for (WayThrough::Closer& c : w.unstarted) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(c.door)];
    if (d.free) continue;  // (Quake II's rules leave the mirror's solid unset.)
    if (!c.known) {
      // (It is put at its first corner a moment into the map.)
      constexpr double kPutBy_s = 3;
      if (s.sv.time < kPutBy_s || d.velocity.x != 0 || d.velocity.y != 0 || d.velocity.z != 0)
        continue;
      c.known = true;
      c.spawn = d.origin;
      // (Its top is a floor, and its box is a unit wider than it is.)
      const sh::Vec3f lo = d.absmin - sh::kPlayerMaxs,
                      hi = d.absmax - sh::kPlayerMins - sh::Vec3f{0, 0, 2};
      for (size_t a = 0; a < g.nodes.size(); a++) {
        const sb::NavNode& n = g.nodes[a];
        for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
          const sb::NavLink& l = g.links[static_cast<size_t>(li)];
          const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
          if (l.mover == c.door || !way_link_in_box(n.origin, to, lo, hi, true)) continue;
          // (Through its box, clear of its shape or over it a step at a time: bunk1's sagging
          // bridge.)
          if (std::ranges::any_of(w.clear_of, [&](const WayThrough::Crossing& x) {
                return x.link == li && x.door == c.door;
              }))
            continue;
          // (Straight off its side stays open: he swims pressed flat against it, his node inside.
          // Not past its corner: hangar2's channel, squeezed by and never back.)
          if (way_link_in_box((n.origin + to) * 0.5f, to, lo, hi, false)) {
            c.links.push_back(li);
            c.froms.push_back(static_cast<int32_t>(a));
          }
        }
      }
    }
    if (dist(d.origin, c.spawn) > 1) continue;
    w.closed_shut.insert(w.closed_shut.end(), c.links.begin(), c.links.end());
    w.closed_from.insert(w.closed_from.end(), c.froms.begin(), c.froms.end());
  }
}

}  // namespace

bool way_closed_floors(WayThrough& w, const MapNav& nav, const ge::shooterbots::BotView& s) {
  const sb::NavGraph& g = nav.graph;
  w.closed_shut.clear();
  w.closed_from.clear();
  constexpr float kLeafSide = 14;
  constexpr float kStepOver = 18 + 1 - 24;  // a step above his feet, a door's box being 1 wider
  constexpr float kClimb = 64;  // up more than a jump and nearly straight: a ladder's climb
  // Inside a leaf thicker than a person (e1m6's block pushed into the side room it empties), not
  // only across its middle.
  const auto within = [](sh::Vec3f at, sh::Vec3f lo, sh::Vec3f hi) {
    return at.x > lo.x && at.x < hi.x && at.y > lo.y && at.y < hi.y && at.z + 32 > lo.z &&
           at.z - 24 < hi.z;
  };
  // `side`: a person's half width, a few units let go. A leaf slid open lies over the edge of the
  // floor beside its doorway: nowhere to stand, though no middle is in it (jail2's gate: he waited
  // for it to move from the one place there it met, for the rest of the map).
  const auto shut_by = [&](WayThrough::Closer& c, sh::Vec3f side) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(c.door)];
    if (dist(d.origin, c.spawn) < 1) return;
    // A raised pillar he stands on is a floor when it comes to rest, no wall (e2m6's stair: its
    // steps were lost to him one by one as each reached its top).
    if (std::any_of(nav.bridges.begin(), nav.bridges.end(),
                    [&](const NavBridge& br) { return br.ent == c.door && br.solid >= 0; }))
      return;
    if (!c.known && d.velocity.x == 0 && d.velocity.y == 0 && d.velocity.z == 0) {
      c.known = true;
      for (size_t a = 0; a < g.nodes.size(); a++) {
        const sb::NavNode& n = g.nodes[a];
        for (int32_t k = 0; k < n.links; k++) {
          const int32_t li = n.first_link + k;
          const sb::NavLink& l = g.links[static_cast<size_t>(li)];
          const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
          // Sunk to where he steps over it, it is no wall (e3m2's, down to a floor's height
          // before the plat behind it: he stood on the plat to the end).
          if (!c.flat && d.absmax.z <= std::max(n.origin.z, to.z) + kStepOver) continue;
          // Nor is a ladder that slid up into place a wall across the climb it gives (ware1's, out
          // of the pit under the train: climbed once, then left out, he stood below to the end).
          const float across = dist({to.x, to.y, 0}, {n.origin.x, n.origin.y, 0});
          if (l.mover == c.door && to.z - n.origin.z > kClimb && across < kClimb) continue;
          if (c.flat ? !way_through_floor(n.origin, to, d.absmin, d.absmax)
                     : !way_parts::crosses(n.origin, to, d.absmin, d.absmax) &&
                           !within(to, d.absmin - side, d.absmax + side))
            continue;
          c.links.push_back(li);
          c.froms.push_back(static_cast<int32_t>(a));
        }
      }
    }
    w.closed_shut.insert(w.closed_shut.end(), c.links.begin(), c.links.end());
    w.closed_from.insert(w.closed_from.end(), c.froms.begin(), c.froms.end());
  };
  for (WayThrough::Closer& c : w.closers) shut_by(c, {});
  for (WayThrough::Closer& c : w.leaves) shut_by(c, {kLeafSide, kLeafSide, 0});
  // The walks over a pillar that has left its rest (map_nav.hpp `NavBridge::under`), and over a
  // floor door there or gone for good (`NavBridge::lost`, `NavBridge::gone`).
  for (const NavBridge& br : nav.bridges) {
    const bool rests = dist(s.sv.edicts[static_cast<size_t>(br.ent)].origin, br.spawn) < 1;
    if (rests && !br.for_good) continue;
    for (const sb::NavExtraLink& u : br.for_good ? (rests ? br.gone : br.lost) : br.under) {
      const sb::NavNode& n = g.nodes[static_cast<size_t>(u.from)];
      for (int32_t li = n.first_link; li < n.first_link + n.links; li++)
        if (g.links[static_cast<size_t>(li)].to == u.to &&
            g.links[static_cast<size_t>(li)].kind == u.kind) {
          w.closed_shut.push_back(li);
          w.closed_from.push_back(u.from);
        }
    }
  }
  shut_unstarted(w, g, s);
  way_rift_shut(w, nav, s);
  way_wall_links(g, s, w.closed_shut, w.closed_from);
  way_wrecks_shut(w.wrecks, s, w.closed_shut, w.closed_from);
  // The walks through a body that held him up, while it stays put (`bodies_held`).
  std::erase_if(w.bodies, [&](const WayThrough::Body& b) {
    const sh::Edict& o = s.sv.edicts[static_cast<size_t>(b.ent)];
    return s.sv.time > b.until || o.free || o.health <= 0 || dist(o.origin, b.at) > kBodyMoved;
  });
  for (const WayThrough::Body& b : w.bodies) {
    const sh::Edict& o = s.sv.edicts[static_cast<size_t>(b.ent)];
    const sh::Vec3f lo = o.origin + o.mins - sh::kPlayerMaxs;
    const sh::Vec3f hi = o.origin + o.maxs - sh::kPlayerMins;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sb::NavNode& n = g.nodes[a];
      if (dist(n.origin, b.at) > kBodyLinks) continue;
      for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
        const sb::NavLink& l = g.links[static_cast<size_t>(li)];
        const sh::Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
        if (l.kind != sb::NavKind::walk || !way_link_in_box(n.origin, to, lo, hi, true)) continue;
        w.closed_shut.push_back(li);
        w.closed_from.push_back(static_cast<int32_t>(a));
      }
    }
  }
  const bool changed = w.closed_shut != w.closed_was;
  w.closed_was = w.closed_shut;
  return changed;
}

void way_blast_steps(WayThrough& w, const Fighter& f, const MapNav& nav,
                     const ge::shooterbots::BotView& s) {
  const sb::NavGraph& g = nav.graph;
  if (w.complete && f.arsenal != nullptr && f.arsenal->blast_only != nullptr &&
      f.arsenal->blast_pickup != nullptr) {
    const auto model_of = [&](const sh::Edict& d) {
      return d.modelindex > 0 && static_cast<size_t>(d.modelindex) < s.models.size()
                 ? std::string_view(s.models[static_cast<size_t>(d.modelindex)])
                 : std::string_view();
    };
    bool undead = false;
    for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      undead = undead || (!d.free && d.health > 0 && f.arsenal->blast_only(model_of(d)));
    }
    for (int e = s.sv.set.maxclients + 1; undead && e < s.sv.num_edicts; e++) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      if (d.free || !f.arsenal->blast_pickup(model_of(d))) continue;
      WayStep st;
      st.kind = WayKind::trigger;
      st.lo = {d.origin.x - 16, d.origin.y - 16, d.origin.z};
      st.hi = {d.origin.x + 16, d.origin.y + 16, d.origin.z + 32};
      st.node = way_node_in(g, st.lo, st.hi);
      st.name = "blast weapon";
      st.first = true;
      w.steps.push_back(st);
    }
  }
}

bool way_dry(const Fighter& f, const Stats& now) {
  for (const BotWeapon& bw : f.arsenal->weapons)
    if ((bw.ammo >= 0 || endless(bw)) && spends(f, now, bw)) return false;
  return true;
}

constexpr float kAxe = 96;  // units: a thing to shoot this near is hit with the axe

void way_axe_place(const WayThrough& w, const Fighter& f, const NavGraph& g, const Stats& now,
                   WayStep& step) {
  if (step.button < 0 || !way_dry(f, now)) return;
  const sh::Vec3f at = f.button_spots[static_cast<size_t>(step.button)].at;
  float best = kAxe;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const float d = dist(g.nodes[n].origin, at);
    if (d >= best || g.nodes[n].mover >= 0 || !w.search.reached(static_cast<int32_t>(n))) continue;
    best = d;
    step.node = static_cast<int32_t>(n);
  }
}

bool way_out_of_shot(const Fighter& f, const Stats& now, const WayStep& step) {
  if (step.button < 0 || step.node < 0 || f.bot.pilot.pilot.g == nullptr) return false;
  for (const BotWeapon& bw : f.arsenal->weapons)
    if ((bw.ammo >= 0 || endless(bw)) && bw.curve != WeaponCurve::lob && loaded(now, bw))
      return false;
  const NavGraph& g = *f.bot.pilot.pilot.g;
  return dist(g.nodes[static_cast<size_t>(step.node)].origin,
              f.button_spots[static_cast<size_t>(step.button)].at) > kAxe;
}

int32_t way_arm(WayThrough& w, const Fighter& f, const BotView& s, const Stats& now, bool preys,
                bool to_shoot, double t, const std::function<bool(int32_t)>& reach) {
  int32_t arm = -1;
  int arm_ent = -1;
  const auto shoots = [&](const BotWeapon& bw) {
    return bw.ammo >= 0 && (!to_shoot || bw.curve != WeaponCurve::lob);
  };
  if ((w.complete && preys) || to_shoot) {
    bool dry = true;
    for (const BotWeapon& bw : f.arsenal->weapons)
      if (shoots(bw) && (to_shoot ? loaded(now, bw) : spends(f, now, bw))) dry = false;
    double arm_c = 0;
    for (const ItemSpot& it : f.items) {
      if (!dry || it.ent < 0 || it.ent >= s.sv.num_edicts || it.node < 0 || !reach(it.node))
        continue;
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(it.ent)];
      // A taken item keeps its model but stops touching: solid not.
      if (d.free || d.modelindex <= 0 || d.solid == sh::kSolidNot) continue;  // taken
      if (static_cast<size_t>(it.ent) < w.arm_left.size() &&
          w.arm_left[static_cast<size_t>(it.ent)] != 0)
        continue;
      bool fires = false;
      if (it.kind == ItemKind::weapon) {
        fires = (now.items & it.weapon) == 0;
      } else {
        const int a = f.arsenal->item_ammo(it.kind);
        for (const BotWeapon& bw : f.arsenal->weapons)
          fires |= shoots(bw) && bw.ammo == a && (now.items & bw.bit) != 0;
      }
      const double c = w.search.cost(it.node);
      if (fires && (arm < 0 || c < arm_c)) {
        arm = it.node;
        arm_ent = it.ent;
        arm_c = c;
      }
    }
  }
  // An item gone to past kWayGiveUp_s and twice the walk to it, in all, is one he cannot take:
  // left for good (e4m7: a box he stood on for ten minutes; e4m8: one on a ledge, turned to
  // between two others for five).
  if (arm_ent >= 0 && static_cast<size_t>(arm_ent) < w.arm_spent.size()) {
    double& sp = w.arm_spent[static_cast<size_t>(arm_ent)];
    if (arm_ent == w.arm_ent) sp += t - w.arm_tick;
    if (sp > kWayGiveUp_s + 2 * w.search.cost(arm)) {
      w.arm_left[static_cast<size_t>(arm_ent)] = 1;
      w.stats.given_up++;
      arm_ent = -1;
      arm = -1;
    }
  }
  w.arm_ent = arm_ent;
  w.arm_tick = t;
  return arm;
}

std::string way_doors_note(const WayThrough& w, const BotView& s) {
  std::string said;
  char line[96];
  for (const int d : w.steps[static_cast<size_t>(w.step)].doors) {
    if (d < 0 || d >= s.sv.num_edicts) continue;
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(d)];
    const sh::Vec3f mid = (e.absmin + e.absmax) * 0.5f;
    std::snprintf(line, sizeof line, " #%d %s at %.0f %.0f %.0f", d,
                  e.modelindex > 0 && static_cast<size_t>(e.modelindex) < s.models.size()
                      ? s.models[static_cast<size_t>(e.modelindex)].c_str()
                      : "?",
                  static_cast<double>(mid.x), static_cast<double>(mid.y),
                  static_cast<double>(mid.z));
    said += line;
  }
  return said;
}

std::string way_prey_note(const WayThrough& w, const Fighter& f, const BotView& s, int me) {
  std::string said;
  char line[160];
  if (w.prey >= 0 && w.prey < s.sv.num_edicts) {
    // which one: its model, its health and how long it has been chased
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(w.prey)];
    std::snprintf(line, sizeof line, " #%d %s hp %.0f for %.0f s", w.prey,
                  d.modelindex > 0 && static_cast<size_t>(d.modelindex) < s.models.size()
                      ? s.models[static_cast<size_t>(d.modelindex)].c_str()
                      : "?",
                  d.health,
                  static_cast<size_t>(w.prey) < w.prey_spent.size()
                      ? w.prey_spent[static_cast<size_t>(w.prey)]
                      : 0.0);
    said += line;
    const Stats st = read_stats(s, me, *f.arsenal);
    std::snprintf(line, sizeof line, " (his weapon %d, ammo %.0f/%.0f/%.0f/%.0f)", st.weapon,
                  double(ammo_of(st, 0)), double(ammo_of(st, 1)), double(ammo_of(st, 2)),
                  double(ammo_of(st, 3)));
    said += line;
  }
  return said;
}

}  // namespace ge::shooterbots
