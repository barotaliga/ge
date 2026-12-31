// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's entity space: the shared space's templates instantiated over the rules'
// entity and trace (q3_space.hpp), and the box entity's sweep and contents as plain functions a
// collision seam can point at.
//
// ge:summary Quake III Arena's entity space: the shared templates instantiated for the rules
// ge:keywords q3 q3-space entity-space instantiate sweep-box box-contents
// ge:skill shooter classic gen3
// ge:test tests/shooters_edge_q3_space_test.cpp

#include "shooters_edge/games/q3/net/q3_space.hpp"

#include "gen3/space_impl.hpp"

namespace sv = shooters_edge::server;
namespace sh = ge::shooter;
namespace gc = ge::classic;

template struct ge::gen3::Space<sv::Q3SpaceGame>;
template gc::Q3Trace ge::gen3::sweep_box<sv::Q3SpaceGame>(void*, sh::Vec3f, sh::Vec3f, sh::Vec3f,
                                                          sh::Vec3f, sh::Vec3f, sh::Vec3f,
                                                          sh::Vec3f, int32_t);
template int32_t ge::gen3::box_contents<sv::Q3SpaceGame>(void*, sh::Vec3f, sh::Vec3f, sh::Vec3f,
                                                         sh::Vec3f);
template void ge::gen3::space_clear(sv::Q3Space&, const sv::Q3Collide&);
template void ge::gen3::space_link(sv::Q3Space&, sv::Q3Ent&);
template void ge::gen3::space_unlink(sv::Q3Space&, sv::Q3Ent&);
template void ge::gen3::space_set_brush_model(sv::Q3Space&, sv::Q3Ent&, int32_t);
template int ge::gen3::space_entities_in_box(const sv::Q3Space&, const sv::Q3Ent*, sh::Vec3f,
                                             sh::Vec3f, int32_t*, int);
template gc::Q3Trace ge::gen3::space_trace(const sv::Q3Space&, const sv::Q3Ent*, sh::Vec3f,
                                           sh::Vec3f, sh::Vec3f, sh::Vec3f, int32_t, int32_t);
template int32_t ge::gen3::space_point_contents(const sv::Q3Space&, const sv::Q3Ent*, sh::Vec3f,
                                                int32_t);
template gc::Q3Trace ge::gen3::space_clip_to_entity(const sv::Q3Space&, const sv::Q3Ent&, sh::Vec3f,
                                                    sh::Vec3f, sh::Vec3f, sh::Vec3f, int32_t);
template bool ge::gen3::space_contact(const sv::Q3Space&, sh::Vec3f, sh::Vec3f, const sv::Q3Ent&);

namespace shooters_edge::server {

gc::Q3Trace q3_sweep_box(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f box_mins, sh::Vec3f box_maxs, sh::Vec3f origin, int32_t mask) {
  return ge::gen3::sweep_box<Q3SpaceGame>(ctx, start, end, mins, maxs, box_mins, box_maxs, origin,
                                          mask);
}

int32_t q3_box_contents(void* ctx, sh::Vec3f point, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                        sh::Vec3f origin) {
  return ge::gen3::box_contents<Q3SpaceGame>(ctx, point, box_mins, box_maxs, origin);
}

}  // namespace shooters_edge::server
