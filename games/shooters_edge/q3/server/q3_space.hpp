// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE ENTITY SPACE OF QUAKE III ARENA'S RULES: where every linked entity is kept so a trace, a
// touch and a blast ask only the ones near them, and the traces themselves through the map and
// the entities together.
//
// - **The map's half is a seam** (`Q3Collide`): the box swept through a brush model standing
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
// - **Linking** (`q3_link`): writes the box a predicting client reads into `s.solid` (a brush
//   model's mark; for a solid or a body the half-width, the depth below the origin and the
//   height above it plus 32, each held to 1..255; 0 for anything else), sets the absolute box
//   (a turned brush model's is the cube of its farthest corner's reach) a unit wider each way,
//   counts the link and puts the entity in its node.
// - **A trace** (`q3_trace`): the map first; a trace stopped at once ends there. Then every
//   entity whose absolute box meets the whole move's box (a unit wider) and
//   whose contents share a bit with the mask, but the passed entity, what it owns and what its
//   owner owns: a brush model in its own frame, any other as its box. An entity the box starts
//   in marks the trace start solid (all solid when it never leaves); a nearer hit replaces the
//   trace whole, keeping a start solid already found.
// - **Contents at a point** (`q3_point_contents`): the map's, with every entity's whose absolute
//   box holds the point (a box entity counts as a body), each read at the place its wire state
//   names (`s.origin`, `s.angles`), not where the rules moved it this frame.
// - **Contact** (`q3_contact`): whether a box in the world touches an entity's brushes or box.
//
// ge:summary Quake III Arena's entity space: sectors, linking, box queries, traces, contents
// ge:keywords q3 q3-space entity-space sector link unlink entities-in-box trace clip-to-entities
// ge:keywords point-contents entity-contact pass-entity owner solid-encoding absmin absmax
// ge:keywords collide-seam brush-model box-model
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_space_test.cpp
#pragma once

#include <cstdint>

#include "shooter/turned.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/server/q3_entity.hpp"

namespace shooters_edge::server {

// The map's half of every trace. A box entity is a body to a trace: `sweep_box` answers only a
// mask that asks for bodies, and `box_contents` is a body's when the point is inside.
struct Q3Collide {
  void* ctx = nullptr;
  // Brush model `model`'s bounds (0: the world's).
  void (*bounds)(void* ctx, int32_t model, sh::Vec3f& mins, sh::Vec3f& maxs) = nullptr;
  // The box from `start` to `end` through brush model `model` standing at `origin` turned by
  // `angles` (the world: model 0 at 0 0 0).
  gc::Q3Trace (*sweep)(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                       int32_t model, sh::Vec3f origin, sh::Vec3f angles, int32_t mask) = nullptr;
  // The box from `start` to `end` against the box (`box_mins`, `box_maxs`) about `origin`.
  gc::Q3Trace (*sweep_box)(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins,
                           sh::Vec3f maxs, sh::Vec3f box_mins, sh::Vec3f box_maxs, sh::Vec3f origin,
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
};

// A box entity as every trace of the game's own collision reads it: a brush of six axial sides
// about `origin`, a body. The moving box is made symmetric about its middle first (its start and
// end moved by the middle), each side's plane is pushed out by the box's corner, and the move
// enters at the largest (d1 - 1/8) / (d1 - d2) and leaves at the smallest (d1 + 1/8) /
// (d1 - d2), each worked in double and rounded to float; a move wholly in front of a side
// misses. A box that never starts outside is start solid (all solid at fraction 0 when it never
// gets out). A move that does not move is a position test: boxes that overlap (touching counts)
// are all solid at fraction 0. The end is the start plus the fraction of the way.
gc::Q3Trace q3_sweep_box(void* ctx, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f box_mins, sh::Vec3f box_maxs, sh::Vec3f origin, int32_t mask);
// A body's contents when `point` is inside the box or on it, else 0.
int32_t q3_box_contents(void* ctx, sh::Vec3f point, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                        sh::Vec3f origin);

inline constexpr int kQ3SectorDepth = 4;
inline constexpr int kQ3SectorCount = 31;

struct Q3Space {
  struct Sector {
    int32_t axis = -1;  // 0 x, 1 y; -1 a leaf
    float dist = 0;
    int32_t child[2] = {-1, -1};
    int32_t head = -1;  // the first entity kept here
  };
  Sector sectors[kQ3SectorCount];
  int32_t sector_count = 0;
  int32_t sector_of[gc::kQ3MaxEntities];  // -1: not kept anywhere
  int32_t next[gc::kQ3MaxEntities];       // the next entity of the same sector
  Q3Collide map;
};

// Empties the space over `map`'s world.
void q3_space_clear(Q3Space& space, const Q3Collide& map);

void q3_link(Q3Space& space, Q3Ent& e);
void q3_unlink(Q3Space& space, Q3Ent& e);
// Gives `e` inline model `model`'s box and contents of any kind, and links it.
void q3_set_brush_model(Q3Space& space, Q3Ent& e, int32_t model);

// The entities whose absolute boxes meet (mins, maxs), into `list` (at most `cap`): how many.
int q3_entities_in_box(const Q3Space& space, const Q3Ent* ents, sh::Vec3f mins, sh::Vec3f maxs,
                       int32_t* list, int cap);

gc::Q3Trace q3_trace(const Q3Space& space, const Q3Ent* ents, sh::Vec3f start, sh::Vec3f mins,
                     sh::Vec3f maxs, sh::Vec3f end, int32_t pass, int32_t mask);
int32_t q3_point_contents(const Q3Space& space, const Q3Ent* ents, sh::Vec3f point, int32_t pass);
// The box from `start` to `end` against entity `e` alone (its brushes in its own frame, or its
// box); nothing stops it when `e` holds none of `mask`.
gc::Q3Trace q3_clip_to_entity(const Q3Space& space, const Q3Ent& e, sh::Vec3f start, sh::Vec3f end,
                              sh::Vec3f mins, sh::Vec3f maxs, int32_t mask);
bool q3_contact(const Q3Space& space, sh::Vec3f mins, sh::Vec3f maxs, const Q3Ent& e);
// Whether the map lets `a` and `b` see each other (`Q3Collide::sees`).
inline bool q3_sees(const Q3Space& space, sh::Vec3f a, sh::Vec3f b) {
  return !space.map.sees || space.map.sees(space.map.ctx, a, b);
}

}  // namespace shooters_edge::server
