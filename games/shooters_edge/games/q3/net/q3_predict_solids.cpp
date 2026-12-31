// ge:summary The solids a predicting Quake III Arena client collides with, as its move's world
// ge:keywords q3 prediction solids packed-box brush-model trace contents
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_solids_test.cpp
#include "shooters_edge/games/q3/net/q3_predict_solids.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

gc::Q3Trace through(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                    int32_t mask) {
  return ge::gen3::solids_trace(*static_cast<const ge::gen3::SolidWorld<Q3AheadGame>*>(ctx), start,
                                mins, maxs, end, pass, mask);
}

int32_t at_point(void* ctx, Vec3f point, int32_t pass) {
  return ge::gen3::solids_contents(*static_cast<const ge::gen3::SolidWorld<Q3AheadGame>*>(ctx),
                                   point, pass);
}

}  // namespace

gc::Q3World Q3SolidWorld::world() {
  return {static_cast<ge::gen3::SolidWorld<Q3AheadGame>*>(this), through, at_point, map.ladder};
}

}  // namespace shooters_edge::net
