// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The entity space's working, for a game's records (space.hpp): the sector tree, linking, the box
// query and the traces through the map and the entities together. A game includes this in one
// file and instantiates the templates there.
//
// ge:summary The entity space's working: sectors built, entities linked, listed and traced
// ge:keywords entity-space sector link unlink entities-in-box trace clip-to-entities instantiate
// ge:keywords point-contents entity-contact solid-encoding
// ge:skill gen3 shooter
// ge:test tests/gen3_space_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <utility>

#include "gen3/space.hpp"

namespace ge::gen3 {

namespace space_detail {

inline float axis_of(sh::Vec3f v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

template <class G>
int32_t make_sector(Space<G>& space, int depth, sh::Vec3f mins, sh::Vec3f maxs) {
  const int32_t index = space.sector_count++;
  typename Space<G>::Sector& node = space.sectors[index];
  node = {};
  if (depth == kSectorDepth) return index;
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

inline int clamp_byte(int v) { return v < 1 ? 1 : v > 255 ? 255 : v; }

// How far a box reaches from its origin turned any way round.
inline float reach_of(sh::Vec3f mins, sh::Vec3f maxs) {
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

template <class G>
void list_sector(const Space<G>& space, const typename G::Ent* ents, int32_t index, BoxQuery& q) {
  const typename Space<G>::Sector& node = space.sectors[index];
  for (int32_t n = node.head; n >= 0; n = space.next[n]) {
    const auto& r = ents[n].r;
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
template <class G>
typename G::Trace clip_to(const Space<G>& space, const typename G::Ent& e, sh::Vec3f start,
                          sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs, int32_t mask,
                          bool capsule) {
  const Collide<typename G::Trace>& map = space.map;
  if (e.r.brush_model)
    return (capsule && map.sweep_capsule ? map.sweep_capsule : map.sweep)(
        map.ctx, start, end, mins, maxs, e.s.model, e.r.origin, e.r.angles, mask);
  return map.sweep_box(map.ctx, start, end, mins, maxs, e.r.mins, e.r.maxs, e.r.origin, mask);
}

// A box clip's end: the start plus the fraction of the way, whatever the fraction.
template <class Trace>
Trace finish(Trace t, sh::Vec3f start, sh::Vec3f end) {
  t.end = {start.x + t.fraction * (end.x - start.x), start.y + t.fraction * (end.y - start.y),
           start.z + t.fraction * (end.z - start.z)};
  return t;
}

// Everything a move's box could meet: from its start to its end, a unit wider each way (a move
// stops a little short of what it hits).
struct Reach {
  sh::Vec3f lo, hi;
};
inline Reach reach_of_move(sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs) {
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

}  // namespace space_detail

template <class G>
typename G::Trace sweep_box(void*, sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs,
                            sh::Vec3f box_mins, sh::Vec3f box_maxs, sh::Vec3f origin,
                            int32_t mask) {
  typename G::Trace t;
  if (!(mask & G::kBody)) return space_detail::finish(t, start, end);
  const auto inside = [&](bool for_good) {
    t.start_solid = true;
    if (for_good) {
      t.all_solid = true;
      t.contents = G::kBody;
      t.fraction = 0;
    }
    return space_detail::finish(t, start, end);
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
    return apart ? space_detail::finish(t, start, end) : inside(true);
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
      const float pushed =
          sign > 0 ? space_detail::axis_of(box_maxs, axis) - space_detail::axis_of(low, axis)
                   : space_detail::axis_of(high, axis) - space_detail::axis_of(box_mins, axis);
      const float before = space_detail::axis_of(s, axis) * sign - pushed;
      const float after = space_detail::axis_of(e, axis) * sign - pushed;
      ends_outside |= after > 0;
      starts_outside |= before > 0;
      // Wholly in front of one side: the boxes never meet.
      if (before > 0 && (after >= before || static_cast<double>(after) >= kSkin))
        return space_detail::finish(t, start, end);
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
    t.contents = G::kBody;
    t.fraction = std::max(enter, 0.0f);
  }
  return space_detail::finish(t, start, end);
}

template <class G>
int32_t box_contents(void*, sh::Vec3f point, sh::Vec3f box_mins, sh::Vec3f box_maxs,
                     sh::Vec3f origin) {
  const sh::Vec3f p = point - origin;
  if (p.x > box_maxs.x || -p.x > -box_mins.x || p.y > box_maxs.y || -p.y > -box_mins.y ||
      p.z > box_maxs.z || -p.z > -box_mins.z)
    return 0;
  return G::kBody;
}

template <class G>
void space_clear(Space<G>& space, const Collide<typename G::Trace>& map) {
  space.map = map;
  space.sector_count = 0;
  for (int32_t& s : space.sector_of) s = -1;
  for (int32_t& n : space.next) n = -1;
  sh::Vec3f mins, maxs;
  map.bounds(map.ctx, 0, mins, maxs);
  space_detail::make_sector(space, 0, mins, maxs);
}

template <class G>
void space_unlink(Space<G>& space, typename G::Ent& e) {
  const int32_t n = e.s.number;
  e.r.linked = false;
  const int32_t at = space.sector_of[n];
  if (at < 0) return;
  space.sector_of[n] = -1;
  typename Space<G>::Sector& node = space.sectors[at];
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

template <class G>
void space_link(Space<G>& space, typename G::Ent& e) {
  const int32_t n = e.s.number;
  if (space.sector_of[n] >= 0) space_unlink(space, e);

  // The box a predicting client reads.
  if (e.r.brush_model) {
    e.s.solid = G::kSolidBrushModel;
  } else if (e.r.contents & (G::kSolid | G::kBody)) {
    const int half = space_detail::clamp_byte(static_cast<int>(e.r.maxs.x));
    const int below = space_detail::clamp_byte(static_cast<int>(-e.r.mins.z));
    const int above = space_detail::clamp_byte(static_cast<int>(e.r.maxs.z + 32));
    e.s.solid = (above << 16) | (below << 8) | half;
  } else {
    e.s.solid = 0;
  }

  if (e.r.brush_model && sh::turned(e.r.angles)) {
    const float reach = space_detail::reach_of(e.r.mins, e.r.maxs);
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
    const typename Space<G>::Sector& node = space.sectors[at];
    if (node.axis == -1) break;
    if (space_detail::axis_of(e.r.absmin, node.axis) > node.dist)
      at = node.child[0];
    else if (space_detail::axis_of(e.r.absmax, node.axis) < node.dist)
      at = node.child[1];
    else
      break;
  }
  space.sector_of[n] = at;
  space.next[n] = space.sectors[at].head;
  space.sectors[at].head = n;
  e.r.linked = true;
}

template <class G>
void space_set_brush_model(Space<G>& space, typename G::Ent& e, int32_t model) {
  e.s.model = model;
  space.map.bounds(space.map.ctx, model, e.r.mins, e.r.maxs);
  e.r.brush_model = true;
  e.r.contents = -1;  // whatever its brushes hold
  space_link(space, e);
}

template <class G>
int space_entities_in_box(const Space<G>& space, const typename G::Ent* ents, sh::Vec3f mins,
                          sh::Vec3f maxs, int32_t* list, int cap) {
  space_detail::BoxQuery q{mins, maxs, list, 0, cap};
  space_detail::list_sector(space, ents, 0, q);
  return q.count;
}

namespace space_detail {

template <class G>
typename G::Trace trace(const Space<G>& space, const typename G::Ent* ents, sh::Vec3f start,
                        sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end, int32_t pass, int32_t mask,
                        bool capsule) {
  const Collide<typename G::Trace>& map = space.map;
  typename G::Trace sofar = (capsule && map.sweep_capsule ? map.sweep_capsule : map.sweep)(
      map.ctx, start, end, mins, maxs, 0, {}, {}, mask);
  const bool hit_map = sofar.fraction != 1.0f;
  sofar.entity = hit_map ? G::kEntityWorld : G::kEntityNone;
  if (sofar.fraction == 0) return sofar;

  // Whom the trace goes through: the passed entity, what it owns and what its owner owns.
  const bool passing = pass != G::kEntityNone;
  const int32_t owner = passing ? ents[pass].r.owner : G::kEntityNone;
  const auto passed = [&](int32_t n, const typename G::Ent& e) {
    if (!passing) return false;
    if (n == pass || e.r.owner == pass) return true;
    return owner != G::kEntityNone && e.r.owner == owner;
  };

  int32_t near[G::kMaxEntities];
  const space_detail::Reach reach = space_detail::reach_of_move(start, end, mins, maxs);
  const int count = space_entities_in_box(space, ents, reach.lo, reach.hi, near, G::kMaxEntities);
  for (int i = 0; i < count && !sofar.all_solid; ++i) {
    const typename G::Ent& e = ents[near[i]];
    if (passed(near[i], e) || !(e.r.contents & mask)) continue;
    // A start inside the entity is kept whatever comes after; a nearer hit takes the trace
    // whole.
    typename G::Trace clip = space_detail::clip_to(space, e, start, end, mins, maxs, mask, capsule);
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

template <class G>
typename G::Trace clip_one(const Space<G>& space, const typename G::Ent& e, sh::Vec3f start,
                           sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs, int32_t mask,
                           bool capsule) {
  if (!(e.r.contents & mask)) {
    typename G::Trace none{};
    none.fraction = 1;
    none.end = end;
    none.entity = G::kEntityNone;
    return none;
  }
  typename G::Trace t = space_detail::finish(
      space_detail::clip_to(space, e, start, end, mins, maxs, mask, capsule), start, end);
  t.entity = t.fraction < 1 || t.start_solid ? e.s.number : G::kEntityNone;
  return t;
}

}  // namespace space_detail

template <class G>
typename G::Trace space_trace(const Space<G>& space, const typename G::Ent* ents, sh::Vec3f start,
                              sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end, int32_t pass,
                              int32_t mask) {
  return space_detail::trace(space, ents, start, mins, maxs, end, pass, mask, false);
}

template <class G>
typename G::Trace space_trace_capsule(const Space<G>& space, const typename G::Ent* ents,
                                      sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                      sh::Vec3f end, int32_t pass, int32_t mask) {
  return space_detail::trace(space, ents, start, mins, maxs, end, pass, mask, true);
}

template <class G>
typename G::Trace space_clip_to_entity(const Space<G>& space, const typename G::Ent& e,
                                       sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins,
                                       sh::Vec3f maxs, int32_t mask) {
  return space_detail::clip_one(space, e, start, end, mins, maxs, mask, false);
}

template <class G>
typename G::Trace space_clip_capsule_to_entity(const Space<G>& space, const typename G::Ent& e,
                                               sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins,
                                               sh::Vec3f maxs, int32_t mask) {
  return space_detail::clip_one(space, e, start, end, mins, maxs, mask, true);
}

template <class G>
int32_t space_point_contents(const Space<G>& space, const typename G::Ent* ents, sh::Vec3f point,
                             int32_t pass) {
  const Collide<typename G::Trace>& map = space.map;
  int32_t contents = map.contents(map.ctx, point, 0, {}, {});
  int32_t list[G::kMaxEntities];
  const int count = space_entities_in_box(space, ents, point, point, list, G::kMaxEntities);
  for (int i = 0; i < count; ++i) {
    if (list[i] == pass) continue;
    const typename G::Ent& hit = ents[list[i]];
    const sh::Vec3f origin = G::sent_origin(hit), angles = G::sent_angles(hit);
    contents |= hit.r.brush_model
                    ? map.contents(map.ctx, point, hit.s.model, origin, angles)
                    : map.box_contents(map.ctx, point, hit.r.mins, hit.r.maxs, origin);
  }
  return contents;
}

template <class G>
bool space_contact(const Space<G>& space, sh::Vec3f mins, sh::Vec3f maxs,
                   const typename G::Ent& e) {
  return space_detail::clip_to(space, e, {}, {}, mins, maxs, -1, false).start_solid;
}

template <class G>
bool space_contact_capsule(const Space<G>& space, sh::Vec3f mins, sh::Vec3f maxs,
                           const typename G::Ent& e) {
  return space_detail::clip_to(space, e, {}, {}, mins, maxs, -1, true).start_solid;
}

}  // namespace ge::gen3
