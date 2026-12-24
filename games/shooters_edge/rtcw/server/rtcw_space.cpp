// Return to Castle Wolfenstein's entity space: the kit's space templates and its brush collision
// instantiated over the server's entity and trace (rtcw_space.hpp).
//
// ge:summary Return to Castle Wolfenstein's entity space: the kit's templates instantiated
// ge:keywords rtcw rtcw-space entity-space instantiate brush-collide
// ge:skill shooter classic gen3
// ge:test tests/rtcw_space_test.cpp
#include "shooters_edge/rtcw/server/rtcw_space.hpp"

#include "brush/trace.hpp"
#include "gen3/brush_collide_impl.hpp"
#include "gen3/space_impl.hpp"

namespace sv = shooters_edge::server;
namespace sh = ge::shooter;
using G = sv::RtcwSpaceGame;

template struct ge::gen3::Space<G>;
template sv::RtcwTrace ge::gen3::sweep_box<G>(void*, sh::Vec3f, sh::Vec3f, sh::Vec3f, sh::Vec3f,
                                              sh::Vec3f, sh::Vec3f, sh::Vec3f, int32_t);
template int32_t ge::gen3::box_contents<G>(void*, sh::Vec3f, sh::Vec3f, sh::Vec3f, sh::Vec3f);
template void ge::gen3::space_clear(sv::RtcwSpace&, const ge::gen3::Collide<sv::RtcwTrace>&);
template void ge::gen3::space_link(sv::RtcwSpace&, sv::RtcwEnt&);
template void ge::gen3::space_unlink(sv::RtcwSpace&, sv::RtcwEnt&);
template void ge::gen3::space_set_brush_model(sv::RtcwSpace&, sv::RtcwEnt&, int32_t);
template int ge::gen3::space_entities_in_box(const sv::RtcwSpace&, const sv::RtcwEnt*, sh::Vec3f,
                                             sh::Vec3f, int32_t*, int);
template sv::RtcwTrace ge::gen3::space_trace(const sv::RtcwSpace&, const sv::RtcwEnt*, sh::Vec3f,
                                             sh::Vec3f, sh::Vec3f, sh::Vec3f, int32_t, int32_t);
template int32_t ge::gen3::space_point_contents(const sv::RtcwSpace&, const sv::RtcwEnt*, sh::Vec3f,
                                                int32_t);
template sv::RtcwTrace ge::gen3::space_clip_to_entity(const sv::RtcwSpace&, const sv::RtcwEnt&,
                                                      sh::Vec3f, sh::Vec3f, sh::Vec3f, sh::Vec3f,
                                                      int32_t);
template bool ge::gen3::space_contact(const sv::RtcwSpace&, sh::Vec3f, sh::Vec3f,
                                      const sv::RtcwEnt&);
template sv::RtcwTrace ge::gen3::space_trace_capsule(const sv::RtcwSpace&, const sv::RtcwEnt*,
                                                     sh::Vec3f, sh::Vec3f, sh::Vec3f, sh::Vec3f,
                                                     int32_t, int32_t);
template sv::RtcwTrace ge::gen3::space_clip_capsule_to_entity(const sv::RtcwSpace&,
                                                              const sv::RtcwEnt&, sh::Vec3f,
                                                              sh::Vec3f, sh::Vec3f, sh::Vec3f,
                                                              int32_t);
template bool ge::gen3::space_contact_capsule(const sv::RtcwSpace&, sh::Vec3f, sh::Vec3f,
                                              const sv::RtcwEnt&);

namespace shooters_edge::server {

RtcwCollide rtcw_brush_collide(ge::brush::BrushTracer& tracer) {
  tracer.set_held_contents(false);
  return {ge::gen3::brush_collide<RtcwSpaceGame>(tracer), &tracer.map(), &tracer};
}

RtcwRulesHeld::RtcwRulesHeld(ge::brush::BrushTracer* tracer, ge::brush::TraceRules rules)
    : tracer_(tracer) {
  if (tracer_ == nullptr) return;
  was_ = tracer_->rules();
  tracer_->set_rules(rules);
}

RtcwRulesHeld::~RtcwRulesHeld() {
  if (tracer_ != nullptr) tracer_->set_rules(was_);
}

}  // namespace shooters_edge::server
