// The kit's entity space (gen3/space.hpp) over a toy game in an empty world: the box a predicting
// client reads written at link time, a box query listing what it meets, a trace stopped by the
// nearer of two boxes and passing the one it is told to, a start inside a box, the contents at a
// point, an unlinked entity gone from every query, and a capsule trace asking the map's capsule
// sweep while a box entity stays a box.
//
// ge:summary Test: the entity space over a toy game: links, box queries, traces, point contents
// ge:keywords test entity-space sector link unlink trace pass-entity point-contents toy-game
// ge:skill gen3 shooter testing
#include <cstdint>

#include "check.hpp"
#include "gen3/space_impl.hpp"

namespace gn = ge::gen3;
namespace sh = ge::shooter;

namespace {

struct ToyEnt {
  struct {
    bool linked = false, brush_model = false;
    int32_t link_count = 0, contents = 0, owner = -1;
    sh::Vec3f mins{}, maxs{}, absmin{}, absmax{}, origin{}, angles{};
  } r;
  struct {
    int32_t number = 0, model = 0, solid = 0;
  } s;
};

struct ToyTrace {
  bool all_solid = false, start_solid = false;
  float fraction = 1;
  sh::Vec3f end{}, normal{};
  int32_t contents = 0, entity = -1;
};

struct ToyGame {
  using Ent = ToyEnt;
  using Trace = ToyTrace;
  static constexpr int kMaxEntities = 8;
  static constexpr int kEntityNone = -1;
  static constexpr int kEntityWorld = 7;
  static constexpr int32_t kBody = 2, kSolid = 1, kSolidBrushModel = 0xffffff;
  static sh::Vec3f sent_origin(const ToyEnt& e) { return e.r.origin; }
  static sh::Vec3f sent_angles(const ToyEnt& e) { return e.r.angles; }
};

using ToySpace = gn::Space<ToyGame>;

// An empty world 2048 units across: nothing but the entities stops a trace.
gn::Collide<ToyTrace> empty_world() {
  gn::Collide<ToyTrace> c;
  c.bounds = [](void*, int32_t, sh::Vec3f& mins, sh::Vec3f& maxs) {
    mins = {-1024, -1024, -1024};
    maxs = {1024, 1024, 1024};
  };
  c.sweep = [](void*, sh::Vec3f, sh::Vec3f end, sh::Vec3f, sh::Vec3f, int32_t, sh::Vec3f, sh::Vec3f,
               int32_t) {
    ToyTrace t;
    t.end = end;
    return t;
  };
  c.sweep_box = gn::sweep_box<ToyGame>;
  c.contents = [](void*, sh::Vec3f, int32_t, sh::Vec3f, sh::Vec3f) { return int32_t{0}; };
  c.box_contents = gn::box_contents<ToyGame>;
  return c;
}

struct World {
  ToySpace space;
  ToyEnt ents[ToyGame::kMaxEntities];
  World() {
    gn::space_clear(space, empty_world());
    for (int n = 0; n < ToyGame::kMaxEntities; ++n) ents[n].s.number = n;
  }
  ToyEnt& body(int n, sh::Vec3f at) {
    ToyEnt& e = ents[n];
    e.r.origin = at;
    e.r.mins = {-16, -16, -24};
    e.r.maxs = {16, 16, 32};
    e.r.contents = ToyGame::kBody;
    gn::space_link(space, e);
    return e;
  }
};

}  // namespace

TEST(a_linked_body_carries_its_box_for_prediction_and_a_wider_absolute_box) {
  World w;
  const ToyEnt& e = w.body(1, {100, 0, 0});
  CHECK(e.r.linked);
  CHECK(e.r.link_count == 1);
  CHECK(e.s.solid == ((64 << 16) | (24 << 8) | 16));
  CHECK(e.r.absmin.x == 83 && e.r.absmax.z == 33);
}

TEST(a_box_query_lists_only_what_it_meets) {
  World w;
  w.body(1, {100, 0, 0});
  w.body(2, {-500, 300, 0});
  int32_t list[ToyGame::kMaxEntities];
  const int count = gn::space_entities_in_box(w.space, w.ents, {50, -50, -50}, {150, 50, 50}, list,
                                              ToyGame::kMaxEntities);
  CHECK(count == 1);
  CHECK(list[0] == 1);
}

TEST(a_trace_stops_at_the_nearer_box_and_passes_the_one_it_is_told_to) {
  World w;
  w.body(1, {100, 0, 0});
  w.body(2, {300, 0, 0});
  const ToyTrace hit = gn::space_trace(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0},
                                       ToyGame::kEntityNone, ToyGame::kBody);
  CHECK(hit.entity == 1);
  CHECK(hit.fraction < 0.25f);
  CHECK(hit.normal.x == -1);
  const ToyTrace passed =
      gn::space_trace(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0}, 1, ToyGame::kBody);
  CHECK(passed.entity == 2);
  const ToyTrace walls = gn::space_trace(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0},
                                         ToyGame::kEntityNone, ToyGame::kSolid);
  CHECK(walls.fraction == 1);
  CHECK(walls.entity == ToyGame::kEntityNone);
}

TEST(a_trace_that_starts_inside_a_box_is_start_solid) {
  World w;
  w.body(1, {0, 0, 0});
  const ToyTrace t = gn::space_trace(w.space, w.ents, {0, 0, 0}, {}, {}, {0, 0, 200},
                                     ToyGame::kEntityNone, ToyGame::kBody);
  CHECK(t.start_solid);
  CHECK(!t.all_solid);
}

TEST(contents_at_a_point_count_a_box_as_a_body_until_it_is_unlinked) {
  World w;
  ToyEnt& e = w.body(3, {0, 0, 0});
  CHECK(gn::space_point_contents(w.space, w.ents, {0, 0, 10}, ToyGame::kEntityNone) ==
        ToyGame::kBody);
  CHECK(gn::space_point_contents(w.space, w.ents, {0, 0, 10}, 3) == 0);
  gn::space_unlink(w.space, e);
  CHECK(!e.r.linked);
  CHECK(gn::space_point_contents(w.space, w.ents, {0, 0, 10}, ToyGame::kEntityNone) == 0);
}

TEST(a_capsule_trace_asks_the_maps_capsule_sweep_and_meets_boxes_as_boxes) {
  World w;
  w.body(1, {100, 0, 0});
  // Without a capsule sweep the map sweeps the box: the body stops both alike.
  const ToyTrace box = gn::space_trace(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0},
                                       ToyGame::kEntityNone, ToyGame::kBody);
  const ToyTrace plain = gn::space_trace_capsule(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0},
                                                 ToyGame::kEntityNone, ToyGame::kBody);
  CHECK(plain.entity == 1);
  CHECK_BITS(plain.fraction, box.fraction);
  // A map with one: its answer, and the body still a box past it.
  w.space.map.sweep_capsule = [](void*, sh::Vec3f, sh::Vec3f end, sh::Vec3f, sh::Vec3f, int32_t,
                                 sh::Vec3f, sh::Vec3f, int32_t) {
    ToyTrace t;
    t.fraction = 0.75f;
    t.contents = 99;
    t.end = end;
    return t;
  };
  const ToyTrace near = gn::space_trace_capsule(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0},
                                                ToyGame::kEntityNone, ToyGame::kBody);
  CHECK(near.entity == 1);
  CHECK_BITS(near.fraction, box.fraction);
  const ToyTrace walls = gn::space_trace_capsule(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0},
                                                 ToyGame::kEntityNone, ToyGame::kSolid);
  CHECK(walls.entity == ToyGame::kEntityWorld && walls.contents == 99);
  CHECK(gn::space_trace(w.space, w.ents, {0, 0, 0}, {}, {}, {400, 0, 0}, ToyGame::kEntityNone,
                        ToyGame::kSolid)
            .fraction == 1);
}
