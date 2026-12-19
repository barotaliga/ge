// A built bot map's lifts, bobbing platforms and blast jumps (q3_botmap_movers.hpp says what is
// made and why).
//
// ge:summary A built bot map's lifts, bobbing platforms and blast jumps, from the map's entities
// ge:keywords q3 bot-map aas-build botmap movers elevator func-plat func-bobbing rocket-jump
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "shooters_edge/q3/server/q3_botmap_movers.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>

#include "core/math.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
namespace br = ge::brush;

constexpr int32_t kCostLiftStart = 50, kCostBob = 300, kCostBlast = 500, kForesightFrames = 30;
// How far an area's floor may be from a platform's top to board or leave it.
constexpr float kBoardReach = 192, kBoardUp = 32, kBoardDown = 128, kBoardStep = 32;
// A blast jump's goal: this much higher than its start at least, a run under this speed.
constexpr float kBlastRise = 64, kBlastRun = 300;
// A body's origin above the floor it stands on, as a bobbing platform's top is reckoned.
constexpr float kStandHeight = 24;
// A train's round of stops is read this far at most.
constexpr size_t kTrainStops = 64;

float number_of(const br::Entity& e, const char* key) {
  return std::strtof(e.get(key).c_str(), nullptr);
}

sh::Vec3f level(sh::Vec3f v) { return {v.x, v.y, 0}; }

// A brush entity's model number (0: none of its own) and its box.
int32_t model_box(const br::Map& map, const br::Entity& e, sh::Vec3f& mins, sh::Vec3f& maxs) {
  const std::string& model = e.get("model");
  if (model.size() < 2 || model[0] != '*') return 0;
  const auto n = std::strtol(model.c_str() + 1, nullptr, 10);
  if (n <= 0 || static_cast<size_t>(n) >= map.models.size()) return 0;
  const br::Model& m = map.models[static_cast<size_t>(n)];
  mins = {m.mins[0], m.mins[1], m.mins[2]};
  maxs = {m.maxs[0], m.maxs[1], m.maxs[2]};
  return static_cast<int32_t>(n);
}

bool joined(const Q3BotMoverAsk& ask, int32_t from, int32_t to) {
  for (const Q3AasWay& w : ask.made[static_cast<size_t>(from)])
    if (w.area == to) return true;
  return false;
}

int32_t area_flags(const Q3Aas& aas, int32_t a) {
  return a > 0 ? aas.settings[static_cast<size_t>(a)].flags : 0;
}

void made(std::vector<Q3BotWayMade>& out, int32_t from, int32_t to, Q3Travel kind, sh::Vec3f start,
          sh::Vec3f end, int32_t face, int32_t edge, int32_t cost) {
  Q3BotWayMade m;
  m.from = from;
  m.way.area = to;
  m.way.face = face;
  m.way.edge = edge;
  m.way.start = start;
  m.way.end = end;
  m.way.kind = static_cast<int32_t>(kind);
  m.way.time = static_cast<uint16_t>(std::clamp(cost, 0, 65535));
  out.push_back(m);
}

// The 8 spots round a box's edge, level: the sides' middles, then the corners.
std::array<sh::Vec3f, 8> round_spots(sh::Vec3f lo, sh::Vec3f hi) {
  const sh::Vec3f mid = (lo + hi) * 0.5f;
  return {{{lo.x, mid.y, 0},
           {mid.x, hi.y, 0},
           {hi.x, mid.y, 0},
           {mid.x, lo.y, 0},
           {lo.x, hi.y, 0},
           {hi.x, hi.y, 0},
           {hi.x, lo.y, 0},
           {lo.x, lo.y, 0}}};
}

// The first area at `p` or up to 60 units above it, in steps of 4, that a body stands or swims
// in and `fits` accepts; `p` is left where it was found. 0 when none.
template <typename Fits>
int32_t footing(const Q3Aas& aas, sh::Vec3f& p, Fits fits) {
  for (int k = 0; k < 16; ++k, p.z += 4) {
    const int32_t a = ge::gen3::aas_area_at(aas, p);
    if (a > 0 && (area_flags(aas, a) & (kQ3AasGrounded | kQ3AasLiquid)) && fits(a, p)) return a;
  }
  return 0;
}

// The closest points of segments p0-p1 and q0-q1 (`a` on the first, `b` on the second); parallel
// ones meet at the middle of their overlap. Returns the distance.
float closest_between(sh::Vec3f p0, sh::Vec3f p1, sh::Vec3f q0, sh::Vec3f q1, sh::Vec3f& a,
                      sh::Vec3f& b) {
  const sh::Vec3f d1 = p1 - p0, d2 = q1 - q0, r = p0 - q0;
  const float aa = sh::dot(d1, d1), ee = sh::dot(d2, d2), f = sh::dot(d2, r);
  float s = 0, t = 0;
  if (aa <= 1e-6f && ee <= 1e-6f) {
    s = t = 0;
  } else if (aa <= 1e-6f) {
    t = std::clamp(f / ee, 0.0f, 1.0f);
  } else {
    const float c = sh::dot(d1, r);
    if (ee <= 1e-6f) {
      s = std::clamp(-c / aa, 0.0f, 1.0f);
    } else {
      const float bb = sh::dot(d1, d2), denom = aa * ee - bb * bb;
      if (denom <= 1e-6f * aa * ee) {
        // Parallel: the overlap of q's ends seen along p, and its middle.
        const float u0 = sh::dot(q0 - p0, d1) / aa, u1 = sh::dot(q1 - p0, d1) / aa;
        const float lo = std::max(0.0f, std::min(u0, u1)), hi = std::min(1.0f, std::max(u0, u1));
        s = lo <= hi ? 0.5f * (lo + hi) : (u0 + u1 < 0 ? 0.0f : 1.0f);
      } else {
        s = std::clamp((bb * f - c * ee) / denom, 0.0f, 1.0f);
      }
      t = std::clamp((bb * s + f) / ee, 0.0f, 1.0f);
      s = std::clamp((bb * t - c) / aa, 0.0f, 1.0f);
    }
  }
  a = p0 + d1 * s;
  b = q0 + d2 * t;
  return sh::length(b - a);
}

struct Meeting {  // where an area's floor meets a platform's top
  int32_t area = 0;
  sh::Vec3f start, end;
};

// Every area whose floor edge meets the rectangle `top` close enough to board it (`onto`: from
// the floor onto the top) or to leave it (from the top onto the floor).
std::vector<Meeting> meetings(const Q3BotMoverAsk& ask, const std::array<sh::Vec3f, 4>& top,
                              bool onto) {
  const Q3Aas& aas = ask.aas;
  std::vector<Meeting> out;
  for (size_t i = 1; i < aas.areas.size(); ++i) {
    const Q3AasArea& area = aas.areas[i];
    float best = 1e9f;
    sh::Vec3f on_floor, on_top;
    int32_t best_face = -1;
    for (int32_t k = 0; k < area.face_count; ++k) {
      const int32_t f =
          std::abs(aas.face_index[static_cast<size_t>(area.first_face) + static_cast<size_t>(k)]);
      const Q3AasFace& face = aas.faces[static_cast<size_t>(f)];
      if (!(face.flags & kQ3AasFaceGround)) continue;
      for (int32_t e = 0; e < face.edge_count; ++e) {
        const int32_t signed_edge =
            aas.edge_index[static_cast<size_t>(face.first_edge) + static_cast<size_t>(e)];
        const Q3AasEdge& edge = aas.edges[static_cast<size_t>(std::abs(signed_edge))];
        const sh::Vec3f v0 = aas.corners[static_cast<size_t>(edge.v[0])];
        const sh::Vec3f v1 = aas.corners[static_cast<size_t>(edge.v[1])];
        for (size_t l = 0; l < top.size(); ++l) {
          sh::Vec3f a, b;
          const float d = closest_between(v0, v1, top[l], top[(l + 1) % top.size()], a, b);
          if (d < best) best = d, on_floor = a, on_top = b, best_face = f;
        }
      }
    }
    if (best > kBoardReach) continue;
    sh::Vec3f start = onto ? on_floor : on_top, end = onto ? on_top : on_floor;
    const float across = sh::length(level(end - start));
    if (across > ask.far || end.z - kBoardUp > start.z || end.z < start.z - kBoardDown) continue;
    float speed = 0;
    if (across > kBoardStep && !ge::gen3::aas_jump_run_speed(ask.ph, 0, start, end, speed))
      continue;
    start.z += 1;
    end.z += 1;
    // Onto the floor's own face (over it) at the same height, or only downwards.
    const Q3AasFace& face = aas.faces[static_cast<size_t>(best_face)];
    const Q3AasPlane& plane = aas.planes[static_cast<size_t>(face.plane)];
    sh::Vec3f test = onto ? end : start;
    if (std::abs(plane.normal.z) > 1e-6f)
      test.z = (plane.dist - plane.normal.x * test.x - plane.normal.y * test.y) / plane.normal.z;
    if (!ge::gen3::aas_inside_face(aas, face, plane.normal, test, 0.1f) && end.z - 16 > start.z)
      continue;
    out.push_back({static_cast<int32_t>(i), start, end});
  }
  return out;
}

// The parts an item plays that make its place worth a blast jump: the heavy weapons, the big armour
// and health, the powers.
constexpr gc::ItemRole kWorthABlast[] = {
    gc::ItemRole::rapid_heavy,   gc::ItemRole::lobber,       gc::ItemRole::launcher,
    gc::ItemRole::beam,          gc::ItemRole::energy,       gc::ItemRole::blast,
    gc::ItemRole::armour_medium, gc::ItemRole::armour_heavy, gc::ItemRole::health_mega,
    gc::ItemRole::damage,        gc::ItemRole::invulnerable,
};

bool worth_a_blast(gc::ItemRole r) {
  return std::find(std::begin(kWorthABlast), std::end(kWorthABlast), r) != std::end(kWorthABlast);
}

}  // namespace

sh::Vec3f q3_botmap_point(const std::string& text) {
  sh::Vec3f v{};
  const char* at = text.c_str();
  float* parts[3] = {&v.x, &v.y, &v.z};
  for (float* part : parts) {
    char* next = nullptr;
    *part = std::strtof(at, &next);
    if (next == at) break;
    at = next;
  }
  return v;
}

void q3_botmap_lifts(const Q3BotMoverAsk& ask, const br::Map& map, std::vector<Q3BotWayMade>& out) {
  const Q3Aas& aas = ask.aas;
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "func_plat") continue;
    sh::Vec3f mins, maxs;
    const int32_t model = model_box(map, e, mins, maxs);
    if (model == 0) continue;
    const sh::Vec3f origin = q3_botmap_point(e.get("origin"));
    float lip = number_of(e, "lip"), height = number_of(e, "height"), speed = number_of(e, "speed");
    if (lip == 0) lip = 8;
    if (height == 0) height = maxs.z - mins.z - lip;
    if (speed == 0) speed = 200;
    const float foot = maxs.z - height + 2, head = maxs.z + 2;
    const sh::Vec3f middle = origin + (mins + maxs) * 0.5f;
    sh::Vec3f lo = mins - sh::Vec3f{1, 1, 1}, hi = maxs + sh::Vec3f{1, 1, 1};
    const auto inside = [&](sh::Vec3f p) {
      return p.x >= origin.x + lo.x && p.x <= origin.x + hi.x && p.y >= origin.y + lo.y &&
             p.y <= origin.y + hi.y && p.z >= origin.z + lo.z && p.z <= origin.z + hi.z;
    };
    const auto cost = kCostLiftStart + static_cast<int32_t>(height * 100 / speed);
    for (const sh::Vec3f spot : round_spots(lo, hi)) {
      sh::Vec3f board{origin.x + spot.x, origin.y + spot.y, foot + 16};
      const int32_t from = footing(aas, board, [](int32_t, sh::Vec3f) { return true; });
      if (from == 0) continue;
      // The start: 24 units out from the platform's middle at its foot.
      sh::Vec3f out_dir = board - sh::Vec3f{middle.x, middle.y, foot};
      sh::normalize(out_dir);
      const sh::Vec3f start{board.x + 24 * out_dir.x, board.y + 24 * out_dir.y, board.z};
      if (inside(start)) continue;
      const sh::Vec3f deck{middle.x, middle.y, head + 32};
      sh::Vec3f ring_lo = lo, ring_hi = hi;
      for (int ring = 0; ring < 3; ++ring) {
        ring_lo = ring_lo - sh::Vec3f{4, 4, 4};
        ring_hi = ring_hi + sh::Vec3f{4, 4, 4};
        bool found = false;
        for (const sh::Vec3f s : round_spots(ring_lo, ring_hi)) {
          sh::Vec3f off{origin.x + s.x, origin.y + s.y, head + 16};
          const int32_t to = footing(aas, off, [&](int32_t, sh::Vec3f p) {
            const Q3AasHit line = ge::gen3::aas_trace(aas, deck, {p.x, p.y, p.z + 1},
                                                      kQ3AasPresenceCrouch, nullptr, -1);
            return line.fraction >= 1;
          });
          if (to == 0 || to == from || !(area_flags(aas, to) & kQ3AasGrounded)) continue;
          if (joined(ask, from, to)) continue;
          bool twice = false;
          for (const Q3BotWayMade& m : out) twice = twice || (m.from == from && m.way.area == to);
          if (twice) continue;
          made(out, from, to, Q3Travel::elevator, start, off, model, static_cast<int32_t>(height),
               cost);
          found = true;
        }
        if (found) break;
      }
    }
  }
}

namespace {

// A platform that travels along one axis (0 x, 1 y, 2 up) between two ends, its middle at
// `ends[0]` and `ends[1]`: `mins`..`maxs` is its box anywhere (only its size counts). Every area
// that boards its top at one end and every area it leaves at the other are joined as a bobbing
// platform's way (up and down: carried up only; level: both ways, unless `one_way`), named by
// `flags` (whose low bits give the axis) and `model`.
void carry(const Q3BotMoverAsk& ask, std::vector<Q3BotWayMade>& out, int32_t model, int32_t flags,
           int axis, sh::Vec3f mins, sh::Vec3f maxs, std::array<sh::Vec3f, 2> ends,
           bool one_way = false) {
  const Q3Aas& aas = ask.aas;
  const sh::Vec3f mid = (mins + maxs) * 0.5f;
  std::array<std::array<sh::Vec3f, 4>, 2> tops;
  std::array<sh::Vec3f, 2> stand;
  const float up = maxs.z - mid.z + kStandHeight;
  for (size_t k = 0; k < 2; ++k) {
    const sh::Vec3f c = ends[k];
    const float z = c.z + up;
    tops[k] = {{{maxs.x - mid.x + c.x, maxs.y - mid.y + c.y, z},
                {maxs.x - mid.x + c.x, mins.y - mid.y + c.y, z},
                {mins.x - mid.x + c.x, mins.y - mid.y + c.y, z},
                {mins.x - mid.x + c.x, maxs.y - mid.y + c.y, z}}};
    stand[k] = {c.x, c.y, z};
  }
  if (ge::gen3::aas_area_at(aas, stand[0]) == 0 || ge::gen3::aas_area_at(aas, stand[1]) == 0)
    return;
  const int passes = axis == 2 || one_way ? 1 : 2;
  for (int pass = 0; pass < passes; ++pass) {
    const auto board = static_cast<size_t>(pass), leave = 1 - board;
    const std::vector<Meeting> ons = meetings(ask, tops[board], true);
    const std::vector<Meeting> offs = meetings(ask, tops[leave], false);
    const int32_t edge = (static_cast<int32_t>(ends[board][axis]) << 16) |
                         (static_cast<int32_t>(ends[leave][axis]) & 0xFFFF);
    for (const Meeting& on : ons) {
      // The start goes back from the edge into the boarding area, to where it crosses into the
      // next area or 16 units.
      // At a corner the way straight back may run into a wall: then back along the travel only.
      sh::Vec3f start{};
      bool inside = false;
      const sh::Vec3f away = level(on.start - stand[board]);
      sh::Vec3f side{};
      const int along = axis < 2 ? axis : std::abs(away.x) >= std::abs(away.y) ? 0 : 1;
      side[along] = away[along];
      for (sh::Vec3f back : {away, side}) {
        sh::normalize(back);
        const sh::Vec3f a = on.start + back, b = on.start + back * 16;
        const std::vector<Q3AasCrossing> crossed = ge::gen3::aas_trace_areas(aas, a, b, 10);
        if (crossed.empty()) continue;
        start = crossed.size() > 1 ? crossed[1].at : b;
        inside = ge::gen3::aas_area_at(aas, start) != 0;
        if (inside) break;
      }
      if (!inside) continue;
      for (const Meeting& off : offs) {
        if (off.area == on.area || ge::gen3::aas_area_at(aas, off.end) == 0) continue;
        made(out, on.area, off.area, Q3Travel::func_bob, start, off.end, (flags << 16) | model,
             edge, kCostBob);
      }
    }
  }
}

const br::Entity* named(const br::Map& map, const std::string& name) {
  if (name.empty()) return nullptr;
  for (const br::Entity& e : map.entities)
    if (e.get("targetname") == name) return &e;
  return nullptr;
}

}  // namespace

void q3_botmap_bobbing(const Q3BotMoverAsk& ask, const br::Map& map,
                       std::vector<Q3BotWayMade>& out) {
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "func_bobbing") continue;
    sh::Vec3f mins, maxs;
    const int32_t model = model_box(map, e, mins, maxs);
    if (model == 0) continue;
    float height = number_of(e, "height");
    if (height == 0) height = 32;
    const sh::Vec3f origin = q3_botmap_point(e.get("origin"));
    mins = mins + origin;
    maxs = maxs + origin;
    const sh::Vec3f mid = (mins + maxs) * 0.5f;
    const auto flags = static_cast<int32_t>(std::strtol(e.get("spawnflags").c_str(), nullptr, 10));
    const int axis = (flags & 1) ? 0 : (flags & 2) ? 1 : 2;
    std::array<sh::Vec3f, 2> ends = {mid, mid};
    ends[0][axis] -= height;
    ends[1][axis] += height;
    carry(ask, out, model, flags, axis, mins, maxs, ends);
  }
}

void q3_botmap_trains(const Q3BotMoverAsk& ask, const br::Map& map,
                      std::vector<Q3BotWayMade>& out) {
  // Quake's and Quake II's trains put the model's lowest corner on each path corner.
  if (map.family == br::Family::v46) return;
  for (const br::Entity& e : map.entities) {
    if (e.get("classname") != "func_train") continue;
    sh::Vec3f mins, maxs;
    const int32_t model = model_box(map, e, mins, maxs);
    if (model == 0) continue;
    // The round of stops: back to the first, every stop one the train leaves again on its own.
    std::vector<const br::Entity*> stops;
    const br::Entity* at = named(map, e.get("target"));
    while (at != nullptr && stops.size() < kTrainStops &&
           std::find(stops.begin(), stops.end(), at) == stops.end()) {
      stops.push_back(at);
      at = named(map, at->get("target"));
    }
    if (stops.size() < 2 || at != stops.front()) continue;
    const bool round = stops.size() > 2;
    bool held = false;
    for (const br::Entity* s : stops) held = held || (round && number_of(*s, "wait") < 0);
    if (held) continue;
    const sh::Vec3f mid = (mins + maxs) * 0.5f;
    const size_t legs = round ? stops.size() : 1;
    for (size_t i = 0; i < legs; ++i) {
      const br::Entity& next = *stops[(i + 1) % stops.size()];
      // A Quake II stop that jumps the train there is no ride.
      if (map.family == br::Family::v38 &&
          (static_cast<int32_t>(number_of(next, "spawnflags")) & 1))
        continue;
      const sh::Vec3f p = q3_botmap_point(stops[i]->get("origin")),
                      q = q3_botmap_point(next.get("origin"));
      const sh::Vec3f along = q - p;
      int axis = -1;
      for (int k = 0; k < 3; ++k) {
        if (along[k] == 0) continue;
        axis = axis < 0 ? k : 3;
      }
      if (axis < 0 || axis > 2) continue;
      const std::array<sh::Vec3f, 2> ends = {p - mins + mid, q - mins + mid};
      const int32_t flags = (axis == 0 ? 1 : axis == 1 ? 2 : 0) | (round ? kQ3BotTrainLeg : 0);
      carry(ask, out, model, flags, axis, mins, maxs, ends, round);
    }
  }
}

int32_t q3_botmap_blast_jumps(const Q3BotMoverAsk& ask, Q3Aas& aas, const br::Map& map,
                              const Q3BotBlastGear& gear, std::vector<Q3BotWayMade>& out) {
  if (gear.items == nullptr || gear.blast <= 0) return 0;
  // The goals: the areas of the items worth a blast jump, and every jump pad area.
  const sh::Vec3f box{15, 15, 15};
  std::vector<int32_t> goals;
  for (const br::Entity& e : map.entities) {
    const auto flags = static_cast<int32_t>(std::strtol(e.get("spawnflags").c_str(), nullptr, 10));
    const gc::ItemRole* role = nullptr;
    if (const gc::ItemReading* r = gc::read_item(*gear.items, e.get("classname"), flags))
      role = &r->role;
    if (role == nullptr || !worth_a_blast(*role) || e.get("origin").empty()) continue;
    sh::Vec3f at = q3_botmap_point(e.get("origin"));
    if (!(flags & 1)) ge::gen3::aas_drop_to_floor(ask.solids, at, box * -1.0f, box);
    int32_t a = ge::gen3::aas_area_at(aas, at);
    if (a == 0 || !(area_flags(aas, a) & kQ3AasGrounded))
      for (const int32_t b : ge::gen3::aas_box_areas(aas, at - box, at + box, 16))
        if (area_flags(aas, b) & kQ3AasGrounded) {
          a = b;
          break;
        }
    if (a > 0) goals.push_back(a);
  }
  for (size_t i = 1; i < aas.settings.size(); ++i)
    if (aas.settings[i].contents & kQ3AasJumpPad) goals.push_back(static_cast<int32_t>(i));
  std::sort(goals.begin(), goals.end());
  goals.erase(std::unique(goals.begin(), goals.end()), goals.end());
  for (const int32_t g : goals) aas.settings[static_cast<size_t>(g)].flags |= kQ3AasBlastGoal;

  int32_t foresights = 0;
  for (size_t i = 1; i < aas.areas.size(); ++i) {
    const Q3AasAreaSettings& s = aas.settings[i];
    if (!(s.flags & kQ3AasGrounded) || (s.flags & kQ3AasLiquid)) continue;
    if (s.contents & (kQ3AasJumpPad | kQ3AasTeleporter)) continue;
    const auto from = static_cast<int32_t>(i);
    sh::Vec3f start = aas.areas[i].center;
    const Q3AasHit down = ge::gen3::aas_trace(aas, start, {start.x, start.y, start.z - 1000},
                                              kQ3AasPresenceCrouch, nullptr, -1);
    if (down.start_solid) continue;
    start = down.end;
    float lift = -1;  // worked out at the first goal high enough
    for (const int32_t to : goals) {
      if (to == from || joined(ask, from, to)) continue;
      const Q3AasArea& goal = aas.areas[static_cast<size_t>(to)];
      if (goal.maxs.z < aas.areas[i].mins.z) continue;
      for (int32_t k = 0; k < goal.face_count; ++k) {
        const int32_t f =
            std::abs(aas.face_index[static_cast<size_t>(goal.first_face) + static_cast<size_t>(k)]);
        const Q3AasFace& face = aas.faces[static_cast<size_t>(f)];
        if (!(face.flags & kQ3AasFaceGround)) continue;
        sh::Vec3f centre{};
        for (int32_t v = 0; v < face.edge_count; ++v) {
          const int32_t se =
              aas.edge_index[static_cast<size_t>(face.first_edge) + static_cast<size_t>(v)];
          const Q3AasEdge& edge = aas.edges[static_cast<size_t>(std::abs(se))];
          centre = centre + aas.corners[static_cast<size_t>(edge.v[se < 0 ? 1 : 0])];
        }
        centre = centre * (1.0f / static_cast<float>(std::max(1, face.edge_count)));
        if (centre.z < start.z + kBlastRise) continue;
        if (lift < 0) lift = ge::gen3::aas_weapon_jump_speed(ask.solids, ask.ph, start, gear.blast);
        float run = 0;
        if (!ge::gen3::aas_jump_run_speed(ask.ph, lift, start, centre, run) || run >= kBlastRun)
          continue;
        sh::Vec3f toward = level(centre - start);
        sh::normalize(toward);
        Q3AasMoveAsk m;
        m.origin = start;
        m.velocity = {0, 0, lift};
        m.on_ground = true;
        m.wish = toward * run;
        m.wish_frames = kForesightFrames;
        m.frames = kForesightFrames;
        m.frame_time = 0.1f;
        m.stop = q3se::kEnterWater | q3se::kEnterSlime | q3se::kEnterLava | q3se::kHardLanding |
                 q3se::kJumpPad | q3se::kHitGround | q3se::kGroundInArea;
        m.stop_area = to;
        Q3AasMove move;
        ++foresights;
        ge::gen3::aas_predict(aas, nullptr, ask.liquids, ask.ph, m, move);
        if (move.frames >= kForesightFrames) continue;
        if (move.stopped_by & (q3se::kEnterSlime | q3se::kEnterLava | q3se::kHardLanding)) continue;
        if (!(move.stopped_by & (q3se::kGroundInArea | q3se::kJumpPad))) continue;
        made(out, from, to, Q3Travel::rocket_jump, start, centre, 0, 0, kCostBlast);
        break;
      }
    }
  }
  return foresights;
}

}  // namespace shooters_edge::server
