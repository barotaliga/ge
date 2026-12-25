// Elevators (`make_elevator`, `nav_cut_shafts`): a car with a stop at each floor that moves only
// when its rider presses a button beside its top, a floor up or down a press (Dissolution of
// Eternity's, r1m7's three floors). The nav rides it as a moving platform between its stops; the
// buttons are kept on it for the pilot to press. A link of the map's own that crosses the shaft
// the car runs up is proven with the car empty; it is kept only where it holds with the car at
// every floor (the car stays where its rider left it).
//
// ge:summary Elevators in the nav: a stop per floor and the buttons that send the car, and the
// ge:summary links across its shaft kept only where they hold with the car at every floor
// ge:keywords nav elevator car floor button call shaft moving-platform stop make_elevator
// ge:keywords nav_cut_shafts new-plat dissolution toggle-door train_elevator trigger_elevator
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <span>
#include <utility>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "core/math.hpp"
#include "shooter/brush_hull.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

bool make_elevator(NavMover& m, int floors, float apart, bool at_top, float speed, float car_mid_z,
                   std::span<const ElevatorButton> buttons) {
  m.stops.clear();
  m.stop_wait_s.clear();
  m.calls.clear();
  if (floors < 2 || apart <= 0) return false;
  const float first = at_top ? -apart * static_cast<float>(floors - 1) : 0.f;
  for (int k = 0; k < floors; k++) {
    m.stops.push_back({m.rest.x, m.rest.y, m.rest.z + first + apart * static_cast<float>(k)});
    m.stop_wait_s.push_back(0);
  }
  m.speed = speed > 0 ? speed : 150.f;
  // A button sends the car a floor from the floor whose car stands under the button's middle by
  // less than a floor (one at the car's own level); pressed from its top there.
  const float mid0 = car_mid_z + first;
  for (const ElevatorButton& b : buttons) {
    const float level = ((b.lo.z + b.hi.z) * 0.5f - mid0) / apart;
    if (level < 0 || level >= static_cast<float>(floors)) continue;
    NavMover::Call c;
    c.lo = b.lo;
    c.hi = b.hi;
    c.stop = static_cast<int32_t>(level);
    c.up = !b.down;
    c.into = b.into;
    c.beside = b.beside;
    if (c.up ? c.stop + 1 >= floors : c.stop == 0) continue;  // a floor it cannot go past
    m.calls.push_back(c);
  }
  if (m.calls.empty()) {
    m.stops.clear();
    m.stop_wait_s.clear();
    return false;
  }
  return true;
}

bool elevator_of(NavMover& m, const EntityBlock& b, std::span<const EntityBlock> blocks,
                 std::span<const ge::shooter::BrushModel> models) {
  const char* model = block_value(b, "model");
  const char* name = block_value(b, "targetname");
  const int own = model && model[0] == '*' ? std::atoi(model + 1) : 0;
  if (own <= 0 || static_cast<size_t>(own) >= models.size() || name == nullptr) return false;
  std::vector<ElevatorButton> buttons;
  for (const EntityBlock& o : blocks) {
    const char* cn = block_value(o, "classname");
    const char* om = block_value(o, "model");
    const char* target = block_value(o, "target");
    const int k = om && om[0] == '*' ? std::atoi(om + 1) : 0;
    if (!cn || std::strcmp(cn, "func_elvtr_button") != 0 || k <= 0 ||
        static_cast<size_t>(k) >= models.size() || !target || std::strcmp(target, name) != 0)
      continue;
    const char* sf = block_value(o, "spawnflags");
    const ge::shooter::BrushModel& bm = models[static_cast<size_t>(k)];
    buttons.push_back({bm.mins, bm.maxs, sf != nullptr && (std::atoi(sf) & 1) != 0});
  }
  const ge::shooter::BrushModel& car = models[static_cast<size_t>(own)];
  const char* cnt = block_value(b, "cnt");
  const char* h = block_value(b, "height");
  const char* sp = block_value(b, "speed");
  const char* sf = block_value(b, "spawnflags");
  const float hv = h ? static_cast<float>(std::atof(h)) : 0.f;
  return make_elevator(m, cnt ? std::atoi(cnt) : 0, hv > 0 ? hv : (car.maxs.z - car.mins.z) - 8,
                       sf != nullptr && (std::atoi(sf) & 8) != 0,
                       sp ? static_cast<float>(std::atof(sp)) : 150.f,
                       (car.mins.z + car.maxs.z) * 0.5f, buttons);
}

namespace {

// Whether anything of the car alone in `car` stops a player coming down on it from `at` to `foot`.
bool stood_under(const ge::shooter::MoveWorld& car, Vec3f at, float foot) {
  return ge::shooter::player_trace(car, at, {at.x, at.y, foot}).fraction < 1;
}

// A car with a hole through its middle (mine2's great lift, a deck round its engine's shaft with
// rails 20 units high along it): how far under its top the floor lies that most of it has. Its
// rails taken for its floor, a rider's feet were never on it: every key let go of for the pit.
float deck_rim(const ge::shooter::MoveWorld& car, const NavMover& m, float top) {
  constexpr float kEach = 32;  // a probe every so often, units
  std::vector<std::pair<float, int>> floors;
  const auto probes = [](float lo, float hi) {
    return static_cast<int>(std::ceil((hi - lo) / kEach - 0.5f));
  };
  for (int i = 0; i < probes(m.absmin.x, m.absmax.x); i++)
    for (int j = 0; j < probes(m.absmin.y, m.absmax.y); j++) {
      const float x = m.absmin.x + (static_cast<float>(i) + 0.5f) * kEach;
      const float y = m.absmin.y + (static_cast<float>(j) + 0.5f) * kEach;
      const Vec3f from{x, y, top + 1};
      const HullTrace down = ge::shooter::player_trace(car, from, {x, y, m.absmin.z});
      if (down.startsolid || down.fraction >= 1) continue;
      const float z = std::round(down.endpos.z);
      const auto at = std::ranges::find(floors, z, &std::pair<float, int>::first);
      if (at == floors.end())
        floors.emplace_back(z, 1);
      else
        at->second++;
    }
  if (floors.empty()) return 0;
  return top - std::ranges::max_element(floors, {}, &std::pair<float, int>::second)->first;
}

}  // namespace

void find_car_floor(NavMover& m) {
  constexpr float kDown = 1;
  ge::shooter::MoveWorld alone;
  alone.solids[alone.count++] = mover_solid(m, m.rest);
  const Vec3f mid = (m.absmin + m.absmax) * 0.5f;
  const float top = m.absmax.z - ge::shooter::kPlayerMins.z;
  float rim = 0;
  if (!stood_under(alone, {mid.x, mid.y, top}, m.absmin.z)) rim = deck_rim(alone, m, top);
  for (int k = 1; top - kDown * static_cast<float>(k) > m.absmin.z; k++) {
    const float z = top - kDown * static_cast<float>(k);
    if (ge::shooter::box_free(alone, {mid.x, mid.y, z}) &&
        !ge::shooter::box_free(alone, {mid.x, mid.y, z - kDown}))
      rim = kDown * static_cast<float>(k);
  }
  // (Its top met a unit off by the traces' own margin is its top.)
  if (rim <= 2) return;
  m.rim = rim;
  m.absmax.z -= rim;
}

bool door_elevator(NavMover& m, const EntityBlock& b, std::span<const EntityBlock> blocks,
                   const ge::shooter::MapSpec& spec) {
  constexpr int kToggle = 32, kStartOpen = 1;  // a door's flags
  constexpr float kCarWide = 64;               // a car's floor is this wide each way, units
  constexpr float kBeside = 40;                // its buttons are in its walls or this near them
  constexpr float kDoorLip = 8, kDoorSpeed = 100;
  const char* cn = block_value(b, "classname");
  const char* name = block_value(b, "targetname");
  const char* an = block_value(b, "angle");
  const char* sf = block_value(b, "spawnflags");
  if (cn == nullptr || std::strcmp(cn, "func_door") != 0 || name == nullptr || an == nullptr ||
      sf == nullptr || (std::atoi(sf) & (kToggle | kStartOpen)) != kToggle)
    return false;
  const int angle = std::atoi(an);
  if (angle != -1 && angle != -2) return false;
  const auto box_of = [&](const EntityBlock& e) {
    const char* model = block_value(e, "model");
    const int k = model && model[0] == '*' ? std::atoi(model + 1) : 0;
    return k > 0 ? map_nav_parts::model_box(spec, k) : map_nav_parts::ModelBox{};
  };
  const map_nav_parts::ModelBox car = box_of(b);
  if (!car.ok || car.maxs.x - car.mins.x < kCarWide || car.maxs.y - car.mins.y < kCarWide)
    return false;
  const char* lp = block_value(b, "lip");
  const char* sp = block_value(b, "speed");
  const float lip = lp ? static_cast<float>(std::atof(lp)) : kDoorLip;
  const float way = (car.maxs.z - car.mins.z) - lip;
  // Either button sends it the way it can go: one by its top is its way down, one by its foot up.
  const bool at_top = angle == -2;
  const float middle = (car.mins.z + car.maxs.z) * 0.5f + (at_top ? 0.f : way);
  std::vector<ElevatorButton> buttons;
  for (const EntityBlock& o : blocks) {
    const char* ocn = block_value(o, "classname");
    const char* target = block_value(o, "target");
    if (ocn == nullptr || std::strcmp(ocn, "func_button") != 0 || target == nullptr ||
        std::strcmp(target, name) != 0)
      continue;
    const map_nav_parts::ModelBox k = box_of(o);
    if (!k.ok || k.mins.x > car.maxs.x + kBeside || k.maxs.x < car.mins.x - kBeside ||
        k.mins.y > car.maxs.y + kBeside || k.maxs.y < car.mins.y - kBeside)
      continue;
    ElevatorButton but{k.mins, k.maxs, (k.mins.z + k.maxs.z) * 0.5f >= middle, {}, false};
    // Where he stands to push it in: off the car's floor for one in the wall beside it.
    const char* way_in = block_value(o, "angle");
    const int into = way_in ? std::atoi(way_in) : 0;
    if (into >= 0 && into % 90 == 0) {
      static constexpr float kWays[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
      const float* w = kWays[(into / 90) % 4];
      but.into = {w[0], w[1], 0};
      const Vec3f mid = (k.mins + k.maxs) * 0.5f, half = (k.maxs - k.mins) * 0.5f;
      const Vec3f at{mid.x - w[0] * (half.x + 17), mid.y - w[1] * (half.y + 17), 0};
      but.beside = at.x + 16 < car.mins.x || at.x - 16 > car.maxs.x || at.y + 16 < car.mins.y ||
                   at.y - 16 > car.maxs.y;
    }
    buttons.push_back(but);
  }
  if (!make_elevator(m, 2, way, at_top, sp ? static_cast<float>(std::atof(sp)) : kDoorSpeed,
                     (car.mins.z + car.maxs.z) * 0.5f, buttons))
    return false;
  // With one button it is ridden that way alone (`sent_all_the_way`): ware1's, down to the yard.
  find_car_floor(m);
  return true;
}

bool train_elevator(NavMover& m, const EntityBlock& b, std::span<const EntityBlock> blocks,
                    const ge::shooter::MapSpec& spec) {
  constexpr float kStraight = 1;  // its floors stand over each other this near, units
  constexpr float kBeside = 8;    // its rider's buttons are in its walls, this near them
  constexpr float kReach = 72;    // and no higher than this over its floor, units
  constexpr float kSpeed = 100;   // a train's, units a second, unless it says
  const char* name = block_value(b, "targetname");
  const char* model = block_value(b, "model");
  const int own = model && model[0] == '*' ? std::atoi(model + 1) : 0;
  if (name == nullptr || own <= 0) return false;
  const map_nav_parts::ModelBox car = map_nav_parts::model_box(spec, own);
  if (!car.ok) return false;
  const auto named = [&](const char* key, const char* who) {
    return who != nullptr && key != nullptr && std::strcmp(key, who) == 0;
  };
  const auto corner = [&](const char* who, Vec3f& at) {
    for (const EntityBlock& c : blocks)
      if (named(block_value(c, "targetname"), who) && block_value(c, "origin") != nullptr) {
        at = map_nav_parts::origin_of(block_value(c, "origin")) - car.mins;
        return true;
      }
    return false;
  };
  struct Press {
    map_nav_parts::ModelBox box;
    float to = 0;  // the height it sends the car to
  };
  std::vector<Press> presses;
  std::vector<Vec3f> stops;
  for (const EntityBlock& lift : blocks) {
    if (!named(block_value(lift, "classname"), "trigger_elevator") ||
        !named(block_value(lift, "target"), name))
      continue;
    for (const EntityBlock& o : blocks) {
      const char* om = block_value(o, "model");
      Vec3f at;
      if (!named(block_value(o, "classname"), "func_button") || om == nullptr || om[0] != '*' ||
          !named(block_value(o, "target"), block_value(lift, "targetname")) ||
          !corner(block_value(o, "pathtarget"), at))
        continue;
      const map_nav_parts::ModelBox k = map_nav_parts::model_box(spec, std::atoi(om + 1));
      if (!k.ok) continue;
      presses.push_back({k, at.z});
      if (std::ranges::none_of(stops, [&](const Vec3f& s) { return s.z == at.z; }))
        stops.push_back(at);
    }
  }
  if (stops.size() < 2) return false;
  for (const Vec3f& s : stops)
    if (std::fabs(s.x - stops[0].x) > kStraight || std::fabs(s.y - stops[0].y) > kStraight)
      return false;
  std::ranges::sort(stops, {}, &Vec3f::z);
  NavMover up = m;
  up.stops = stops;
  up.stop_wait_s.assign(stops.size(), 0);
  up.calls.clear();
  const char* sp = block_value(b, "speed");
  up.speed = sp ? static_cast<float>(std::atof(sp)) : kSpeed;
  find_car_floor(up);
  const float floor = up.absmax.z - up.rest.z;  // the car's floor over its place
  for (const Press& p : presses) {
    const Vec3f lo = car.mins + stops[0], hi = car.maxs + stops[0];
    if (p.box.mins.x > hi.x + kBeside || p.box.maxs.x < lo.x - kBeside ||
        p.box.mins.y > hi.y + kBeside || p.box.maxs.y < lo.y - kBeside)
      continue;
    const float mid = (p.box.mins.z + p.box.maxs.z) * 0.5f;
    for (size_t k = 0; k < stops.size(); k++) {
      const float over = mid - (stops[k].z + floor);
      if (over < 0 || over > kReach || p.to == stops[k].z) continue;
      up.calls.push_back(
          {p.box.mins, p.box.maxs, static_cast<int32_t>(k), p.to > stops[k].z, {}, false});
    }
  }
  if (up.calls.empty()) return false;
  m = up;
  return true;
}

int64_t nav_cut_shafts(const MoveWorld& world, const MoveSettings& move, NavGraph& g,
                       std::span<const NavMover> movers) {
  int64_t cut = 0;
  for (const NavMover& m : movers) {
    if (!elevator(m) || world.count >= kMaxSolids) continue;
    // The car's whole way, its box at the bottom stop to its box at the top.
    Vec3f lo = m.absmin, hi = m.absmax;
    for (const Vec3f& at : m.stops) {
      const Vec3f d = at - m.rest;
      lo = {std::min(lo.x, m.absmin.x + d.x), std::min(lo.y, m.absmin.y + d.y),
            std::min(lo.z, m.absmin.z + d.z)};
      hi = {std::max(hi.x, m.absmax.x + d.x), std::max(hi.y, m.absmax.y + d.y),
            std::max(hi.z, m.absmax.z + d.z)};
    }
    std::vector<NavLink> links;
    links.reserve(g.links.size());
    for (size_t a = 0; a < g.nodes.size(); a++) {
      NavNode& n = g.nodes[a];
      const int32_t first = static_cast<int32_t>(links.size());
      for (int32_t k = 0; k < n.links; k++) {
        const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
        const Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin;
        const bool own = l.mover == m.ent || n.mover == m.ent ||
                         g.nodes[static_cast<size_t>(l.to)].mover == m.ent;
        const bool proven = l.kind == NavKind::walk || l.kind == NavKind::drop ||
                            (l.kind == NavKind::jump && !l.updraft);
        const Vec3f blo{std::min(n.origin.x, to.x) + kPlayerMins.x,
                        std::min(n.origin.y, to.y) + kPlayerMins.y,
                        std::min(n.origin.z, to.z) + kPlayerMins.z};
        const Vec3f bhi{std::max(n.origin.x, to.x) + kPlayerMaxs.x,
                        std::max(n.origin.y, to.y) + kPlayerMaxs.y,
                        std::max(n.origin.z, to.z) + kPlayerMaxs.z};
        bool holds = true;
        if (!own && proven && blo.x < hi.x && bhi.x > lo.x && blo.y < hi.y && bhi.y > lo.y &&
            blo.z < hi.z && bhi.z > lo.z) {
          for (size_t s = 0; s < m.stops.size() && holds; s++) {
            // Not at a floor that puts the car where the link starts (r1m7's pit under the car at
            // the bottom: a jump out of it, fallen into with the car away, holds whenever he can
            // stand there; cut, he waited in the pit for the car for good).
            const Vec3f d = m.stops[s] - m.rest;
            const Vec3f clo = m.absmin + d, chi = m.absmax + d;
            if (n.origin.x + kPlayerMins.x < chi.x - 1 && n.origin.x + kPlayerMaxs.x > clo.x + 1 &&
                n.origin.y + kPlayerMins.y < chi.y - 1 && n.origin.y + kPlayerMaxs.y > clo.y + 1 &&
                n.origin.z + kPlayerMins.z < chi.z - 1 && n.origin.z + kPlayerMaxs.z > clo.z + 1)
              continue;
            MoveWorld there = world;
            there.solids[there.count++] = mover_solid(m, m.stops[s]);
            holds = prove_link(there, move, n.origin, to, l.kind, l.speed, g.set).reached;
          }
        }
        if (!holds) {
          cut++;
          continue;
        }
        links.push_back(l);
      }
      n.first_link = first;
      n.links = static_cast<int32_t>(links.size()) - first;
    }
    g.links = std::move(links);
  }
  return cut;
}

}  // namespace ge::shooterbots
