// The map's half of Quake III Arena's entity space over a brush tracer (q3_brush_collide.hpp): the
// shared one (kits/gen3/brush_collide.hpp) instantiated for the rules' trace.
//
// ge:summary Quake III Arena's entity space over a brush tracer: the shared one instantiated
// ge:keywords q3 q3-collide brush-tracer brush-model turned-model collide-seam
// ge:skill shooter classic brush gen3
// ge:test tests/shooters_edge_q3_space_test.cpp
#include "shooters_edge/q3/server/q3_brush_collide.hpp"

#include "gen3/brush_collide_impl.hpp"

namespace shooters_edge::server {

Q3Collide q3_brush_collide(ge::brush::BrushTracer& tracer) {
  return ge::gen3::brush_collide<Q3SpaceGame>(tracer);
}

}  // namespace shooters_edge::server
