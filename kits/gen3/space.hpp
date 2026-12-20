// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE ENTITY SPACE of a game's rules: where every linked entity is kept so a trace, a
// touch and a blast ask only the ones near them, and the traces themselves through the map and
// the entities together.
//
// - **The map's half is a seam** (`Collide`): the box swept through a brush model standing
//   anywhere and turned any way, the box swept against another box, the contents at a point,
//   a model's bounds. Whichever collision a match runs answers it (the map's own, or another
//   game's under a remixed physics), and the space adds the entities to it by the same rules
//   either way.
// - **Sectors**: a fixed tree over the world's bounds in x and y, four splits deep (31 nodes); a
//   node splits its longer side at the middle, child 0 the upper half. An entity is kept at the
//   first node, walking down from the root, whose split its absolute box crosses, at the HEAD of
//   that node's list. The order is part of the result: a box query lists a node's entities from
//   its head, then child 0 when the box reaches above the split, then child 1 when it reaches
//   below; traces and touches visit entities in that order.
// - **Linking** (`space_link`): writes the box a predicting client reads into `s.solid` (a brush
//   model's mark; for a solid or a body the half-width, the depth below the origin and the
//   height above it plus 32, each held to 1..255; 0 for anything else), sets the absolute box
//   (a turned brush model's is the cube of its farthest corner's reach) a unit wider each way,
//   counts the link and puts the entity in its node.
// - **A trace** (`space_trace`): the map first; a trace stopped at once ends there. Then every
//   entity whose absolute box meets the whole move's box (a unit wider) and
//   whose contents share a bit with the mask, but the passed entity, what it owns and what its
//   owner owns: a brush model in its own frame, any other as its box. An entity the box starts
//   in marks the trace start solid (all solid when it never leaves); a nearer hit replaces the
//   trace whole, keeping a start solid already found.
// - **Contents at a point** (`space_point_contents`): the map's, with every entity's whose absolute
//   box holds the point (a box entity counts as a body), each read at the place its wire state
//   names (`s.origin`, `s.angles`), not where the rules moved it this frame.
// - **Contact** (`space_contact`): whether a box in the world touches an entity's brushes or box.
// - **Capsules** (`space_trace_capsule`, `space_clip_capsule_to_entity`, `space_contact_capsule`):
// the box stands for its capsule
//   against the map and every brush model (`Collide::sweep_capsule`); against an entity that is a
//   box it is still a box, box against box.
//
// THE GAME comes in as `G` (its contract is above `Space`); the templates are defined in
// space_impl.hpp: a game includes it in one file and instantiates them.
//
// ge:summary The entity space: sectors, links, box queries, traces and contents through the map
// ge:summary and the entities together, over a game's entity and trace records
// ge:keywords entity-space sector link unlink entities-in-box trace clip-to-entities collide
// ge:keywords point-contents entity-contact solid-encoding sweep-box box-contents capsule
// ge:skill gen3 shooter
// ge:test tests/gen3_space_test.cpp
#pragma once

#include <cstdint>

#include "shooter/turned.hpp"

namespace ge::gen3 {

namespace sh = ge::shooter;

// The map's half of every trace, answering in the game's `Trace`. A box entity is a body to a
// trace: `sweep_box` answers only a mask that asks for bodies, and `box_contents` is a body's
// when the point is inside.
template <class Trace>
struct Collide {
  void* ctx = nullptr;
  // Brush model `model`'s bounds (0: the world's).
  void (*bounds)(void* ctx, int32_t model, sh::Vec3f& mins, sh::Vec3f& maxs) = nullptr;
  // The box from `start` to `end` through brush model `model` standing at `origin` turned by
  // `angles` (the world: model 0 at 0 0 0).
  Trace (*sweep)(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                 int32_t model, sh::Vec3f origin, sh::Vec3f angles, int32_t mask) = nullptr;
  // The box from `start` to `end` against the box (`box_mins`, `box_maxs`) about `origin`.
  Trace (*sweep_box)(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                     sh::Vec3f box_mins, sh::Vec3f box_maxs, sh::Vec3f origin,
                     int32_t mask) = nullptr;
  int32_t (*contents)(void* ctx, sh::Vec3f point, int32_t model, sh::Vec3f origin,
                      sh::Vec3f angles) = nullptr;
  int32_t (*box_contents)(void* ctx, sh::Vec3f point, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                          sh::Vec3f origin) = nullptr;
  // Whether the map lets `a` and `b` see each other: its visibility, with the doors now shut
  // counted. Left unset, every place sees every other.
  bool (*sees)(void* ctx, sh::Vec3f a, sh::Vec3f b) = nullptr;
  // The contents bit the map's ladders carry (0: none; Quake II's maps have them).
  int32_t ladder = 0;
  // `sweep` with the box standing for its capsule (kits/brush's `trace_capsule`; turned with the
  // model). Left unset, a capsule is swept as its box.
  Trace (*sweep_capsule)(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                         int32_t model, sh::Vec3f origin, sh::Vec3f angles, int32_t mask) = nullptr;
};

inline constexpr int kSectorDepth = 4;
inline constexpr int kSectorCount = 31;

// THE GAME, `G`:
//
//   using Ent = ...;     its entity: `r` (linked, link_count, brush_model, mins, maxs, contents,
//                        absmin, absmax, origin, angles, owner) and `s` (number, model, solid)
//   using Trace = ...;   a trace: all_solid, start_solid, fraction, end, normal, contents, entity
//   static constexpr int kMaxEntities, kEntityNone, kEntityWorld;
//   static constexpr int32_t kBody, kSolid;          the contents bits of a body and of a wall
//   static constexpr int32_t kSolidBrushModel;       `s.solid` of a brush model's box
//   static sh::Vec3f sent_origin(const Ent&), sent_angles(const Ent&);   where `s` says it is
template <class G>
struct Space {
  struct Sector {
    int32_t axis = -1;  // 0 x, 1 y; -1 a leaf
    float dist = 0;
    int32_t child[2] = {-1, -1};
    int32_t head = -1;  // the first entity kept here
  };
  Sector sectors[kSectorCount];
  int32_t sector_count = 0;
  int32_t sector_of[G::kMaxEntities];  // -1: not kept anywhere
  int32_t next[G::kMaxEntities];       // the next entity of the same sector
  Collide<typename G::Trace> map;
};

// A box entity as every trace of the game's own collision reads it: a brush of six axial sides
// about `origin`, a body. The moving box is made symmetric about its middle first (its start and
// end moved by the middle), each side's plane is pushed out by the box's corner, and the move
// enters at the largest (d1 - 1/8) / (d1 - d2) and leaves at the smallest (d1 + 1/8) /
// (d1 - d2), each worked in double and rounded to float; a move wholly in front of a side
// misses. A box that never starts outside is start solid (all solid at fraction 0 when it never
// gets out). A move that does not move is a position test: boxes that overlap (touching counts)
// are all solid at fraction 0. The end is the start plus the fraction of the way.
template <class G>
typename G::Trace sweep_box(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins,
                            sh::Vec3f maxs, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                            sh::Vec3f origin, int32_t mask);
// A body's contents when `point` is inside the box or on it, else 0.
template <class G>
int32_t box_contents(void* ctx, sh::Vec3f point, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                     sh::Vec3f origin);

// Empties the space over `map`'s world.
template <class G>
void space_clear(Space<G>& space, const Collide<typename G::Trace>& map);

template <class G>
void space_link(Space<G>& space, typename G::Ent& e);
template <class G>
void space_unlink(Space<G>& space, typename G::Ent& e);
// Gives `e` inline model `model`'s box and contents of any kind, and links it.
template <class G>
void space_set_brush_model(Space<G>& space, typename G::Ent& e, int32_t model);

// The entities whose absolute boxes meet (mins, maxs), into `list` (at most `cap`): how many.
template <class G>
int space_entities_in_box(const Space<G>& space, const typename G::Ent* ents, sh::Vec3f mins,
                          sh::Vec3f maxs, int32_t* list, int cap);

template <class G>
typename G::Trace space_trace(const Space<G>& space, const typename G::Ent* ents, sh::Vec3f start,
                              sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end, int32_t pass,
                              int32_t mask);
// `space_trace` with the box standing for its capsule (above).
template <class G>
typename G::Trace space_trace_capsule(const Space<G>& space, const typename G::Ent* ents,
                                      sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                      sh::Vec3f end, int32_t pass, int32_t mask);
template <class G>
int32_t space_point_contents(const Space<G>& space, const typename G::Ent* ents, sh::Vec3f point,
                             int32_t pass);
// The box from `start` to `end` against entity `e` alone (its brushes in its own frame, or its
// box); nothing stops it when `e` holds none of `mask`.
template <class G>
typename G::Trace space_clip_to_entity(const Space<G>& space, const typename G::Ent& e,
                                       sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins,
                                       sh::Vec3f maxs, int32_t mask);
template <class G>
typename G::Trace space_clip_capsule_to_entity(const Space<G>& space, const typename G::Ent& e,
                                               sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins,
                                               sh::Vec3f maxs, int32_t mask);
template <class G>
bool space_contact(const Space<G>& space, sh::Vec3f mins, sh::Vec3f maxs, const typename G::Ent& e);
template <class G>
bool space_contact_capsule(const Space<G>& space, sh::Vec3f mins, sh::Vec3f maxs,
                           const typename G::Ent& e);
// Whether the map lets `a` and `b` see each other (`Collide::sees`).
template <class G>
bool space_sees(const Space<G>& space, sh::Vec3f a, sh::Vec3f b) {
  return !space.map.sees || space.map.sees(space.map.ctx, a, b);
}

}  // namespace ge::gen3
