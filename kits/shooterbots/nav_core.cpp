// What the navigation graph is made of, worked out from its finished links: the pockets no way
// leaves and the bridges built out of them, the room round each node, the ways back and the core.
//
// ge:summary The nav graph's pockets bridged, its rooms, its ways back and its core
// ge:keywords nav nav_bridge_pockets nav_room nav_back nav_core pocket core strongly-connected
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

#include "shooter/slide.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/nav_columns.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kStepHeight = 18;        // the move climbs a step this high without a jump
constexpr float kStandingJump_s = 0.4f;  // a standing jump's link costs this much more, s
constexpr float kFloorNormal = kNavFloorNormal;

float across(Vec3f a, Vec3f b) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  return root_of(dx * dx + dy * dy);
}

// Free, level floor straight back from `from`, away from `to`, for `dist` units.
bool room_to_run_up(const MoveWorld& world, Vec3f from, Vec3f to, float dist) {
  Vec3f dir{from.x - to.x, from.y - to.y, 0};
  if (normalize(dir) == 0) return false;
  const Vec3f back = mad(from, dist, dir);
  const HullTrace along = player_trace(world, from, back);
  if (along.fraction < 1 || along.startsolid) return false;
  const HullTrace down = player_trace(world, back, {back.x, back.y, back.z - 2});
  return down.fraction < 1 && !down.startsolid && down.plane.normal.z >= kFloorNormal &&
         down.endpos.z >= from.z - 1 && down.endpos.z <= from.z + 1;
}

}  // namespace

namespace {

// Grows `mark` over the links from every node it marks (a breadth-first search, many sources).
void grow_marks(const NavGraph& g, std::vector<uint8_t>& mark) {
  std::vector<int32_t> queue;
  for (size_t n = 0; n < mark.size(); n++)
    if (mark[n]) queue.push_back(static_cast<int32_t>(n));
  for (size_t q = 0; q < queue.size(); q++) {
    const NavNode& n = g.nodes[static_cast<size_t>(queue[q])];
    for (int32_t k = 0; k < n.links; k++) {
      const int32_t to = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)].to;
      if (mark[static_cast<size_t>(to)]) continue;
      mark[static_cast<size_t>(to)] = 1;
      queue.push_back(to);
    }
  }
}

// The nodes that reach a node `mark` marks (the search over the links backwards), on foot: no
// rocket jump counts as a way.
std::vector<uint8_t> reaching(const NavGraph& g, const std::vector<uint8_t>& mark) {
  std::vector<int32_t> start(g.nodes.size() + 1, 0);
  for (const NavLink& l : g.links)
    if (!nav_blast(l.kind)) start[static_cast<size_t>(l.to) + 1]++;
  for (size_t n = 0; n < g.nodes.size(); n++) start[n + 1] += start[n];
  std::vector<int32_t> from(static_cast<size_t>(start.back())),
      fill(start.begin(), start.end() - 1);
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (nav_blast(l.kind)) continue;
      from[static_cast<size_t>(fill[static_cast<size_t>(l.to)]++)] = static_cast<int32_t>(a);
    }
  }
  std::vector<uint8_t> out = mark;
  std::vector<int32_t> queue;
  for (size_t n = 0; n < out.size(); n++)
    if (out[n]) queue.push_back(static_cast<int32_t>(n));
  for (size_t q = 0; q < queue.size(); q++) {
    const auto n = static_cast<size_t>(queue[q]);
    for (int32_t x = start[n]; x < start[n + 1]; x++) {
      const int32_t a = from[static_cast<size_t>(x)];
      if (out[static_cast<size_t>(a)]) continue;
      out[static_cast<size_t>(a)] = 1;
      queue.push_back(a);
    }
  }
  return out;
}

// Pockets: the nodes `outside` marks, grouped by the links among them either way (union-find);
// each node's group, -1 for the rest.
std::vector<int32_t> pockets_of(const NavGraph& g, const std::vector<uint8_t>& outside) {
  std::vector<int32_t> up(g.nodes.size());
  for (size_t n = 0; n < up.size(); n++) up[n] = static_cast<int32_t>(n);
  const auto root = [&](int32_t n) {
    while (up[static_cast<size_t>(n)] != n) {
      up[static_cast<size_t>(n)] = up[static_cast<size_t>(up[static_cast<size_t>(n)])];
      n = up[static_cast<size_t>(n)];
    }
    return n;
  };
  for (size_t a = 0; a < g.nodes.size(); a++) {
    if (!outside[a]) continue;
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const int32_t to = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)].to;
      if (!outside[static_cast<size_t>(to)]) continue;
      const int32_t ra = root(static_cast<int32_t>(a)), rb = root(to);
      if (ra != rb) up[static_cast<size_t>(ra < rb ? rb : ra)] = ra < rb ? ra : rb;
    }
  }
  std::vector<int32_t> group(g.nodes.size(), -1);
  for (size_t n = 0; n < group.size(); n++)
    if (outside[n]) group[n] = root(static_cast<int32_t>(n));
  return group;
}

// The floor nodes within `far` across of `p` (the columns round it): a floor node, not a swim
// node, by the grid.
template <class F>
void floor_near(const NavGraph& g, Vec3f p, float far, F&& each) {
  const auto span = static_cast<int32_t>(std::ceil(far / g.set.spacing));
  const auto ci = static_cast<int32_t>((p.x - g.lo.x) / g.set.spacing);
  const auto cj = static_cast<int32_t>((p.y - g.lo.y) / g.set.spacing);
  for (int32_t i = ci - span; i <= ci + span; i++) {
    if (i < 0 || i >= g.cols) continue;
    for (int32_t j = cj - span; j <= cj + span; j++) {
      if (j < 0 || j >= g.rows) continue;
      const size_t c =
          static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
      for (int32_t k = 0; k < g.col_n[c]; k++) each(g.col_first[c] + k);
    }
  }
}

}  // namespace

NavBridgeCounts nav_bridge_pockets(const MoveWorld& world, const MoveSettings& move, NavGraph& g,
                                   std::vector<uint8_t>& main, const NavBridgeSettings& set) {
  NavBridgeCounts out;
  if (main.size() != g.nodes.size()) return out;
  struct Pair {
    float d;
    int32_t from, to;
  };
  const auto avoided = [&](size_t n) { return n < set.avoid.size() && set.avoid[n] != 0; };
  // One way for a pocket: `inward` from the main part into it, else out of it into the main part.
  // True when a link was added to `extra`.
  const std::vector<uint8_t>* landing_back = nullptr;  // the nodes a rocket jump may land on
  const auto bridge = [&](const std::vector<int32_t>& group, int32_t pocket,
                          const std::vector<uint8_t>& land, bool inward, bool rocket,
                          std::vector<NavExtraLink>& extra) {
    const float up = rocket ? set.rocket_up : set.up;
    std::vector<Pair> pairs;
    for (size_t p = 0; p < g.nodes.size(); p++) {
      if (group[p] != pocket || g.nodes[p].swim || g.nodes[p].col < 0) continue;
      const Vec3f po = g.nodes[p].origin;
      floor_near(g, po, set.far, [&](int32_t m) {
        if (!land[static_cast<size_t>(m)] || g.nodes[static_cast<size_t>(m)].mover >= 0 ||
            avoided(static_cast<size_t>(m)))
          return;
        const Vec3f mo = g.nodes[static_cast<size_t>(m)].origin;
        const Vec3f from = inward ? mo : po, to = inward ? po : mo;
        if (to.z - from.z > up || from.z - to.z > set.down || across(from, to) > set.far) return;
        const Vec3f d = to - from;
        pairs.push_back({std::sqrt(dot(d, d)), inward ? m : static_cast<int32_t>(p),
                         inward ? static_cast<int32_t>(p) : m});
      });
    }
    // The nearest first (the node numbers break a tie).
    std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) {
      return a.d != b.d ? a.d < b.d : a.from != b.from ? a.from < b.from : a.to < b.to;
    });
    const auto lands_in = [&](Vec3f end) {
      const int32_t q = nav_nearest(g, end);
      if (q < 0) return -1;
      const bool ok =
          !avoided(static_cast<size_t>(q)) &&
          (inward ? group[static_cast<size_t>(q)] == pocket : land[static_cast<size_t>(q)]);
      const Vec3f o = g.nodes[static_cast<size_t>(q)].origin;
      const float dz = end.z - o.z;
      return ok && across(end, o) <= 24 && dz <= kStepHeight && dz >= -kStepHeight ? q : -1;
    };
    if (rocket) {
      // In tiers, each over the pairs: the flips that land on their target (the skilled jump,
      // placed by its pitch) from the full speed on the nearest pairs with the floor behind for
      // the run and the turn, then from half of it, then standing; then the shots at the feet
      // that do (the nearest pairs); failing all, the best landing of any (`attempt`'s score).
      NavExtraLink first;
      int best = -1;  // the score of `first`, -1: none landed
      // From `at`, by any link but a rocket jump, a node the pocket wants (always, with none
      // wanted).
      const auto leads_to_wanted = [&](int32_t at) {
        if (set.wanted.size() != g.nodes.size()) return true;
        std::vector<uint8_t> seen(g.nodes.size(), 0);
        std::vector<int32_t> queue{at};
        seen[static_cast<size_t>(at)] = 1;
        for (size_t q = 0; q < queue.size(); q++) {
          const size_t n = static_cast<size_t>(queue[q]);
          if (group[n] == pocket && set.wanted[n]) return true;
          for (int32_t k = 0; k < g.nodes[n].links; k++) {
            const NavLink& l =
                g.links[static_cast<size_t>(g.nodes[n].first_link) + static_cast<size_t>(k)];
            if (nav_blast(l.kind) || seen[static_cast<size_t>(l.to)]) continue;
            seen[static_cast<size_t>(l.to)] = 1;
            queue.push_back(l.to);
          }
        }
        return false;
      };
      const auto attempt = [&](size_t x, float share, float pitch, bool back) {
        const Vec3f from = g.nodes[static_cast<size_t>(pairs[x].from)].origin;
        const Vec3f to = g.nodes[static_cast<size_t>(pairs[x].to)].origin;
        const float speed = share * move.maxspeed;
        out.proofs++;
        RocketJumpSpec rj = set.rj;
        rj.back = back;
        (back ? rj.back_pitch : rj.pitch) = pitch;
        const NavProof pr = prove_rocket_jump(world, move, from, to, speed, g.set, rj);
        const int32_t at = pr.reached ? pairs[x].to : lands_in(pr.end);
        // Never onto a node with no way back out (a jumper there would be trapped).
        if (at < 0 || (landing_back && !(*landing_back)[static_cast<size_t>(at)])) return false;
        // On its target, and on the way to what the pocket holds: taken. Any other landing is
        // kept while it is the best yet: leading to what the pocket holds first, then on target
        // (a ledge with nothing on it may be the step to one a later round bridges on foot).
        const int score = (leads_to_wanted(at) ? 2 : 0) + (pr.reached ? 1 : 0);
        if (score > best) {
          best = score;
          first = {pairs[x].from, at,   NavKind::rocket, pr.time_s + set.rocket_cost_s, speed,
                   back,          pitch};
        }
        return score == 3;
      };
      // A running start needs the floor behind to run on, as a jump's does (a flip's the more
      // for its turn).
      const auto room = [&](size_t x, float share, bool back) {
        const Vec3f from = g.nodes[static_cast<size_t>(pairs[x].from)].origin;
        const Vec3f to = g.nodes[static_cast<size_t>(pairs[x].to)].origin;
        return share <= 0 || room_to_run_up(world, from, to,
                                            g.set.run_up + (back ? set.rj.turn_room * share : 0));
      };
      const auto keep = [&] {
        extra.push_back(first);
        out.by_rocket++;
        out.by_flip += first.back;
        return true;
      };
      for (const float share : {1.f, 0.5f, 0.f}) {
        int tried = 0;
        for (size_t x = 0; x < pairs.size() && tried < set.rocket_tries; x++) {
          if (!room(x, share, true)) continue;
          tried++;
          for (const float pitch : set.flip_pitches)
            if (attempt(x, share, pitch, true)) return keep();
        }
      }
      for (size_t x = 0; x < pairs.size() && static_cast<int>(x) < set.rocket_tries; x++)
        for (const float share : {1.f, 0.5f, 0.f})
          if (room(x, share, false) && attempt(x, share, set.rj.pitch, false)) return keep();
      return best >= 0 ? keep() : false;
    }
    for (size_t x = 0; x < pairs.size() && static_cast<int>(x) < set.tries; x++) {
      const Vec3f from = g.nodes[static_cast<size_t>(pairs[x].from)].origin;
      const Vec3f to = g.nodes[static_cast<size_t>(pairs[x].to)].origin;
      struct Way {
        NavKind kind;
        float share;
      };
      const Way ways[] = {{to.z < from.z - kStepHeight ? NavKind::drop : NavKind::walk, 0},
                          {NavKind::jump, 1},
                          {NavKind::jump, 0.75f},
                          {NavKind::jump, 0.5f},
                          {NavKind::jump, 0}};
      for (const Way& w : ways) {
        out.proofs++;
        const float speed = w.share * move.maxspeed;
        const NavProof pr = prove_link(
            world, move, from, to, w.kind == NavKind::drop ? NavKind::walk : w.kind, speed, g.set);
        int32_t at = pr.reached ? pairs[x].to : lands_in(pr.end);
        if (at < 0) continue;
        NavExtraLink l{pairs[x].from, at, w.kind,
                       pr.time_s + (speed == 0 && w.kind == NavKind::jump ? kStandingJump_s : 0),
                       speed};
        extra.push_back(l);
        return true;
      }
    }
    return false;
  };
  // Inward: every pocket the main part does not reach, rounds until none is added; rocket jumps
  // only once no other way adds a pocket (a pocket a later round reaches on foot is not jumped to).
  bool rockets_now = false;
  for (int round = 0; round < 12; round++) {
    std::vector<uint8_t> outside(g.nodes.size());
    for (size_t n = 0; n < outside.size(); n++) outside[n] = main[n] || avoided(n) ? 0 : 1;
    const std::vector<int32_t> group = pockets_of(g, outside);
    const std::vector<uint8_t> back_now = rockets_now ? reaching(g, main) : std::vector<uint8_t>{};
    std::vector<int32_t> size(g.nodes.size(), 0);
    for (const int32_t r : group)
      if (r >= 0) size[static_cast<size_t>(r)]++;
    std::vector<NavExtraLink> extra;
    for (size_t r = 0; r < size.size(); r++) {
      if (size[r] < set.least || group[r] != static_cast<int32_t>(r)) continue;
      if (round == 0) out.pockets++;
      landing_back = rockets_now ? &back_now : nullptr;
      if (rockets_now && !set.wanted.empty()) {
        bool worth = false;
        for (size_t n = 0; n < group.size() && n < set.wanted.size() && !worth; n++)
          worth = group[n] == static_cast<int32_t>(r) && set.wanted[n];
        if (!worth) continue;
      }
      if (bridge(group, static_cast<int32_t>(r), main, true, rockets_now, extra)) out.bridged_in++;
      if (rockets_now && !extra.empty()) break;  // one rocket jump a round, then on foot again
    }
    if (extra.empty()) {
      if (rockets_now || !set.rockets) break;
      rockets_now = true;
      continue;
    }
    rockets_now = false;
    nav_add_links(g, extra);
    grow_marks(g, main);
  }
  // Outward: the nodes the main part reaches that reach none of it back, in rounds. A pocket is a
  // group of stuck nodes joined by links either way, so a way out of its lower end leaves its upper
  // end stuck still (xship's landing bay, part of the one pocket with the decks it falls to); each
  // round reckons again what is stuck and bridges what is left, until a round adds nothing. A group
  // tried and not bridged is not tried again (`failed`, by its root).
  {
    // `out_from`: the core, and every node a rocket jump out starts from (`reaching` follows no
    // blast link, so without them a pocket bridged by a rocket stayed stuck and was bridged again
    // every round).
    std::vector<uint8_t> out_from = nav_core(g, main);
    std::vector<uint8_t> failed(g.nodes.size(), 0);
    for (int round = 0; round < 8; round++) {
      // Reckoned from the main part's core: every node of the main part reaches the main part
      // itself, a pit dropped into as well.
      const std::vector<uint8_t> back = reaching(g, out_from);
      std::vector<uint8_t> stuck(g.nodes.size());
      for (size_t n = 0; n < stuck.size(); n++)
        stuck[n] = main[n] && !back[n] && !avoided(n) ? 1 : 0;
      // `back` within the main part: the land a way out lands on.
      std::vector<uint8_t> land(g.nodes.size());
      for (size_t n = 0; n < land.size(); n++) land[n] = main[n] && back[n] ? 1 : 0;
      const std::vector<int32_t> group = pockets_of(g, stuck);
      std::vector<NavExtraLink> extra;
      // On foot first; a dry pit with no way up on foot, by a rocket jump out onto land with a way
      // back (xship's landing bay, 96 under the ledges round it: fallen into, he stood there to the
      // end of the map).
      landing_back = &land;
      for (size_t r = 0; r < group.size(); r++) {
        if (group[r] != static_cast<int32_t>(r) || failed[r]) continue;
        if (bridge(group, static_cast<int32_t>(r), land, false, false, extra) ||
            (set.rockets && bridge(group, static_cast<int32_t>(r), land, false, true, extra)))
          out.bridged_out++;
        else
          failed[r] = 1;
      }
      if (extra.empty()) break;
      for (const NavExtraLink& e : extra) out_from[static_cast<size_t>(e.from)] = 1;
      nav_add_links(g, extra);
    }
  }
  return out;
}

NavTrickCounts nav_add_tricks(const MoveWorld& world, const MoveSettings& move, NavGraph& g,
                              std::span<const NavTrick> tricks, std::span<const uint8_t> back,
                              const NavTrickSettings& set) {
  NavTrickCounts out;
  out.rocket_from.assign(tricks.size(), -1);
  out.grenade_from.assign(tricks.size(), -1);
  if (!back.empty() && back.size() != g.nodes.size()) return out;
  // Where a proof ended, as a node: the floor node under it (within 24 across and a step up or
  // down), within `land` of people's landing; -1 none.
  const auto landed = [&](Vec3f end, Vec3f people) {
    const int32_t q = nav_nearest(g, end);
    if (q < 0) return -1;
    const NavNode& n = g.nodes[static_cast<size_t>(q)];
    const float dz = end.z - n.origin.z, pz = n.origin.z - people.z;
    const bool under = across(end, n.origin) <= 24 && dz <= kStepHeight && dz >= -kStepHeight;
    const bool there = across(n.origin, people) <= set.land && pz <= 32 && pz >= -32;
    const bool out_again = back.empty() || back[static_cast<size_t>(q)];
    return under && there && out_again && !n.swim ? q : -1;
  };
  std::vector<NavExtraLink> extra;
  for (size_t t = 0; t < tricks.size(); t++) {
    const NavTrick& tr = tricks[t];
    // The takeoff nodes: the floor nodes within `near` of people's, nearest first.
    struct Near {
      float d;
      int32_t n;
    };
    std::vector<Near> starts;
    floor_near(g, tr.from, set.near, [&](int32_t n) {
      const NavNode& nd = g.nodes[static_cast<size_t>(n)];
      const Vec3f d = nd.origin - tr.from;
      const float dist = std::sqrt(dot(d, d));
      if (dist <= set.near && nd.mover < 0 && !nd.wet) starts.push_back({dist, n});
    });
    std::sort(starts.begin(), starts.end(),
              [](const Near& a, const Near& b) { return a.d != b.d ? a.d < b.d : a.n < b.n; });
    if (static_cast<int>(starts.size()) > set.takeoffs)
      starts.resize(static_cast<size_t>(set.takeoffs));
    const float run = tr.run < move.maxspeed ? tr.run : move.maxspeed;
    const float speeds[3] = {run, run * 0.75f, 0};
    const float offs[5] = {0, -8, 8, -16, 16};
    bool done = !set.rockets;
    for (size_t x = 0; x < starts.size() && !done; x++) {
      const Vec3f from = g.nodes[static_cast<size_t>(starts[x].n)].origin;
      for (const float speed : speeds) {
        if (done) break;
        const float share = speed / move.maxspeed;
        if (speed > 0 && !room_to_run_up(world, from, tr.to,
                                         g.set.run_up + (tr.back ? set.rj.turn_room * share : 0)))
          continue;
        for (const float off : offs) {
          RocketJumpSpec rj = set.rj;
          rj.back = tr.back;
          float pitch = tr.pitch + off;
          pitch = pitch < 10 ? 10 : pitch > 89 ? 89 : pitch;
          (tr.back ? rj.back_pitch : rj.pitch) = pitch;
          out.proofs++;
          const NavProof pr = prove_rocket_jump(world, move, from, tr.to, speed, g.set, rj);
          const int32_t at = pr.landed ? landed(pr.end, tr.to) : -1;
          if (at < 0 || at == starts[x].n) continue;
          NavExtraLink l{starts[x].n, at,   NavKind::rocket, pr.time_s + set.cost_s, speed,
                         tr.back,     pitch};
          l.level = tr.level;
          l.hot = tr.hot;
          extra.push_back(l);
          out.held++;
          out.flips += tr.back;
          out.rocket_from[t] = starts[x].n;
          done = true;
          break;
        }
      }
    }
    // The grenade jump: standing at the takeoff, each stand past the grenade in turn.
    done = !set.grenades;
    for (size_t x = 0; x < starts.size() && !done; x++)
      for (const float lead : set.leads) {
        out.proofs++;
        const Vec3f from = g.nodes[static_cast<size_t>(starts[x].n)].origin;
        const NavProof pr = prove_grenade_jump(world, move, from, tr.to, lead, g.set, set.gj);
        const int32_t at = pr.landed ? landed(pr.end, tr.to) : -1;
        if (at < 0 || at == starts[x].n) continue;
        NavExtraLink l{starts[x].n, at, NavKind::grenade, pr.time_s + set.cost_s};
        l.pitch = set.gj.pitch;
        l.lead = lead;
        extra.push_back(l);
        out.grenades++;
        out.grenade_from[t] = starts[x].n;
        done = true;
        break;
      }
    // The combo, for a trick people made as one and no rocket jump alone landed: the grenade jump
    // with a rocket under the feet on the jump.
    done = !set.combos || !tr.combo || out.rocket_from[t] >= 0;
    GrenadeJumpSpec cj = set.gj;
    cj.rocket_pitch = 89;
    for (size_t x = 0; x < starts.size() && !done; x++)
      for (const float lead : set.leads) {
        out.proofs++;
        const Vec3f from = g.nodes[static_cast<size_t>(starts[x].n)].origin;
        const NavProof pr = prove_grenade_jump(world, move, from, tr.to, lead, g.set, cj);
        const int32_t at = pr.landed ? landed(pr.end, tr.to) : -1;
        if (at < 0 || at == starts[x].n) continue;
        NavExtraLink l{starts[x].n, at, NavKind::grenade, pr.time_s + set.cost_s};
        l.pitch = set.gj.pitch;
        l.lead = lead;
        l.combo = true;
        l.level = tr.level > 1 ? tr.level : uint8_t{1};
        extra.push_back(l);
        out.combos++;
        done = true;
        break;
      }
  }
  nav_add_links(g, extra);
  return out;
}

void nav_room(NavGraph& g, int most) {
  const size_t n = g.nodes.size();
  g.room.assign(n, 0);
  std::vector<int32_t> queue;
  std::vector<uint8_t> done(n, 0);
  for (size_t a = 0; a < n; a++) {
    const NavNode& nd = g.nodes[a];
    if (nd.swim || nd.col < 0 || nd.wet) {
      done[a] = 1;  // no room: never strayed off the line there
      continue;
    }
    // Its walk links to the eight neighbouring columns, one a column.
    uint8_t seen = 0;
    for (int32_t k = 0; k < nd.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(nd.first_link) + static_cast<size_t>(k)];
      if (l.kind != NavKind::walk || l.mover >= 0) continue;
      const NavNode& to = g.nodes[static_cast<size_t>(l.to)];
      const int32_t di = to.col - nd.col, dj = to.row - nd.row;
      if (to.wet || di < -1 || di > 1 || dj < -1 || dj > 1 || (di == 0 && dj == 0)) continue;
      const int bit = (di + 1) * 3 + (dj + 1);
      seen = static_cast<uint8_t>(seen | (1u << (bit > 4 ? bit - 1 : bit)));
    }
    if (seen != 0xFF) {
      done[a] = 1;  // an edge: room 0
      queue.push_back(static_cast<int32_t>(a));
    }
  }
  // Breadth first from the edges over the walk links: a step further in, a step more room.
  for (size_t q = 0; q < queue.size(); q++) {
    const auto a = static_cast<size_t>(queue[q]);
    const NavNode& nd = g.nodes[a];
    for (int32_t k = 0; k < nd.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(nd.first_link) + static_cast<size_t>(k)];
      const auto b = static_cast<size_t>(l.to);
      if (l.kind != NavKind::walk || done[b]) continue;
      done[b] = 1;
      g.room[b] = static_cast<uint8_t>(g.room[a] + 1 < most ? g.room[a] + 1 : most);
      queue.push_back(l.to);
    }
  }
}

std::vector<uint8_t> nav_back(const NavGraph& g, const std::vector<uint8_t>& mark) {
  return reaching(g, mark);
}

std::vector<uint8_t> nav_core(const NavGraph& g, const std::vector<uint8_t>& mark) {
  // Kosaraju's two passes, without recursion: the finishing order of a walk forward over the
  // marked nodes, then each part gathered by a walk backward in its reverse.
  const size_t n_nodes = g.nodes.size();
  const auto marked = [&](size_t n) { return n < mark.size() && mark[n] != 0; };
  std::vector<int32_t> order;
  order.reserve(n_nodes);
  std::vector<uint8_t> seen(n_nodes, 0);
  std::vector<std::pair<int32_t, int32_t>> stack;  // node, next link
  for (size_t root = 0; root < n_nodes; root++) {
    if (seen[root] || !marked(root)) continue;
    seen[root] = 1;
    stack.push_back({static_cast<int32_t>(root), 0});
    while (!stack.empty()) {
      auto& [a, k] = stack.back();
      const NavNode& node = g.nodes[static_cast<size_t>(a)];
      if (k < node.links) {
        const NavLink& l = g.links[static_cast<size_t>(node.first_link) + static_cast<size_t>(k)];
        k++;
        const auto to = static_cast<size_t>(l.to);
        if (nav_blast(l.kind) || seen[to] || !marked(to)) continue;
        seen[to] = 1;
        stack.push_back({l.to, 0});
      } else {
        order.push_back(a);
        stack.pop_back();
      }
    }
  }
  std::vector<int32_t> start(n_nodes + 1, 0);
  for (const NavLink& l : g.links)
    if (!nav_blast(l.kind)) start[static_cast<size_t>(l.to) + 1]++;
  for (size_t n = 0; n < n_nodes; n++) start[n + 1] += start[n];
  std::vector<int32_t> from(static_cast<size_t>(start.back())),
      fill(start.begin(), start.end() - 1);
  for (size_t a = 0; a < n_nodes; a++) {
    const NavNode& node = g.nodes[a];
    for (int32_t k = 0; k < node.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(node.first_link) + static_cast<size_t>(k)];
      if (nav_blast(l.kind)) continue;
      from[static_cast<size_t>(fill[static_cast<size_t>(l.to)]++)] = static_cast<int32_t>(a);
    }
  }
  std::vector<int32_t> part(n_nodes, -1);
  int32_t best = -1, parts = 0;
  size_t best_n = 0;
  std::vector<int32_t> queue;
  for (size_t i = order.size(); i-- > 0;) {
    const auto root = static_cast<size_t>(order[i]);
    if (part[root] >= 0) continue;
    queue.assign(1, order[i]);
    part[root] = parts;
    for (size_t q = 0; q < queue.size(); q++) {
      const auto n = static_cast<size_t>(queue[q]);
      for (int32_t x = start[n]; x < start[n + 1]; x++) {
        const auto a = static_cast<size_t>(from[static_cast<size_t>(x)]);
        if (part[a] >= 0 || !marked(a)) continue;
        part[a] = parts;
        queue.push_back(static_cast<int32_t>(a));
      }
    }
    if (queue.size() > best_n) {
      best_n = queue.size();
      best = parts;
    }
    parts++;
  }
  std::vector<uint8_t> out(n_nodes, 0);
  for (size_t n = 0; n < n_nodes; n++) out[n] = best >= 0 && part[n] == best ? 1 : 0;
  return out;
}

}  // namespace ge::shooterbots
