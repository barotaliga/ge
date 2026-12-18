// QUAKE III ARENA'S BOT MAP ASKED ABOUT PLACES (q3_aas.hpp): what the original bots ask of the
// map besides a point's area, answered as theirs were.
//
// - **A body's line**: a standing or crouching body moved along a line through the areas, stopped
//   where it would enter solid or an area it cannot be in (a crouch-only area for a standing
//   body), or where an entity linked into an area blocks it; the stop is set an eighth of a unit
//   back towards the start, and the plane hit faces the start.
// - **The areas a line crosses**, in order, with the point where it enters each.
// - **Entities in areas**: an entity's box (grown by a body's box) linked into every area it
//   touches, so a line through an area can ask the entities there; the areas a box touches.
// - **Faces**: whether a point is inside a face, the ground face under a point in an area, the
//   face a line stopped in.
//
// ge:summary Quake III Arena's bot map asked: a body's line, the areas a line crosses, entities
// ge:keywords q3 aas bot-map aas-trace trace-areas link-entity bbox-areas ground-face presence-box
// ge:keywords q3_aas_trace q3_aas_trace_areas q3_aas_link
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/q3/server/q3_aas.hpp"

namespace shooters_edge::server {

// The box a body of `presence` (stand or crouch) fills around its origin: the game's own body's.
void q3_aas_presence_box(int32_t presence, sh::Vec3f& mins, sh::Vec3f& maxs);
// The same for the body `aas` was built for (its boxes: another game's under the server's
// `sv_body`), the ducked one 4 above the bot map's as the move's ducked box stands to it; the
// game's own when the bot map has no box of that presence.
void q3_aas_presence_box(const Q3Aas& aas, int32_t presence, sh::Vec3f& mins, sh::Vec3f& maxs);

// A line through the world's solids, as the game answers it for one entity's model.
struct Q3AasEntityHit {
  bool start_solid = false;
  float fraction = 1;
  sh::Vec3f end;
  int32_t entity = 0;
};
using Q3AasEntityClip = bool (*)(void* world, int32_t entity, sh::Vec3f from, sh::Vec3f mins,
                                 sh::Vec3f maxs, sh::Vec3f to, Q3AasEntityHit& hit);

// The entities linked into the bot map's areas.
struct Q3AasLinks {
  std::vector<std::vector<int32_t>> in_area;    // per area: the entities in it
  std::vector<std::vector<int32_t>> of_entity;  // per entity: the areas it is in
  Q3AasEntityClip clip = nullptr;               // asks one entity's model
  void* world = nullptr;
};

// Links `entity`'s box (absolute) into every area it touches, replacing where it was.
void q3_aas_link(const Q3Aas& aas, Q3AasLinks& links, int32_t entity, sh::Vec3f mins,
                 sh::Vec3f maxs);
// The same for a body of `presence` whose own box is `mins`..`maxs`: grown by the body's box.
void q3_aas_link_body(const Q3Aas& aas, Q3AasLinks& links, int32_t entity, sh::Vec3f mins,
                      sh::Vec3f maxs, int32_t presence);
void q3_aas_unlink(Q3AasLinks& links, int32_t entity);
// The areas the box `mins`..`maxs` touches, at most `most`.
std::vector<int32_t> q3_aas_box_areas(const Q3Aas& aas, sh::Vec3f mins, sh::Vec3f maxs,
                                      size_t most);

struct Q3AasHit {
  bool start_solid = false;
  float fraction = 1;
  sh::Vec3f end;
  int32_t entity = 0;     // the entity that stopped it
  int32_t area = 0;       // the area that refused the body (0: solid or an entity)
  int32_t last_area = 0;  // the last area the body was in
  int32_t plane = 0;      // the plane it stopped on, facing the start
};

// A body of `presence` moved from `from` to `to`. With `links`, entities in the areas crossed
// stop it too, all but `pass` (-1 asks no entity).
Q3AasHit q3_aas_trace(const Q3Aas& aas, sh::Vec3f from, sh::Vec3f to, int32_t presence,
                      const Q3AasLinks* links, int32_t pass);

// The areas the line crosses in order, each with the point where it enters, at most `most`.
struct Q3AasCrossing {
  int32_t area = 0;
  sh::Vec3f at;
};
std::vector<Q3AasCrossing> q3_aas_trace_areas(const Q3Aas& aas, sh::Vec3f from, sh::Vec3f to,
                                              size_t most);

// Whether `point` is inside face `face` seen along `normal`, within `slack`.
bool q3_aas_inside_face(const Q3Aas& aas, const Q3AasFace& face, sh::Vec3f normal, sh::Vec3f point,
                        float slack);
// The ground face of `area` that `point` is above, or -1.
int32_t q3_aas_ground_face(const Q3Aas& aas, int32_t area, sh::Vec3f point);
// The face of the area a body's line stopped in, or -1.
int32_t q3_aas_hit_face(const Q3Aas& aas, const Q3AasHit& hit);

// The presence a point's area allows (none outside every area).
int32_t q3_aas_presence_at(const Q3Aas& aas, sh::Vec3f point);
// The number of `point`'s area among all the areas with ways out, cluster by cluster (0 when it
// has none); with no point, how many such areas there are.
int32_t q3_aas_way_area_index(const Q3Aas& aas, const sh::Vec3f* point);

}  // namespace shooters_edge::server
