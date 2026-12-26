// The navigation graph's build: the floor columns, the candidates, the proofs through player_move,
// the movers' tags; the nearest node, the route over ai::Search, the reach and the hash.
//
// ge:summary The nav graph's build, proofs, route, nearest node, reach and hash
// ge:keywords nav build_nav prove_link nav_route nav_nearest nav_reach floor-column
// ge:keywords gap candidate edge detour fnv
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#include "shooterbots/nav.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <span>
#include <utility>

#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/parallel.hpp"
#include "shooter/slide.hpp"
#include "shooterbots/nav_columns.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kCarRim = 9;       // how wide a car's rim is taken to be, units
constexpr float kStepHeight = 18;  // the move climbs a step this high without a jump
constexpr float kArriveUp = 2;     // a proof arrives within this up or down, units
constexpr float kStall_s = 0.25f;  // a proof getting no nearer for this long is refused
constexpr float kNearestUp = 64;   // nav_nearest's reach up and down, units
// A ridden mover's top node is the nearest only within this far across, units: with no floor node
// round him, a fall through space's open shaft took the dish's top 2700 away at his height for
// his place, and the route from it steered him off the ledge he was falling onto.
constexpr float kNearestTopAcross = 256;
constexpr float kNearestFlood = 64, kNearestFloodUp = 40;  // of risen water's top, units
constexpr int32_t kSwimUnder = 2;  // and a swimmer's swim node looked for this many cells down
constexpr float kGapUp = 24;  // a floor this near the straight line between two nodes bridges it
// A jump may land this short of its target on the target's floor (a stair's tread), units.
constexpr float kLandShort = 24;
constexpr float kStandingJump_s = 0.4f;  // a standing jump's link costs this much more, s
constexpr float kJumpUp = 64;      // the most a jump link is tried upward, units (the apex is 45.6)
constexpr float kUpAcross = 2.5f;  // a jump up is tried only this many columns across
constexpr float kJumpShares[3] = {1, 0.5f, 0.25f};  // a jump's speeds, of maxspeed
constexpr double kDetour = 1.5;  // a walk this many times a straight run's time needs no jump
constexpr double kDetourSlack_s = 0.25;
constexpr float kRunUpStep = 8;     // (`one_leap`) a run-up is over a floor this far up or down
constexpr double kChained_s = 0.4;  // (`one_leap`) a jump on that walk counts for this much more
constexpr float kTreadStep = 4;  // a tread's search between two columns samples this often, units
constexpr float kTreadUp = 4;    // a tread stands this far off both columns' floors, units

float across(Vec3f a, Vec3f b) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  return root_of(dx * dx + dy * dy);
}

// The view's yaw at `to` from `from`, degrees.
float yaw_at(Vec3f from, Vec3f to) {
  const double r =
      core::libm::atan2(static_cast<double>(to.y - from.y), static_cast<double>(to.x - from.x));
  return static_cast<float>(r * (180.0 / core::kPi));
}

bool boxes_meet(Vec3f alo, Vec3f ahi, Vec3f blo, Vec3f bhi) {
  return alo.x <= bhi.x && alo.y <= bhi.y && alo.z <= bhi.z && blo.x <= ahi.x && blo.y <= ahi.y &&
         blo.z <= ahi.z;
}

int32_t mover_at(std::span<const NavMover> movers, Vec3f lo, Vec3f hi) {
  for (const NavMover& m : movers)
    if (!moving_platform(m) && boxes_meet(lo, hi, m.absmin, m.absmax)) return m.ent;
  return -1;
}

// The mover holding a node standing at `p`: a ridden one only under the node's own origin (a
// player beside a plat is not on it), any other wherever its box meets the player's.
int32_t mover_holding(std::span<const NavMover> movers, Vec3f p) {
  for (const NavMover& m : movers) {
    if (moving_platform(m)) continue;  // its top nodes are its own (build_nav's TRAINS)
    if (ridden(m)) {
      if (p.x > m.absmin.x && p.x < m.absmax.x && p.y > m.absmin.y && p.y < m.absmax.y &&
          p.z + kPlayerMins.z <= m.absmax.z + 1 && p.z + kPlayerMaxs.z >= m.absmin.z)
        return m.ent;
    } else if (boxes_meet(p + kPlayerMins, p + kPlayerMaxs, m.absmin, m.absmax)) {
      return m.ent;
    }
  }
  return -1;
}

// Whether an elevator's buttons send it a floor at a time from stop `k` to stop `j`.
bool sent_all_the_way(const NavMover& m, size_t k, size_t j) {
  const bool up = j > k;
  for (size_t at = k; at != j; at = up ? at + 1 : at - 1)
    if (std::none_of(m.calls.begin(), m.calls.end(), [&](const NavMover::Call& c) {
          return c.stop == static_cast<int32_t>(at) && c.up == up;
        }))
      return false;
  return true;
}

}  // namespace

const char* nav_kind_name(NavKind k) {
  switch (k) {
    case NavKind::walk:
      return "walk";
    case NavKind::drop:
      return "drop";
    case NavKind::jump:
      return "jump";
    case NavKind::ride:
      return "ride";
    case NavKind::swim:
      return "swim";
    case NavKind::rocket:
      return "rocket";
    case NavKind::grenade:
      return "grenade";
    case NavKind::script:
      return "script";
  }
  return "?";
}

Solid mover_solid(const NavMover& m, Vec3f origin) {
  if (m.tracer != nullptr)
    return brushes_solid(*m.tracer, m.brush_model, origin, m.absmin - m.rest,
                         m.absmax - m.rest + Vec3f{0, 0, m.rim});
  Solid s;
  s.kind = SolidKind::brush;
  s.origin = origin;
  if (m.model == nullptr) return s;
  s.point_hull = m.model->hulls[0];
  s.clip_hull = m.model->hulls[1];
  s.mins = m.model->mins;
  s.maxs = m.model->maxs;
  return s;
}

void map_world(const BrushModel& map, MoveWorld& world) {
  world.count = 1;
  Solid& s = world.solids[0];
  s = Solid{};
  s.kind = SolidKind::brush;
  s.point_hull = map.hulls[0];
  s.clip_hull = map.hulls[1];
  s.mins = map.mins;
  s.maxs = map.maxs;
}

NavProof prove_link(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                    NavKind kind, float speed, const NavSettings& set, std::vector<Vec3f>* path) {
  NavProof p;
  MoveState s;
  s.origin = from;
  s.maxspeed = move.maxspeed;
  float yaw = yaw_at(from, to);
  if (kind == NavKind::jump) {
    Vec3f dir{to.x - from.x, to.y - from.y, 0};
    normalize(dir);
    s.velocity = dir * speed;
  }
  const bool jump = kind == NavKind::jump;
  const float step_s = static_cast<float>(set.msec) * 0.001f;
  const float floor_z = (from.z < to.z ? from.z : to.z) - kArriveUp;
  float best = across(from, to);
  float best_s = 0;
  bool landed = false;     // a jump down on the target's floor, walking the rest
  bool over = false;       // passed over the target in the air
  bool come_down = false;  // and down again on its floor beyond it, to walk back
  p.lo = from + kPlayerMins;
  p.hi = from + kPlayerMaxs;
  if (path) path->push_back(from);
  for (int i = 0;; i++) {
    const float t = static_cast<float>(i + 1) * step_s;
    if (across(s.origin, to) > 0.01f) yaw = yaw_at(s.origin, to);
    MoveCmd c;
    c.msec = static_cast<uint8_t>(set.msec);
    c.angles = {0, yaw, 0};
    c.forward = static_cast<int16_t>(move.maxspeed);
    c.buttons = jump && i == 0 ? kButtonJump : 0;
    player_move(s, c, move, world);
    p.commands++;
    if (path) path->push_back(s.origin);
    // No run to jump off waist-deep: the button swims him up there (e2m3's pool floor, a "jump" 215
    // across off it he turned circles in the water before for minutes).
    if (jump && speed > 0 && i == 0 && s.waterlevel >= 2) return p;
    const Vec3f blo = s.origin + kPlayerMins, bhi = s.origin + kPlayerMaxs;
    for (int a = 0; a < 3; a++) {
      if (blo[a] < p.lo[a]) p.lo[a] = blo[a];
      if (bhi[a] > p.hi[a]) p.hi[a] = bhi[a];
    }
    p.end = s.origin;
    p.time_s = t;
    const float h = across(s.origin, to);
    const float dz = s.origin.z - to.z;
    const bool grounded = s.ground >= 0;
    if (grounded && h <= set.arrive && dz <= kArriveUp && dz >= -kArriveUp) {
      p.reached = true;
      return p;
    }
    // Walked down a ramp (base1's east stair, 28 degrees): the move leaves the ground on a slope
    // that steep and comes down again further on, so he can pass over the target in the air. Down
    // on the slope past it, no lower than the slope's run, he is there.
    // Off the slope's crest (e3m1's ramp down from the yard) he passes over it higher than that,
    // a few units over the slope: a step over it counts.
    if (!jump && !grounded && h <= set.arrive && dz <= kStepHeight && dz >= -kArriveUp) over = true;
    if (grounded && s.origin.z < floor_z) {
      // Or down within the target's own column, a step under it: a ramp's foot, steeper than its
      // run there (e4m5's, the only way out of its gold key's room).
      p.reached = over && (dz >= -h || (h <= set.arrive && dz >= -kStepHeight));
      return p;  // fell below both ends: missed, unless down the slope past it
    }
    if (jump && grounded && !landed) {
      // A standing jump landed on the target's own floor just short of it (a stair's tread): the
      // rest is walked, the stall rule holding the walk. Anything else did not leave the ground,
      // or fell short (a moving jump is one flight, unless `one_leap` asks for the longest).
      if ((speed > 0 && !set.one_leap) || i == 0 || dz > kArriveUp ||
          dz < -(speed > 0 ? kRunUpStep : kArriveUp) || h > kLandShort)
        return p;
      landed = true;
    }
    if (t >= set.limit_s) return p;
    // Off a step he runs on over the node one step down and lands past it on its own floor
    // (hangar1's stair, 54 units on): the walk back is measured from where he landed.
    if (over && grounded && !come_down) {
      come_down = true;
      best = h;
      best_s = t;
    }
    // Getting no nearer counts only on the ground: a player in the air overshoots and comes back.
    if (h < best - 0.5f || !grounded) {
      if (h < best) best = h;
      best_s = t;
    } else if (t - best_s > kStall_s) {
      return p;
    }
  }
}

NavProof prove_head_jump(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                         float speed, const NavSettings& set) {
  MoveWorld w = world;
  if (w.count >= kMaxSolids) return {};
  Solid& mate = w.solids[w.count++];
  mate = Solid{};
  mate.kind = SolidKind::box;
  mate.origin = from;
  mate.mins = kPlayerMins;
  mate.maxs = kPlayerMaxs;
  // His box's top, and a 32nd over it (an origin exactly on a plane starts in it).
  const Vec3f top{from.x, from.y, from.z + (kPlayerMaxs.z - kPlayerMins.z) + 0.03125f};
  return prove_link(w, move, top, to, NavKind::jump, speed, set);
}

void build_nav(const MoveWorld& world, std::span<const NavMover> movers, const MoveSettings& move,
               const NavSettings& set, NavGraph& g) {
  g = NavGraph{};
  g.set = set;
  g.move = move;
  const Solid& w = world.solids[0];
  g.lo = w.mins;
  g.hi = w.maxs;
  g.cols = static_cast<int32_t>((g.hi.x - g.lo.x) / set.spacing);
  g.rows = static_cast<int32_t>((g.hi.y - g.lo.y) / set.spacing);
  const size_t ncol = static_cast<size_t>(g.cols) * static_cast<size_t>(g.rows);
  g.col_first.assign(ncol, 0);
  g.col_n.assign(ncol, 0);

  // Every node's (or grid column's) work on the calling thread and the pool's, node a on thread a %
  // workers (the nodes of a room cost alike, so neighbours are spread over the threads). `body(a,
  // scratch)` writes only what belongs to node a. A brush map's tracer keeps scratch of its own
  // (its stack and stamps), so each thread traces `on`, the world with tracers of its own: copies
  // of the map's, the same answers.
  const size_t workers = ge::core::default_workers();
  auto each_node_parallel = [&](size_t count, auto&& body) {
    ge::core::parallel_bands(workers, workers, [&](size_t lo, size_t hi) {
      ai::Search scratch;
      MoveWorld on = world;
      std::vector<ge::brush::BrushTracer> own;
      own.reserve(static_cast<size_t>(on.count));
      for (int i = 0; i < on.count; i++)
        if (on.solids[i].tracer != nullptr) {
          own.push_back(*on.solids[i].tracer);
          on.solids[i].tracer = &own.back();
        }
      for (size_t k = lo; k < hi; k++)
        for (size_t a = k; a < count && !nav_stopped(set); a += workers) body(a, scratch, on);
    });
  };

  // The nodes, column by column: each column's floors first, then the TREADS between columns
  // (below), then laid out in column order, top first.
  const float top = g.hi.z - kPlayerMaxs.z - 1;
  const float bottom = g.lo.z;
  std::vector<std::pair<size_t, Vec3f>> pockets;  // (column, floor): the pockets
  std::vector<Vec3f> floors;
  std::vector<std::vector<Vec3f>> col_floors(ncol);
  NavVoid unsealed;  // floors in the rock of a map whose player hull is open outside its rooms
  auto col_of = [&](int32_t i, int32_t j) {
    return static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
  };
  // The scans side by side; what they found sifted in column order (`unsealed` learns as it goes).
  std::vector<std::vector<Vec3f>> col_pockets(ncol);
  each_node_parallel(ncol, [&](size_t c, ai::Search&, const MoveWorld& on) {
    const size_t i = c / static_cast<size_t>(g.rows), j = c % static_cast<size_t>(g.rows);
    const float x = g.lo.x + set.spacing * (static_cast<float>(i) + 0.5f);
    const float y = g.lo.y + set.spacing * (static_cast<float>(j) + 0.5f);
    column_floors(on, x, y, top, bottom, col_floors[c], set.pockets ? &col_pockets[c] : nullptr);
  });
  for (size_t c = 0; c < ncol && !nav_stopped(set); c++) {
    std::erase_if(col_floors[c], [&](Vec3f f) { return nav_floor_in_void(world, f, unsealed); });
    for (const Vec3f p : col_pockets[c])
      if (!nav_floor_in_void(world, p, unsealed)) pockets.push_back({c, p});
    g.counts.columns++;
  }
  if (nav_stopped(set)) return;
  // The squeezes (below) fill in what lies between two pockets of one corridor; without them the
  // pockets stand a column apart themselves.
  nav_merge_pockets(world, g.cols, g.rows, pockets, col_floors,
                    set.squeeze ? 0 : 0.75f * set.spacing);
  // TREADS: a stair's tread narrower than the grid falls between two columns' samples, and the
  // nav sees the stair as one riser too high to jump. Between two neighbouring columns' floors
  // more than a step and at most two jumps apart in height, the floor is sampled every
  // kTreadStep along the line; a floor strictly between their heights is a tread, and a node
  // stands at the middle of its run (in the column that holds it) unless one stands there.
  if (set.treads) {
    const std::vector<std::vector<Vec3f>> grid = col_floors;
    std::vector<Vec3f> tread;
    auto known = [&](Vec3f p) {
      const int32_t i = static_cast<int32_t>((p.x - g.lo.x) / set.spacing);
      const int32_t j = static_cast<int32_t>((p.y - g.lo.y) / set.spacing);
      for (int32_t di = -1; di <= 1; di++)
        for (int32_t dj = -1; dj <= 1; dj++) {
          if (i + di < 0 || j + dj < 0 || i + di >= g.cols || j + dj >= g.rows) continue;
          for (const Vec3f& f : col_floors[col_of(i + di, j + dj)])
            if (f.z - p.z <= kTreadUp && p.z - f.z <= kTreadUp &&
                across(f, p) < set.spacing * 0.75f)
              return true;
        }
      return false;
    };
    // The straight neighbours first over the whole grid, then the diagonals: a tread found on a
    // diagonal stands off the stair's middle, where its own links snag the walls.
    constexpr int32_t kHalf[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
    for (int pass = 0; pass < 2; pass++)
      for (int32_t i = 0; i < g.cols; i++)
        for (int32_t j = 0; j < g.rows; j++)
          for (int q = pass * 2; q < pass * 2 + 2; q++) {
            const int32_t(&d)[2] = kHalf[q];
            const int32_t i2 = i + d[0], j2 = j + d[1];
            if (i2 < 0 || j2 < 0 || i2 >= g.cols || j2 >= g.rows) continue;
            for (const Vec3f& a : grid[col_of(i, j)])
              for (const Vec3f& b : grid[col_of(i2, j2)]) {
                const float lo = a.z < b.z ? a.z : b.z, hi = a.z < b.z ? b.z : a.z;
                if (hi - lo <= kStepHeight || hi - lo > 2 * kJumpUp) continue;
                const int steps = static_cast<int>(across(a, b) / kTreadStep);
                float run_z = 0;
                int run_first = -1, run_last = -1;
                auto close_run = [&]() {
                  if (run_first < 0) return;
                  const float f =
                      (static_cast<float>(run_first + run_last) * 0.5f) / static_cast<float>(steps);
                  const Vec3f at{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, run_z};
                  // The tread's own floor under its middle (a sample's height, traced there).
                  column_floors(world, at.x, at.y, hi + 1, lo - 1, tread);
                  for (const Vec3f& t : tread) {
                    if (t.z - run_z > 1 || run_z - t.z > 1 || known(t)) continue;
                    const int32_t ti = static_cast<int32_t>((t.x - g.lo.x) / set.spacing);
                    const int32_t tj = static_cast<int32_t>((t.y - g.lo.y) / set.spacing);
                    if (ti < 0 || tj < 0 || ti >= g.cols || tj >= g.rows) break;
                    col_floors[col_of(ti, tj)].push_back(t);
                    g.counts.treads++;
                    break;
                  }
                  run_first = -1;
                };
                for (int k = 1; k < steps; k++) {
                  const float f = static_cast<float>(k) / static_cast<float>(steps);
                  // From just over the higher floor down to just under the lower: the floors
                  // between them under the box at this point.
                  column_floors(world, a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, hi + 1, lo - 1,
                                floors);
                  bool found = false;
                  for (const Vec3f& t : floors) {
                    if (t.z <= lo + kTreadUp || t.z >= hi - kTreadUp) continue;
                    if (run_first >= 0 && (t.z - run_z > 1 || run_z - t.z > 1)) close_run();
                    if (run_first < 0) {
                      run_first = k;
                      run_z = t.z;
                    }
                    run_last = k;
                    found = true;
                    break;
                  }
                  if (!found) close_run();
                }
                close_run();
              }
          }
  }
  if (set.squeeze) g.counts.squeezes = nav_add_squeezes(world, g, col_floors);
  for (int32_t i = 0; i < g.cols; i++)
    for (int32_t j = 0; j < g.rows; j++) {
      std::vector<Vec3f>& fl = col_floors[col_of(i, j)];
      // Top first (a tread joins its column's floors at its height; stable for equal heights).
      std::stable_sort(fl.begin(), fl.end(), [](Vec3f p, Vec3f q) { return p.z > q.z; });
      const size_t c = col_of(i, j);
      g.col_first[c] = static_cast<int32_t>(g.nodes.size());
      g.col_n[c] = static_cast<int32_t>(fl.size());
      for (const Vec3f& f : fl) {
        NavNode n;
        n.origin = f;
        n.col = i;
        n.row = j;
        n.mover = mover_holding(movers, f);
        g.nodes.push_back(n);
      }
    }

  // Whether a column at (x, y) holds a floor within kGapUp of height z.
  auto floor_near = [&](float x, float y, float z) {
    const int32_t i = static_cast<int32_t>((x - g.lo.x) / set.spacing);
    const int32_t j = static_cast<int32_t>((y - g.lo.y) / set.spacing);
    if (i < 0 || j < 0 || i >= g.cols || j >= g.rows) return false;
    const size_t c = static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
    for (int32_t k = 0; k < g.col_n[c]; k++) {
      const float dz =
          g.nodes[static_cast<size_t>(g.col_first[c]) + static_cast<size_t>(k)].origin.z - z;
      if (dz <= kGapUp && dz >= -kGapUp) return true;
    }
    return false;
  };
  // A column between a and b with no floor near the height of either, open at the higher one: a
  // gap (a ledge stepped down from is no gap, its foot at the lower end's height; nor is a wall).
  auto gap_between = [&](const MoveWorld& on, Vec3f a, Vec3f b) {
    const float d = across(a, b);
    const int steps = static_cast<int>(d / (set.spacing * 0.5f));
    for (int k = 1; k < steps; k++) {
      const float f = static_cast<float>(k) / static_cast<float>(steps);
      const float x = a.x + (b.x - a.x) * f, y = a.y + (b.y - a.y) * f;
      if (!floor_near(x, y, a.z) && !floor_near(x, y, b.z) &&
          box_free(on, {x, y, a.z > b.z ? a.z : b.z}))
        return true;
    }
    return false;
  };

  // An EDGE node: a neighbouring column without a floor near its height (a ledge's lip, a pit's
  // rim, a wall's foot). Gap jumps are tried only from an edge to an edge.
  std::vector<uint8_t> edge(g.nodes.size(), 0);
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t di = -1; di <= 1 && !edge[a]; di++)
      for (int32_t dj = -1; dj <= 1 && !edge[a]; dj++)
        if ((di != 0 || dj != 0) &&
            !floor_near(n.origin.x + set.spacing * static_cast<float>(di),
                        n.origin.y + set.spacing * static_cast<float>(dj), n.origin.z))
          edge[a] = 1;
  }

  // One candidate's tries, in order, until one reaches; the link kept, or the refusal counted.
  struct Try {
    NavKind kind;
    float speed;
  };
  // A candidate's proof as a value, so the build can prove candidates side by side (each one a
  // pure function of the map and the two nodes) and then take them in the serial order: the
  // graph and its counts come out the same bits for any number of threads.
  struct Proven {
    NavLink link{};
    bool kept = false;
    int32_t proofs = 0, no_run_up = 0;
    int64_t commands = 0;
  };
  auto prove_value = [&](const MoveWorld& on, size_t a, int32_t b, const Try* tries, int n,
                         const NavSettings& by) {
    Proven p;
    const Vec3f from = g.nodes[a].origin, to = g.nodes[static_cast<size_t>(b)].origin;
    for (int q = 0; q < n; q++) {
      const NavProof pr = prove_link(on, move, from, to, tries[q].kind, tries[q].speed, by);
      p.proofs++;
      p.commands += pr.commands;
      if (!pr.reached) continue;
      if (tries[q].kind == NavKind::jump && tries[q].speed > kHopRun &&
          !room_to_run_up(on, from, to, set.run_up, set.one_leap ? kRunUpStep : 0)) {
        p.no_run_up++;
        continue;
      }
      NavKind kind = tries[q].kind;
      if (kind == NavKind::walk && to.z < from.z - kStepHeight) kind = NavKind::drop;
      // A standing jump is the way of last resort: harder on a person's hands than a run's.
      const float cost = kind == NavKind::jump && tries[q].speed <= kHopRun ? kStandingJump_s : 0;
      p.link = {b, kind, pr.time_s + cost, mover_at(movers, pr.lo, pr.hi), tries[q].speed};
      p.kept = true;
      return p;
    }
    return p;
  };
  // One candidate's tries, in order, until one reaches; the link kept, or the refusal counted.
  auto take = [&](const Proven& p, std::vector<NavLink>& out) {
    g.counts.proofs += p.proofs;
    g.counts.commands += p.commands;
    g.counts.no_run_up += p.no_run_up;
    if (!p.kept) {
      g.counts.refused++;
      return;
    }
    out.push_back(p.link);
    g.counts.by_kind[static_cast<int>(p.link.kind)]++;
  };
  auto prove_in = [&](const MoveWorld& on, size_t a, int32_t b, const Try* tries, int n,
                      std::vector<NavLink>& out) {
    take(prove_value(on, a, b, tries, n, set), out);
  };
  auto prove = [&](size_t a, int32_t b, const Try* tries, int n, std::vector<NavLink>& out) {
    prove_in(world, a, b, tries, n, out);
  };
  Try jumps[std::size(kJumpShares)];
  int njumps = 0;
  for (const float share : kJumpShares) jumps[njumps++] = {NavKind::jump, move.maxspeed * share};
  const Try walk{NavKind::walk, 0};

  // Every node's links, by node until they are laid out flat.
  std::vector<std::vector<NavLink>> out(g.nodes.size());
  auto each_column = [&](const NavNode& na, int32_t span, auto&& fn) {
    for (int32_t i = na.col - span; i <= na.col + span; i++) {
      if (i < 0 || i >= g.cols) continue;
      for (int32_t j = na.row - span; j <= na.row + span; j++) {
        if (j < 0 || j >= g.rows) continue;
        const size_t c =
            static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
        for (int32_t k = 0; k < g.col_n[c]; k++) fn(i, j, g.col_first[c] + k);
      }
    }
  };

  // PASS 1: the neighbours, walked (or jumped onto when higher than a step). Proven side by side,
  // then taken in node order.
  std::vector<std::vector<Proven>> proven(g.nodes.size());
  each_node_parallel(g.nodes.size(), [&](size_t a, ai::Search&, const MoveWorld& on) {
    const NavNode& na = g.nodes[a];
    each_column(na, 1, [&](int32_t, int32_t, int32_t b) {
      if (static_cast<size_t>(b) == a) return;
      const NavNode& nb = g.nodes[static_cast<size_t>(b)];
      const float rise = nb.origin.z - na.origin.z;
      if (rise > kJumpUp) return;
      Try tries[2 + std::size(jumps)];
      int n = 0;
      tries[n++] = walk;
      if (rise > kStepHeight) {
        for (int q = 0; q < njumps; q++) tries[n++] = jumps[q];
        tries[n++] = {NavKind::jump, 0};  // a standing jump: a stair's tread has no run-up
      } else if (set.hops && rise >= -kStepHeight && gap_between(on, na.origin, nb.origin)) {
        tries[n++] = {NavKind::jump, kHopRun};
      }
      proven[a].push_back(prove_value(on, a, b, tries, n, set));
    });
  });
  for (size_t a = 0; a < g.nodes.size(); a++)
    for (const Proven& p : proven[a]) take(p, out[a]);

  // PASS 2: further jumps, only to a node the walks of pass 1 do not reach in about the time a
  // straight run would take (kDetour of it): onto something higher than a step within
  // kUpAcross columns, or across a gap from an edge to an edge. Node a's search sees the jumps
  // kept for the nodes before it, so the candidates are found in node order; but a search over
  // pass 1's links alone reaches less, so the candidates it finds are every one the ordered walk
  // can find, in the same order: those are proven side by side first, and the ordered walk takes
  // its own from them.
  const int32_t span = static_cast<int32_t>(set.reach / set.spacing) + 1;
  const double limit = kDetour * set.reach / move.maxspeed + kDetourSlack_s;
  auto walk_from = [&](size_t a, ai::Search& walked) {
    walked.reset(g.nodes.size());
    walked.seed(static_cast<int32_t>(a));
    walked.run(
        [&](int32_t n) {
          for (const NavLink& l : out[static_cast<size_t>(n)]) {
            const double chained = set.one_leap && l.kind == NavKind::jump ? kChained_s : 0;
            const double cost = walked.cost(n) + l.time_s + chained;
            if (cost <= limit && walked.improves(l.to, cost)) walked.reach(l.to, cost, n);
          }
        },
        [](int32_t) { return false; });
  };
  auto candidates = [&](const MoveWorld& on, size_t a, const ai::Search& walked, auto&& fn) {
    const NavNode& na = g.nodes[a];
    each_column(na, span, [&](int32_t i, int32_t j, int32_t b) {
      if (static_cast<size_t>(b) == a) return;
      if (i - na.col <= 1 && na.col - i <= 1 && j - na.row <= 1 && na.row - j <= 1) return;
      const Vec3f to = g.nodes[static_cast<size_t>(b)].origin;
      const float d = across(na.origin, to);
      const float rise = to.z - na.origin.z;
      if (d > set.reach || rise > kJumpUp) return;
      if (walked.reached(b) && walked.cost(b) <= kDetour * d / move.maxspeed + kDetourSlack_s)
        return;
      const bool up = rise > kStepHeight && d <= set.spacing * kUpAcross;
      if (!up && (!edge[a] || !edge[static_cast<size_t>(b)] || !gap_between(on, na.origin, to)))
        return;
      fn(b);
    });
  };
  std::vector<std::vector<std::pair<int32_t, Proven>>> ahead(g.nodes.size());
  each_node_parallel(g.nodes.size(), [&](size_t a, ai::Search& walked, const MoveWorld& on) {
    walk_from(a, walked);
    candidates(on, a, walked, [&](int32_t b) {
      ahead[a].emplace_back(b, prove_value(on, a, b, jumps, njumps, set));
    });
  });
  ai::Search walked(g.nodes.size());
  for (size_t a = 0; a < g.nodes.size() && !nav_stopped(set); a++) {
    walk_from(a, walked);
    size_t next = 0;  // the ordered candidates are a subsequence of those proven ahead
    candidates(world, a, walked, [&](int32_t b) {
      while (next < ahead[a].size() && ahead[a][next].first != b) next++;
      if (next < ahead[a].size()) {
        take(ahead[a][next++].second, out[a]);
      } else {
        prove(a, b, jumps, njumps, out[a]);  // never: kept so a mistake costs time, not links
      }
    });
  }

  if (nav_stopped(set)) return;

  // RIDES: each ridden mover placed at the far end of its travel, the columns it held at rest
  // traced again for the floor on its top, a ride up to each, and the ways off it proven there.
  g.movers.assign(movers.begin(), movers.end());
  constexpr int32_t kTopGap = 2;  // columns a top's nodes look across a gap round it
  // (`lift_leaps`) A lift that stands free in a room, its top a step off nothing (e4m8's block
  // before the side galleries): what it lifts him for lies a run's jump away.
  constexpr float kLeapUnder = 80;   // a landing this far under the top at most,
  constexpr float kLeapOver = 40;    // this far over the floor the lift rests on at least,
  constexpr float kLeapReach = 200;  // and this far across from the rim at most, units
  constexpr float kLeapHang = 4;   // his middle past the rim as he leaves it, his feet on it still
  constexpr float kLeapWalk = 80;  // the top's own nodes this near are joined to that take-off
  constexpr float kLeapLand = 20;  // down this near the node it aims at: the rest is walked
  constexpr float kLeapRim = 40;   // off the lift's own rim, units
  constexpr size_t kLeaps = 24;    // the nearest this many that prove are kept off a top,
  constexpr size_t kLeapTries = 240;  // of the nearest this many tried
  // Whether `b` is a floor the lift is there for: up at its top, out of a jump's reach from below.
  // The posts at the lift's own corners are no such floor (that block's stand as high as its top).
  const auto lifted_to = [&](const NavMover& m, const NavNode& na, const NavNode& nb) {
    if (nb.origin.x > m.absmin.x - kLeapRim && nb.origin.x < m.absmax.x + kLeapRim &&
        nb.origin.y > m.absmin.y - kLeapRim && nb.origin.y < m.absmax.y + kLeapRim)
      return false;
    const float rise = nb.origin.z - na.origin.z;
    return nb.mover != m.ent && nb.ride < 0 && !nb.wet && rise <= kStepHeight &&
           rise >= -kLeapUnder && nb.origin.z > na.origin.z - m.travel.z + kLeapOver;
  };
  const auto off_reaches = [&](const NavMover& m, size_t rest) {
    for (size_t a = rest; a < g.nodes.size(); a++)
      for (const NavLink& l : out[a])
        if (lifted_to(m, g.nodes[a], g.nodes[static_cast<size_t>(l.to)])) return true;
    return false;
  };
  // Each such floor near enough is jumped to from the rim, on the line from the top's middle out to
  // it (his run-up is across the top), a node of its own there when the leap is proven.
  const auto leaps_off = [&](const NavMover& m, const MoveWorld& there, size_t rest) {
    const size_t tops = g.nodes.size();
    if (tops == rest) return;
    NavSettings near = set;
    near.arrive = kLeapLand;
    const Vec3f mid = (m.absmin + m.absmax) * 0.5f;
    const Vec3f half = (m.absmax - m.absmin) * 0.5f;
    const auto rim_to = [&](Vec3f b) {
      const Vec3f d = b - mid;
      const float rx = std::fabs(d.x) / (half.x + kLeapHang);
      const float ry = std::fabs(d.y) / (half.y + kLeapHang);
      const float share = 1 / std::max({rx, ry, 1.0f});
      return Vec3f{mid.x + d.x * share, mid.y + d.y * share, g.nodes[rest].origin.z};
    };
    std::vector<std::pair<float, int32_t>> to;
    for (size_t b = 0; b < rest; b++) {
      const float d = across(rim_to(g.nodes[b].origin), g.nodes[b].origin);
      if (d <= kLeapReach && lifted_to(m, g.nodes[rest], g.nodes[b]))
        to.push_back({d, static_cast<int32_t>(b)});
    }
    std::sort(to.begin(), to.end());
    size_t kept = 0;
    for (size_t k = 0; k < to.size() && k < kLeapTries && kept < kLeaps; k++) {
      NavNode r = g.nodes[rest];
      r.origin = rim_to(g.nodes[static_cast<size_t>(to[k].second)].origin);
      const auto ri = static_cast<int32_t>(g.nodes.size());
      g.nodes.push_back(r);
      edge.push_back(0);
      out.emplace_back();
      take(prove_value(there, static_cast<size_t>(ri), to[k].second, jumps, njumps, near),
           out.back());
      if (out.back().empty()) {
        g.nodes.pop_back();
        edge.pop_back();
        out.pop_back();
        continue;
      }
      kept++;
      for (size_t a = rest; a < tops; a++) {
        if (across(g.nodes[a].origin, r.origin) > kLeapWalk) continue;
        prove_in(there, a, ri, &walk, 1, out[a]);
        prove_in(there, static_cast<size_t>(ri), static_cast<int32_t>(a), &walk, 1, out.back());
      }
    }
  };
  for (const NavMover& m : movers) {
    if (!ridden(m) || moving_platform(m)) continue;
    MoveWorld there = world;
    if (there.count >= kMaxSolids) continue;
    there.solids[there.count++] = mover_solid(m, m.rest + m.travel);
    const size_t rest = g.nodes.size();
    for (size_t a = 0; a < rest; a++) {
      const NavNode& na = g.nodes[a];
      if (na.mover != m.ent) continue;
      if (ride_under(movers, m, na.origin)) continue;
      float x = na.origin.x, y = na.origin.y;
      if (!ride_column(g, m, rest, x, y)) continue;
      // The mover's top in this column: the highest floor above a step and below its travel's
      // reach plus the player's height (a ceiling's own floor above is not it).
      const float above = na.origin.z + m.travel.z + (kPlayerMaxs.z - kPlayerMins.z);
      const Vec3f* on = nullptr;
      const auto top_there = [&] {
        column_floors(there, x, y, top, bottom, floors);
        for (const Vec3f& f : floors)
          if (f.z > na.origin.z + kStepHeight && f.z <= above && (on == nullptr || f.z > on->z))
            on = &f;
      };
      top_there();
      // Flush with the floor beside it, his box a hair over the lift's edge: up there that hair is
      // in the shaft's wall (e3m4's last lift, over a pit too deep to step into: no other way on
      // to it was found, and none up). Ridden a little further in.
      if (on == nullptr && ride_inward(m, x, y)) top_there();
      if (on == nullptr) continue;
      // The floor over it reaches in there: his head meets it and sends the lift down again
      // (e1m4's, wider than the hole it rises through: up and down in it for the rest of the map).
      if (player_trace(world, {x, y, na.origin.z + 1}, {x, y, on->z}).fraction < 1) continue;
      NavNode t;
      t.origin = *on;
      t.col = na.col;
      t.row = na.row;
      t.mover = m.ent;
      t.ride = m.ent;
      const int32_t ti = static_cast<int32_t>(g.nodes.size());
      g.nodes.push_back(t);
      edge.push_back(0);
      out.emplace_back();
      out[a].push_back({ti, NavKind::ride, m.ride_s, m.ent, 0});
      g.counts.by_kind[static_cast<int>(NavKind::ride)]++;
      // Off the top: to the nodes beside it that the mover does not hold.
      const Vec3f tz = t.origin;
      each_column(t, 1, [&](int32_t, int32_t, int32_t b) {
        const NavNode& nb = g.nodes[static_cast<size_t>(b)];
        if (nb.mover == m.ent) return;
        const float rise = nb.origin.z - tz.z;
        if (rise > kJumpUp) return;
        Try tries[1 + std::size(jumps)];
        int n = 0;
        tries[n++] = walk;
        if (rise > kStepHeight)
          for (int q = 0; q < njumps; q++) tries[n++] = jumps[q];
        prove_in(there, static_cast<size_t>(ti), b, tries, n, out[static_cast<size_t>(ti)]);
      });
    }
    // A top that stops a stride short of the floors beside it (e4m7's hall, sixteen units off its
    // ledges: he stood on it at the top with nowhere to go): across the gap, on foot (a box wider
    // than it never falls in) or jumped.
    bool off = false;
    for (size_t a = rest; a < g.nodes.size(); a++) off = off || !out[a].empty();
    for (size_t a = rest; !off && a < g.nodes.size(); a++) {
      const NavNode na = g.nodes[a];
      each_column(na, kTopGap, [&](int32_t, int32_t, int32_t b) {
        const NavNode& nb = g.nodes[static_cast<size_t>(b)];
        const float rise = nb.origin.z - na.origin.z;
        if (nb.mover == m.ent || rise > kStepHeight || rise < -kStepHeight) return;
        Try tries[1 + std::size(jumps)];
        int n = 0;
        tries[n++] = walk;
        for (int q = 0; q < njumps; q++) tries[n++] = jumps[q];
        prove_in(there, a, b, tries, n, out[a]);
      });
    }
    // One that stands at its top until a button calls it down (`sinks`) is walked onto there: its
    // button may be in the wall over it (jail1's way out: planned to from the hall beside it by the
    // drop down its shaft and the ride up, a way that is shut while it stands there).
    for (size_t a = rest; m.sinks && a < g.nodes.size(); a++) {
      const NavNode na = g.nodes[a];
      each_column(na, kTopGap, [&](int32_t, int32_t, int32_t b) {
        const NavNode& nb = g.nodes[static_cast<size_t>(b)];
        const float rise = na.origin.z - nb.origin.z;
        if (nb.mover == m.ent || rise > kStepHeight || rise < -kStepHeight) return;
        prove_in(there, static_cast<size_t>(b), static_cast<int32_t>(a), &walk, 1,
                 out[static_cast<size_t>(b)]);
      });
    }
    // Across the top: from each top node to its neighbours there, so one in a wide top's middle
    // (a cage's floor, base3's, its every neighbour on the mover too) walks to an edge and off.
    for (size_t a = rest; a < g.nodes.size(); a++)
      for (size_t b = rest; b < g.nodes.size(); b++) {
        const NavNode &na = g.nodes[a], &nb = g.nodes[b];
        if (a == b || na.col - nb.col > 1 || nb.col - na.col > 1 || na.row - nb.row > 1 ||
            nb.row - na.row > 1)
          continue;
        Try tries[1] = {walk};
        prove_in(there, a, static_cast<int32_t>(b), tries, 1, out[a]);
      }
    if (set.lift_leaps && !off_reaches(m, rest)) leaps_off(m, there, rest);
  }

  // How many columns from a moving platform's top node a jump across a gap on or off it reaches,
  // the run-up it needs (a short ledge's), and how near a node of its top a jump onto it lands.
  constexpr int32_t kDockSpan = 3;
  constexpr float kDockRunUp = 16, kDockLand = 24, kStoneDrop = 160;  // jumped off a stone down to
  constexpr float kElevatorPress_s = 3;  // an elevator's button pressed and its 2 s lock-out
  constexpr float kDockRisk_s = 2;  // its price over a walk on: a miss is a fall (into lava there)
  // MOVING PLATFORMS: each placed at every stop in turn; the columns over its top there traced
  // for its floor, a node on each where the player's whole box stands on it, walked or jumped
  // onto from the nodes beside it and off to them (links kept for that stop: the pilot waits for
  // the platform to be there), and a ride from each to the same spot on its top at every other
  // stop (its run round the track and the waits on the way).
  for (NavMover& m : g.movers) nav_pass_floors(m, g.nodes);
  for (const NavMover& m : g.movers) {
    if (!moving_platform(m)) continue;
    const size_t ns = m.stops.size();
    std::vector<std::vector<std::pair<Vec3f, int32_t>>> tops(ns);  // (spot on its top, node)
    std::vector<char> docked(ns, 0);  // a stop some floor walks on at (else a stepping stone)
    for (size_t k = 0; k < ns; k++) {
      MoveWorld there = world;
      if (there.count >= kMaxSolids) break;
      there.solids[there.count++] = mover_solid(m, m.stops[k]);
      const Vec3f shift = m.stops[k] - m.rest;
      const Vec3f lo = m.absmin + shift, hi = m.absmax + shift;
      const int32_t i0 = static_cast<int32_t>((lo.x - g.lo.x) / set.spacing);
      const int32_t i1 = static_cast<int32_t>((hi.x - g.lo.x) / set.spacing);
      const int32_t j0 = static_cast<int32_t>((lo.y - g.lo.y) / set.spacing);
      const int32_t j1 = static_cast<int32_t>((hi.y - g.lo.y) / set.spacing);
      // Along a side so narrow that no column fits on it (fact1's plates, as wide as he is), the
      // middle of the top is stood on. A car's rim takes some of it (mine4's ore carts).
      const float inside = kPlayerMaxs.x + (m.rim > 0 ? kCarRim : 0);
      const auto middle = [&](float lo_at, float a0, float a1, int32_t c0, int32_t c1) {
        for (int32_t c = c0; c <= c1; c++) {
          const float at = lo_at + set.spacing * (static_cast<float>(c) + 0.5f);
          if (at - a0 >= inside && a1 - at >= inside) return int32_t{-1};
        }
        if (a1 - a0 < 2 * kPlayerMaxs.x) return int32_t{-1};
        return static_cast<int32_t>(((a0 + a1) * 0.5f - lo_at) / set.spacing);
      };
      const int32_t mid_i = middle(g.lo.x, lo.x, hi.x, i0, i1);
      const int32_t mid_j = middle(g.lo.y, lo.y, hi.y, j0, j1);
      // A node on its top at column (i, j), and the steps on and off beside it at this stop:
      // whether there are any.
      const auto stood_on = [&](Vec3f on, int32_t i, int32_t j) {
        NavNode t;
        t.origin = on;
        t.col = i;
        t.row = j;
        t.mover = m.ent;
        t.ride = m.ent;
        t.stop = static_cast<int32_t>(k);
        const int32_t ti = static_cast<int32_t>(g.nodes.size());
        g.nodes.push_back(t);
        edge.push_back(0);
        out.emplace_back();
        tops[k].push_back({t.origin - m.stops[k], ti});
        bool steps = false;
        // On and off beside it, with the platform at this stop.
        each_column(t, 1, [&](int32_t, int32_t, int32_t b) {
          const NavNode& nb = g.nodes[static_cast<size_t>(b)];
          if (nb.mover == m.ent) return;
          for (int dir = 0; dir < 2; dir++) {
            const size_t from = dir == 0 ? static_cast<size_t>(b) : static_cast<size_t>(ti);
            const int32_t to = dir == 0 ? ti : b;
            const float rise = g.nodes[static_cast<size_t>(to)].origin.z - g.nodes[from].origin.z;
            if (rise > kJumpUp) continue;
            Try tries[1 + std::size(jumps)];
            int n = 0;
            tries[n++] = walk;
            if (rise > kStepHeight)
              for (int q = 0; q < njumps; q++) tries[n++] = jumps[q];
            const size_t before = out[from].size();
            prove_in(there, from, to, tries, n, out[from]);
            if (out[from].size() > before) {
              out[from].back().mover = m.ent;
              out[from].back().stop = static_cast<int32_t>(k);
              out[from].back().time_s += passing_s(m, k);
              docked[k] |= out[from].back().kind == NavKind::walk;
              steps = true;
            }
          }
        });
        return steps;
      };
      for (int32_t i = i0; i <= i1; i++)
        for (int32_t j = j0; j <= j1; j++) {
          if (i < 0 || j < 0 || i >= g.cols || j >= g.rows) continue;
          const float x = i == mid_i ? (lo.x + hi.x) * 0.5f
                                     : g.lo.x + set.spacing * (static_cast<float>(i) + 0.5f);
          const float y = j == mid_j ? (lo.y + hi.y) * 0.5f
                                     : g.lo.y + set.spacing * (static_cast<float>(j) + 0.5f);
          if ((i != mid_i && (x - lo.x < kPlayerMaxs.x || hi.x - x < kPlayerMaxs.x)) ||
              (j != mid_j && (y - lo.y < kPlayerMaxs.y || hi.y - y < kPlayerMaxs.y)))
            continue;
          const float stand = hi.z - kPlayerMins.z;  // a player standing on its top
          const Vec3f* on = nullptr;
          // A top that fills its shaft from wall to wall is stood on a hair to a side of the
          // middle.
          for (const float aside : {0.0f, -1.0f, 1.0f}) {
            if (on != nullptr || (aside != 0 && i != mid_i && j != mid_j)) break;
            column_floors(there, i == mid_i ? x + aside : x, j == mid_j ? y + aside : y, top,
                          bottom, floors);
            for (const Vec3f& f : floors)
              if (f.z >= stand - 2 && f.z <= stand + 2) on = &f;
          }
          if (on != nullptr) stood_on(*on, i, j);
        }
      // A frame with a hole through its middle, as wide as he is, holds nobody on any column.
      // One with no floor beside it leads nowhere: borne up there he took it for the place he
      // stands at, with no way on (fact2's car, run up under its shaft's roof).
      Vec3f on;
      if (tops[k].empty() && nav_frame_spot(there, lo, hi, on) &&
          !stood_on(on, static_cast<int32_t>((on.x - g.lo.x) / set.spacing),
                    static_cast<int32_t>((on.y - g.lo.y) / set.spacing))) {
        g.nodes.pop_back();
        edge.pop_back();
        out.pop_back();
        tops[k].pop_back();
      }
    }
    // Across a gap at each stop: a running jump off its top to a floor a few columns off that
    // nothing else reaches, and back onto its top, landing anywhere on it (boss1's ferries over
    // lava to the two buttons' ledges: each ledge stands 72 units off the ferry's end, its one node
    // three columns from the ferry's last). A stepping stone's (r1m2's raft in lava) twice as far.
    for (size_t k = 0; k < ns; k++) {
      MoveWorld there = world;
      if (there.count >= kMaxSolids) break;
      there.solids[there.count++] = mover_solid(m, m.stops[k]);
      const Vec3f shift = m.stops[k] - m.rest;
      const Vec3f lo = m.absmin + shift, hi = m.absmax + shift;
      const float stand = hi.z - kPlayerMins.z;
      const int32_t reach = docked[k] ? kDockSpan : 2 * kDockSpan;
      // The top's node nearest where a jump came down on it, or -1 when it came down elsewhere.
      const auto landed_on = [&](Vec3f end) {
        if (end.z < stand - 2 || end.z > stand + 2 || end.x < lo.x || end.x > hi.x ||
            end.y < lo.y || end.y > hi.y)
          return int32_t{-1};
        int32_t best = -1;
        float best_d = kDockLand * kDockLand;
        for (const auto& [spot, c] : tops[k]) {
          const Vec3f d = g.nodes[static_cast<size_t>(c)].origin - end;
          const float dd = d.x * d.x + d.y * d.y;
          if (dd < best_d) {
            best_d = dd;
            best = c;
          }
        }
        return best;
      };
      for (const auto& [spot, ti] : tops[k]) {
        const NavNode t = g.nodes[static_cast<size_t>(ti)];
        each_column(t, reach, [&](int32_t ci, int32_t cj, int32_t b) {
          if (ci >= t.col - 1 && ci <= t.col + 1 && cj >= t.row - 1 && cj <= t.row + 1) return;
          const NavNode& nb = g.nodes[static_cast<size_t>(b)];
          // (`lift_leaps`) Up onto a ledge a jump gets onto too (e4m4's raft, 25 under the shore
          // the silver key is on).
          if (nb.mover >= 0 ||
              nb.origin.z - t.origin.z > (set.lift_leaps ? kJumpUp : kStepHeight) ||
              t.origin.z - nb.origin.z > (docked[k] ? kStepHeight : kStoneDrop))
            return;
          // Walked across where the floor it docks at keeps its top's nodes in (boss1's ferry
          // slides out from under the floor's edge: the top's first node under that edge, the
          // walk on stood on the floor and never reached it). Jumped only to and from a floor no
          // other way reaches (a ledge the platform alone serves): a jump onto it from the floor
          // it docks at, flown faster than proven, carried a bot past its end into the lava.
          bool island = true;
          for (const NavLink& l : out[static_cast<size_t>(b)])
            island = island && g.nodes[static_cast<size_t>(l.to)].mover == m.ent;
          for (int dir = 0; dir < 2; dir++) {
            const size_t from = dir == 0 ? static_cast<size_t>(b) : static_cast<size_t>(ti);
            const Vec3f a0 = g.nodes[from].origin;
            const Vec3f to = dir == 0 ? t.origin : nb.origin;
            for (int q = -1; q < (island || !docked[k] ? njumps : 0); q++) {
              const bool walking = q < 0;
              const float speed = walking ? 0.f : jumps[q].speed;
              const NavProof pr = prove_link(there, move, a0, to,
                                             walking ? NavKind::walk : NavKind::jump, speed, set);
              g.counts.proofs++;
              g.counts.commands += pr.commands;
              const int32_t land = pr.reached             ? (dir == 0 ? ti : b)
                                   : dir == 0 && !walking ? landed_on(pr.end)
                                                          : -1;
              if (land < 0 || (!walking && !room_to_run_up(there, a0, to, kDockRunUp))) continue;
              bool have = false;
              for (const NavLink& l : out[from]) have = have || l.to == land;
              if (have) break;
              NavLink l;
              l.to = land;
              l.kind = walking ? NavKind::walk : NavKind::jump;
              l.time_s = pr.time_s + (walking ? 0.f : kDockRisk_s) + passing_s(m, k);
              l.speed = speed;
              l.mover = m.ent;
              l.stop = static_cast<int32_t>(k);
              out[from].push_back(l);
              g.counts.by_kind[static_cast<int>(l.kind)]++;
              break;
            }
          }
        });
      }
    }
    // Across its top at each stop: its nodes walked between (the platform there).
    for (size_t k = 0; k < ns; k++) {
      MoveWorld there = world;
      if (there.count >= kMaxSolids) break;
      there.solids[there.count++] = mover_solid(m, m.stops[k]);
      for (const auto& [spot, a] : tops[k])
        for (const auto& [spot2, b] : tops[k]) {
          if (a == b) continue;
          const Vec3f d = spot2 - spot;
          if (d.x * d.x + d.y * d.y > 2.1f * set.spacing * set.spacing) continue;  // neighbours
          const size_t before = out[static_cast<size_t>(a)].size();
          prove_in(there, static_cast<size_t>(a), b, &walk, 1, out[static_cast<size_t>(a)]);
          if (out[static_cast<size_t>(a)].size() > before) {
            out[static_cast<size_t>(a)].back().mover = m.ent;
            out[static_cast<size_t>(a)].back().stop = static_cast<int32_t>(k);
          }
        }
    }
    // The rides: from a spot at one stop to the same spot at each other, round the track, or to the
    // top's node nearest it where the columns fall elsewhere on the top there (e2m4's trains stop
    // 40 and 272 units on: with the same spot alone their ring was in two parts, never ridden).
    std::vector<float> leg(ns);  // the run from stop k to the next, and its wait there, s
    for (size_t k = 0; k < ns; k++) {
      const Vec3f d = m.stops[(k + 1) % ns] - m.stops[k];
      leg[k] = root_of(dot(d, d)) / (m.speed > 0 ? m.speed : 100.f) +
               ((k + 1) % ns < m.stop_wait_s.size() ? m.stop_wait_s[(k + 1) % ns] : 0.f);
    }
    for (size_t k = 0; k < ns; k++)
      for (const auto& [spot, a] : tops[k]) {
        float run = 0;
        for (size_t step = 1; step < ns; step++) {
          run += leg[(k + step - 1) % ns];
          const size_t j = (k + step) % ns;
          // An elevator goes straight to the floor, a press and its lock-out at each floor on the
          // way (it moves a floor a press, and takes no press for a while after each stop).
          const float floors_on = static_cast<float>(j > k ? j - k : k - j);
          const Vec3f dz = m.stops[j] - m.stops[k];
          const float lift_s =
              root_of(dot(dz, dz)) / (m.speed > 0 ? m.speed : 150.f) + floors_on * kElevatorPress_s;
          const float ride_s = elevator(m) ? lift_s : run;
          // Only where a button beside its top sends it on at every floor of the way: one with a
          // button at its top alone goes down and stays there (ware1's: he stood on it at the
          // bottom to the end of the map).
          if (elevator(m) && !sent_all_the_way(m, k, j)) continue;
          int32_t b = -1;
          float best_d = kDockLand * kDockLand;
          for (const auto& [spot2, c] : tops[j]) {
            const Vec3f d = spot2 - spot;
            if (dot(d, d) >= best_d) continue;
            best_d = dot(d, d);
            b = c;
          }
          if (b >= 0) {
            NavLink l;
            l.to = b;
            l.kind = NavKind::ride;
            l.time_s = ride_s;
            l.mover = m.ent;
            l.stop = static_cast<int32_t>(j);
            out[static_cast<size_t>(a)].push_back(l);
            g.counts.by_kind[static_cast<int>(NavKind::ride)]++;
          }
        }
      }
  }

  for (size_t a = 0; a < g.nodes.size(); a++) {
    g.nodes[a].first_link = static_cast<int32_t>(g.links.size());
    g.nodes[a].links = static_cast<int32_t>(out[a].size());
    g.links.insert(g.links.end(), out[a].begin(), out[a].end());
  }
}

// A node with no links at all (a corner cell cut off from the rest) is taken as the nearest only
// when no node with a way out of it is this much nearer, squared units (64 units).
constexpr float kDeadNode = 64 * 64;

int32_t nav_nearest(const NavGraph& g, Vec3f p) {
  if ((g.cols == 0 || g.rows == 0) && g.swim_first < 0 && g.flood_first < 0) return -1;
  const int32_t ci = static_cast<int32_t>((p.x - g.lo.x) / g.set.spacing);
  const int32_t cj = static_cast<int32_t>((p.y - g.lo.y) / g.set.spacing);
  int32_t best = -1;
  float best_d = 0;
  for (int32_t i = ci - 1; i <= ci + 1 && g.set.spacing > 0; i++) {
    if (i < 0 || i >= g.cols) continue;
    for (int32_t j = cj - 1; j <= cj + 1; j++) {
      if (j < 0 || j >= g.rows) continue;
      const size_t c =
          static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
      for (int32_t k = 0; k < g.col_n[c]; k++) {
        const int32_t n = g.col_first[c] + k;
        const Vec3f d = g.nodes[static_cast<size_t>(n)].origin - p;
        if (d.z > kNearestUp || d.z < -kNearestUp) continue;
        const float dd = dot(d, d) + (g.nodes[static_cast<size_t>(n)].links > 0 ? 0 : kDeadNode);
        if (best < 0 || dd < best_d) {
          best = n;
          best_d = dd;
        }
      }
    }
  }
  // A ridden mover's top nodes come after the columns' (build_nav), the swim nodes after them.
  const size_t tops =
      g.col_n.empty() ? g.nodes.size() : static_cast<size_t>(g.col_first.back() + g.col_n.back());
  const size_t tops_end = g.swim_first >= 0 ? static_cast<size_t>(g.swim_first) : g.nodes.size();
  for (size_t n = tops; n < tops_end; n++) {
    const Vec3f d = g.nodes[n].origin - p;
    if (d.z > kNearestUp || d.z < -kNearestUp) continue;
    if (d.x * d.x + d.y * d.y > kNearestTopAcross * kNearestTopAcross) continue;
    const float dd = dot(d, d);
    if (best < 0 || dd < best_d) {
      best = static_cast<int32_t>(n);
      best_d = dd;
    }
  }
  // The swim node of the cell `p` is in, when it is the nearer; or, with none there, of the
  // nearest cell under it within kSwimUnder cells: a swimmer at the surface floats in a cell
  // with no node (its centre out of the water), and with no node near enough either he planned
  // from nowhere (e2m1's courtyard pool: 13 minutes at its top, the way out under water).
  if (g.swim_first >= 0 && g.swim_cell > 0) {
    const auto i = static_cast<int32_t>(std::floor((p.x - g.swim_lo.x) / g.swim_cell));
    const auto j = static_cast<int32_t>(std::floor((p.y - g.swim_lo.y) / g.swim_cell));
    const auto k0 = static_cast<int32_t>(std::floor((p.z - g.swim_lo.z) / g.swim_cell));
    for (int32_t k = k0; k >= k0 - kSwimUnder; k--) {
      if (i < 0 || j < 0 || k < 0 || i >= g.swim_nx || j >= g.swim_ny || k >= g.swim_nz) continue;
      const int32_t n = g.swim_node[(static_cast<size_t>(k) * static_cast<size_t>(g.swim_ny) +
                                     static_cast<size_t>(j)) *
                                        static_cast<size_t>(g.swim_nx) +
                                    static_cast<size_t>(i)];
      // Not a cell with no way out of it at all (shallow water over a pool's floor, too low to
      // swim across): a bot standing there in e2m5's pool planned from it and found nothing.
      if (n >= 0 && g.nodes[static_cast<size_t>(n)].links > 0) {
        const Vec3f d = g.nodes[static_cast<size_t>(n)].origin - p;
        const float dd = dot(d, d);
        if (best < 0 || dd < best_d) {
          best = n;
          best_d = dd;
        }
        break;
      }
    }
  }
  // A swimmer at the top of risen water (waste3's pit: he knew of no node there, and hung at its
  // edge). Their grid is coarse, so one within its cell's half diagonal and a bit is his.
  if (g.flood_first >= 0)
    for (size_t n = static_cast<size_t>(g.flood_first); n < g.nodes.size(); n++) {
      const Vec3f d = g.nodes[n].origin - p;
      if (std::fabs(d.z) > kNearestFloodUp || !g.nodes[n].swim) continue;
      const float dd = dot(d, d);
      if (dd > kNearestFlood * kNearestFlood || (best >= 0 && dd >= best_d)) continue;
      best = static_cast<int32_t>(n);
      best_d = dd;
    }
  return best;
}

bool nav_under_raised(const NavGraph& g, const NavLink& l, int32_t mover) {
  constexpr float kStep = 18;
  if (l.kind != NavKind::walk) return false;
  for (const NavMover& m : g.movers)
    if (m.ent == mover)
      return m.top_called &&
             g.nodes[static_cast<size_t>(l.to)].origin.z + kPlayerMins.z < m.absmax.z - kStep;
  return false;
}

NavRoute nav_route(const NavGraph& g, int32_t from, int32_t to, ai::Search& search,
                   float mover_penalty_s, std::span<const int32_t> barred,
                   std::span<const NavExtraLink> cut, const NavJumper& jumper,
                   std::span<const NavExtraLink> shut) {
  // `shut`: every link's end looked up in a 64-bit filter of its ends first, so the search scans
  // the list only for a link that may be in it.
  uint64_t shut_to = 0;
  for (const NavExtraLink& c : shut) shut_to |= uint64_t{1} << (static_cast<uint32_t>(c.to) & 63u);
  auto is_shut = [&](int32_t a, int32_t b) {
    if (((shut_to >> (static_cast<uint32_t>(b) & 63u)) & 1u) == 0) return false;
    for (const NavExtraLink& c : shut)
      if (c.from == a && c.to == b) return true;
    return false;
  };
  auto is_cut = [&](int32_t a, int32_t b) {
    for (const NavExtraLink& c : cut)
      if (c.from == a && c.to == b) return true;
    return false;
  };
  auto is_barred = [&](int32_t m, const NavLink& l) {
    if (m < 0) return false;
    for (const int32_t b : barred)
      if (b == m) return !nav_under_raised(g, l, m);
    return false;
  };
  NavRoute r;
  if (from < 0 || to < 0) return r;
  // The fastest any link crosses ground, so the heuristic never overestimates.
  const double fastest = nav_fastest(g);
  const Vec3f goal = g.nodes[static_cast<size_t>(to)].origin;
  auto heuristic = [&](int32_t n) {
    return fastest > 0 ? across(g.nodes[static_cast<size_t>(n)].origin, goal) / fastest : 0.0;
  };
  search.reset(g.nodes.size());
  search.seed(from, 0, heuristic(from));
  const int32_t found = search.run(
      [&](int32_t a) {
        const NavNode& n = g.nodes[static_cast<size_t>(a)];
        for (int32_t k = 0; k < n.links; k++) {
          const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
          // A shut door is crossed neither by a link it is tagged on nor into a node inside it
          // (a link that crosses two doors carries one of them); a cut link (a door's leaf
          // across it, a gap trick given up) is not taken.
          if (is_barred(l.mover, l) || is_barred(g.nodes[static_cast<size_t>(l.to)].mover, l) ||
              ((l.mover >= 0 || l.gap || jumper.cuts_all) && !cut.empty() && is_cut(a, l.to)) ||
              (shut_to != 0 && is_shut(a, l.to)) ||
              !(jumper.takes(l) || jumper.builds_to(l, search.cost(a))))
            continue;
          double cost =
              search.cost(a) + jumper.cost_s(l) + (nav_link_waits(g, n, l) ? mover_penalty_s : 0);
          if (jumper.wall_share > 0 && l.kind == NavKind::walk && !g.room.empty()) {
            const uint8_t room = g.room[static_cast<size_t>(l.to)];
            if (room < 2) cost += l.time_s * jumper.wall_share * (room == 0 ? 1.0f : 0.5f);
          }
          if (search.improves(l.to, cost)) search.reach(l.to, cost, a, heuristic(l.to));
        }
      },
      [&](int32_t n) { return n == to; }, heuristic);
  r.expanded = search.expanded();
  if (found < 0) return r;
  r.nodes = search.path_to(found);
  for (size_t i = 0; i + 1 < r.nodes.size(); i++) {
    const NavNode& n = g.nodes[static_cast<size_t>(r.nodes[i])];
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (l.to == r.nodes[i + 1]) {
        r.time_s += l.time_s;
        break;
      }
    }
  }
  return r;
}

int32_t nav_reach(const NavGraph& g, int32_t from, ai::Search& search, const NavJumper& jumper,
                  std::span<const int32_t> shut, std::span<const NavExtraLink> shut_links) {
  uint64_t shut_to = 0;  // a 64-bit filter of the shut links' ends (as `nav_route`'s)
  for (const NavExtraLink& c : shut_links)
    shut_to |= uint64_t{1} << (static_cast<uint32_t>(c.to) & 63u);
  search.reset(g.nodes.size());
  if (from < 0) return 0;
  search.seed(from);
  search.run_all([&](int32_t a) {
    const NavNode& n = g.nodes[static_cast<size_t>(a)];
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (!jumper.takes(l)) continue;
      bool closed = false;
      for (const int32_t m : shut) closed |= l.mover == m;
      if (((shut_to >> (static_cast<uint32_t>(l.to) & 63u)) & 1u) != 0)
        for (const NavExtraLink& c : shut_links) closed |= c.from == a && c.to == l.to;
      if (closed) continue;
      const double cost = search.cost(a) + jumper.cost_s(l);
      if (search.improves(l.to, cost)) search.reach(l.to, cost, a);
    }
  });
  int32_t count = 0;
  for (size_t a = 0; a < g.nodes.size(); a++)
    if (search.reached(static_cast<int32_t>(a))) count++;
  return count;
}

void nav_add_links(NavGraph& g, std::span<const NavExtraLink> extra) {
  if (extra.empty()) return;
  // The extra links by their start, each node's in the order given (a counting sort).
  const size_t nodes = g.nodes.size();
  std::vector<int32_t> start(nodes + 1, 0);
  for (const NavExtraLink& e : extra)
    if (e.from >= 0 && static_cast<size_t>(e.from) < nodes && e.to >= 0 &&
        static_cast<size_t>(e.to) < nodes)
      start[static_cast<size_t>(e.from) + 1]++;
  for (size_t a = 0; a < nodes; a++) start[a + 1] += start[a];
  std::vector<int32_t> order(static_cast<size_t>(start[nodes]));
  std::vector<int32_t> fill(start.begin(), start.end() - 1);
  for (size_t i = 0; i < extra.size(); i++) {
    const NavExtraLink& e = extra[i];
    if (e.from < 0 || static_cast<size_t>(e.from) >= nodes || e.to < 0 ||
        static_cast<size_t>(e.to) >= nodes)
      continue;
    order[static_cast<size_t>(fill[static_cast<size_t>(e.from)]++)] = static_cast<int32_t>(i);
  }
  std::vector<NavLink> links;
  links.reserve(g.links.size() + order.size());
  for (size_t a = 0; a < nodes; a++) {
    NavNode& n = g.nodes[a];
    const int32_t first = static_cast<int32_t>(links.size());
    for (int32_t k = 0; k < n.links; k++)
      links.push_back(g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)]);
    for (int32_t x = start[a]; x < start[a + 1]; x++) {
      const NavExtraLink& e = extra[static_cast<size_t>(order[static_cast<size_t>(x)])];
      NavLink l;
      l.to = e.to;
      l.kind = e.kind;
      l.time_s = e.time_s;
      l.speed = e.speed;
      l.back = e.back;
      l.pitch = e.pitch;
      l.level = e.level;
      l.lead = e.lead;
      l.combo = e.combo;
      l.updraft = e.updraft;
      l.deadly = e.deadly;
      l.mover = e.mover;
      l.script = e.script;
      l.teleport = e.teleport;
      l.escape = e.escape;
      l.gap = e.gap;
      l.hot = e.hot;
      l.ladder = e.ladder;
      l.face = e.face;
      l.leave_z = e.leave_z;
      l.stop = e.stop;
      links.push_back(l);
    }
    n.first_link = first;
    n.links = static_cast<int32_t>(links.size()) - first;
  }
  g.links = std::move(links);
}

int64_t nav_close_entries(NavGraph& g, std::span<const uint8_t> closed,
                          std::vector<NavExtraLink>* cut_links) {
  if (closed.size() != g.nodes.size()) return 0;
  std::vector<NavLink> links;
  links.reserve(g.links.size());
  int64_t cut = 0;
  for (size_t a = 0; a < g.nodes.size(); a++) {
    NavNode& n = g.nodes[a];
    const int32_t first = static_cast<int32_t>(links.size());
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (!closed[a] && closed[static_cast<size_t>(l.to)]) {
        cut++;
        if (cut_links) cut_links->push_back({static_cast<int32_t>(a), l.to, l.kind, l.time_s});
        continue;
      }
      links.push_back(l);
    }
    n.first_link = first;
    n.links = static_cast<int32_t>(links.size()) - first;
  }
  g.links = std::move(links);
  return cut;
}

void flip_keys(float way, float view, float& forward, float& side) {
  const ViewAxes ax = angle_vectors({0, view, 0});
  const Vec3f w = angle_vectors({0, way, 0}).forward;
  const float f = dot(w, ax.forward), r = dot(w, ax.right);
  // Each axis pressed when the way lies within 67.5 degrees of it (cos 67.5 = 0.383).
  constexpr float kPress = 0.383f;
  forward = f > kPress ? 1.f : f < -kPress ? -1.f : 0.f;
  side = r > kPress ? 1.f : r < -kPress ? -1.f : 0.f;
}

RocketBurst rocket_burst(const MoveWorld& world, Vec3f origin, Vec3f angles,
                         const RocketJumpSpec& rj) {
  RocketBurst out;
  const Vec3f fwd = angle_vectors(angles).forward;
  const Vec3f start = origin + Vec3f{0, 0, rj.eye} + fwd * 8 - Vec3f{0, 0, 8};
  const Vec3f end = start + fwd * 4096;
  const HullTrace tr = point_trace(world, start, end);
  if (tr.fraction >= 1 || tr.startsolid) return out;
  out.ok = true;
  out.at = start + (end - start) * tr.fraction - fwd * rj.back_off;
  out.flight_s = tr.fraction * 4096 / rj.missile_speed;
  return out;
}

float rocket_blast(MoveState& s, Vec3f at, const RocketJumpSpec& rj) {
  const Vec3f centre = s.origin + (kPlayerMins + kPlayerMaxs) * 0.5f;
  const float d = (rj.damage - 0.5f * length(at - centre)) * rj.self_share;
  if (d <= 0) return 0;
  Vec3f away = s.origin - at;
  normalize(away);
  s.velocity = s.velocity + away * (d * rj.push);
  s.ground = -1;
  return d;
}

// A rocket jump's running start keeps at least this share of its speed through the first command.
constexpr float kRunKept = 0.8f;

NavProof prove_rocket_jump(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                           float speed, const NavSettings& set, const RocketJumpSpec& rj,
                           float* health, std::vector<Vec3f>* path) {
  NavProof p;
  MoveState s;
  s.origin = from;
  s.maxspeed = move.maxspeed;
  Vec3f dir{to.x - from.x, to.y - from.y, 0};
  normalize(dir);
  s.velocity = dir * speed;
  float yaw = yaw_at(from, to);
  const float step_s = static_cast<float>(set.msec) * 0.001f;
  const float floor_z = (from.z < to.z ? from.z : to.z) - kArriveUp;
  p.end = from;  // a refusal ends where it started
  p.lo = from + kPlayerMins;
  p.hi = from + kPlayerMaxs;
  if (path) path->push_back(from);
  bool burst = false;
  float burst_t = -1;
  Vec3f burst_at;
  // The flip's view: behind at the shot, then turned back toward the target in flight.
  float view = rj.back ? yaw + 180 : yaw;
  const float shot_pitch = rj.back ? rj.back_pitch : rj.pitch;
  const int shot = rj.run;  // the commands run before the jump and the shot
  for (int i = 0;; i++) {
    const float t = static_cast<float>(i + 1) * step_s;
    if (i > 0 && across(s.origin, to) > 0.01f) yaw = yaw_at(s.origin, to);
    if (i < shot) {
      // The run-up: straight at the target, on the ground all the way (a step, a stair or a
      // ramp climbed on the way lifts the jump at its end).
      MoveCmd c;
      c.msec = static_cast<uint8_t>(set.msec);
      c.angles = {0, yaw, 0};
      c.forward = static_cast<int16_t>(move.maxspeed);
      player_move(s, c, move, world);
      if (s.ground < 0 && i + 1 < shot) return p;  // ran off an edge before the jump
      p.commands++;
      if (path) path->push_back(s.origin);
      p.end = s.origin;
      p.time_s = t;
      if (t >= set.limit_s) return p;
      continue;
    }
    if (i == shot && rj.back) view = yaw + 180;
    if (!rj.back) {
      view = yaw;
    } else if (i > shot) {
      float off = yaw - view;
      while (off > 180) off -= 360;
      while (off < -180) off += 360;
      const float most = rj.turn * step_s;
      view += off > most ? most : off < -most ? -most : off;
    }
    MoveCmd c;
    c.msec = static_cast<uint8_t>(set.msec);
    c.angles = {i == shot ? shot_pitch : 0, view, 0};
    if (rj.back) {
      // Strafing round: the keys nearest the way to the target in the view's frame.
      float f = 0, r = 0;
      flip_keys(yaw, view, f, r);
      c.forward = static_cast<int16_t>(move.maxspeed * f);
      c.side = static_cast<int16_t>(move.maxspeed * r);
    } else {
      c.forward = static_cast<int16_t>(move.maxspeed);
    }
    c.buttons = i == shot ? kButtonJump : 0;
    player_move(s, c, move, world);
    // A running start a wall stops at once is not a run (the jumper never has the speed there).
    if (i == 0 && shot == 0 && speed > 0 && dot(s.velocity, dir) < kRunKept * speed) return p;
    if (i == shot) {
      // The rocket, fired after the command's move.
      const RocketBurst rb = rocket_burst(world, s.origin, {shot_pitch, view, 0}, rj);
      if (!rb.ok) return p;  // nothing to burst on
      burst_at = rb.at;
      burst_t = t + rb.flight_s;
    }
    if (!burst && t >= burst_t) {
      burst = true;
      const float d = rocket_blast(s, burst_at, rj);
      if (d <= 0) return p;  // too far from the blast: no push
      if (health) *health = d;
    }
    p.commands++;
    if (path) path->push_back(s.origin);
    const Vec3f blo = s.origin + kPlayerMins, bhi = s.origin + kPlayerMaxs;
    for (int a = 0; a < 3; a++) {
      if (blo[a] < p.lo[a]) p.lo[a] = blo[a];
      if (bhi[a] > p.hi[a]) p.hi[a] = bhi[a];
    }
    p.end = s.origin;
    p.time_s = t;
    const float h = across(s.origin, to);
    const float dz = s.origin.z - to.z;
    const bool grounded = s.ground >= 0;
    if (burst && grounded) {
      // One flight: on the target, or landed elsewhere (`end` tells where).
      p.landed = true;
      p.reached = h <= set.arrive * 3 && dz <= kArriveUp && dz >= -kArriveUp;
      return p;
    }
    if (grounded && s.origin.z < floor_z) return p;
    if (t >= set.limit_s) return p;
  }
}

Vec3f grenade_at(const MoveWorld& world, Vec3f origin, Vec3f angles, float t,
                 const GrenadeJumpSpec& gj, int msec) {
  const Vec3f fwd = angle_vectors(angles).forward;
  Vec3f at = origin + Vec3f{0, 0, gj.blast.eye} + fwd * 8 - Vec3f{0, 0, 8};
  Vec3f v = fwd * gj.speed + Vec3f{0, 0, gj.up};
  const float dt = static_cast<float>(msec) * 0.001f;
  bool rest = false;
  for (float done = 0; done + dt * 0.5f < t && !rest; done += dt) {
    // The toss: gravity first, then the move, then the bounce off what it met.
    v.z -= gj.gravity * dt;
    const Vec3f end = at + v * dt;
    const HullTrace tr = point_trace(world, at, end);
    if (tr.startsolid || tr.allsolid) break;
    at = at + (end - at) * tr.fraction;
    if (tr.fraction >= 1) continue;
    v = clip_velocity(v, tr.plane.normal, gj.bounce);
    if (tr.plane.normal.z > 0.7f && v.z < 60) rest = true;
  }
  return at;
}

NavProof prove_grenade_jump(const MoveWorld& world, const MoveSettings& move, Vec3f from, Vec3f to,
                            float lead, const NavSettings& set, const GrenadeJumpSpec& gj,
                            float* health, std::vector<Vec3f>* path) {
  NavProof p;
  MoveState s;
  s.origin = from;
  s.maxspeed = move.maxspeed;
  Vec3f dir{to.x - from.x, to.y - from.y, 0};
  normalize(dir);
  const float aim = yaw_at(from, to);
  const float step_s = static_cast<float>(set.msec) * 0.001f;
  const float floor_z = (from.z < to.z ? from.z : to.z) - kArriveUp;
  p.end = from;
  p.lo = from + kPlayerMins;
  p.hi = from + kPlayerMaxs;
  if (path) path->push_back(from);
  Vec3f burst_at, stand;
  float shot_t = 0;
  bool burst = false, jumped = false;
  // A combo's rocket (`rocket_pitch`): fired on the jump, where and when it bursts.
  const bool combo = gj.rocket_pitch > 0;
  Vec3f rocket_at;
  float rocket_t = -1;
  bool rocket_burst_done = !combo, fire = false;
  float taken = 0;
  const float limit = gj.fuse + set.limit_s;
  for (int i = 0;; i++) {
    const float t = static_cast<float>(i + 1) * step_s;
    MoveCmd c;
    c.msec = static_cast<uint8_t>(set.msec);
    if (i == 0) {
      c.angles = {gj.pitch, aim, 0};  // the shot, standing
    } else if (!jumped && t < shot_t + gj.fuse - gj.jump_before_s) {
      // To the stand past the grenade, slowing into it (the friction stops a player in a few
      // units from a walk).
      const float d = across(s.origin, stand);
      c.angles = {0, d > 1 ? yaw_at(s.origin, stand) : aim, 0};
      const float want = d * 6;
      c.forward = static_cast<int16_t>(d > 2 ? (want < move.maxspeed ? want : move.maxspeed) : 0);
    } else {
      // The jump with the fuse nearly out, then forward at the target through the flight.
      c.angles = {0, across(s.origin, to) > 0.01f ? yaw_at(s.origin, to) : aim, 0};
      c.forward = static_cast<int16_t>(move.maxspeed);
      if (!jumped) {
        c.buttons = kButtonJump;
        fire = combo;
        if (combo) c.angles.x = gj.rocket_pitch;
      }
      jumped = true;
    }
    player_move(s, c, move, world);
    if (fire) {
      // The combo's rocket, fired after the jump command's move, down at the grenade.
      fire = false;
      const RocketBurst rb = rocket_burst(world, s.origin, c.angles, gj.blast);
      if (!rb.ok) return p;
      rocket_at = rb.at;
      rocket_t = t + rb.flight_s;
    }
    if (i == 0) {
      // The grenade, thrown after the command's move; where it lies when the fuse runs out.
      shot_t = t;
      burst_at = grenade_at(world, s.origin, {gj.pitch, aim, 0}, gj.fuse, gj, set.msec);
      stand = burst_at + dir * lead;
      stand.z = s.origin.z;
    }
    if (!burst && t >= shot_t + gj.fuse) {
      burst = true;
      const float d = rocket_blast(s, burst_at, gj.blast);
      if (d <= 0 && !combo) return p;  // too far from the blast: no push
      taken += d;
      if (health) *health = taken;
    }
    if (!rocket_burst_done && rocket_t >= 0 && t >= rocket_t) {
      rocket_burst_done = true;
      const float d = rocket_blast(s, rocket_at, gj.blast);
      taken += d;
      if (health) *health = taken;
    }
    p.commands++;
    if (path) path->push_back(s.origin);
    const Vec3f blo = s.origin + kPlayerMins, bhi = s.origin + kPlayerMaxs;
    for (int a = 0; a < 3; a++) {
      if (blo[a] < p.lo[a]) p.lo[a] = blo[a];
      if (bhi[a] > p.hi[a]) p.hi[a] = bhi[a];
    }
    p.end = s.origin;
    p.time_s = t;
    const bool grounded = s.ground >= 0;
    if (burst && rocket_burst_done && grounded) {
      if (combo && taken <= 0) return p;  // neither blast pushed him
      const float h = across(s.origin, to), dz = s.origin.z - to.z;
      p.landed = true;
      p.reached = h <= set.arrive * 3 && dz <= kArriveUp && dz >= -kArriveUp;
      return p;
    }
    if (grounded && s.origin.z < floor_z) return p;
    if (t >= limit) return p;
  }
}

}  // namespace ge::shooterbots
