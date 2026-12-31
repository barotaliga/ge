// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S ENTITY SPACE: the shared space (kits/gen3/space.hpp) over the rules' own
// entity (`Q3Ent`) and trace. The sectors, linking, the box query, the traces and the contents at
// a point are the kit's; this file names them for the rules (`Q3Space`, `Q3Collide`, `q3_link`,
// `q3_trace`, ...), and q3_space.cpp instantiates them.
//
// ge:summary Quake III Arena's entity space: the shared space bound to the rules' entity and trace
// ge:keywords q3 q3-space entity-space sector link unlink entities-in-box trace clip-to-entities
// ge:keywords point-contents entity-contact pass-entity owner solid-encoding absmin absmax
// ge:keywords collide-seam brush-model box-model
// ge:skill shooter classic gen3
// ge:test tests/shooters_edge_q3_space_test.cpp
#pragma once

#include <cstdint>

#include "gen3/space.hpp"
#include "shooter/turned.hpp"
#include "shooters_edge/games/q3/defs/q3_entity.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace shooters_edge::server {

// What the shared space reads of the rules.
struct Q3SpaceGame {
  using Ent = Q3Ent;
  using Trace = gc::Q3Trace;
  static constexpr int kMaxEntities = gc::kQ3MaxEntities;
  static constexpr int kEntityNone = gc::kQ3EntityNone;
  static constexpr int kEntityWorld = gc::kQ3EntityWorld;
  static constexpr int32_t kBody = gc::kQ3Body;
  static constexpr int32_t kSolid = gc::kQ3Solid;
  static constexpr int32_t kSolidBrushModel = shooters_edge::server::kQ3SolidBrushModel;
  static sh::Vec3f sent_origin(const Q3Ent& e) { return gc::q3_vec(e.s.origin); }
  static sh::Vec3f sent_angles(const Q3Ent& e) { return gc::q3_vec(e.s.angles); }
};

using Q3Collide = ge::gen3::Collide<gc::Q3Trace>;
using Q3Space = ge::gen3::Space<Q3SpaceGame>;
inline constexpr int kQ3SectorDepth = ge::gen3::kSectorDepth;
inline constexpr int kQ3SectorCount = ge::gen3::kSectorCount;

// A box entity as every trace of the game's own collision reads it (ge::gen3::sweep_box).
gc::Q3Trace q3_sweep_box(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f box_mins, sh::Vec3f box_maxs, sh::Vec3f origin, int32_t mask);
// A body's contents when `point` is inside the box or on it, else 0.
int32_t q3_box_contents(void* ctx, sh::Vec3f point, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                        sh::Vec3f origin);

inline void q3_space_clear(Q3Space& space, const Q3Collide& map) {
  ge::gen3::space_clear(space, map);
}
inline void q3_link(Q3Space& space, Q3Ent& e) { ge::gen3::space_link(space, e); }
inline void q3_unlink(Q3Space& space, Q3Ent& e) { ge::gen3::space_unlink(space, e); }
inline void q3_set_brush_model(Q3Space& space, Q3Ent& e, int32_t model) {
  ge::gen3::space_set_brush_model(space, e, model);
}
inline int q3_entities_in_box(const Q3Space& space, const Q3Ent* ents, sh::Vec3f mins,
                              sh::Vec3f maxs, int32_t* list, int cap) {
  return ge::gen3::space_entities_in_box(space, ents, mins, maxs, list, cap);
}
inline gc::Q3Trace q3_trace(const Q3Space& space, const Q3Ent* ents, sh::Vec3f start,
                            sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end, int32_t pass,
                            int32_t mask) {
  return ge::gen3::space_trace(space, ents, start, mins, maxs, end, pass, mask);
}
inline int32_t q3_point_contents(const Q3Space& space, const Q3Ent* ents, sh::Vec3f point,
                                 int32_t pass) {
  return ge::gen3::space_point_contents(space, ents, point, pass);
}
inline gc::Q3Trace q3_clip_to_entity(const Q3Space& space, const Q3Ent& e, sh::Vec3f start,
                                     sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs, int32_t mask) {
  return ge::gen3::space_clip_to_entity(space, e, start, end, mins, maxs, mask);
}
inline bool q3_contact(const Q3Space& space, sh::Vec3f mins, sh::Vec3f maxs, const Q3Ent& e) {
  return ge::gen3::space_contact(space, mins, maxs, e);
}
inline bool q3_sees(const Q3Space& space, sh::Vec3f a, sh::Vec3f b) {
  return ge::gen3::space_sees(space, a, b);
}

}  // namespace shooters_edge::server
