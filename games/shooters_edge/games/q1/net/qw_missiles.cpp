// The QuakeWorld match counters' shared reads off the QC server (qw_missiles.hpp).
//
// ge:summary Defines the entity fields, missile kinds and box gap the QW match counters share
// ge:keywords missile entity-field gap-to-box
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_stats_test.cpp
#include "shooters_edge/games/q1/net/qw_missiles.hpp"

#include <cstring>

#include "quakec/vm.hpp"

namespace shooters_edge::net::missiles {

namespace pg = ge::quakec;
namespace sh = ge::shooter;

float field(const server::QcServer& s, int e, int f) {
  return f < 0 ? 0 : pg::as_float(*pg::entity_field(s.q.vm, e, f));
}

int entity_of(const server::QcServer& s, int e, int f) {
  return f < 0 ? -1
               : pg::entity_number(s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, f)));
}

Kind kind_of(const server::QcServer& s, int e) {
  if (s.sv.edicts[static_cast<size_t>(e)].free) return kNone;
  const char* cn =
      pg::vm_string(s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, pg::kFClassname)));
  if (cn == nullptr) return kNone;
  if (std::strcmp(cn, "rocket") == 0) return kRocket;
  if (std::strcmp(cn, "grenade") == 0) return kGrenade;
  if (std::strcmp(cn, "spike") == 0) {
    const char* m =
        pg::vm_string(s.q.vm, static_cast<int32_t>(*pg::entity_field(s.q.vm, e, pg::kFModel)));
    return m != nullptr && std::strstr(m, "s_spike") != nullptr ? kHeavyNail : kNail;
  }
  return kNone;
}

float gap_to_box(const sh::Edict& p, sh::Vec3f at) {
  float g = 0;
  const float lo[3] = {p.absmin.x, p.absmin.y, p.absmin.z},
              hi[3] = {p.absmax.x, p.absmax.y, p.absmax.z};
  const float v[3] = {at.x, at.y, at.z};
  for (int k = 0; k < 3; k++) {
    const float d = v[k] < lo[k] ? lo[k] - v[k] : (v[k] > hi[k] ? v[k] - hi[k] : 0);
    g = d > g ? d : g;
  }
  return g;
}

}  // namespace shooters_edge::net::missiles
