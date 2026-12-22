// The way through's shot buttons on a bridge (way_shots.hpp).
//
// ge:summary A shot button whose node is on a bridge still in: shot at its face from off it
// ge:keywords way_face_shot_buttons shot-button button-face bridge
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#include "bot/brain/way_shots.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/way_bosses.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

constexpr float kWayShotAcross = 900;  // a shot button is shot from this near, units

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

// Whether `o` is at the face `face` of a button whose middle is `at`: out from it, no more than
// 60 degrees off straight out (a node above or beside it sees its edge: r1m4's ledge over it was
// as far out of reach as the one behind).
bool at_face(sh::Vec3f o, sh::Vec3f at, sh::Vec3f face) {
  const sh::Vec3f v = o - at;
  const float out = dot(v, face);
  return out > 0 && out * out >= 0.25f * dot(v, v);
}

// Whether a player's eye at node origin `o` sees button `bs`.
bool sees(const ge::shooterbots::BotView& s, sh::Vec3f o, const ButtonSpot& bs) {
  const sh::HullTrace tr = sh::trace_move(s.sv, {o.x, o.y, o.z + 22 - kShotUnder}, {}, {}, bs.at,
                                          sh::kTraceNoMonsters, -1);
  return way_shot_sees(tr, bs.ent);
}

// How long node after node takes to door `ents` by the graph's links (blast jumps and rides
// aside), from the door back, s; none further than `most`.
std::vector<float> times_to(const NavGraph& g, const std::vector<int>& ents, float most) {
  const auto of_door = [&](int32_t e) {
    return e >= 0 && std::find(ents.begin(), ents.end(), e) != ents.end();
  };
  std::vector<std::vector<std::pair<int32_t, float>>> into(g.nodes.size());
  std::vector<float> time(g.nodes.size(), 1e9f);
  using Row = std::pair<float, int32_t>;
  std::priority_queue<Row, std::vector<Row>, std::greater<>> open;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const NavNode& a = g.nodes[n];
    bool at = of_door(a.mover);
    for (int32_t j = 0; j < a.links; j++) {
      const NavLink& l = g.links[static_cast<size_t>(a.first_link) + static_cast<size_t>(j)];
      if (l.kind == NavKind::rocket || l.kind == NavKind::grenade || l.kind == NavKind::ride)
        continue;
      at = at || of_door(l.mover);
      into[static_cast<size_t>(l.to)].push_back({static_cast<int32_t>(n), l.time_s});
    }
    if (!at) continue;
    time[n] = 0;
    open.push({0.f, static_cast<int32_t>(n)});
  }
  while (!open.empty()) {
    const auto [d, n] = open.top();
    open.pop();
    if (d > time[static_cast<size_t>(n)]) continue;
    for (const auto& [from, link_s] : into[static_cast<size_t>(n)]) {
      const float to = d + link_s;
      if (to > most || to >= time[static_cast<size_t>(from)]) continue;
      time[static_cast<size_t>(from)] = to;
      open.push({to, from});
    }
  }
  return time;
}

// Whether a player at `o` stands on level floor (a buttress's steep face over e3m3's lava holds
// nodes too, and he slid off it as he aimed).
bool level_footing(const ge::shooterbots::BotView& s, sh::Vec3f o) {
  constexpr float kLevelZ = 0.9f;  // the floor's normal, up
  const sh::HullTrace tr = sh::trace_move(s.sv, o, sh::kPlayerMins, sh::kPlayerMaxs,
                                          {o.x, o.y, o.z - 20}, sh::kTraceNoMonsters, -1);
  return tr.fraction < 1 && !tr.startsolid && tr.plane.normal.z >= kLevelZ;
}

}  // namespace

void way_shot_in_time(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s) {
  const NavGraph& g = nav.graph;
  for (ButtonSpot& bs : f.button_spots) {
    if (!bs.shoot || bs.open_s <= 0 || bs.doors.empty()) continue;
    const float most = bs.open_s;
    const std::vector<float> time = times_to(g, bs.doors, most);
    std::vector<std::pair<double, int32_t>> places;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      if (time[n] > most || g.nodes[n].mover >= 0 || (n < g.harm.size() && g.harm[n] != 0) ||
          !nav.main.reached(static_cast<int32_t>(n)) || dist(o, bs.at) >= kShotFrom ||
          !sees(s, o, bs) || !level_footing(s, o))
        continue;
      places.push_back({nav.main.cost(static_cast<int32_t>(n)), static_cast<int32_t>(n)});
    }
    if (places.empty()) continue;
    std::sort(places.begin(), places.end());
    bs.press_nodes.clear();
    for (const auto& [cost, n] : places) bs.press_nodes.push_back(n);
    bs.node = bs.press_nodes.front();
    bs.in_time = true;
  }
}

void way_face_shot_buttons(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s) {
  const NavGraph& g = nav.graph;
  std::vector<uint8_t> on_bridge(g.nodes.size(), 0);
  for (const NavBridge& br : nav.bridges)
    if (!br.floor && !br.touch)
      for (const int32_t n : br.nodes) on_bridge[static_cast<size_t>(n)] = 1;
  for (ButtonSpot& bs : f.button_spots) {
    if (!bs.shoot || bs.node < 0 || !bs.model.empty()) continue;
    // Its face: the other side from the way a press pushes it in (zero for one pressed up or
    // down, whose node is then any that sees it).
    const sh::Vec3f face = bs.push * -1.0f;
    const bool known = dot(face, face) != 0;
    // A node off any bridge still in is kept (one he does not reach is sought among those he
    // does as the plan goes: way_shot_sides, `shotplace`).
    if (on_bridge[static_cast<size_t>(bs.node)] == 0) continue;
    int32_t best = -1;
    float best_d = kWayShotAcross;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      const float dd = dist(o, bs.at);
      if (dd >= best_d || on_bridge[n] != 0 || g.nodes[n].mover >= 0) continue;
      if ((known && !at_face(o, bs.at, face)) || !sees(s, o, bs)) continue;
      best = static_cast<int32_t>(n);
      best_d = dd;
    }
    if (best >= 0) bs.node = best;
  }
}

}  // namespace ge::shooterbots
