// The running jump down over a pit of slime or lava, longer than any jump the nav's build tries
// (map_nav.hpp `nav_pit_jumps`). The build tries a jump as far as a level one goes
// (`NavSettings::reach`); one that comes down lower flies on, and a campaign puts its way on across
// just such a pit: e2m5's ledge over the slime, its only way to the buttons that raise the stair.
// And the jumps into a pocket that come down between two of its nodes (`nav_pocket_jumps`): the
// Laboratory's two alcoves over its slime, a switch in each, 130 units off the bridge.
//
// ge:summary Long running jumps down over slime or lava, for the ways no other link makes short
// ge:keywords nav_pit_jumps nav_pocket_jumps long-jump jump-down pit slime lava over-harm run-up
// ge:keywords e2m5 ledge campaign
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "shooter/hull.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

// A jump's price over its flight is the settings' `harm_jump_s`, what every other jump over harm
// costs: cheaper, two of these were his way off boss1's plate where a small hop beside the lava,
// priced in full, leads off it.
constexpr float kFurthest = 304;     // the longest jump tried, units across
constexpr float kLeastDrop = 24;     // its landing at least this much lower, units
constexpr float kMostDrop = 224;     // and no more (a longer fall hurts)
constexpr float kPitSide = 48;       // it starts with the pit this near, units across
constexpr float kRunUp = 48;         // level floor behind its start for the run, units
constexpr float kLongWay_s = 6;      // the way round takes this much longer than the jump, s
constexpr float kGraze = 16;         // a run at a jump is this far off its line, units
constexpr float kLandsBy = 24;       // `nav_pocket_jumps`: down this near its node, units across
constexpr float kLandsUp = 2;        // and on the node's own floor
constexpr float kSlower = 0.9f;      // it lands so at this share of the full run too
constexpr float kPocketLeast = 96;   // the shortest tried, units across
constexpr float kPocketUp = 32;      // its landing at most this much higher, units
constexpr size_t kPocketTries = 12;  // the nearest this many tried from one brink
constexpr int kMostRoutes = 600;     // the pairs a way round is searched for, at most

struct PitJump {
  int32_t from = -1, to = -1;
  float across = 0;
};

// Whether `at` has level floor behind it for a run toward `to`.
bool runs_up(const MoveWorld& world, sh::Vec3f at, sh::Vec3f to) {
  const float dx = at.x - to.x, dy = at.y - to.y;
  const float d = std::sqrt(dx * dx + dy * dy);
  if (d <= 0) return false;
  const sh::Vec3f back{at.x + dx / d * kRunUp, at.y + dy / d * kRunUp, at.z};
  const sh::HullTrace way = sh::player_trace(world, at, back);
  if (way.startsolid || way.fraction < 1) return false;
  return sh::player_trace(world, back, {back.x, back.y, back.z - 4}).fraction < 1;
}

// Whether a jump run at from `kGraze` beside its line, on either side, still lands: one that does
// not squeezes past a corner, and no one runs at it dead on every time (e2m5's jump over the slime,
// its line 8 units off a wall's corner: stopped by it in the air, and down into the slime).
bool room_beside(const MoveWorld& world, const sh::MoveSettings& move, const NavSettings& set,
                 sh::Vec3f from, sh::Vec3f to) {
  const float dx = to.x - from.x, dy = to.y - from.y;
  const float d = std::sqrt(dx * dx + dy * dy);
  for (const float side : {kGraze, -kGraze}) {
    const sh::Vec3f off{from.x - dy / d * side, from.y + dx / d * side, from.z};
    if (!prove_link(world, move, off, to, NavKind::jump, move.maxspeed, set).reached) return false;
  }
  return true;
}

// Whether the running jump from `from` toward `to` at `speed` comes down on `to`'s own floor near
// enough to walk the rest: between two nodes, where the build's proof (a flight that ends on the
// node itself) calls it a miss.
bool lands_by(const MoveWorld& world, const sh::MoveSettings& move, const NavSettings& set,
              sh::Vec3f from, sh::Vec3f to, float speed) {
  const NavProof pr = prove_link(world, move, from, to, NavKind::jump, speed, set);
  if (pr.reached) return true;
  const float dx = pr.end.x - to.x, dy = pr.end.y - to.y, dz = pr.end.z - to.z;
  if (dx * dx + dy * dy > kLandsBy * kLandsBy || dz > kLandsUp || dz < -kLandsUp) return false;
  if (sh::player_trace(world, pr.end, {pr.end.x, pr.end.y, pr.end.z - 2}).fraction >= 1)
    return false;
  return prove_link(world, move, pr.end, to, NavKind::walk, move.maxspeed, set).reached;
}

// The floors, dry and no mover's, with a floor in harm beside and under them.
std::vector<size_t> brinks(const NavGraph& g, std::span<const uint8_t> harm, size_t floors) {
  std::vector<size_t> pit, out;
  for (size_t n = 0; n < floors && n < harm.size(); n++)
    if (harm[n]) pit.push_back(n);
  for (size_t a = 0; a < floors && !pit.empty(); a++) {
    if (g.nodes[a].mover >= 0 || (a < harm.size() && harm[a])) continue;
    const sh::Vec3f o = g.nodes[a].origin;
    if (std::any_of(pit.begin(), pit.end(), [&](size_t p) {
          const sh::Vec3f d = g.nodes[p].origin - o;
          return d.z < -kLeastDrop && d.x * d.x + d.y * d.y < kPitSide * kPitSide;
        }))
      out.push_back(a);
  }
  return out;
}

}  // namespace

int64_t nav_pocket_jumps(const MoveWorld& world, const sh::MoveSettings& move,
                         const NavSettings& set, std::span<const uint8_t> harm, NavGraph& g) {
  const size_t floors = g.swim_first >= 0 ? static_cast<size_t>(g.swim_first) : g.nodes.size();
  const std::vector<size_t> edge = brinks(g, harm, floors);
  ai::Search search;
  int64_t made = 0;
  for (const size_t a : edge) {
    const sh::Vec3f from = g.nodes[a].origin;
    std::vector<PitJump> tries;
    for (const size_t b : edge) {
      const sh::Vec3f d = g.nodes[b].origin - from;
      const float across = std::sqrt(d.x * d.x + d.y * d.y);
      if (across >= kPocketLeast && across <= set.reach && d.z <= kPocketUp && d.z >= -kMostDrop)
        tries.push_back({static_cast<int32_t>(a), static_cast<int32_t>(b), across});
    }
    if (tries.empty()) continue;
    nav_reach(g, static_cast<int32_t>(a), search);
    std::erase_if(tries, [&](const PitJump& t) {
      return search.reached(t.to) &&
             search.cost(t.to) <
                 static_cast<double>(t.across / move.maxspeed + set.harm_jump_s + kLongWay_s);
    });
    std::sort(tries.begin(), tries.end(), [](const PitJump& x, const PitJump& y) {
      return x.across != y.across ? x.across < y.across : x.to < y.to;
    });
    if (tries.size() > kPocketTries) tries.resize(kPocketTries);
    for (const PitJump& t : tries) {
      const sh::Vec3f to = g.nodes[static_cast<size_t>(t.to)].origin;
      if (!runs_up(world, from, to) || !lands_by(world, move, set, from, to, move.maxspeed) ||
          !lands_by(world, move, set, from, to, move.maxspeed * kSlower))
        continue;
      NavExtraLink link{t.from, t.to, NavKind::jump, t.across / move.maxspeed + set.harm_jump_s,
                        move.maxspeed};
      link.deadly = true;
      nav_add_links(g, std::span(&link, 1));
      made++;
      break;
    }
  }
  return made;
}

int64_t nav_pit_jumps(const MoveWorld& world, const sh::MoveSettings& move, const NavSettings& set,
                      std::span<const uint8_t> harm, NavGraph& g) {
  const size_t floors = g.swim_first >= 0 ? static_cast<size_t>(g.swim_first) : g.nodes.size();
  const auto dry = [&](size_t n) { return g.nodes[n].mover < 0 && (n >= harm.size() || !harm[n]); };
  std::vector<size_t> pit;
  for (size_t n = 0; n < floors && n < harm.size(); n++)
    if (harm[n]) pit.push_back(n);
  if (pit.empty()) return 0;
  std::vector<PitJump> tries;
  for (size_t a = 0; a < floors; a++) {
    if (!dry(a)) continue;
    const sh::Vec3f o = g.nodes[a].origin;
    bool beside = false;
    for (const size_t p : pit) {
      const sh::Vec3f d = g.nodes[p].origin - o;
      beside = beside || (d.z < -kLeastDrop && d.x * d.x + d.y * d.y < kPitSide * kPitSide);
    }
    if (!beside) continue;
    for (size_t b = 0; b < floors; b++) {
      const sh::Vec3f d = g.nodes[b].origin - o;
      const float across = std::sqrt(d.x * d.x + d.y * d.y);
      if (across <= set.reach || across > kFurthest || d.z > -kLeastDrop || d.z < -kMostDrop ||
          !dry(b))
        continue;
      tries.push_back({static_cast<int32_t>(a), static_cast<int32_t>(b), across});
    }
  }
  // The shortest first: the surest of the jumps over one pit, and once it is a link the way round
  // the others would save is short.
  std::sort(tries.begin(), tries.end(), [](const PitJump& x, const PitJump& y) {
    if (x.across != y.across) return x.across < y.across;
    return x.from != y.from ? x.from < y.from : x.to < y.to;
  });
  ai::Search search;
  int64_t made = 0;
  int routes = 0;
  // The jumps with room beside their line first; one that squeezes by only where none has it.
  for (const bool roomy : {true, false}) {
    for (const PitJump& t : tries) {
      const sh::Vec3f from = g.nodes[static_cast<size_t>(t.from)].origin;
      const sh::Vec3f to = g.nodes[static_cast<size_t>(t.to)].origin;
      if (!runs_up(world, from, to)) continue;
      const NavProof pr = prove_link(world, move, from, to, NavKind::jump, move.maxspeed, set);
      if (!pr.reached || (roomy && !room_beside(world, move, set, from, to))) continue;
      if (++routes > kMostRoutes) return made;
      const NavRoute round = nav_route(g, t.from, t.to, search);
      if (!round.nodes.empty() && round.time_s < pr.time_s + set.harm_jump_s + kLongWay_s) continue;
      NavExtraLink link{t.from, t.to, NavKind::jump, pr.time_s + set.harm_jump_s, move.maxspeed};
      link.deadly = true;
      nav_add_links(g, std::span(&link, 1));
      made++;
    }
  }
  return made;
}

}  // namespace ge::shooterbots
