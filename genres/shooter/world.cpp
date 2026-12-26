// The move's trace over its list of solids (world.hpp states the rules).
//
// ge:summary The player box trace over a move's solids, the free-box test, point contents
// ge:keywords player_trace box_free brush_contents water_contents grown-box skip-bounds
// ge:skill shooter
// ge:test tests/shooter_world_test.cpp
#include "shooter/world.hpp"

#include "brush/trace.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/turned.hpp"

namespace ge::shooter {

namespace {

// A box solid's extent grown by the player's box (`lo`..`hi`), about the solid's origin.
void grown_box(const Solid& s, Vec3f lo, Vec3f hi, Vec3f& mins, Vec3f& maxs) {
  mins = s.mins - hi;
  maxs = s.maxs - lo;
}

// What a living player's box collides with in a brush map (38 and 46 name these bits alike), but
// monsters' bodies: the list holds those as boxes.
constexpr int32_t kBrushesMask = kSqSolid | kSqPlayerClip | kSqWindow;

// A brush map's contents bits as the hull family's number.
int contents_number(int32_t bits) {
  if ((bits & (kSqSolid | kSqWindow)) != 0) return kContentsSolid;
  if ((bits & kSqLava) != 0) return kContentsLava;
  if ((bits & kSqSlime) != 0) return kContentsSlime;
  if ((bits & kSqWater) != 0) return kContentsWater;
  return kContentsEmpty;
}

// A box (`lo`..`hi`) swept from `start` to `end` (the solid's own space) through its brushes, as a
// hull trace.
HullTrace brushes_trace(const Solid& s, Vec3f start, Vec3f end, Vec3f lo, Vec3f hi, int32_t mask) {
  const Vec3f from = start, along = end - start;
  const bool turns = turned(s.angles);
  if (turns) {
    start = to_model(start, s.angles);
    end = to_model(end, s.angles);
  }
  const float a[3] = {start.x, start.y, start.z}, b[3] = {end.x, end.y, end.z};
  const float mn[3] = {lo.x, lo.y, lo.z}, mx[3] = {hi.x, hi.y, hi.z};
  const ge::brush::Trace t = s.tracer->trace(a, b, mn, mx, mask, s.model);
  HullTrace tr;
  tr.allsolid = t.all_solid;
  tr.startsolid = t.start_solid;
  tr.inopen = !t.all_solid;
  tr.fraction = t.fraction;
  tr.endpos = {t.end[0], t.end[1], t.end[2]};
  tr.plane.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
  tr.plane.dist = t.plane.d;
  if (turns) {
    tr.endpos = from + along * tr.fraction;
    tr.plane.normal = to_world(tr.plane.normal, s.angles);
    tr.plane.dist = dot(tr.endpos, tr.plane.normal);
  }
  tr.plane.type = plane_type(tr.plane.normal);
  tr.brush_bits = t.contents;
  tr.surface_flags = t.flags;
  return tr;
}

// What is at `p` in a brush model of either family.
Vec3f in_model(const Solid& s, Vec3f p) {
  return turned(s.angles) ? to_model(p - s.origin, s.angles) : p - s.origin;
}

// A brush model says nothing about a place outside its own bounds: its tree is cut from that box,
// so it may count all that lies past one of the box's sides as inside it (hangar2's ladder door: a
// ladder everywhere north of it, and no swimmer could kick himself out of the water there).
int32_t solid_bits(const Solid& s, Vec3f p) {
  if (s.model != 0) {
    const Vec3f lo = s.origin + s.mins, hi = s.origin + s.maxs;
    if (p.x < lo.x || p.y < lo.y || p.z < lo.z || p.x > hi.x || p.y > hi.y || p.z > hi.z) return 0;
  }
  const Vec3f q = in_model(s, p);
  const float at[3] = {q.x, q.y, q.z};
  return s.tracer->contents(at, s.model);
}

int solid_contents(const Solid& s, Vec3f p) {
  if (s.kind == SolidKind::brushes) return contents_number(solid_bits(s, p));
  return point_contents(s.point_hull, in_model(s, p));
}

}  // namespace

HullTrace player_trace(const MoveWorld& world, Vec3f start, Vec3f end) {
  return player_trace(world, start, end, kPlayerMins, kPlayerMaxs);
}

HullTrace player_trace(const MoveWorld& world, Vec3f start, Vec3f end, Vec3f mins, Vec3f maxs) {
  HullTrace total;
  total.allsolid = false;
  total.fraction = 1;
  total.endpos = end;
  total.ent = -1;

  Vec3f lo, hi;
  for (int i = 0; i < 3; i++) {
    lo[i] = (start[i] < end[i] ? start[i] : end[i]) - 1;
    hi[i] = (start[i] > end[i] ? start[i] : end[i]) + 1;
  }

  for (int i = 0; i < world.count; i++) {
    const Solid& s = world.solids[i];
    Vec3f gmins, gmaxs;
    grown_box(s, mins, maxs, gmins, gmaxs);
    if (i > 0) {
      const Vec3f a = s.origin + gmins;
      const Vec3f b = s.origin + gmaxs;
      if (a.x > hi.x || a.y > hi.y || a.z > hi.z || b.x < lo.x || b.y < lo.y || b.z < lo.z)
        continue;
    }
    HullTrace tr;
    if (s.kind == SolidKind::box) {
      const BoxHull box = make_box_hull(gmins, gmaxs);
      tr = trace_hull(box.hull(), start - s.origin, end - s.origin);
    } else if (s.kind == SolidKind::brushes) {
      tr = brushes_trace(s, start - s.origin, end - s.origin, mins, maxs, kBrushesMask);
    } else {
      tr = trace_hull(s.clip_hull, start - s.origin, end - s.origin);
    }
    if (tr.allsolid) tr.startsolid = true;
    if (tr.startsolid) tr.fraction = 0;
    if (tr.fraction < total.fraction) {
      tr.endpos = tr.endpos + s.origin;
      tr.ent = i;
      total = tr;
    }
  }
  return total;
}

bool box_free(const MoveWorld& world, Vec3f p) {
  return box_free(world, p, kPlayerMins, kPlayerMaxs);
}

bool box_free(const MoveWorld& world, Vec3f p, Vec3f mins, Vec3f maxs) {
  for (int i = 0; i < world.count; i++) {
    const Solid& s = world.solids[i];
    int c;
    if (s.kind == SolidKind::box) {
      Vec3f gmins, gmaxs;
      grown_box(s, mins, maxs, gmins, gmaxs);
      const BoxHull box = make_box_hull(gmins, gmaxs);
      c = point_contents(box.hull(), p - s.origin);
    } else if (s.kind == SolidKind::brushes) {
      const HullTrace tr = brushes_trace(s, p - s.origin, p - s.origin, mins, maxs, kBrushesMask);
      c = tr.startsolid ? kContentsSolid : kContentsEmpty;
    } else {
      c = point_contents(s.clip_hull, p - s.origin);
    }
    if (c == kContentsSolid) return false;
  }
  return true;
}

int water_contents(const MoveWorld& world, Vec3f p) {
  if (world.count == 0) return kContentsEmpty;
  const Solid& w = world.solids[0];
  return solid_contents(w, p);
}

int brush_contents(const MoveWorld& world, Vec3f p) {
  int first = kContentsEmpty;
  for (int i = 0; i < world.count; i++) {
    const Solid& s = world.solids[i];
    if (s.kind == SolidKind::box) continue;
    const int c = solid_contents(s, p);
    if (c == kContentsSolid) return c;
    if (first == kContentsEmpty) first = c;
  }
  return first;
}

int32_t brush_bits_at(const MoveWorld& world, Vec3f p) {
  int32_t bits = 0;
  for (int i = 0; i < world.count; i++) {
    const Solid& s = world.solids[i];
    if (s.kind == SolidKind::brushes) bits |= solid_bits(s, p);
  }
  return bits;
}

HullTrace point_trace(const MoveWorld& world, Vec3f start, Vec3f end) {
  HullTrace tr;
  if (world.count == 0) {
    tr.allsolid = false;
    tr.endpos = end;
    return tr;
  }
  const Solid& w = world.solids[0];
  if (w.kind == SolidKind::brushes) {
    tr = brushes_trace(w, start - w.origin, end - w.origin, {}, {}, kSqSolid | kSqWindow);
  } else {
    tr = trace_hull(w.point_hull, start - w.origin, end - w.origin);
  }
  tr.endpos = tr.endpos + w.origin;
  return tr;
}

HullTrace solid_box_trace(const Solid& s, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end) {
  HullTrace tr =
      brushes_trace(s, start - s.origin, end - s.origin, mins, maxs, kSqSolid | kSqWindow);
  if (tr.allsolid)
    tr.endpos = start;
  else
    tr.endpos = tr.endpos + s.origin;
  return tr;
}

int solid_point_contents(const Solid& s, Vec3f p) { return solid_contents(s, p); }

Solid brushes_solid(ge::brush::BrushTracer& tracer, uint32_t model, Vec3f origin, Vec3f mins,
                    Vec3f maxs) {
  Solid s;
  s.kind = SolidKind::brushes;
  s.tracer = &tracer;
  s.model = model;
  s.origin = origin;
  s.mins = mins;
  s.maxs = maxs;
  return s;
}

Solid turned_brushes_solid(ge::brush::BrushTracer& tracer, uint32_t model, Vec3f origin, Vec3f mins,
                           Vec3f maxs, Vec3f angles) {
  Solid s = brushes_solid(tracer, model, origin, mins, maxs);
  s.angles = angles;
  for (int c = 0; c < 8; c++) {
    const Vec3f at = to_world({(c & 1) != 0 ? maxs.x : mins.x, (c & 2) != 0 ? maxs.y : mins.y,
                               (c & 4) != 0 ? maxs.z : mins.z},
                              angles);
    for (int i = 0; i < 3; i++) {
      s.mins[i] = c == 0 || at[i] < s.mins[i] ? at[i] : s.mins[i];
      s.maxs[i] = c == 0 || at[i] > s.maxs[i] ? at[i] : s.maxs[i];
    }
  }
  return s;
}

}  // namespace ge::shooter
