// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's entity space (q3_space.hpp): the sector tree, linking, the box query and
// the traces through the map and the entities together.
//
// ge:summary Quake III Arena's entity space: sectors built, entities linked, listed and traced
// ge:keywords q3 q3-space sector link unlink entities-in-box trace clip-to-entities
// ge:keywords point-contents entity-contact solid-encoding
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_space_test.cpp
#include "shooters_edge/q3/server/q3_space.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace shooters_edge::server {

namespace {

float axis_of(sh::Vec3f v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

int32_t make_sector(Q3Space& space, int depth, sh::Vec3f mins, sh::Vec3f maxs) {
  const int32_t index = space.sector_count++;
  Q3Space::Sector& node = space.sectors[index];
  node = {};
  if (depth == kQ3SectorDepth) return index;
  const sh::Vec3f size = maxs - mins;
  node.axis = size.x > size.y ? 0 : 1;
  node.dist = 0.5f * (axis_of(maxs, node.axis) + axis_of(mins, node.axis));
  sh::Vec3f upper_mins = mins, lower_maxs = maxs;
  (node.axis == 0 ? upper_mins.x : upper_mins.y) = node.dist;
  (node.axis == 0 ? lower_maxs.x : lower_maxs.y) = node.dist;
  const int32_t upper = make_sector(space, depth + 1, upper_mins, maxs);
  const int32_t lower = make_sector(space, depth + 1, mins, lower_maxs);
  space.sectors[index].child[0] = upper;
  space.sectors[index].child[1] = lower;
  return index;
}

int clamp_byte(int v) { return v < 1 ? 1 : v > 255 ? 255 : v; }

// How far a box reaches from its origin turned any way round.
float reach_of(sh::Vec3f mins, sh::Vec3f maxs) {
  const auto wider = [](float a, float b) {
    a = std::fabs(a);
    b = std::fabs(b);
    return a > b ? a : b;
  };
  return sh::length({wider(mins.x, maxs.x), wider(mins.y, maxs.y), wider(mins.z, maxs.z)});
}

struct BoxQuery {
  sh::Vec3f mins, maxs;
  int32_t* list;
  int count, cap;
};

void list_sector(const Q3Space& space, const Q3Ent* ents, int32_t index, BoxQuery& q) {
  const Q3Space::Sector& node = space.sectors[index];
  for (int32_t n = node.head; n >= 0; n = space.next[n]) {
    const Q3Shared& r = ents[n].r;
    if (r.absmin.x > q.maxs.x || r.absmin.y > q.maxs.y || r.absmin.z > q.maxs.z ||
        r.absmax.x < q.mins.x || r.absmax.y < q.mins.y || r.absmax.z < q.mins.z)
      continue;
    if (q.count == q.cap) return;
    q.list[q.count++] = n;
  }
  if (node.axis == -1) return;
  if (axis_of(q.maxs, node.axis) > node.dist) list_sector(space, ents, node.child[0], q);
  if (axis_of(q.mins, node.axis) < node.dist) list_sector(space, ents, node.child[1], q);
}

// The box swept against one entity: its brushes in its own frame, or its box.
gc::Q3Trace clip_to(const Q3Space& space, const Q3Ent& e, sh::Vec3f start, sh::Vec3f end,
                    sh::Vec3f mins, sh::Vec3f maxs, int32_t mask) {
  const Q3Collide& map = space.map;
  if (e.r.brush_model)
    return map.sweep(map.ctx, start, end, mins, maxs, e.s.model, e.r.origin, e.r.angles, mask);
  return map.sweep_box(map.ctx, start, end, mins, maxs, e.r.mins, e.r.maxs, e.r.origin, mask);
}

// A box clip's end: the start plus the fraction of the way, whatever the fraction.
gc::Q3Trace finish(gc::Q3Trace t, sh::Vec3f start, sh::Vec3f end) {
  t.end = {start.x + t.fraction * (end.x - start.x), start.y + t.fraction * (end.y - start.y),
           start.z + t.fraction * (end.z - start.z)};
  return t;
}

// Everything a move's box could meet: from its start to its end, a unit wider each way (a move
// stops a little short of what it hits).
struct Reach {
  sh::Vec3f lo, hi;
};
Reach reach_of_move(sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs) {
  Reach r;
  const auto along = [](float from, float to, float mn, float mx, float& lo, float& hi) {
    const auto [first, last] = std::minmax(from, to);
    lo = first + mn - 1;
    hi = last + mx + 1;
  };
  along(start.x, end.x, mins.x, maxs.x, r.lo.x, r.hi.x);
  along(start.y, end.y, mins.y, maxs.y, r.lo.y, r.hi.y);
  along(start.z, end.z, mins.z, maxs.z, r.lo.z, r.hi.z);
  return r;
}

}  // namespace

gc::Q3Trace q3_sweep_box(void*, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f box_mins, sh::Vec3f box_maxs, sh::Vec3f origin, int32_t mask) {
  gc::Q3Trace t;
  if (!(mask & gc::kQ3Body)) return finish(t, start, end);
  const auto inside = [&](bool for_good) {
    t.start_solid = true;
    if (for_good) {
      t.all_solid = true;
      t.contents = gc::kQ3Body;
      t.fraction = 0;
    }
    return finish(t, start, end);
  };
  // The moving box as a point with half sizes, in the still box's frame: made symmetric about
  // its middle twice over (the second pass takes up what the first one's rounding left).
  const sh::Vec3f middle = (mins + maxs) * 0.5f;
  const sh::Vec3f from = start + middle - origin, to = end + middle - origin;
  const sh::Vec3f rest = ((mins - middle) + (maxs - middle)) * 0.5f;
  const sh::Vec3f low = mins - middle - rest, high = maxs - middle - rest;
  const sh::Vec3f s = from + rest, e = to + rest;
  if (from.x == to.x && from.y == to.y && from.z == to.z) {
    // Not a move but a place: the boxes overlap or they do not, and touching counts.
    const sh::Vec3f a = s + low, b = s + high;
    const bool apart = a.x > box_maxs.x || a.y > box_maxs.y || a.z > box_maxs.z ||
                       b.x < box_mins.x || b.y < box_mins.y || b.z < box_mins.z;
    return apart ? finish(t, start, end) : inside(true);
  }

  constexpr double kSkin = 0.125;  // how far short of a side a move stops
  struct {
    int axis = 0;
    float sign = 0;
  } wall;  // the side entered last
  float enter = -1, leave = 1;
  bool starts_outside = false, ends_outside = false;
  for (int axis = 0; axis < 3; ++axis)
    for (const float sign : {1.0f, -1.0f}) {
      // The side's plane pushed out by the moving box's corner: the low corner for the side
      // facing up its axis, the high one for the side facing down it. `before` and `after` are
      // how far outside it the move starts and ends.
      const float pushed = sign > 0 ? axis_of(box_maxs, axis) - axis_of(low, axis)
                                    : axis_of(high, axis) - axis_of(box_mins, axis);
      const float before = axis_of(s, axis) * sign - pushed;
      const float after = axis_of(e, axis) * sign - pushed;
      ends_outside |= after > 0;
      starts_outside |= before > 0;
      // Wholly in front of one side: the boxes never meet.
      if (before > 0 && (after >= before || static_cast<double>(after) >= kSkin))
        return finish(t, start, end);
      if (before <= 0 && after <= 0) continue;
      const auto gap = static_cast<double>(before - after);
      if (before > after) {
        const float f = std::max(static_cast<float>((before - kSkin) / gap), 0.0f);
        if (f > enter) {
          wall = {axis, sign};
          enter = f;
        }
      } else {
        leave = std::min(leave, std::min(static_cast<float>((before + kSkin) / gap), 1.0f));
      }
    }
  if (!starts_outside) return inside(!ends_outside);
  if (enter > -1 && enter < leave && enter < t.fraction) {
    sh::Vec3f normal{};
    (wall.axis == 0 ? normal.x : wall.axis == 1 ? normal.y : normal.z) = wall.sign;
    t.normal = normal;
    t.contents = gc::kQ3Body;
    t.fraction = std::max(enter, 0.0f);
  }
  return finish(t, start, end);
}

int32_t q3_box_contents(void*, sh::Vec3f point, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                        sh::Vec3f origin) {
  const sh::Vec3f p = point - origin;
  if (p.x > box_maxs.x || -p.x > -box_mins.x || p.y > box_maxs.y || -p.y > -box_mins.y ||
      p.z > box_maxs.z || -p.z > -box_mins.z)
    return 0;
  return gc::kQ3Body;
}

void q3_space_clear(Q3Space& space, const Q3Collide& map) {
  space.map = map;
  space.sector_count = 0;
  for (int32_t& s : space.sector_of) s = -1;
  for (int32_t& n : space.next) n = -1;
  sh::Vec3f mins, maxs;
  map.bounds(map.ctx, 0, mins, maxs);
  make_sector(space, 0, mins, maxs);
}

void q3_unlink(Q3Space& space, Q3Ent& e) {
  const int32_t n = e.s.number;
  e.r.linked = false;
  const int32_t at = space.sector_of[n];
  if (at < 0) return;
  space.sector_of[n] = -1;
  Q3Space::Sector& node = space.sectors[at];
  if (node.head == n) {
    node.head = space.next[n];
    return;
  }
  for (int32_t scan = node.head; scan >= 0; scan = space.next[scan])
    if (space.next[scan] == n) {
      space.next[scan] = space.next[n];
      return;
    }
}

void q3_link(Q3Space& space, Q3Ent& e) {
  const int32_t n = e.s.number;
  if (space.sector_of[n] >= 0) q3_unlink(space, e);

  // The box a predicting client reads.
  if (e.r.brush_model) {
    e.s.solid = kQ3SolidBrushModel;
  } else if (e.r.contents & (gc::kQ3Solid | gc::kQ3Body)) {
    const int half = clamp_byte(static_cast<int>(e.r.maxs.x));
    const int below = clamp_byte(static_cast<int>(-e.r.mins.z));
    const int above = clamp_byte(static_cast<int>(e.r.maxs.z + 32));
    e.s.solid = (above << 16) | (below << 8) | half;
  } else {
    e.s.solid = 0;
  }

  if (e.r.brush_model && sh::turned(e.r.angles)) {
    const float reach = reach_of(e.r.mins, e.r.maxs);
    e.r.absmin = {e.r.origin.x - reach, e.r.origin.y - reach, e.r.origin.z - reach};
    e.r.absmax = {e.r.origin.x + reach, e.r.origin.y + reach, e.r.origin.z + reach};
  } else {
    e.r.absmin = e.r.origin + e.r.mins;
    e.r.absmax = e.r.origin + e.r.maxs;
  }
  // A move stops a little short of what it hits, so boxes that do not quite touch still count.
  e.r.absmin = {e.r.absmin.x - 1, e.r.absmin.y - 1, e.r.absmin.z - 1};
  e.r.absmax = {e.r.absmax.x + 1, e.r.absmax.y + 1, e.r.absmax.z + 1};

  ++e.r.link_count;

  int32_t at = 0;
  for (;;) {
    const Q3Space::Sector& node = space.sectors[at];
    if (node.axis == -1) break;
    if (axis_of(e.r.absmin, node.axis) > node.dist)
      at = node.child[0];
    else if (axis_of(e.r.absmax, node.axis) < node.dist)
      at = node.child[1];
    else
      break;
  }
  space.sector_of[n] = at;
  space.next[n] = space.sectors[at].head;
  space.sectors[at].head = n;
  e.r.linked = true;
}

void q3_set_brush_model(Q3Space& space, Q3Ent& e, int32_t model) {
  e.s.model = model;
  space.map.bounds(space.map.ctx, model, e.r.mins, e.r.maxs);
  e.r.brush_model = true;
  e.r.contents = -1;  // whatever its brushes hold
  q3_link(space, e);
}

int q3_entities_in_box(const Q3Space& space, const Q3Ent* ents, sh::Vec3f mins, sh::Vec3f maxs,
                       int32_t* list, int cap) {
  BoxQuery q{mins, maxs, list, 0, cap};
  list_sector(space, ents, 0, q);
  return q.count;
}

gc::Q3Trace q3_trace(const Q3Space& space, const Q3Ent* ents, sh::Vec3f start, sh::Vec3f mins,
                     sh::Vec3f maxs, sh::Vec3f end, int32_t pass, int32_t mask) {
  const Q3Collide& map = space.map;
  gc::Q3Trace sofar = map.sweep(map.ctx, start, end, mins, maxs, 0, {}, {}, mask);
  const bool hit_map = sofar.fraction != 1.0f;
  sofar.entity = hit_map ? gc::kQ3EntityWorld : gc::kQ3EntityNone;
  if (sofar.fraction == 0) return sofar;

  // Whom the trace goes through: the passed entity, what it owns and what its owner owns.
  const bool passing = pass != gc::kQ3EntityNone;
  const int32_t owner = passing ? ents[pass].r.owner : gc::kQ3EntityNone;
  const auto passed = [&](int32_t n, const Q3Ent& e) {
    if (!passing) return false;
    if (n == pass || e.r.owner == pass) return true;
    return owner != gc::kQ3EntityNone && e.r.owner == owner;
  };

  int32_t near[gc::kQ3MaxEntities];
  const Reach reach = reach_of_move(start, end, mins, maxs);
  const int count = q3_entities_in_box(space, ents, reach.lo, reach.hi, near, gc::kQ3MaxEntities);
  for (int i = 0; i < count && !sofar.all_solid; ++i) {
    const Q3Ent& e = ents[near[i]];
    if (passed(near[i], e) || !(e.r.contents & mask)) continue;
    // A start inside the entity is kept whatever comes after; a nearer hit takes the trace
    // whole.
    gc::Q3Trace clip = clip_to(space, e, start, end, mins, maxs, mask);
    if (clip.all_solid)
      sofar.all_solid = true;
    else if (clip.start_solid)
      sofar.start_solid = true;
    if (clip.fraction >= sofar.fraction) continue;
    clip.start_solid |= sofar.start_solid;
    clip.entity = e.s.number;
    sofar = clip;
  }
  return sofar;
}

gc::Q3Trace q3_clip_to_entity(const Q3Space& space, const Q3Ent& e, sh::Vec3f start, sh::Vec3f end,
                              sh::Vec3f mins, sh::Vec3f maxs, int32_t mask) {
  if (!(e.r.contents & mask)) {
    gc::Q3Trace none{};
    none.fraction = 1;
    none.end = end;
    none.entity = gc::kQ3EntityNone;
    return none;
  }
  gc::Q3Trace t = finish(clip_to(space, e, start, end, mins, maxs, mask), start, end);
  t.entity = t.fraction < 1 || t.start_solid ? e.s.number : gc::kQ3EntityNone;
  return t;
}

int32_t q3_point_contents(const Q3Space& space, const Q3Ent* ents, sh::Vec3f point, int32_t pass) {
  const Q3Collide& map = space.map;
  int32_t contents = map.contents(map.ctx, point, 0, {}, {});
  int32_t list[gc::kQ3MaxEntities];
  const int count = q3_entities_in_box(space, ents, point, point, list, gc::kQ3MaxEntities);
  for (int i = 0; i < count; ++i) {
    if (list[i] == pass) continue;
    const Q3Ent& hit = ents[list[i]];
    const sh::Vec3f origin = gc::q3_vec(hit.s.origin), angles = gc::q3_vec(hit.s.angles);
    contents |= hit.r.brush_model
                    ? map.contents(map.ctx, point, hit.s.model, origin, angles)
                    : map.box_contents(map.ctx, point, hit.r.mins, hit.r.maxs, origin);
  }
  return contents;
}

bool q3_contact(const Q3Space& space, sh::Vec3f mins, sh::Vec3f maxs, const Q3Ent& e) {
  return clip_to(space, e, {}, {}, mins, maxs, -1).start_solid;
}

}  // namespace shooters_edge::server
