// Quake III Arena's entity space (games/q3/net/q3_space.hpp) over the recorded matches' hall: an
// entity linked is found by a box and lost once unlinked, the box a predicting client reads is
// packed into its state, a trace stops at the map or at whatever stands in its way (the passed
// entity and its missiles let through), a brush entity collides where it stands now, and the
// contents at a point are the map's with the entities' added.
//
// ge:summary Test: Quake III Arena's entity space: links, box queries, traces, contents, contact
// ge:keywords test q3 q3-space entity-space link unlink trace pass-entity owner brush-model
// ge:keywords point-contents solid-encoding contact
// ge:skill shooter classic testing
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// The hall (1024 square about the origin, floor at 0, ceiling at 384) with an empty entity list.
struct Room {
  std::unique_ptr<sv::Q3ScenarioHall> hall;
  std::vector<sv::Q3Ent> ents;
  sv::Q3Space space;

  Room() : ents(gc::kQ3MaxEntities) {
    std::string error;
    hall = sv::q3_scenario_hall(&error);
    CHECK_MSG(hall != nullptr, error);
    for (size_t i = 0; i < ents.size(); ++i) ents[i].s.number = static_cast<int32_t>(i);
    if (hall) sv::q3_space_clear(space, sv::q3_brush_collide(*hall->tracer));
  }

  // A player-sized body standing with its feet on `feet`.
  sv::Q3Ent& body(int32_t n, sh::Vec3f feet) {
    sv::Q3Ent& e = ents[static_cast<size_t>(n)];
    e.in_use = true;
    e.r.mins = {-15, -15, -24};
    e.r.maxs = {15, 15, 32};
    e.r.contents = gc::kQ3Body;
    e.r.origin = {feet.x, feet.y, feet.z + 24};
    gc::q3_put(e.s.origin, e.r.origin);
    sv::q3_link(space, e);
    return e;
  }

  gc::Q3Trace line(sh::Vec3f from, sh::Vec3f to, int32_t pass = gc::kQ3EntityNone) const {
    return sv::q3_trace(space, ents.data(), from, {}, {}, to, pass, gc::kQ3MaskShot);
  }

  bool in_box(int32_t n, sh::Vec3f mins, sh::Vec3f maxs) const {
    int32_t found[64];
    const int count = sv::q3_entities_in_box(space, ents.data(), mins, maxs, found, 64);
    for (int i = 0; i < count; ++i)
      if (found[i] == n) return true;
    return false;
  }
};

// A trace going up an axis stops a hair short of the surface it met, never past it: a
// thirty-second of a unit before the map's brushes, an eighth before an entity's box.
bool short_of(float at, float surface) { return at <= surface && surface - at < 0.13f; }

}  // namespace

TEST(a_linked_entity_is_found_by_a_box_and_lost_once_unlinked) {
  Room room;
  if (!room.hall) return;
  sv::Q3Ent& e = room.body(70, {100, 100, 0});
  CHECK(e.r.linked && e.r.link_count == 1);
  // The box in the world, a unit wider each way.
  CHECK(e.r.absmin.x == 84 && e.r.absmin.z == -1 && e.r.absmax.y == 116 && e.r.absmax.z == 57);
  CHECK(room.in_box(70, {90, 90, 0}, {110, 110, 40}));
  CHECK(!room.in_box(70, {200, 200, 0}, {240, 240, 40}));
  // One lying across the middle of the hall is kept high in the tree and still found from
  // either side.
  room.body(71, {0, 0, 0});
  CHECK(room.in_box(71, {-20, -20, 0}, {-10, -10, 40}));
  CHECK(room.in_box(71, {10, 10, 0}, {20, 20, 40}));
  sv::q3_unlink(room.space, e);
  CHECK(!e.r.linked);
  CHECK(!room.in_box(70, {90, 90, 0}, {110, 110, 40}));
  CHECK(room.in_box(71, {-20, -20, 0}, {20, 20, 40}));
}

TEST(the_box_a_client_predicts_with_is_packed_into_the_state) {
  Room room;
  if (!room.hall) return;
  // Half-width 15, 24 below the origin, 32 above it plus 32.
  CHECK(room.body(70, {0, 0, 0}).s.solid == (15 | (24 << 8) | (64 << 16)));
  // Something that is neither solid nor a body packs nothing.
  sv::Q3Ent& field = room.ents[72];
  field.r.mins = {-8, -8, -8};
  field.r.maxs = {8, 8, 8};
  field.r.contents = gc::kQ3Trigger;
  sv::q3_link(room.space, field);
  CHECK(field.s.solid == 0);
}

TEST(a_trace_stops_at_the_map_or_at_what_stands_in_its_way) {
  Room room;
  if (!room.hall) return;
  const sh::Vec3f from{-400, 0, 100}, to{600, 0, 100};
  // Nothing in the way: the east wall at 512.
  gc::Q3Trace t = room.line(from, to);
  CHECK(t.entity == gc::kQ3EntityWorld);
  CHECK(short_of(t.end.x, 512) && short_of(t.fraction, 0.912f));
  // A body in the way stops it at its near side.
  room.body(70, {0, 0, 76});
  t = room.line(from, to);
  CHECK(t.entity == 70 && short_of(t.end.x, -15));
  // The entity passed is let through, and so is what it owns and what its owner owns.
  CHECK(room.line(from, to, 70).entity == gc::kQ3EntityWorld);
  room.body(71, {100, 0, 76}).r.owner = 70;
  CHECK(room.line({50, 0, 100}, to, 70).entity == gc::kQ3EntityWorld);
  room.body(73, {300, 0, 76}).r.owner = 70;
  CHECK(room.line({50, 0, 100}, to, 73).entity == gc::kQ3EntityWorld);
  CHECK(room.line({50, 0, 100}, to).entity == 71);
  // A trace begun inside an entity says so.
  t = room.line({0, 0, 100}, {0, 0, 101});
  CHECK(t.start_solid && t.all_solid && t.entity == 70);
  // A mask that leaves bodies out passes them.
  t = sv::q3_trace(room.space, room.ents.data(), from, {}, {}, to, gc::kQ3EntityNone,
                   gc::kQ3MaskSolid);
  CHECK(t.entity == gc::kQ3EntityWorld);
}

TEST(a_brush_entity_collides_where_it_stands_now) {
  Room room;
  if (!room.hall) return;
  // The west leaf of the hall's door: 16 thick at y 440, 128 high.
  sv::Q3Ent& leaf = room.ents[80];
  leaf.in_use = true;
  leaf.r.contents = gc::kQ3Solid;
  sv::q3_set_brush_model(room.space, leaf, 3);
  sv::q3_link(room.space, leaf);
  CHECK(leaf.r.brush_model);
  const sh::Vec3f from{-32, 400, 64}, to{-32, 500, 64};
  gc::Q3Trace t = room.line(from, to);
  CHECK(t.entity == 80 && short_of(t.end.y, 440));
  CHECK(sv::q3_contact(room.space, {-40, 436, 60}, {-24, 444, 68}, leaf));
  CHECK(!sv::q3_contact(room.space, {-40, 400, 60}, {-24, 420, 68}, leaf));
  // Slid up out of the doorway, it is out of the way.
  leaf.r.origin = {0, 0, 200};
  gc::q3_put(leaf.s.origin, leaf.r.origin);
  sv::q3_link(room.space, leaf);
  t = room.line(from, to);
  CHECK(t.fraction == 1);
  CHECK(room.line({-32, 400, 264}, {-32, 500, 264}).entity == 80);
}

TEST(the_contents_at_a_point_are_the_maps_and_the_entities_together) {
  Room room;
  if (!room.hall) return;
  const auto at = [&](sh::Vec3f point, int32_t pass = gc::kQ3EntityNone) {
    return sv::q3_point_contents(room.space, room.ents.data(), point, pass);
  };
  CHECK(at({0, 0, 100}) == 0);
  CHECK(at({-448, 448, 50}) & gc::kQ3Water);  // the pool in the north-west corner
  CHECK(at({448, 448, 10}) & gc::kQ3Lava);
  room.body(70, {-448, 448, 0});
  CHECK(at({-448, 448, 50}) == (gc::kQ3Water | gc::kQ3Body));
  CHECK(at({-448, 448, 50}, 70) == gc::kQ3Water);
}
