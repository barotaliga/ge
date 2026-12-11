// Quake II's protocol 34 server messages, what a client is sent (q2_wire.hpp): the view's
// clusters and area bits, what it hears, which entities it keeps, and the sight's links.
//
// ge:summary Quake II's wire, server side: a client's sight, hearing, area bits and kept entities
// ge:keywords q2 wire pvs phs area-bits sight hearing
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_wire_test.cpp
#include "shooters_edge/q2/server/q2_wire_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_wire;

bool q2_sight_view(Q2Wire& w, const float eye[3]) {
  w.area = 0;
  w.area_bits.clear();
  if (w.sight == nullptr || w.sight->map == nullptr) return false;
  const ge::brush::Map& m = *w.sight->map;
  ge::brush::clusters_seen_from(m, eye, 8.0f, w.seen);
  ge::brush::clusters_heard_from(m, eye, w.heard);
  if (!m.areas.empty() && !w.sight->groups.empty()) {
    w.area = ge::brush::area_at(m, eye);
    const size_t n = m.areas.size();
    w.area_bits.assign((n + 7) / 8, w.area == 0 ? 0xff : 0);
    if (w.area != 0)
      for (size_t a = 1; a < n; a++)
        if (ge::brush::areas_connected(w.sight->groups, w.area, int32_t(a)))
          w.area_bits[a / 8] |= uint8_t(1u << (a % 8));
  }
  return true;
}

void q2_write_area_bits(std::vector<uint8_t>& out, const Q2Wire& w) {
  if (w.area_bits.empty()) {
    out.push_back(32);
    out.insert(out.end(), 32, 0xFF);
    return;
  }
  out.push_back(static_cast<uint8_t>(w.area_bits.size()));
  out.insert(out.end(), w.area_bits.begin(), w.area_bits.end());
}

namespace detail::q2_wire {

bool bit(const std::vector<uint8_t>& bits, int32_t c) {
  return c >= 0 && size_t(c) / 8 < bits.size() && ((bits[size_t(c) / 8] >> (c % 8)) & 1) != 0;
}

// Whether sound `e` may leave its position out for this viewer, so his client plays it on its
// entity as it moves: the entity is in the frame just written, is not a brush model (a door's
// sound is placed at its middle, not its origin) and stands where the sound was made.
bool follows(const Q2Wire& w, const RulesCommon& c, const NetEvent& e) {
  if (e.ent <= 0 || size_t(e.ent) >= w.last.size()) return false;
  const Q2EntityState& s = w.last[size_t(e.ent)];
  if (!s.present || s.model[0] == 0) return false;
  if (size_t(s.model[0]) < c.models.size() && !c.models[size_t(s.model[0])].empty() &&
      c.models[size_t(s.model[0])][0] == '*')
    return false;
  const float at[3] = {e.origin.x, e.origin.y, e.origin.z};
  for (int k = 0; k < 3; k++)
    if (std::abs(static_cast<float>(s.origin[k]) / 8.0f - at[k]) > 1.0f) return false;
  return true;
}

}  // namespace detail::q2_wire

bool q2_sight_hears(const Q2Wire& w, const float ear[3], sh::Vec3f at) {
  const ge::brush::Map& m = *w.sight->map;
  if (m.leaves.empty()) return true;
  const float p[3] = {at.x, at.y, at.z};
  const int32_t from = m.leaves[ge::brush::leaf_at(m, p)].cluster;
  const int32_t to = m.leaves[ge::brush::leaf_at(m, ear)].cluster;
  if (!m.phs.empty() && !ge::brush::cluster_hears(m, from, to)) return false;
  if (w.sight->groups.empty() || m.areas.empty()) return true;
  const int32_t a = ge::brush::area_at(m, p), b = ge::brush::area_at(m, ear);
  return a != 0 && b != 0 && ge::brush::areas_connected(w.sight->groups, a, b);
}

namespace detail::q2_wire {

// Whether an extended game's looping sound at squared distance `d2` from the eye has faded out:
// the distance less 80 units, times 0.0006 per unit of its attenuation (0.003 for the default or
// static), past 1; one of no attenuation never fades.
bool loop_out_of_reach(const Q2EntityState& s, float d2) {
  float m = 0.003f;
  if (s.loop_attenuation == 192) return false;  // none (q2_limits.hpp's coding)
  const float a = ge::classic::protocol::q2_loop_attenuation_from_wire(s.loop_attenuation);
  if (a > 0 && a != 3) m = a * 0.0006f;
  const float reach = 80.0f + 1.0f / m;  // (distance − 80) × m > 1, squared
  return d2 > reach * reach;
}

}  // namespace detail::q2_wire

bool q2_sight_keeps(const Q2Wire& w, int n, const Q2EntityState& s, const float eye[3]) {
  if (n == w.slot + 1) return true;
  if (size_t(n) >= w.sight->links.size()) return true;
  const Q2SightLinks& l = w.sight->links[size_t(n)];
  if (l.everywhere) return true;
  // An extended game's looping sound goes by the hearing set (q2_wire.hpp, Q2Sight::extended).
  const bool loop_heard = w.sight->extended && (s.sound & 0x3FFF) != 0;
  if (loop_heard) {
    bool heard = false;
    for (int i = 0; i < l.count && !heard; i++) heard = bit(w.heard, l.clusters[i]);
    if (!heard) return false;
  } else if ((s.renderfx & kBeam) != 0) {
    if (l.count == 0 || !bit(w.heard, l.clusters[0])) return false;
  } else {
    bool seen = false;
    for (int i = 0; i < l.count && !seen; i++) seen = bit(w.seen, l.clusters[i]);
    if (!seen) return false;
  }
  if (!w.sight->groups.empty() && !w.sight->map->areas.empty()) {  // a shut door between them
    const auto joined = [&](int32_t a) {
      return a != 0 && w.area != 0 && ge::brush::areas_connected(w.sight->groups, w.area, a);
    };
    if (!joined(l.area1) && (l.area2 == 0 || !joined(l.area2))) return false;
  }
  float d2 = 0;
  for (int k = 0; k < 3; k++) {
    const float d = static_cast<float>(s.origin[k]) / 8.0f - eye[k];
    d2 += d * d;
  }
  if (loop_heard) {  // within the loop's reach anything goes; past it only what is seen
    if (!loop_out_of_reach(s, d2)) return true;
    if (s.model[0] == 0) return false;
    if ((s.renderfx & kBeam) != 0) return true;
    for (int i = 0; i < l.count; i++)
      if (bit(w.seen, l.clusters[i])) return true;
    return false;
  }
  if (s.model[0] == 0 && d2 > 400.0f * 400.0f) return false;
  return true;
}

namespace detail::q2_wire {

// The entities past the frame's cap (sv_maxents), by number: 1 kept out this frame.
std::vector<uint8_t> over_cap(const Q2Wire& w, const RulesCommon& c, const float eye[3], bool cut) {
  struct Want {
    int n, rank;
    float d2;
  };
  std::vector<Want> in;
  for (int n = 1; n < kQ2Entities; n++) {
    const Q2EntityState s = entity_state(c, n);
    if (!s.present || (cut && !q2_sight_keeps(w, n, s, eye))) continue;
    const std::string& model =
        s.model[0] > 0 && size_t(s.model[0]) < c.models.size() ? c.models[size_t(s.model[0])] : "";
    const bool alive =
        size_t(n) < c.world.entities.size() && c.world.entities[size_t(n)].health > 0;
    const int rank = n <= sh::kMaxClients || (!model.empty() && model[0] == '*') || alive ? 0
                     : model.empty() || model.find("/gibs/") != std::string::npos         ? 2
                                                                                          : 1;
    float d2 = 0;
    for (int k = 0; k < 3; k++) {
      const float d = static_cast<float>(s.origin[k]) / 8.0f - eye[k];
      d2 += d * d;
    }
    in.push_back({n, rank, d2});
  }
  std::vector<uint8_t> out;
  const auto most = static_cast<size_t>(w.opt.max_entities);
  if (in.size() <= most) return out;
  if (w.opt.prioritize)
    std::stable_sort(in.begin(), in.end(), [](const Want& a, const Want& b) {
      return a.rank != b.rank ? a.rank < b.rank : a.d2 < b.d2;
    });
  out.assign(kQ2Entities, 0);
  for (size_t i = most; i < in.size(); i++) out[size_t(in[i].n)] = 1;
  return out;
}

}  // namespace detail::q2_wire

void q2_sight_reset(Q2Sight& s, const ge::brush::Map* map, int entities) {
  s.map = map;
  s.links.assign(size_t(std::max(entities, kQ2Entities)), Q2SightLinks{});
}

void q2_sight_link(Q2Sight& s, int number, const float lo[3], const float hi[3]) {
  if (s.map == nullptr || number <= 0 || size_t(number) >= s.links.size()) return;
  Q2SightLinks& l = s.links[size_t(number)];
  l = Q2SightLinks{};
  uint32_t leaves[128];
  const uint32_t found = ge::brush::box_leaves(*s.map, lo, hi, leaves, 128);
  if (found > 128) {
    l.everywhere = true;
    return;
  }
  for (uint32_t i = 0; i < found; i++) {  // its areas: the first two its leaves lie in
    const int32_t a = leaves[i] < s.map->leaves.size() ? s.map->leaves[leaves[i]].area : 0;
    if (a == 0 || a == l.area1 || a == l.area2) continue;
    if (l.area1 == 0)
      l.area1 = a;
    else if (l.area2 == 0)
      l.area2 = a;
  }
  for (uint32_t i = 0; i < found; i++) {
    const int32_t c = leaves[i] < s.map->leaves.size() ? s.map->leaves[leaves[i]].cluster : -1;
    if (c < 0) continue;
    if (std::find(l.clusters, l.clusters + l.count, c) != l.clusters + l.count) continue;
    if (l.count == kSightClusters) {
      l.everywhere = true;
      return;
    }
    l.clusters[l.count++] = c;
  }
}

void q2_sight_link_rules(Q2Sight& s, const RulesCommon& c) {
  const RulesWorld& w = c.world;
  const int count = std::min(w.entity_count, kQ2Entities);
  for (int n = 1; n < count; n++) {
    const WorldEntity& e = w.entities[size_t(n)];
    if (e.free) continue;
    const bool linked =
        e.absmin.x != e.absmax.x || e.absmin.y != e.absmax.y || e.absmin.z != e.absmax.z;
    const float lo[3] = {linked ? e.absmin.x : e.origin.x + e.mins.x,
                         linked ? e.absmin.y : e.origin.y + e.mins.y,
                         linked ? e.absmin.z : e.origin.z + e.mins.z};
    const float hi[3] = {linked ? e.absmax.x : e.origin.x + e.maxs.x,
                         linked ? e.absmax.y : e.origin.y + e.maxs.y,
                         linked ? e.absmax.z : e.origin.z + e.maxs.z};
    q2_sight_link(s, n, lo, hi);
  }
}

}  // namespace shooters_edge::server
