// The trace through a Quake II map's world and what moves in it: the brushes, each solid mover in
// its own frame, the monsters' and corpses' boxes and the teleporters' discs; the move's world.
//
// ge:summary Quake II's trace through the world, its movers, monsters, corpses and pads
// ge:keywords q2 map-trace sweep-box mover-trace monster-box teleporter-disc move-world
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

#include "bsp/trace.hpp"
#include "core/output.hpp"
#include "shooter/turned.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server {

namespace {

bool brush(const Q2Entity& e) { return !e.model.empty() && e.model[0] == '*'; }

// A turning mover's reach: the box it can sweep, any way round.
sh::Vec3f abs_min(const Q2Entity& e) {
  if (!e.turns) return e.origin + e.mins;
  const float r = sh::turned_reach(e.mins, e.maxs);
  return e.origin - sh::Vec3f{r, r, r};
}
sh::Vec3f abs_max(const Q2Entity& e) {
  if (!e.turns) return e.origin + e.maxs;
  return e.origin + (e.origin - abs_min(e));
}

// A point in a mover's own frame at `angles`, and back (shooter/turned.hpp).
using sh::to_world;
sh::Vec3f to_local(sh::Vec3f d, sh::Vec3f angles) { return sh::to_model(d, angles); }

bool overlap(sh::Vec3f alo, sh::Vec3f ahi, sh::Vec3f blo, sh::Vec3f bhi) {
  return alo.x < bhi.x && ahi.x > blo.x && alo.y < bhi.y && ahi.y > blo.y && alo.z < bhi.z &&
         ahi.z > blo.z;
}

// The entities to ask, by number in the map's order: a move's own list, the kept list of what can
// stop a trace while it is current (q2_blockers.hpp), else every one (`list` null).
struct Asked {
  const int32_t* list = nullptr;
  size_t count = 0;
  [[nodiscard]] size_t at(size_t n) const { return list != nullptr ? size_t(list[n]) : n; }
};
Asked asked_of(const Q2Server& s, const MapWorld* only) {
  if (only != nullptr) return {only->meets.data(), size_t(only->count)};
  if (blockers_current(s)) return {s.blockers.list.data(), s.blockers.list.size()};
  return {nullptr, s.entities.size()};
}

// The trace, over the entities `only` names (null: every one).
ge::classic::Q2Trace trace_over(const Q2Server& s, const MapWorld* only, sh::Vec3f start,
                                sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end, int32_t mask,
                                int skip) {
  // A turned mover is traced in its own frame: the line turned into it, the box kept upright.
  const auto one = [&](sh::Vec3f o, uint32_t model, sh::Vec3f angles) {
    sh::Vec3f from = start - o, to = end - o;
    if (sh::turned(angles)) {
      from = to_local(from, angles);
      to = to_local(to, angles);
    }
    const float a[3] = {from.x, from.y, from.z};
    const float b[3] = {to.x, to.y, to.z};
    const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
    return s.tracer->trace(a, b, lo, hi, mask, model);
  };
  const ge::bsp::Trace w = one({}, 0, {});
  ge::classic::Q2Trace r;
  r.all_solid = w.all_solid;
  r.start_solid = w.start_solid;
  r.fraction = w.fraction;
  r.end = {w.end[0], w.end[1], w.end[2]};
  r.normal = {w.plane.n[0], w.plane.n[1], w.plane.n[2]};
  r.surface_flags = w.flags;
  r.contents = w.contents;
  r.entity = w.fraction < 1 || w.start_solid ? 0 : -1;
  // Where the sweep's box can reach, a unit about it.
  const sh::Vec3f slo =
      sh::Vec3f{std::min(start.x, end.x) + mins.x, std::min(start.y, end.y) + mins.y,
                std::min(start.z, end.z) + mins.z} -
      sh::Vec3f{1, 1, 1};
  const sh::Vec3f shi =
      sh::Vec3f{std::max(start.x, end.x) + maxs.x, std::max(start.y, end.y) + maxs.y,
                std::max(start.z, end.z) + maxs.z} +
      sh::Vec3f{1, 1, 1};
  const Asked asked = asked_of(s, only);
  for (size_t at = 0; at < asked.count; at++) {
    const size_t i = asked.at(at);
    const Q2Entity& e = s.entities[i];
    if (!can_meet(e)) continue;
    const int32_t meets = e.corpse ? sh::kSqDeadMonster : sh::kSqMonster;
    if (e.box && !e.gone && (mask & meets) != 0 && int(i) != skip) {  // a monster, or a corpse
      if (!overlap(slo, shi, e.origin + e.mins, e.origin + e.maxs)) continue;
      sh::Vec3f n;
      const float f = sweep_box(start, end, mins, maxs, e.origin + e.mins, e.origin + e.maxs, n);
      if (f >= 0 && (f < r.fraction || (f == 0 && !r.start_solid))) {
        // Started inside it, not only touching its face (a box between two touching ones was
        // held still by both as if buried: base2's bodies by the south pool).
        if (f == 0 && overlap(start + mins, start + maxs, e.origin + e.mins, e.origin + e.maxs)) {
          r.start_solid = true;
          // And ended inside it: a player's snap to the eighth-unit grid asks this of each place it
          // tries. Not told, it left him a fraction inside whoever he ran into, held there until
          // that one walked off (jail2's prisoner in his corner: for two and a half minutes).
          if (overlap(end + mins, end + maxs, e.origin + e.mins, e.origin + e.maxs))
            r.all_solid = true;
        }
        r.fraction = f;
        r.end = start + (end - start) * f;
        r.normal = n;
        r.surface_flags = 0;
        r.contents = meets;
        r.entity = map_row(static_cast<int>(i));
      }
      continue;
    }
    if (e.pad != 0 && !e.gone && (mask & sh::kSqSolid) != 0 && int(i) != skip) {  // a disc
      if (!overlap(slo, shi, e.origin + kDiscMins, e.origin + kDiscMaxs)) continue;
      sh::Vec3f n;
      const float f =
          sweep_box(start, end, mins, maxs, e.origin + kDiscMins, e.origin + kDiscMaxs, n);
      if (f >= 0 && (f < r.fraction || (f == 0 && !r.start_solid))) {
        if (f == 0 &&
            overlap(start + mins, start + maxs, e.origin + kDiscMins, e.origin + kDiscMaxs))
          r.start_solid = r.all_solid = true;
        r.fraction = f;
        r.end = start + (end - start) * f;
        r.normal = n;
        r.surface_flags = 0;
        r.contents = sh::kSqSolid;
        r.entity = map_row(static_cast<int>(i));
      }
      continue;
    }
    if (!e.solid || e.modelindex <= 0) continue;
    // Only when the sweep's box can reach the mover's.
    if (!overlap(slo, shi, abs_min(e), abs_max(e)) || !brush(e)) continue;
    const ge::bsp::Trace t = one(e.origin, uint32_t(e.modelindex), e.angles);
    const bool turned = sh::turned(e.angles);
    if (t.all_solid) r.all_solid = true;
    if (t.start_solid || t.fraction < r.fraction) {
      r.start_solid = r.start_solid || t.start_solid;
      if (t.fraction < r.fraction) {
        r.fraction = t.fraction;
        r.end = sh::Vec3f{t.end[0], t.end[1], t.end[2]} + e.origin;
        r.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
        if (turned) {
          r.end = start + (end - start) * t.fraction;
          r.normal = to_world(r.normal, e.angles);
        }
        r.surface_flags = t.flags;
        r.contents = t.contents;
      }
      r.entity = map_row(static_cast<int>(i));
    }
  }
  return r;
}

int32_t contents_over(const Q2Server& s, const MapWorld* only, sh::Vec3f p) {
  if (s.tracer == nullptr) return 0;
  const float q[3] = {p.x, p.y, p.z};
  int32_t c = s.tracer->contents(q);
  const Asked asked = asked_of(s, only);
  for (size_t at = 0; at < asked.count; at++) {
    const Q2Entity& e = s.entities[asked.at(at)];
    if (e.gone || !e.solid || e.modelindex <= 0) continue;
    if (!overlap(p, p, abs_min(e), abs_max(e)) || !brush(e)) continue;
    sh::Vec3f l = p - e.origin;
    if (sh::turned(e.angles)) l = to_local(l, e.angles);
    const float lq[3] = {l.x, l.y, l.z};
    c |= s.tracer->contents(lq, uint32_t(e.modelindex));
  }
  return c;
}

ge::classic::Q2Trace world_trace(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                                 sh::Vec3f end) {
  const auto* w = static_cast<const MapWorld*>(ctx);
  ge::classic::Q2Trace t =
      trace_over(*w->s, w->count < 0 ? nullptr : w, start, mins, maxs, end, w->mask, -1);
  if (t.entity < 0) t.entity = 0;  // the world answers every trace, hit or not
  return t;
}

int32_t world_contents(void* ctx, sh::Vec3f p) {
  const auto* w = static_cast<const MapWorld*>(ctx);
  return contents_over(*w->s, w->count < 0 ? nullptr : w, p);
}

}  // namespace

bool can_meet(const Q2Entity& e) { return !e.gone && (e.solid || e.box || e.pad != 0); }

#ifndef NDEBUG
namespace {

// A debug build looks at every entity after all: one that can stop a trace and is not listed was
// written past its `Blocks`.
void check_list(const Q2Server& s) {
  size_t at = 0;
  for (size_t i = 0; i < s.entities.size(); i++) {
    if (!can_meet(s.entities[i])) continue;
    while (at < s.blockers.list.size() && size_t(s.blockers.list[at]) < i) at++;
    if (at < s.blockers.list.size() && size_t(s.blockers.list[at]) == i) continue;
    ge::core::output::error(
        "q2 blockers: entity " + std::to_string(i) + " (" + std::string(s.entities[i].classname) +
        ") can stop a trace and is not listed; next: find what sets its solid, box, pad or gone "
        "without the field's own assignment");
    std::abort();
  }
}

}  // namespace
#endif

bool blockers_current(const Q2Server& s) {
  const Q2Blockers& b = s.blockers;
  const bool current = b.made_at == block_changes.load(std::memory_order_relaxed) &&
                       b.entities == s.entities.data() && b.count == s.entities.size();
#ifndef NDEBUG
  if (current) check_list(s);
#endif
  return current;
}

void list_blockers(Q2Server& s) {
  if (blockers_current(s)) return;
  Q2Blockers& b = s.blockers;
  b.made_at = block_changes.load(std::memory_order_relaxed);
  b.entities = s.entities.data();
  b.count = s.entities.size();
  b.list.clear();
  for (size_t i = 0; i < s.entities.size(); i++)
    if (can_meet(s.entities[i])) b.list.push_back(static_cast<int32_t>(i));
}

ge::classic::Q2Trace map_trace(const Q2Server& s, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                               sh::Vec3f end, int32_t mask, int skip) {
  return trace_over(s, nullptr, start, mins, maxs, end, mask, skip);
}

int32_t map_contents(const Q2Server& s, sh::Vec3f p) { return contents_over(s, nullptr, p); }

ge::classic::Q2World MapWorld::world() {
  count = 0;
  const Asked asked = asked_of(*s, nullptr);
  for (size_t at = 0; at < asked.count; at++) {
    const size_t i = asked.at(at);
    if (!can_meet(s->entities[i])) continue;
    if (size_t(count) == meets.size()) {
      count = -1;
      break;
    }
    meets[size_t(count++)] = static_cast<int32_t>(i);
  }
  return {this, world_trace, world_contents};
}

}  // namespace shooters_edge::server
