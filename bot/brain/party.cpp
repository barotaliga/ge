// A party of bots splitting a campaign map's work (party.hpp).
//
// ge:summary The party's share: each stop to its nearest bot, what one knows told to all
// ge:keywords party party_share mates split nearest holder leash seen ever walk route-cost
// ge:keywords party_stay party_work helper exit_held
// ge:skill shooterbots bots
// ge:test tests/shooterbots_party_test.cpp
#include "bot/brain/party.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "bot/brain/companion.hpp"
#include "bot/brain/features.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/way_flood.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace {

float dist2(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return d.x * d.x + d.y * d.y + d.z * d.z;
}

// A member's time to `at` (node `node`): his walk's from his last plan where it reached the node;
// else -1 (unknown: the straight distance stands in for everyone).
double walk_s(const PartyMember& m, int32_t node) {
  const ge::ai::Search& sr = m.way->search;
  if (node < 0 || static_cast<size_t>(node) >= sr.nodes()) return -1;
  return sr.reached(node) ? sr.cost(node) : -2;  // -2: his search does not reach it
}

// The member nearest `at` (node `node`) among the living (-1 none): by the walk when every living
// member's search has a time for it (one whose search does not reach it is out, unless none
// does), else by straight distance; the last holder kept while he is no more than kPartyKeep
// (kPartyKeep_s) further than the nearest (so two bots level with a stop do not trade it).
int nearest(std::span<const PartyMember> party, const std::vector<sh::Vec3f>& where, sh::Vec3f at,
            int32_t node, int was, bool& walked) {
  std::vector<double> cost(party.size(), 0);
  bool by_walk = true, any = false;
  for (size_t k = 0; k < party.size(); k++) {
    if (!party[k].alive) continue;
    cost[k] = walk_s(party[k], node);
    by_walk = by_walk && cost[k] != -1;
    any = any || cost[k] >= 0;
  }
  by_walk = by_walk && any;
  for (size_t k = 0; k < party.size(); k++)
    if (party[k].alive && !by_walk) cost[k] = sh::length(where[k] - at) / kPartyRun;
  int best = -1;
  for (size_t k = 0; k < party.size(); k++) {
    if (!party[k].alive || cost[k] < 0) continue;
    if (best < 0 || cost[k] < cost[static_cast<size_t>(best)]) best = static_cast<int>(k);
  }
  walked = by_walk;
  if (best >= 0 && was >= 0 && static_cast<size_t>(was) < party.size() &&
      party[static_cast<size_t>(was)].alive && cost[static_cast<size_t>(was)] >= 0) {
    const double keep = by_walk ? kPartyKeep_s : kPartyKeep / kPartyRun;
    if (cost[static_cast<size_t>(was)] <= cost[static_cast<size_t>(best)] + keep) return was;
  }
  return best;
}

bool near_people(const PartyOptions& opt, sh::Vec3f at) {
  if (opt.leash <= 0 || opt.humans.empty()) return true;
  for (const sh::Vec3f& h : opt.humans)
    if (dist2(h, at) <= opt.leash * opt.leash) return true;
  return false;
}

}  // namespace

void party_share(Party& p, std::span<PartyMember> party, const MapNav& nav, const BotView& s,
                 const PartyOptions& opt) {
  if (party.empty() || party[0].way == nullptr) return;
  const NavGraph& g = nav.graph;
  const size_t steps = party[0].way->steps.size();
  const size_t ents = s.sv.edicts.size();
  p.stats.shares++;
  std::vector<sh::Vec3f> where(party.size());
  for (size_t k = 0; k < party.size(); k++)
    where[k] = s.sv.edicts[static_cast<size_t>(party[k].ent)].origin;

  // What one knows, all know: the places seen, the secrets and triggers walked through.
  for (size_t k = 0; k < party.size(); k++) {
    WayThrough& a = *party[k].way;
    for (size_t j = 0; j < party.size(); j++) {
      if (j == k) continue;
      const WayThrough& b = *party[j].way;
      const size_t n = std::min(a.seen.size(), b.seen.size());
      for (size_t i = 0; i < n; i++)
        if (b.seen[i] && !a.seen[i]) {
          a.seen[i] = 1;
          p.stats.seen_told++;
        }
      const size_t m = std::min(a.steps.size(), b.steps.size());
      for (size_t i = 0; i < m; i++) {
        WayStep& st = a.steps[i];
        if (st.ever || !b.steps[i].ever) continue;
        if (st.kind == WayKind::secret || (st.kind == WayKind::trigger && !st.keyed)) {
          st.ever = true;
          p.stats.ever_told++;
        }
      }
    }
  }

  // Who takes what.
  p.step_holder.resize(steps, -1);
  p.prey_holder.resize(ents, -1);
  int64_t leashed = 0, walk_count = 0;
  for (size_t i = 0; i < steps; i++) {
    const WayStep& st = party[0].way->steps[i];
    const sh::Vec3f at = st.node >= 0 && static_cast<size_t>(st.node) < g.nodes.size()
                             ? g.nodes[static_cast<size_t>(st.node)].origin
                             : (st.lo + st.hi) * 0.5f;
    int holder = -1;
    for (size_t k = 0; k < party.size() && holder < 0; k++) {
      const WayThrough& w = *party[k].way;
      if (party[k].alive && w.step == static_cast<int>(i) && w.kind != WayKind::explore &&
          w.kind != WayKind::exit)
        holder = static_cast<int>(k);
    }
    bool walked = false;
    if (holder < 0) holder = nearest(party, where, at, st.node, p.step_holder[i], walked);
    walk_count += walked ? 1 : 0;
    // The way out is everyone's; with people playing, theirs alone.
    if (way_exit(st)) holder = opt.exit_held ? static_cast<int>(party.size()) : -1;
    if (holder >= 0 && !near_people(opt, at)) {
      holder = static_cast<int>(party.size());  // no one's: too far from the people
      leashed++;
    }
    p.step_holder[i] = static_cast<int8_t>(holder >= static_cast<int>(party.size()) ? -1 : holder);
    for (size_t k = 0; k < party.size(); k++) {
      WayThrough& w = *party[k].way;
      w.mates_steps.resize(steps, 0);
      w.mates_steps[i] = holder == static_cast<int>(party.size())       ? uint8_t{2}
                         : holder >= 0 && holder != static_cast<int>(k) ? uint8_t{1}
                                                                        : uint8_t{0};
    }
  }
  for (size_t e = static_cast<size_t>(s.sv.set.maxclients) + 1; e < ents; e++) {
    const sh::Edict& d = s.sv.edicts[e];
    const bool monster = (d.flags & sh::kFlagMonster) != 0 || d.solid == sh::kSolidSlidebox;
    int holder = -1;
    if (!d.free && monster && d.health > 0 && d.solid != sh::kSolidNot) {
      for (size_t k = 0; k < party.size() && holder < 0; k++)
        if (party[k].alive && party[k].way->prey == static_cast<int>(e))
          holder = static_cast<int>(k);
      bool walked = false;
      if (holder < 0) {
        const int32_t node = sb::nav_nearest(g, d.origin);
        holder = nearest(party, where, d.origin, node, p.prey_holder[e], walked);
      }
      walk_count += walked ? 1 : 0;
      if (holder >= 0 && !near_people(opt, d.origin)) {
        holder = static_cast<int>(party.size());
        leashed++;
      }
    }
    p.prey_holder[e] = static_cast<int8_t>(holder >= static_cast<int>(party.size()) ? -1 : holder);
    for (size_t k = 0; k < party.size(); k++) {
      WayThrough& w = *party[k].way;
      w.mates_prey.resize(ents, 0);
      w.mates_prey[e] = holder == static_cast<int>(party.size())       ? uint8_t{2}
                        : holder >= 0 && holder != static_cast<int>(k) ? uint8_t{1}
                                                                       : uint8_t{0};
    }
  }
  p.stats.leashed = leashed;
  p.stats.walked = walk_count;
}

bool party_stay(Fighter& f, const MapNav& nav, const BotView& s, int me, const PartyOptions& opt) {
  if (opt.leash <= 0 || opt.humans.empty()) return false;
  const NavGraph& g = nav.graph;
  const sh::Vec3f self = s.sv.edicts[static_cast<size_t>(me)].origin;
  const sh::Vec3f goal = f.objective >= 0 && static_cast<size_t>(f.objective) < g.nodes.size()
                             ? g.nodes[static_cast<size_t>(f.objective)].origin
                             : self;
  if (f.objective >= 0 && near_people(opt, goal)) return false;
  size_t h = 0;
  for (size_t k = 1; k < opt.humans.size(); k++)
    if (dist2(opt.humans[k], self) < dist2(opt.humans[h], self)) h = k;
  const float to = sh::length(self - opt.humans[h]);
  // Out of his way: a spot kPartyNear behind where he looks (he looks where he goes), else short
  // of him on this side. Never onto him, never standing at his elbow in a doorway.
  sh::Vec3f spot = opt.humans[h] + (self - opt.humans[h]) * (kPartyNear / std::max(to, 1.0f));
  if (h < opt.facing.size()) {
    const double yaw = opt.facing[h] * ge::core::kPi / 180.0;
    spot = opt.humans[h] - sh::Vec3f{static_cast<float>(ge::core::libm::cos(yaw) * kPartyNear),
                                     static_cast<float>(ge::core::libm::sin(yaw) * kPartyNear), 0};
  }
  int32_t n = sb::nav_nearest(g, spot);
  if (n < 0) n = sb::nav_nearest(g, opt.humans[h]);
  // Never a place on a lift, to wait there: standing on it he holds it where it is for good (e4m6's
  // plat, the leader waiting for it beside him). The nearest off it on the same floor.
  if (n >= 0) {
    const sh::Vec3f at = g.nodes[static_cast<size_t>(n)].origin;
    const auto carried = [&](const NavNode& c) {
      const NavMover* m = c.mover >= 0 ? pilot_parts::mover_of(g.movers, c.mover) : nullptr;
      return m != nullptr && ridden(*m);
    };
    if (carried(g.nodes[static_cast<size_t>(n)])) {
      float best = kPartyOffLift * kPartyOffLift;
      for (size_t i = 0; i < g.nodes.size(); i++) {
        const NavNode& c = g.nodes[i];
        const float d = dist2(c.origin, at);
        if (d >= best || c.swim || carried(c) ||
            std::fabs(c.origin.z - at.z) > pilot_parts::kStepHeight)
          continue;
        best = d;
        n = static_cast<int32_t>(i);
      }
    }
  }
  f.objective = n;
  return f.objective >= 0;
}

namespace {

// Whether the player `e` stands against a ride's side, in its way or under it (never aboard it).
bool in_rides_way(const NavGraph& g, const BotView& s, const sh::Edict& e) {
  constexpr float kBy = 4;  // against it: this near its side, units
  for (const NavMover& m : g.movers) {
    if (!ridden(m) || m.ent <= 0 || static_cast<size_t>(m.ent) >= s.sv.edicts.size()) continue;
    const sh::Edict& r = s.sv.edicts[static_cast<size_t>(m.ent)];
    if (!r.free && e.origin.x + sh::kPlayerMaxs.x + kBy > r.absmin.x &&
        e.origin.x + sh::kPlayerMins.x - kBy < r.absmax.x &&
        e.origin.y + sh::kPlayerMaxs.y + kBy > r.absmin.y &&
        e.origin.y + sh::kPlayerMins.y - kBy < r.absmax.y &&
        e.origin.z + sh::kPlayerMaxs.z + kBy > r.absmin.z &&
        e.origin.z + sh::kPlayerMins.z + kBy < r.absmax.z)
      return true;
  }
  return false;
}

}  // namespace

bool party_stranded(PartyStrand& st, const Fighter& f, const MapNav& nav, const BotView& s, int me,
                    double t, const PartyOptions& opt) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  const sb::Pilot& pp = f.bot.pilot.pilot;
  const NavGraph& g = nav.graph;
  bool stuck = e.health > 0 && pp.mode == sb::PilotMode::idle && pp.route.size() < 2 &&
               f.objective >= 0 && static_cast<size_t>(f.objective) < g.nodes.size();
  const bool in_way = stuck && in_rides_way(g, s, e);
  stuck = stuck && (in_way || dist2(g.nodes[static_cast<size_t>(f.objective)].origin, e.origin) >
                                  kPartyNear * kPartyNear);
  // At his goal, and no goal of his is nearer to them.
  bool left = !stuck && !opt.humans.empty() && e.health > 0 && pp.mode == sb::PilotMode::arrived &&
              pp.route.size() < 2;
  for (const sh::Vec3f& h : opt.humans) {
    stuck = stuck && (in_way || dist2(h, e.origin) > kPartyNear * kPartyNear);
    left = left && dist2(h, e.origin) > kPartyLeash * kPartyLeash;
  }
  if (!stuck && !left) {
    st.since = -1;
    return false;
  }
  if (st.since < 0) st.since = t;
  if (t - st.since < (left ? kPartyLeft_s : kPartyStranded_s) || t - st.asked < kPartyKillEvery_s)
    return false;
  st.asked = t;
  st.since = -1;
  st.kills++;
  return true;
}

bool party_leader_stranded(PartyStrand& st, double boxed_at, const BotView& s, int me, double t) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(me)];
  if (e.health <= 0 || st.since < 0 || dist2(st.at, e.origin) > kLeaderRound * kLeaderRound) {
    st.since = e.health > 0 ? t : -1;
    st.at = e.origin;
    return false;
  }
  const double stood = t - st.since;
  if (stood < kLeaderStranded_s || (boxed_at < st.since && stood < kLeaderRooted_s)) return false;
  st.asked = t;
  st.since = -1;
  st.kills++;
  return true;
}

namespace {

constexpr float kStepUp = 18;  // a player's step, units

// The heading nearest `away` (radians) a member at `self` can step along, a wall or another player
// nowhere within kPartyStep of him and a floor under its end; `away` when there is none.
double open_way(const BotView& s, int me, const sh::Vec3f& self, double away) {
  const sh::Vec3f from = self + sh::Vec3f{0, 0, kStepUp};  // over a stair or a kerb
  for (const double off : {0.0, 0.25, -0.25, 0.5, -0.5, 0.75, -0.75}) {
    const double yaw = away + off * ge::core::kPi;
    const sh::Vec3f to = from + sh::Vec3f{static_cast<float>(ge::core::libm::cos(yaw)),
                                          static_cast<float>(ge::core::libm::sin(yaw)), 0} *
                                    kPartyStep;
    if (sh::trace_move(s.sv, from, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNormal, me)
            .fraction < 1)
      continue;
    const sh::Vec3f under{to.x, to.y, to.z - kPartyFloor};
    if (sh::trace_move(s.sv, to, {}, {}, under, sh::kTraceNoMonsters, me).fraction < 1) return yaw;
  }
  return away;
}

}  // namespace

bool party_give_way(const MapNav& nav, const BotView& s, int me,
                    const std::vector<sh::Vec3f>& humans, sh::MoveCmd& cmd) {
  const sh::Vec3f self = s.sv.edicts[static_cast<size_t>(me)].origin;
  for (const NavMover& m : nav.graph.movers) {
    if (!ridden(m) || m.ent <= 0 || static_cast<size_t>(m.ent) >= s.sv.edicts.size()) continue;
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(m.ent)];
    if (self.x + sh::kPlayerMaxs.x > d.absmin.x && self.x + sh::kPlayerMins.x < d.absmax.x &&
        self.y + sh::kPlayerMaxs.y > d.absmin.y && self.y + sh::kPlayerMins.y < d.absmax.y &&
        d.absmin.z >= self.z + sh::kPlayerMins.z && d.absmin.z < self.z + kPartyOverhead)
      return false;
  }
  for (const sh::Vec3f& h : humans) {
    const float dx = self.x - h.x, dy = self.y - h.y;
    const float d = std::sqrt(dx * dx + dy * dy);
    if (d >= kPartyClear || self.z - h.z > 56 || h.z - self.z > 56) continue;
    // Straight away from him (square on him: to the side his view puts on the right); with a wall
    // behind, the nearest way to it that is open.
    const double kDeg = 180.0 / ge::core::kPi;
    const double away =
        d > 1 ? ge::core::libm::atan2(dy, dx) : (cmd.angles.y / kDeg) - ge::core::kPi / 2;
    const double rel = open_way(s, me, self, away) - cmd.angles.y / kDeg;
    cmd.forward = sh::quantize_axis(static_cast<float>(ge::core::libm::cos(rel) * 320));
    cmd.side = sh::quantize_axis(static_cast<float>(-ge::core::libm::sin(rel) * 320));
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
    return true;
  }
  return false;
}

void party_lift_turns(std::span<const Fighter* const> members, std::span<const int> ents,
                      const MapNav& nav, const BotView& s, std::vector<uint8_t>& hold) {
  const size_t n = members.size();
  hold.assign(n, 0);
  const NavGraph& g = nav.graph;
  std::vector<int32_t> lift(n, -1);
  std::vector<float> dist(n, 0);
  std::vector<uint8_t> aboard(n, 0);
  for (size_t i = 0; i < n; i++) {
    const Fighter* f = members[i];
    if (f == nullptr) continue;
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(ents[i])];
    if (e.health <= 0) continue;
    const Pilot& p = f->bot.pilot.pilot;
    for (size_t k = p.k; k < p.route.size() && k <= p.k + 3; k++) {
      const int32_t m = g.nodes[static_cast<size_t>(p.route[k])].mover;
      if (m < 0 || static_cast<size_t>(m) >= s.sv.edicts.size()) continue;
      lift[i] = m;
      aboard[i] = k == p.k ? 1 : 0;
      break;
    }
    if (lift[i] < 0) continue;
    const sh::Edict& me = s.sv.edicts[static_cast<size_t>(lift[i])];
    const float dx = e.origin.x < me.absmin.x   ? me.absmin.x - e.origin.x
                     : e.origin.x > me.absmax.x ? e.origin.x - me.absmax.x
                                                : 0.0f;
    const float dy = e.origin.y < me.absmin.y   ? me.absmin.y - e.origin.y
                     : e.origin.y > me.absmax.y ? e.origin.y - me.absmax.y
                                                : 0.0f;
    dist[i] = std::sqrt(dx * dx + dy * dy);
  }
  for (size_t i = 0; i < n; i++) {
    if (lift[i] < 0 || aboard[i] || dist[i] <= 0 || dist[i] >= kPartyLiftBack) continue;
    for (size_t j = 0; j < n; j++) {
      if (j == i || lift[j] != lift[i]) continue;
      // His turn: aboard, or nearer (the lower index on a tie).
      if (aboard[j] || dist[j] < dist[i] || (dist[j] == dist[i] && j < i)) {
        hold[i] = 1;
        break;
      }
    }
  }
}

void party_hold_back(sh::MoveCmd& cmd) {
  cmd.forward = 0;
  cmd.side = 0;
  cmd.up = 0;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
}

namespace {

struct Box {
  sh::Vec3f lo, hi;
};
Box box_union(const Box& a, const Box& b) {
  return {{std::min(a.lo.x, b.lo.x), std::min(a.lo.y, b.lo.y), std::min(a.lo.z, b.lo.z)},
          {std::max(a.hi.x, b.hi.x), std::max(a.hi.y, b.hi.y), std::max(a.hi.z, b.hi.z)}};
}
bool box_overlap(const Box& a, const Box& b, float pad) {
  return a.lo.x < b.hi.x + pad && a.hi.x > b.lo.x - pad && a.lo.y < b.hi.y + pad &&
         a.hi.y > b.lo.y - pad && a.lo.z < b.hi.z + pad && a.hi.z > b.lo.z - pad;
}
Box player_box(sh::Vec3f at) { return {at + sh::kPlayerMins, at + sh::kPlayerMaxs}; }

// Walk toward `to` on the view's yaw (still within 12 units of it), the jump let go.
void steer_to(sh::Vec3f self, sh::Vec3f to, sh::MoveCmd& cmd) {
  const float dx = to.x - self.x, dy = to.y - self.y;
  const float len = std::sqrt(dx * dx + dy * dy);
  cmd.up = 0;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
  if (len < 12) {
    cmd.forward = 0;
    cmd.side = 0;
    return;
  }
  const double yaw = static_cast<double>(cmd.angles.y) * (core::kPi / 180);
  const auto c = static_cast<float>(core::libm::cos(yaw));
  const auto sn = static_cast<float>(core::libm::sin(yaw));
  // The view's forward is (cos, sin) across; its right (sin, -cos).
  cmd.forward = sh::quantize_axis(320 * (dx * c + dy * sn) / len);
  cmd.side = sh::quantize_axis(320 * (dx * sn - dy * c) / len);
}

}  // namespace

bool party_clear_door(PartyDoorOut& out, const Fighter& f, int ent, const MapNav& nav,
                      const BotView& s, sh::MoveCmd& cmd) {
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(ent)];
  const NavGraph& g = nav.graph;
  const Pilot& p = f.bot.pilot.pilot;
  const double now = static_cast<double>(s.sv.time);
  if (e.health <= 0) {
    out.door = -1;
    out.held = -1;
    return false;
  }
  const auto moving = [](const sh::Edict& d) {
    return d.velocity.x != 0 || d.velocity.y != 0 || d.velocity.z != 0;
  };
  const auto at_rest = [](const NavMover& mv, const sh::Edict& d) {
    return d.absmin.x == mv.absmin.x && d.absmin.y == mv.absmin.y && d.absmin.z == mv.absmin.z;
  };
  const auto door_of = [&](int ent_no) -> const NavMover* {
    for (const NavMover& mv : g.movers)
      if (mv.ent == ent_no) return &mv;
    return nullptr;
  };
  if (out.door >= 0) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(out.door)];
    const NavMover* mv = door_of(out.door);
    // Let go when it is back at rest, or at the latest kPartyDoorOut_s on.
    if (mv == nullptr || at_rest(*mv, d) || now >= out.until || out.to < 0) {
      out.door = -1;
    } else {
      steer_to(e.origin, g.nodes[static_cast<size_t>(out.to)].origin, cmd);
      return true;
    }
  }
  // The nearest floor node at his height whose box is clear of `keep` by `pad`.
  const auto clear_node = [&](const Box& keep, float pad) {
    float best = 0;
    int32_t to = -1;
    for (size_t i = 0; i < g.nodes.size(); i++) {
      const NavNode& n = g.nodes[i];
      if (n.mover >= 0 || n.swim) continue;
      if (std::abs(n.origin.z - e.origin.z) > pilot_parts::kStepHeight) continue;
      if (box_overlap(player_box(n.origin), keep, pad)) continue;
      const float dx = n.origin.x - e.origin.x, dy = n.origin.y - e.origin.y;
      const float dd = dx * dx + dy * dy;
      if (to < 0 || dd < best) {
        best = dd;
        to = static_cast<int32_t>(i);
      }
    }
    return to;
  };
  const auto step_out = [&](int door, int32_t to) {
    out.door = door;
    out.to = to;
    out.until = now + kPartyDoorOut_s;
    out.held = -1;
    out.steps++;
    steer_to(e.origin, g.nodes[static_cast<size_t>(to)].origin, cmd);
    return true;
  };
  const Box me = player_box(e.origin);
  const auto is_door = [](const NavMover& mv) {
    return mv.model == nullptr && mv.tracer == nullptr && mv.stops.empty() && mv.calls.empty() &&
           mv.ent > 0;
  };
  // Waiting on a link an open door still stands across, in its field: he holds it open himself.
  int held = -1;
  if (p.mode == PilotMode::wait && p.k + 1 < p.route.size()) {
    const sh::Vec3f a = g.nodes[static_cast<size_t>(p.route[p.k])].origin;
    const sh::Vec3f b = g.nodes[static_cast<size_t>(p.route[p.k + 1])].origin;
    for (const NavMover& mv : g.movers) {
      if (!is_door(mv) || static_cast<size_t>(mv.ent) >= s.sv.edicts.size()) continue;
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(mv.ent)];
      if (moving(d) || at_rest(mv, d) || !pilot_parts::leaf_in_way(a, b, false, d.absmin, d.absmax))
        continue;
      if (!box_overlap(me, box_union({mv.absmin, mv.absmax}, {d.absmin, d.absmax}),
                       kPartyDoorField))
        continue;
      held = mv.ent;
      break;
    }
  }
  if (held < 0 || held != out.held) {
    out.held = held;
    out.held_since = now;
    return false;
  }
  if (now - out.held_since < kPartyDoorHeld_s) return false;
  const NavMover* mv = door_of(held);
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(held)];
  const int32_t to =
      clear_node(box_union({mv->absmin, mv->absmax}, {d.absmin, d.absmax}), kPartyDoorField + 8);
  if (to < 0) return false;
  return step_out(held, to);
}

void party_work_init(PartyWork& w, Fighter& f, const MapNav& nav, const BotView& s,
                     const sh::MapSpec& spec) {
  w.way = WayThrough();
  w.wedge = Wedge();
  // The way through keeps its own doors and buttons (way_through.hpp), not `locked`'s.
  f.features.set(Feature::locked, false);
  hunt_init(f, s);
  f.ledge_guard = true;  // a fall into a pit with no way out ends his part
  w.way.complete = true;
  w.way.complete_until = 1e9;  // the people decide when the map ends
  way_complete_init(f, nav, s, spec);
  way_init(w.way, f, nav, s, spec);
}

PartyHeld party_held(const BotView& s, int ent) {
  const sh::PlayerNumbers& n = s.world.clients[static_cast<size_t>(ent) - 1].numbers;
  return {s.world.entities[static_cast<size_t>(ent)].health > 0 ? n.health : 0,
          n.armour * n.armour_type};
}

void party_heal_tally(PartyHealTally& t, std::span<const PartyHeld> before,
                      std::span<const PartyHeld> after) {
  if (before.empty() || after.size() != before.size()) return;
  const PartyHeld pb = before[0], pa = after[0];
  if (pb.health > 0 && pa.health > pb.health) t.person_healed += pa.health - pb.health;
  if (pb.health <= 0 || pa.health <= 0) return;
  for (size_t k = 1; k < before.size(); k++) {
    const PartyHeld b = before[k], a = after[k];
    if (b.health <= 0) continue;  // a respawn's full health is no pickup
    if (a.health > b.health && pb.health <= b.health && pb.health < 100)
      t.health_in_need += a.health - b.health;
    if (a.armour > b.armour && pb.armour <= b.armour) t.armour_in_need += a.armour - b.armour;
  }
}

int party_leave_items(Fighter& f, const BotView& s, int me, const PartyOptions& opt) {
  f.left_to_people.assign(f.items.size(), 0);
  if (opt.health.size() != opt.humans.size() || f.arsenal == nullptr) return 0;
  const Stats st = read_stats(s, me, *f.arsenal);
  if (st.health <= kPartyOwnNeed) return 0;
  const float mine = st.armor * st.armortype;
  const float leash2 =
      (opt.leash > 0 ? opt.leash : kPartyLeash) * (opt.leash > 0 ? opt.leash : kPartyLeash);
  int left = 0;
  for (size_t i = 0; i < f.items.size(); i++) {
    const ItemSpot& it = f.items[i];
    const bool health = it.kind == ItemKind::health || it.kind == ItemKind::mega;
    const bool armour =
        it.kind == ItemKind::armor1 || it.kind == ItemKind::armor2 || it.kind == ItemKind::armor3;
    if (!health && !armour) continue;
    for (size_t h = 0; h < opt.humans.size(); h++) {
      const float hp = opt.health[h];
      if (hp <= 0 || dist2(opt.humans[h], it.at) > leash2) continue;
      // A box heals only to 100 (the mega over it); armour is always worth it to one with less.
      const bool needs = health ? hp <= st.health && (it.kind == ItemKind::mega || hp < 100)
                                : h < opt.armour.size() && opt.armour[h] <= mine;
      if (needs) {
        f.left_to_people[i] = 1;
        left++;
        break;
      }
    }
  }
  // A goal now a person's is let go: the next think chooses again.
  if (f.goal_item >= 0 && static_cast<size_t>(f.goal_item) < f.left_to_people.size() &&
      f.left_to_people[static_cast<size_t>(f.goal_item)] != 0) {
    f.goal_item = -1;
    f.next_think = 0;
  }
  return left;
}

void party_work_plan(PartyWork& w, Fighter& f, const MapNav& nav, const BotView& s, int me,
                     double t, const PartyOptions& opt) {
  const int64_t plans = w.way.stats.plans;
  const int left = party_leave_items(f, s, me, opt);
  way_plan(w.way, f, nav, s, me, t);
  if (left > 0 && w.way.stats.plans != plans) w.left_items++;
  // Kept to the people each frame, counted once a plan.
  if (party_stay(f, nav, s, me, opt) && w.way.stats.plans != plans) w.stays++;
}

void party_work_command(PartyWork& w, Fighter& f, const MapNav& nav, const BotView& s, int me,
                        double t, const PartyOptions& opt, sh::MoveCmd& cmd) {
  const sh::MoveCmd his = cmd;
  way_dive(w.way, nav, s, me, cmd);
  way_reach_in(w.way, nav, s, me, cmd);
  if (f.stepped_clear) {
    // Out of the way of a train first (mover_dodge.hpp): what he was at waits.
  } else if (way_flood_out(w.way, nav, s, me, cmd) || way_touch(w.way, s, me, cmd) ||
             way_take(w.way, f, s, me, cmd)) {
    f.bot.yaw = cmd.angles.y;  // he turned to it: his keys follow his view
  } else if (!way_body(w.way.body, f, s, me, t, cmd)) {
    // A climber is held to the ladder by his pilot: a shove aside takes him off it.
    if (!f.bot.pilot.pilot.climbing)
      unwedge(w.wedge, f, s, me, t, cmd, way_held(f.bot.pilot.pilot), &w.way);
    way_edge(nav, f, s, me, cmd);
    way_hold_on_mover(w.way, nav.graph, f, s, me, cmd);
  }
  if (party_give_way(nav, s, me, opt.humans, cmd)) w.gave_way++;
  if (exits_keep_off(f, s, me, cmd)) w.exits_turned++;
  party_clear_door(w.door, f, me, nav, s, cmd);
  beams_keep(f.beams, s, me, t, his, cmd);
}

void party_round(PartyRound& r, const MapNav* nav, const BotView& s, std::span<const bool> bot,
                 std::span<WayThrough* const> helpers) {
  r.members.clear();
  r.people.humans.clear();
  r.people.facing.clear();
  r.people.health.clear();
  r.people.armour.clear();
  r.people.leash = kPartyLeash;
  r.people.exit_held = true;
  const int slots = std::min({static_cast<int>(s.sv.clients.size()), static_cast<int>(bot.size()),
                              static_cast<int>(helpers.size())});
  for (int i = 0; i < slots; i++) {
    if (!s.sv.clients[static_cast<size_t>(i)].active) continue;
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(i) + 1];
    if (!bot[static_cast<size_t>(i)]) {
      r.people.humans.push_back(e.origin);
      r.people.facing.push_back(s.world.entities[static_cast<size_t>(i) + 1].view_angles.y);
      const PartyHeld held = party_held(s, i + 1);
      r.people.health.push_back(held.health);
      r.people.armour.push_back(held.armour);
    } else if (WayThrough* way = helpers[static_cast<size_t>(i)]; way != nullptr) {
      r.members.push_back({way, i + 1, e.health > 0});
    }
  }
  if (!r.members.empty() && nav != nullptr) party_share(r.share, r.members, *nav, s, r.people);
}

}  // namespace ge::shooterbots
