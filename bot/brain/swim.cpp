// The way out of the water (swim.hpp): the wet cells, the exits, the breadth-first field.
//
// ge:summary The swim field's build and its query: wet cells, exit seeds, BFS, the next waypoint
// ge:keywords swim water pool escape flow-field build_swim swim_next bfs sink well hanging-water
// ge:skill shooterbots bots
// ge:test tests/shooterbots_swim_test.cpp
#include "bot/brain/swim.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/pmove.hpp"

namespace ge::shooterbots {

namespace {

// A map's box past this many cells (10000 units a side at 32) gets no swim grid: more of them than
// its nav is worth waiting for (a match map of 36M took eight minutes), or sham bounds.
constexpr size_t kMostCells = size_t{1} << 25;

constexpr float kStepUp = 18;     // stepped up without a climb
constexpr float kSinkPitch = 89;  // a swimmer's view pitched down to sink out of the water

// Where in a cell's column a player's origin is wet and free, a share of the cell off its centre:
// the centre, or up or down in it. A pool a body's height deep (q2dm7's slime: 22 units between a
// box standing on its floor and its surface) had no wet centre at all, so no way out of it.
constexpr float kWetAt[] = {0, 0, 0.3f, -0.3f};  // by the cell's `wet_cells` (0 is dry)
constexpr uint8_t kWetTries = 3;

// Whether a player fits at `p`, a hair to spare on every side. A brush map's position test counts a
// box flat against a wall as in it, and its walls stand on the same 32 units as the cells: half of
// a flooded tunnel's cells were no water at all (hangar2's drain, swum into and never out of).
// A clip hull is cut for the player's box, so there the answer is the plain one.
bool cell_free(const MoveWorld& world, Vec3f p) {
  constexpr Vec3f kHair{0.25f, 0.25f, 0.25f};
  return box_free(world, p, kPlayerMins + kHair, kPlayerMaxs - kHair);
}

bool wet_at(const MoveWorld& world, Vec3f p) {
  return cell_free(world, p) && water_contents(world, p) <= kContentsWater;
}

// Water a route swims through: slime and lava harm the swimmer, so the graph never enters them
// (the escape field still leads out of them).
bool swum_at(const MoveWorld& world, Vec3f p) {
  return cell_free(world, p) && water_contents(world, p) == kContentsWater;
}

// Whether the water at `from` or at `to` runs against the way between them (Quake II's currents, in
// the map's contents): 400 units/s, faster than anyone swims, so that way is none (city1's well,
// which runs up all the way: he hung at its top with the down key held for the rest of the map).
bool against_current(const MoveWorld& world, Vec3f from, Vec3f to, Vec3f at = {0, 0, -23}) {
  using namespace ge::shooter;
  static constexpr struct {
    int32_t bit;
    Vec3f along;
  } kCurrents[] = {{kSqCurrent0, {1, 0, 0}},    {kSqCurrent90, {0, 1, 0}},
                   {kSqCurrent180, {-1, 0, 0}}, {kSqCurrent270, {0, -1, 0}},
                   {kSqCurrentUp, {0, 0, 1}},   {kSqCurrentDown, {0, 0, -1}}};
  // (`at`: the feet, where the move reads the water it is in.)
  const int32_t bits = brush_bits_at(world, from + at) | brush_bits_at(world, to + at);
  if ((bits & kSqMaskCurrent) == 0) return false;
  const Vec3f way = to - from;
  return std::any_of(std::begin(kCurrents), std::end(kCurrents),
                     [&](const auto& c) { return (bits & c.bit) != 0 && dot(way, c.along) < 0; });
}

// Whether he who has just come within reach of the dry node at `to` gets his feet on it: the climb
// is held on for a second. Bobbing at the surface under a bank reaches as high as the node's reach
// and never leaves the water (Quake II's train: 200 seconds under a sloped rim).
bool stands_out(const MoveWorld& world, const MoveSettings& set, MoveState s, Vec3f to) {
  if (water_contents(world, to) <= kContentsWater) return true;
  for (int i = 0; i < 77; i++) {
    if (s.ground >= 0 && s.waterlevel <= 1 && std::fabs(s.origin.z - to.z) < 24) return true;
    run_command(s, swim_out(s, to, 13, &set), set, world);
  }
  return false;
}

// A climb out from `from` onto the node at `to`, run on the move: its time when there within
// `seconds`, else -1.
float out_time(const MoveWorld& world, const MoveSettings& set, Vec3f from, Vec3f to,
               float seconds) {
  MoveState s;
  s.origin = from;
  const int steps = static_cast<int>(seconds * 1000 / 13);
  for (int i = 0; i < steps; i++) {
    run_command(s, swim_out(s, to, 13, &set), set, world);
    const Vec3f d = s.origin - to;
    if (d.x * d.x + d.y * d.y < 24 * 24 && std::fabs(d.z) < 24)
      return stands_out(world, set, s, to) ? static_cast<float>(i + 1) * 0.013f : -1;
  }
  return -1;
}

// A walk off a dry node at `from` toward the water at `to` (below it), run on the move: its time
// when it is swimming (waist deep or more) within `near` of `to`, across and up, within `seconds`,
// else -1.
float fall_in_time(const MoveWorld& world, const MoveSettings& set, Vec3f from, Vec3f to,
                   float near, float seconds) {
  MoveState s;
  s.origin = from;
  s.ground = 0;  // standing on the world
  const int steps = static_cast<int>(seconds * 1000 / 13);
  MoveCmd c;
  c.msec = 13;
  for (int i = 0; i < steps; i++) {
    const Vec3f d = to - s.origin;
    // On over the lip (his box still rests on it with his middle over the water: e4m1's boxes),
    // then let it fall, and swum back to where he went past it.
    const bool over = d.x * d.x + d.y * d.y <= 12 * 12;
    if (!over) {
      const double rad = core::libm::atan2(static_cast<double>(d.y), static_cast<double>(d.x));
      c.angles = {0, static_cast<float>(rad * (180.0 / core::kPi)), 0};
    }
    c.forward = !over || s.ground >= 0 ? 320 : 0;
    run_command(s, c, set, world);
    const Vec3f e = s.origin - to;
    // At its cell, not only over it (`sinkin`): q2ctf1's well, its top cell in that column
    // 160 units under the surface, was "reached" on landing in 0.7 s; from the surface the swim
    // down cost more than out, along the ledge and off it again, and swimmers went round that
    // loop for a minute.
    if (s.waterlevel >= 2 && e.x * e.x + e.y * e.y < near * near && std::fabs(e.z) < near)
      return static_cast<float>(i + 1) * 0.013f;
  }
  return -1;
}

// Whether the water at `c` is open to a fall from the height of `o` over it: a ledge over its own
// pool has water right under its floor, which nobody falls into (e4m1's boxes over the flooded
// hall: the nearest water of the ledge's every node was under the ledge).
// `c` moves aside to where the fall is open when it is not over the cell's own middle: a shaft
// narrower than a cell between two columns of them (e1m4's secret over the flooded hall, 24 units
// across: he climbed up it by the way and stood on the ledge until time ran out).
bool open_from(const MoveWorld& world, Vec3f o, Vec3f& c) {
  constexpr float kAside = 12;
  constexpr Vec3f kShifts[] = {
      {0, 0, 0}, {-kAside, 0, 0}, {kAside, 0, 0}, {0, -kAside, 0}, {0, kAside, 0}};
  for (const Vec3f& by : kShifts) {
    const Vec3f in = c + by, over{in.x, in.y, o.z};
    if (!box_free(world, over) || player_trace(world, over, in).fraction < 1) continue;
    c = in;
    return true;
  }
  return false;
}

bool proven_out(const MoveWorld& world, const MoveSettings& set, Vec3f from, Vec3f to,
                float seconds) {
  return out_time(world, set, from, to, seconds) >= 0;
}

}  // namespace

float swim_out_time(const MoveWorld& world, const MoveSettings& set, Vec3f from, Vec3f to,
                    float seconds) {
  return out_time(world, set, from, to, seconds);
}

MoveCmd swim_out(const MoveState& s, Vec3f exit, int msec, const MoveSettings* set) {
  MoveCmd c;
  c.msec = static_cast<uint8_t>(msec);
  const float dx = exit.x - s.origin.x, dy = exit.y - s.origin.y;
  const double rad = core::libm::atan2(static_cast<double>(dy), static_cast<double>(dx));
  c.angles = {s.waterlevel >= 3   ? -30.f
              : s.waterlevel <= 1 ? 25.f
                                  : 0.f,
              static_cast<float>(rad * (180.0 / core::kPi)), 0};
  // In the water: head under, up; chest deep, level (the move's water jump takes him over the
  // edge); feet alone wet, down a little to chest deep again. Out of it: at the node.
  if (s.waterlevel == 0) c.angles.x = 0;
  c.forward = 320;
  if (s.waterlevel >= 3) c.buttons = kButtonJump;
  const float bank = exit.z + kPlayerMins.z;  // the floor the exit node stands on
  if (set != nullptr && s.waterlevel == 2 && bank > s.origin.z + set->waterjump_open)
    c.buttons = kButtonJump;
  // On the floor of a shallow, up off it: the water jump wants the air over the bank's lip, which
  // from down there can be the water's own top inch (hangar2's sewer, below its stairs).
  if (set != nullptr && s.waterlevel == 2 && s.ground != -1 &&
      bank > s.origin.z + kPlayerMins.z + kStepUp)
    c.buttons = kButtonJump;
  return c;
}

void build_swim(const MoveWorld& world, const NavGraph& g, std::span<const uint8_t> exits,
                const SwimSettings& set, SwimField& f, const SwimField* same_water) {
  f = SwimField{};
  f.cell = set.cell;
  f.lo = g.lo;
  f.nx = static_cast<int32_t>(std::ceil((g.hi.x - g.lo.x) / f.cell)) + 1;
  f.ny = static_cast<int32_t>(std::ceil((g.hi.y - g.lo.y) / f.cell)) + 1;
  f.nz = static_cast<int32_t>(std::ceil((g.hi.z - g.lo.z) / f.cell)) + 1;
  if (f.nx <= 0 || f.ny <= 0 || f.nz <= 0) return;
  const size_t n =
      static_cast<size_t>(f.nx) * static_cast<size_t>(f.ny) * static_cast<size_t>(f.nz);
  if (n > kMostCells) {
    f = SwimField{};
    return;
  }
  f.next.assign(n, -1);
  f.exit_node.assign(n, -1);
  f.steps.assign(n, 0);
  const auto index = [&](int32_t i, int32_t j, int32_t k) {
    return (static_cast<size_t>(k) * static_cast<size_t>(f.ny) + static_cast<size_t>(j)) *
               static_cast<size_t>(f.nx) +
           static_cast<size_t>(i);
  };
  const auto centre = [&](int32_t i, int32_t j, int32_t k) {
    return Vec3f{f.lo.x + (static_cast<float>(i) + 0.5f) * f.cell,
                 f.lo.y + (static_cast<float>(j) + 0.5f) * f.cell,
                 f.lo.z + (static_cast<float>(k) + 0.5f) * f.cell};
  };
  std::vector<uint8_t>& wet = f.wet_cells;
  // The wet place in a cell, tried at `at` of kWetAt.
  const auto place = [&](int32_t i, int32_t j, int32_t k, uint8_t at) {
    Vec3f p = centre(i, j, k);
    p.z += kWetAt[at] * f.cell;
    return p;
  };
  if (same_water && same_water->wet_cells.size() == n && same_water->cell == f.cell) {
    wet = same_water->wet_cells;
    f.wet = same_water->wet;
  } else {
    wet.assign(n, 0);
    for (int32_t k = 0; k < f.nz; k++)
      for (int32_t j = 0; j < f.ny; j++)
        for (int32_t i = 0; i < f.nx; i++)
          for (uint8_t at = 1; at <= kWetTries; at++) {
            if (!wet_at(world, place(i, j, k, at))) continue;
            wet[index(i, j, k)] = at;
            f.wet++;
            break;
          }
  }

  // The seeds: wet cells near an exit node, each keeping its nearest exit.
  std::vector<int32_t> queue;
  queue.reserve(static_cast<size_t>(f.wet));
  std::vector<float> seed_d(n, 0);
  const int32_t span = static_cast<int32_t>(std::ceil(set.exit_reach / f.cell)) + 1;
  for (size_t a = 0; a < g.nodes.size() && a < exits.size(); a++) {
    if (!exits[a]) continue;
    const Vec3f o = g.nodes[a].origin;
    const int32_t ci = static_cast<int32_t>((o.x - f.lo.x) / f.cell);
    const int32_t cj = static_cast<int32_t>((o.y - f.lo.y) / f.cell);
    const int32_t ck = static_cast<int32_t>((o.z - f.lo.z) / f.cell);
    for (int32_t k = ck - span; k <= ck + span; k++)
      for (int32_t j = cj - span; j <= cj + span; j++)
        for (int32_t i = ci - span; i <= ci + span; i++) {
          if (i < 0 || j < 0 || k < 0 || i >= f.nx || j >= f.ny || k >= f.nz) continue;
          const size_t c = index(i, j, k);
          if (!wet[c]) continue;
          const Vec3f in = place(i, j, k, wet[c]);
          const Vec3f d = in - o;
          // A way out goes up, and no higher than a swimmer climbs out of the water onto a ledge.
          if (d.z > 0 || -d.z > set.climb) continue;
          const float dd = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
          if (dd > set.exit_reach) continue;
          if (f.exit_node[c] >= 0 && dd >= seed_d[c]) continue;
          if (set.prove_s > 0 && !proven_out(world, set.move, in, o, set.prove_s)) continue;
          if (f.exit_node[c] < 0) {
            queue.push_back(static_cast<int32_t>(c));
          } else if (dd >= seed_d[c]) {
            continue;
          }
          f.exit_node[c] = static_cast<int32_t>(a);
          f.next[c] = -2;
          seed_d[c] = dd;
        }
  }

  // The field: breadth first from the seeds, each cell pointing back the way it was reached.
  static const int32_t kStep[6][3] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                                      {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
  for (size_t q = 0; q < queue.size(); q++) {
    const size_t c = static_cast<size_t>(queue[q]);
    const int32_t i = static_cast<int32_t>(c % static_cast<size_t>(f.nx));
    const int32_t j =
        static_cast<int32_t>((c / static_cast<size_t>(f.nx)) % static_cast<size_t>(f.ny));
    const int32_t k =
        static_cast<int32_t>(c / (static_cast<size_t>(f.nx) * static_cast<size_t>(f.ny)));
    for (const auto& s : kStep) {
      const int32_t a = i + s[0], b = j + s[1], e = k + s[2];
      if (a < 0 || b < 0 || e < 0 || a >= f.nx || b >= f.ny || e >= f.nz) continue;
      const size_t d = index(a, b, e);
      if (!wet[d] || f.exit_node[d] >= 0) continue;
      const Vec3f p = place(i, j, k, wet[c]), r = place(a, b, e, wet[d]);
      if (!cell_free(world, {(p.x + r.x) * 0.5f, (p.y + r.y) * 0.5f, (p.z + r.z) * 0.5f})) continue;
      f.next[d] = static_cast<int32_t>(c);
      f.exit_node[d] = f.exit_node[c];
      f.steps[d] = static_cast<uint16_t>(f.steps[c] + 1);
      queue.push_back(static_cast<int32_t>(d));
    }
  }
  f.leading = static_cast<int64_t>(queue.size());
}

SwimNavCounts nav_add_swim(const MoveWorld& world, NavGraph& g, std::span<const uint8_t> wet_floor,
                           const SwimNavSettings& set) {
  SwimNavCounts out;
  const float cell = set.cell;
  const int32_t nx = static_cast<int32_t>(std::ceil((g.hi.x - g.lo.x) / cell)) + 1;
  const int32_t ny = static_cast<int32_t>(std::ceil((g.hi.y - g.lo.y) / cell)) + 1;
  const int32_t nz = static_cast<int32_t>(std::ceil((g.hi.z - g.lo.z) / cell)) + 1;
  if (nx <= 0 || ny <= 0 || nz <= 0 || g.swim_first >= 0) return out;
  const size_t n = static_cast<size_t>(nx) * static_cast<size_t>(ny) * static_cast<size_t>(nz);
  if (n > kMostCells) return out;
  const auto index = [&](int32_t i, int32_t j, int32_t k) {
    return (static_cast<size_t>(k) * static_cast<size_t>(ny) + static_cast<size_t>(j)) *
               static_cast<size_t>(nx) +
           static_cast<size_t>(i);
  };
  const auto centre = [&](int32_t i, int32_t j, int32_t k) {
    return Vec3f{g.lo.x + (static_cast<float>(i) + 0.5f) * cell,
                 g.lo.y + (static_cast<float>(j) + 0.5f) * cell,
                 g.lo.z + (static_cast<float>(k) + 0.5f) * cell};
  };
  const auto cell_of = [&](Vec3f p) -> int64_t {
    const auto i = static_cast<int32_t>(std::floor((p.x - g.lo.x) / cell));
    const auto j = static_cast<int32_t>(std::floor((p.y - g.lo.y) / cell));
    const auto k = static_cast<int32_t>(std::floor((p.z - g.lo.z) / cell));
    if (i < 0 || j < 0 || k < 0 || i >= nx || j >= ny || k >= nz) return -1;
    return static_cast<int64_t>(index(i, j, k));
  };
  const size_t floors = g.nodes.size();
  for (size_t a = 0; a < floors && a < wet_floor.size(); a++) g.nodes[a].wet = wet_floor[a] != 0;
  g.swim_lo = g.lo;
  g.swim_cell = cell;
  g.swim_nx = nx;
  g.swim_ny = ny;
  g.swim_nz = nz;
  g.swim_node.assign(n, -1);
  g.swim_first = static_cast<int32_t>(floors);
  // The water a swimmer can be in, and how far each cell of it lies from air: from the cells a
  // swimmer rises out of into air, breadth first through the water (`breath_reach`).
  std::vector<uint8_t> swum(n, 0);
  for (int32_t k = 0; k < nz; k++)
    for (int32_t j = 0; j < ny; j++)
      for (int32_t i = 0; i < nx; i++) swum[index(i, j, k)] = swum_at(world, centre(i, j, k));
  constexpr uint16_t kFar = 0xffff;
  std::vector<uint16_t> to_air(n, kFar);
  std::vector<int32_t> queue;
  for (int32_t k = 0; k < nz; k++)
    for (int32_t j = 0; j < ny; j++)
      for (int32_t i = 0; i < nx; i++) {
        const size_t c = index(i, j, k);
        if (!swum[c]) continue;
        const Vec3f up = centre(i, j, k) + Vec3f{0, 0, cell};
        if (k + 1 < nz && swum[index(i, j, k + 1)]) continue;
        if (water_contents(world, up) != kContentsEmpty) continue;  // the head out in air
        to_air[c] = 0;
        queue.push_back(static_cast<int32_t>(c));
      }
  static const int32_t kNear[6][3] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                                      {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
  for (size_t q = 0; q < queue.size(); q++) {
    const auto c = static_cast<size_t>(queue[q]);
    const auto i = static_cast<int32_t>(c % static_cast<size_t>(nx));
    const auto j = static_cast<int32_t>((c / static_cast<size_t>(nx)) % static_cast<size_t>(ny));
    const auto k = static_cast<int32_t>(c / (static_cast<size_t>(nx) * static_cast<size_t>(ny)));
    for (const auto& s : kNear) {
      const int32_t a = i + s[0], b = j + s[1], e = k + s[2];
      if (a < 0 || b < 0 || e < 0 || a >= nx || b >= ny || e >= nz) continue;
      const size_t d = index(a, b, e);
      if (!swum[d] || to_air[d] != kFar) continue;
      to_air[d] = static_cast<uint16_t>(to_air[c] + 1);
      queue.push_back(static_cast<int32_t>(d));
    }
  }
  // The mouths of tunnels lower than the grid's cells: a cell whose middle is in the ceiling or
  // the floor and whose box fits a little higher or lower (`kWetAt`; e2m5's moat, its one way out
  // a slot 16 units high). Only the ones on the way from air to water nothing else joins to it are
  // kept: along every pool's floor and ceiling they would double its cells.
  std::vector<uint8_t> slot(n, 0);  // the place in kWetAt, of a slot's cell
  const auto place = [&](int32_t i, int32_t j, int32_t k) {
    Vec3f p = centre(i, j, k);
    p.z += kWetAt[slot[index(i, j, k)]] * cell;
    return p;
  };
  const auto slot_at = [&](int32_t i, int32_t j, int32_t k) {
    if (cell_free(world, centre(i, j, k))) return uint8_t{0};
    for (uint8_t at = 2; at <= kWetTries; at++)
      if (swum_at(world, centre(i, j, k) + Vec3f{0, 0, kWetAt[at] * cell})) return at;
    return uint8_t{0};
  };
  bool cut_off = false;  // water no grid step joins to air
  for (size_t c = 0; c < n && !cut_off; c++) cut_off = swum[c] && to_air[c] == kFar;
  if (cut_off) {
    std::vector<int32_t> joined, back(n, -1);
    std::vector<uint8_t> tried(n, 0);
    size_t at_queue = 0, at_joined = 0;
    while (at_queue < queue.size() || at_joined < joined.size()) {
      // The nearest to air first, of the open water's cells and of those joined through slots.
      const bool open =
          at_joined == joined.size() ||
          (at_queue < queue.size() && to_air[static_cast<size_t>(queue[at_queue])] <=
                                          to_air[static_cast<size_t>(joined[at_joined])]);
      const auto c = static_cast<size_t>(open ? queue[at_queue++] : joined[at_joined++]);
      const auto i = static_cast<int32_t>(c % static_cast<size_t>(nx));
      const auto j = static_cast<int32_t>((c / static_cast<size_t>(nx)) % static_cast<size_t>(ny));
      const auto k = static_cast<int32_t>(c / (static_cast<size_t>(nx) * static_cast<size_t>(ny)));
      for (const auto& s : kNear) {
        const int32_t a = i + s[0], b = j + s[1], e = k + s[2];
        if (a < 0 || b < 0 || e < 0 || a >= nx || b >= ny || e >= nz) continue;
        const size_t d = index(a, b, e);
        if (to_air[d] != kFar) continue;
        if (!swum[d] && !tried[d]) {
          tried[d] = 1;
          slot[d] = slot_at(a, b, e);
        }
        if (!swum[d] && slot[d] == 0) continue;
        if (player_trace(world, place(i, j, k), place(a, b, e)).fraction < 1) continue;
        to_air[d] = static_cast<uint16_t>(to_air[c] + 1);
        back[d] = static_cast<int32_t>(c);
        joined.push_back(static_cast<int32_t>(d));
      }
    }
    std::vector<uint8_t> kept(n, 0);
    for (const int32_t j : joined)
      if (swum[static_cast<size_t>(j)])
        for (int32_t c = j; c >= 0 && !kept[static_cast<size_t>(c)];
             c = back[static_cast<size_t>(c)])
          kept[static_cast<size_t>(c)] = 1;
    for (size_t c = 0; c < n; c++) {
      if (slot[c] == 0) continue;
      if (kept[c]) {
        swum[c] = 1;
        out.slots++;
      } else {
        slot[c] = 0;
      }
    }
  }
  const auto breath_cells = static_cast<int32_t>(set.breath_reach / cell);
  // The swim nodes, in cell order.
  for (int32_t k = 0; k < nz; k++)
    for (int32_t j = 0; j < ny; j++)
      for (int32_t i = 0; i < nx; i++) {
        const Vec3f c = place(i, j, k);
        if (!swum[index(i, j, k)]) continue;
        if (to_air[index(i, j, k)] > breath_cells) {
          out.breathless++;
          continue;
        }
        NavNode node;
        node.origin = c;
        node.col = node.row = -1;
        node.swim = node.wet = true;
        g.swim_node[index(i, j, k)] = static_cast<int32_t>(g.nodes.size());
        g.nodes.push_back(node);
        out.cells++;
      }
  std::vector<NavExtraLink> extra;
  // Cell to cell, the box free half-way (all the way, into a slot).
  static const int32_t kStep[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  for (int32_t k = 0; k < nz; k++)
    for (int32_t j = 0; j < ny; j++)
      for (int32_t i = 0; i < nx; i++) {
        const int32_t a = g.swim_node[index(i, j, k)];
        if (a < 0) continue;
        for (const auto& st : kStep) {
          const int32_t ii = i + st[0], jj = j + st[1], kk = k + st[2];
          if (ii >= nx || jj >= ny || kk >= nz) continue;
          const int32_t b = g.swim_node[index(ii, jj, kk)];
          if (b < 0) continue;
          const Vec3f p = place(i, j, k), r = place(ii, jj, kk);
          const bool narrow = slot[index(i, j, k)] != 0 || slot[index(ii, jj, kk)] != 0;
          if (narrow
                  ? player_trace(world, p, r).fraction < 1
                  : !cell_free(world, {(p.x + r.x) * 0.5f, (p.y + r.y) * 0.5f, (p.z + r.z) * 0.5f}))
            continue;
          if (!against_current(world, p, r)) {
            extra.push_back({a, b, NavKind::swim, set.cell_s});
            out.cell_links++;
          }
          if (!against_current(world, r, p)) {
            extra.push_back({b, a, NavKind::swim, set.cell_s});
            out.cell_links++;
          }
        }
      }
  // OUT OF THE WATER'S BOTTOM: a bottom wet cell with open air under it (r2m3's well, its water
  // hanging over the room under it) is left by sinking out of it, down onto the floor it falls to
  // (the fall run on the move; the floor node within 24 of where it lands, in its column).
  for (int32_t k = 1; k < nz; k++)
    for (int32_t j = 0; j < ny; j++)
      for (int32_t i = 0; i < nx; i++) {
        const int32_t a = g.swim_node[index(i, j, k)];
        if (a < 0 || g.swim_node[index(i, j, k - 1)] >= 0) continue;
        const Vec3f under = centre(i, j, k - 1);
        if (!cell_free(world, under) || water_contents(world, under) <= kContentsWater) continue;
        out.proofs++;
        MoveState ms;
        ms.origin = place(i, j, k);
        MoveCmd c;
        c.msec = 13;
        c.angles = {kSinkPitch, 0, 0};
        c.forward = 320;  // pitched straight down: a swimmer sinks
        int steps = 0;
        const int most = static_cast<int>(set.prove_s * 1000 / 13);
        for (; steps < most && ms.ground < 0; steps++) run_command(ms, c, set.move, world);
        if (ms.ground < 0 || ms.waterlevel > 0) continue;
        const Vec3f at = ms.origin;
        const auto ci = static_cast<int32_t>((at.x - g.lo.x) / g.set.spacing);
        const auto cj = static_cast<int32_t>((at.y - g.lo.y) / g.set.spacing);
        if (ci < 0 || cj < 0 || ci >= g.cols || cj >= g.rows) continue;
        const size_t col =
            static_cast<size_t>(ci) * static_cast<size_t>(g.rows) + static_cast<size_t>(cj);
        for (int32_t q = 0; q < g.col_n[col]; q++) {
          const int32_t f = g.col_first[col] + q;
          const Vec3f d = g.nodes[static_cast<size_t>(f)].origin - at;
          if (d.x * d.x + d.y * d.y > 24 * 24 || std::fabs(d.z) > 24) continue;
          extra.push_back({a, f, NavKind::swim, static_cast<float>(steps) * 0.013f});
          out.sinks++;
          break;
        }
      }
  // A pool's floor walked against its current, waist deep, gets nowhere either (cool1's stepped
  // pool: he swam at its bank for the rest of the map).
  constexpr Vec3f kWaist{0, 0, -1};
  for (size_t a = 0; a < floors && a < wet_floor.size(); a++) {
    if (!wet_floor[a]) continue;
    NavNode& at = g.nodes[a];
    const auto first = g.links.begin() + at.first_link;
    const auto kept = std::remove_if(first, first + at.links, [&](const NavLink& l) {
      return l.kind == NavKind::walk &&
             against_current(world, at.origin, g.nodes[static_cast<size_t>(l.to)].origin, kWaist);
    });
    at.links = static_cast<int32_t>(kept - first);
  }
  // A pool's floor and the water it stands in (the cell it is in, else the one above it).
  // One too shallow to swim in is joined to none: it is the edge of any deep water beside it, as
  // dry floor is (e1m3's shaft down to the ring, its mouth in a knee-deep pool: in, and never out).
  std::vector<uint8_t> afloat(floors, 0);
  for (size_t a = 0; a < floors && a < wet_floor.size(); a++) {
    if (!wet_floor[a]) continue;
    const Vec3f o = g.nodes[a].origin;
    int64_t c = cell_of(o);
    if (c < 0 || g.swim_node[static_cast<size_t>(c)] < 0) c = cell_of({o.x, o.y, o.z + cell});
    if (c < 0 || g.swim_node[static_cast<size_t>(c)] < 0) continue;
    const int32_t w = g.swim_node[static_cast<size_t>(c)];
    extra.push_back({static_cast<int32_t>(a), w, NavKind::swim, set.floor_s});
    extra.push_back({w, static_cast<int32_t>(a), NavKind::swim, set.floor_s});
    out.floor_links += 2;
    afloat[a] = 1;
  }
  // A dry node over water further down than a climb out: off its edge and down into it (the
  // water's top cell within `fall_across`, the fall proven by the move). One a node, the nearest.
  const auto across_span = static_cast<int32_t>(std::ceil(set.fall_across / cell)) + 1;
  const auto fall_ins = [&](size_t a, Vec3f o) {
    const auto ci = static_cast<int32_t>(std::floor((o.x - g.lo.x) / cell));
    const auto cj = static_cast<int32_t>(std::floor((o.y - g.lo.y) / cell));
    const auto ck = static_cast<int32_t>(std::floor((o.z - g.lo.z) / cell));
    int32_t best = -1;
    float best_d = 0;
    Vec3f best_at;
    for (int32_t j = cj - across_span; j <= cj + across_span; j++)
      for (int32_t i = ci - across_span; i <= ci + across_span; i++) {
        if (i < 0 || j < 0 || i >= nx || j >= ny) continue;
        // The top wet cell of this column below the node.
        for (int32_t k = std::min(ck, nz - 1); k >= 0; k--) {
          const int32_t w = g.swim_node[index(i, j, k)];
          if (w < 0) continue;
          Vec3f c = place(i, j, k);
          const float dx = c.x - o.x, dy = c.y - o.y;
          const float d = std::sqrt(dx * dx + dy * dy);
          if (d <= set.fall_across && o.z - c.z > set.climb && (best < 0 || d < best_d) &&
              open_from(world, o, c)) {
            best = w;
            best_d = d;
            best_at = c;
          }
          break;
        }
      }
    if (best < 0) return;
    out.proofs++;
    const float s = fall_in_time(world, set.move, o, best_at, cell * 1.5f, set.prove_s);
    if (s < 0) return;
    extra.push_back({static_cast<int32_t>(a), best, NavKind::swim, s});
    out.falls++;
  };
  // Water he swims in with his feet at its floor, too shallow for a cell (hangar2's sewer, 40 units
  // under the stairs out of it: no jump from it and no swim node by it): its floor's nodes, by
  // their column, and the climb out from the nearest that proves it.
  std::vector<std::vector<int32_t>> shallows(static_cast<size_t>(nx) * static_cast<size_t>(ny));
  for (size_t b = 0; b < floors; b++) {
    const Vec3f p = g.nodes[b].origin;
    const int64_t c = cell_of(p);
    if (c < 0 || g.swim_node[static_cast<size_t>(c)] >= 0 || !swum_at(world, p)) continue;
    shallows[static_cast<size_t>(c) % shallows.size()].push_back(static_cast<int32_t>(b));
  }
  const auto out_of_shallows = [&](size_t a, Vec3f o) {
    const auto ci = static_cast<int32_t>(std::floor((o.x - g.lo.x) / cell));
    const auto cj = static_cast<int32_t>(std::floor((o.y - g.lo.y) / cell));
    const auto reach = static_cast<int32_t>(std::ceil(set.exit_reach / cell));
    std::vector<std::pair<float, int32_t>> by;
    for (int32_t j = std::max(cj - reach, 0); j <= std::min(cj + reach, ny - 1); j++)
      for (int32_t i = std::max(ci - reach, 0); i <= std::min(ci + reach, nx - 1); i++)
        for (const int32_t b :
             shallows[static_cast<size_t>(j) * static_cast<size_t>(nx) + static_cast<size_t>(i)]) {
          const Vec3f d = o - g.nodes[static_cast<size_t>(b)].origin;
          const float dd = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
          if (d.z > kStepUp && d.z <= set.climb && dd <= set.exit_reach) by.push_back({dd, b});
        }
    std::sort(by.begin(), by.end());
    for (size_t x = 0; x < by.size() && static_cast<int>(x) < set.exit_tries; x++) {
      const NavNode& b = g.nodes[static_cast<size_t>(by[x].second)];
      bool joined = false;
      for (int32_t k = 0; k < b.links; k++)
        joined = joined || g.links[static_cast<size_t>(b.first_link) + static_cast<size_t>(k)].to ==
                               static_cast<int32_t>(a);
      if (joined) return;
      if (against_current(world, b.origin, o)) continue;
      out.proofs++;
      const float s = out_time(world, set.move, b.origin, o, set.prove_s);
      if (s < 0) continue;
      extra.push_back({by[x].second, static_cast<int32_t>(a), NavKind::swim, s});
      out.exits++;
      return;
    }
  };
  // A dry edge and the water under it: out by the proven climb, in off the edge.
  const auto span = static_cast<int32_t>(std::ceil(set.exit_reach / cell)) + 1;
  struct Near {
    float d;
    int32_t node;
    Vec3f at;
  };
  std::vector<Near> near;
  for (size_t a = 0; a < floors; a++) {
    if (afloat[a]) continue;
    const Vec3f o = g.nodes[a].origin;
    const auto ci = static_cast<int32_t>(std::floor((o.x - g.lo.x) / cell));
    const auto cj = static_cast<int32_t>(std::floor((o.y - g.lo.y) / cell));
    const auto ck = static_cast<int32_t>(std::floor((o.z - g.lo.z) / cell));
    near.clear();
    for (int32_t k = ck - span; k <= ck; k++)
      for (int32_t j = cj - span; j <= cj + span; j++)
        for (int32_t i = ci - span; i <= ci + span; i++) {
          if (i < 0 || j < 0 || k < 0 || i >= nx || j >= ny || k >= nz) continue;
          const int32_t w = g.swim_node[index(i, j, k)];
          if (w < 0) continue;
          const Vec3f d = place(i, j, k) - o;
          if (d.z > 0 || -d.z > set.climb) continue;
          const float dd = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
          if (dd <= set.exit_reach) near.push_back({dd, w, place(i, j, k)});
        }
    if (near.empty()) {
      out_of_shallows(a, o);
      fall_ins(a, o);
      continue;
    }
    // The nearest first (the cell order breaks a tie: the same graph every build).
    for (size_t x = 1; x < near.size(); x++)
      for (size_t y = x; y > 0 && (near[y].d < near[y - 1].d ||
                                   (near[y].d == near[y - 1].d && near[y].node < near[y - 1].node));
           y--)
        std::swap(near[y], near[y - 1]);
    bool out_proven = false;
    for (size_t x = 0; x < near.size() && static_cast<int>(x) < set.exit_tries; x++) {
      // (The proof's move knows no currents.)
      if (against_current(world, near[x].at, o)) continue;
      out.proofs++;
      float s = out_time(world, set.move, near[x].at, o, set.prove_s);
      if (s < 0 && set.down != nullptr)
        s = out_time(*set.down, set.move, near[x].at, o, set.prove_s);
      if (s < 0) continue;
      extra.push_back({near[x].node, static_cast<int32_t>(a), NavKind::swim, s});
      extra.push_back({static_cast<int32_t>(a), near[x].node, NavKind::swim, set.in_s});
      out.exits++;
      out_proven = true;
      break;
    }
    // No climb out from here (a ledge a swimmer cannot climb: base1's pool room's), but off its
    // edge into the water under it all the same: in by the nearest, the way back out elsewhere.
    if (!out_proven) {
      out_of_shallows(a, o);
      size_t in = 0;
      while (in < near.size() && !open_from(world, o, near[in].at)) in++;
      if (in == near.size()) continue;
      out.proofs++;
      const float s = fall_in_time(world, set.move, o, near[in].at, cell * 1.5f, set.prove_s);
      if (s >= 0) {
        extra.push_back({static_cast<int32_t>(a), near[in].node, NavKind::swim, s});
        out.falls++;
      }
    }
  }
  nav_add_links(g, extra);
  g.counts.by_kind[static_cast<int>(NavKind::swim)] += static_cast<int64_t>(extra.size());
  return out;
}

bool swim_exiting(const SwimField& f, Vec3f p, int32_t& exit_node) {
  exit_node = -1;
  if (f.next.empty()) return false;
  const int32_t i = static_cast<int32_t>(std::floor((p.x - f.lo.x) / f.cell));
  const int32_t j = static_cast<int32_t>(std::floor((p.y - f.lo.y) / f.cell));
  const int32_t k = static_cast<int32_t>(std::floor((p.z - f.lo.z) / f.cell));
  if (i < 0 || j < 0 || k < 0 || i >= f.nx || j >= f.ny || k >= f.nz) return false;
  const size_t c = (static_cast<size_t>(k) * static_cast<size_t>(f.ny) + static_cast<size_t>(j)) *
                       static_cast<size_t>(f.nx) +
                   static_cast<size_t>(i);
  if (f.next[c] != -2) return false;
  exit_node = f.exit_node[c];
  return true;
}

bool swim_wet(const SwimField& f, Vec3f p) {
  if (f.next.empty()) return false;
  const int32_t i = static_cast<int32_t>(std::floor((p.x - f.lo.x) / f.cell));
  const int32_t j = static_cast<int32_t>(std::floor((p.y - f.lo.y) / f.cell));
  const int32_t k = static_cast<int32_t>(std::floor((p.z - f.lo.z) / f.cell));
  if (i < 0 || j < 0 || k < 0 || i >= f.nx || j >= f.ny || k >= f.nz) return false;
  const size_t c = (static_cast<size_t>(k) * static_cast<size_t>(f.ny) + static_cast<size_t>(j)) *
                       static_cast<size_t>(f.nx) +
                   static_cast<size_t>(i);
  return f.exit_node[c] >= 0;
}

namespace {

// The cell at `p` with a way out, or its neighbour nearest the exit (-1: none), one across a face
// before one across an edge or a corner; `steps` the steps from there (one more from a neighbour),
// `here` whether it is the cell at `p` itself.
int64_t way_cell(const SwimField& f, Vec3f p, int32_t& steps, bool& here) {
  if (f.next.empty()) return -1;
  const int32_t ci = static_cast<int32_t>(std::floor((p.x - f.lo.x) / f.cell));
  const int32_t cj = static_cast<int32_t>(std::floor((p.y - f.lo.y) / f.cell));
  const int32_t ck = static_cast<int32_t>(std::floor((p.z - f.lo.z) / f.cell));
  // The cell it is in, or the neighbour nearest its exit (a swimmer at the surface is in a dry
  // cell with the water's top cell under it). Across a corner lies rock as often as water: under
  // the ceiling of jail4's flooded pipe, a hair into the cells above it, he pressed up at a cell
  // of the shaft beyond the corner until the map's end.
  int64_t best = -1;
  int32_t best_steps = 0;
  bool best_face = false;
  for (int32_t k = ck - 1; k <= ck + 1; k++)
    for (int32_t j = cj - 1; j <= cj + 1; j++)
      for (int32_t i = ci - 1; i <= ci + 1; i++) {
        if (i < 0 || j < 0 || k < 0 || i >= f.nx || j >= f.ny || k >= f.nz) continue;
        const size_t c =
            (static_cast<size_t>(k) * static_cast<size_t>(f.ny) + static_cast<size_t>(j)) *
                static_cast<size_t>(f.nx) +
            static_cast<size_t>(i);
        if (f.exit_node[c] < 0) continue;
        const int off = (i != ci ? 1 : 0) + (j != cj ? 1 : 0) + (k != ck ? 1 : 0);
        const int32_t st = f.steps[c] + (off == 0 ? 0 : 1);
        const bool face = off <= 1;
        if (best < 0 || (face && !best_face) || (face == best_face && st < best_steps)) {
          best = static_cast<int64_t>(c);
          best_steps = st;
          best_face = face;
        }
      }
  if (best < 0) return -1;
  const size_t c = static_cast<size_t>(best);
  here = static_cast<int32_t>(c % static_cast<size_t>(f.nx)) == ci &&
         static_cast<int32_t>((c / static_cast<size_t>(f.nx)) % static_cast<size_t>(f.ny)) == cj &&
         static_cast<int32_t>(c / (static_cast<size_t>(f.nx) * static_cast<size_t>(f.ny))) == ck;
  steps = best_steps;
  return best;
}

}  // namespace

int32_t swim_steps(const SwimField& f, Vec3f p) {
  int32_t steps = 0;
  bool here = false;
  return way_cell(f, p, steps, here) < 0 ? -1 : steps;
}

bool swim_next(const SwimField& f, const NavGraph& g, Vec3f p, Vec3f& to) {
  int32_t steps = 0;
  bool here = false;
  const int64_t best = way_cell(f, p, steps, here);
  if (best < 0) return false;
  const size_t c = static_cast<size_t>(best);
  const size_t go = here && f.next[c] >= 0 ? static_cast<size_t>(f.next[c]) : c;
  if (here && f.next[c] == -2) {
    to = g.nodes[static_cast<size_t>(f.exit_node[c])].origin;
    return true;
  }
  const size_t nx = static_cast<size_t>(f.nx), ny = static_cast<size_t>(f.ny);
  const size_t gi = go % nx, gj = (go / nx) % ny, gk = go / (nx * ny);
  to = {f.lo.x + (static_cast<float>(gi) + 0.5f) * f.cell,
        f.lo.y + (static_cast<float>(gj) + 0.5f) * f.cell,
        f.lo.z + (static_cast<float>(gk) + 0.5f + kWetAt[f.wet_cells[go]]) * f.cell};
  return true;
}

}  // namespace ge::shooterbots
