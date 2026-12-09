// ge:summary The solids a predicting Quake III Arena client collides with, off a snapshot
// ge:keywords q3 prediction solids packed-box brush-model trace contents
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_solids_test.cpp
#include "shooters_edge/q3/net/q3_predict_solids.hpp"

#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/server/q3_entity.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

gc::Q3Trace through(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                    int32_t mask) {
  const auto& w = *static_cast<const Q3SolidWorld*>(ctx);
  const server::Q3Collide& map = w.map;
  gc::Q3Trace best = map.sweep(map.ctx, start, end, mins, maxs, 0, {}, {}, mask);
  best.entity = best.fraction != 1.0f ? gc::kQ3EntityWorld : gc::kQ3EntityNone;
  if (best.fraction == 0) return best;
  for (const Q3Solid& s : w.solids) {
    if (s.number == pass) continue;
    gc::Q3Trace hit =
        s.brushes ? map.sweep(map.ctx, start, end, mins, maxs, s.model, s.origin, s.angles, mask)
                  : map.sweep_box(map.ctx, start, end, mins, maxs, s.mins, s.maxs, s.origin, mask);
    if (hit.all_solid) {
      best.all_solid = true;
      break;
    }
    best.start_solid = best.start_solid || hit.start_solid;
    if (hit.fraction >= best.fraction) continue;
    hit.start_solid = hit.start_solid || best.start_solid;
    hit.entity = s.number;
    best = hit;
  }
  return best;
}

int32_t at_point(void* ctx, Vec3f point, int32_t pass) {
  const auto& w = *static_cast<const Q3SolidWorld*>(ctx);
  const server::Q3Collide& map = w.map;
  int32_t all = map.contents(map.ctx, point, 0, {}, {});
  for (const Q3Solid& s : w.solids) {
    if (s.number == pass) continue;
    all |= s.brushes ? map.contents(map.ctx, point, s.model, s.origin, s.angles)
                     : map.box_contents(map.ctx, point, s.mins, s.maxs, s.origin);
  }
  return all;
}

}  // namespace

gc::Q3World Q3SolidWorld::world() { return {this, through, at_point, map.ladder}; }

Vec3f q3_solid_carries(const Q3SolidWorld& world, int32_t number, int32_t at_ms) {
  for (const Q3Solid& s : world.solids)
    if (s.number == number && s.brushes) return gc::q3_at(s.path, at_ms) - s.origin;
  return {};
}

bool q3_solid_moves(const Q3SolidWorld& world, int32_t number) {
  for (const Q3Solid& s : world.solids)
    if (s.number == number && s.brushes) return s.path.kind != gc::kQ3TrStationary;
  return false;
}

int q3_solids_from(const Q3ServerStream& stream, const Q3Snapshot& snap, int32_t self,
                   std::vector<Q3Solid>& out) {
  out.clear();
  if (!snap.valid) return 0;
  for (int i = 0; i < snap.entity_count; i++) {
    const Q3EntityState& e = stream.entity(snap, i);
    if (e.solid == 0 || e.number == self) continue;
    Q3Solid s;
    s.number = e.number;
    s.origin = gc::q3_at(e.pos, snap.server_time);
    if (e.solid == server::kQ3SolidBrushModel) {
      s.brushes = true;
      s.model = e.model;
      s.angles = gc::q3_at(e.apos, snap.server_time);
      s.path = e.pos;
    } else {
      const auto half = float(e.solid & 255);
      s.mins = {-half, -half, -float((e.solid >> 8) & 255)};
      s.maxs = {half, half, float((e.solid >> 16) & 255) - 32.0f};
    }
    out.push_back(s);
  }
  return int(out.size());
}

}  // namespace shooters_edge::net
