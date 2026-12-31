// Return to Castle Wolfenstein's entity space (games/rtcw/server/rtcw_space.hpp) in a small hall:
// an entity linked, found by a box and lost once unlinked; a trace stopped by the floor, by a body,
// and passing the body it starts from; a brush model colliding where it stands; the contents at a
// point (a box entity reads as a body there); the shot masks of each release.
//
// ge:summary Test: Return to Castle Wolfenstein's entity space: links, box queries, traces,
// ge:summary brush models, contents, masks
// ge:keywords test rtcw entity-space link trace brush-model point-contents mask
// ge:skill shooter testing

#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace {

namespace br = ge::bsp;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// A hall 512 square with a floor at 0, and a crate (brush model 1) 64 on a side.
struct Hall {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::vector<sv::RtcwEnt> ents;
  sv::RtcwSpace space;

  Hall() : ents(gc::kRtcwMaxEntities) {
    br::BrushWorld world;
    world.models.resize(2);
    const float floor_lo[3] = {-256, -256, -16}, floor_hi[3] = {256, 256, 0};
    const float roof_lo[3] = {-256, -256, 256}, roof_hi[3] = {256, 256, 272};
    world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
    world.models[0].push_back(br::box_brush(roof_lo, roof_hi));
    const float crate_lo[3] = {-32, -32, 0}, crate_hi[3] = {32, 32, 64};
    world.models[1].push_back(br::box_brush(crate_lo, crate_hi));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    for (size_t i = 0; i < ents.size(); ++i) ents[i].s.number = int32_t(i);
    g3::space_clear(space, sv::rtcw_brush_collide(*tracer));
  }

  // A soldier-sized body standing with its feet on `feet`.
  sv::RtcwEnt& body(int32_t n, sh::Vec3f feet) {
    sv::RtcwEnt& e = ents[size_t(n)];
    e.r.mins = {-18, -18, -24};
    e.r.maxs = {18, 18, 48};
    e.r.contents = gc::kRtcwBody;
    e.r.origin = {feet.x, feet.y, feet.z + 24};
    e.s.origin[0] = e.r.origin.x, e.s.origin[1] = e.r.origin.y, e.s.origin[2] = e.r.origin.z;
    g3::space_link(space, e);
    return e;
  }

  sv::RtcwTrace line(sh::Vec3f from, sh::Vec3f to, int32_t pass = gc::kRtcwEntityNone) const {
    return g3::space_trace(space, ents.data(), from, {}, {}, to, pass, gc::rtcw_mask_shot(false));
  }

  bool in_box(int32_t n, sh::Vec3f mins, sh::Vec3f maxs) const {
    int32_t found[64];
    const int count = g3::space_entities_in_box(space, ents.data(), mins, maxs, found, 64);
    for (int i = 0; i < count; ++i)
      if (found[i] == n) return true;
    return false;
  }
};

}  // namespace

TEST(a_linked_entity_is_found_by_a_box_and_lost_once_unlinked) {
  Hall hall;
  sv::RtcwEnt& e = hall.body(70, {100, 100, 0});
  CHECK(e.r.linked && e.r.link_count == 1);
  // The box in the world, a unit wider each way.
  CHECK(e.r.absmin.x == 81 && e.r.absmin.z == -1 && e.r.absmax.y == 119 && e.r.absmax.z == 73);
  CHECK(hall.in_box(70, {90, 90, 0}, {110, 110, 40}));
  CHECK(!hall.in_box(70, {200, 200, 0}, {240, 240, 40}));
  g3::space_unlink(hall.space, e);
  CHECK(!e.r.linked && !hall.in_box(70, {90, 90, 0}, {110, 110, 40}));
}

TEST(a_trace_stops_at_the_floor_at_a_body_and_passes_its_own) {
  Hall hall;
  hall.body(5, {100, 0, 0});
  // Down onto the floor.
  const sv::RtcwTrace down = hall.line({-150, 0, 100}, {-150, 0, -100});
  CHECK(down.entity == gc::kRtcwEntityWorld && down.fraction > 0.49f && down.fraction < 0.5f);
  CHECK(down.normal.z == 1);
  // Across the hall into the body's side, at x 82.
  const sv::RtcwTrace across = hall.line({-150, 0, 40}, {200, 0, 40});
  CHECK(across.entity == 5 && across.end.x < 82.1f && across.end.x > 81.8f);
  // The body's own shot goes through it.
  const sv::RtcwTrace own = hall.line({100, 0, 40}, {200, 0, 40}, 5);
  CHECK(own.entity == gc::kRtcwEntityNone && own.fraction == 1);
}

TEST(a_brush_model_collides_where_it_stands) {
  Hall hall;
  sv::RtcwEnt& crate = hall.ents[90];
  crate.s.model = 1;
  crate.r.contents = gc::kRtcwSolid;
  crate.r.origin = {150, 150, 0};
  crate.s.origin[0] = 150, crate.s.origin[1] = 150;
  g3::space_set_brush_model(hall.space, crate, 1);
  CHECK(crate.r.brush_model && crate.s.solid == sv::kRtcwSolidBrushModel);
  // Where the crate was built: nothing; where it stands: its top at 64.
  CHECK(hall.line({0, 0, 120}, {0, 0, 40}).entity == gc::kRtcwEntityNone);
  const sv::RtcwTrace onto = hall.line({150, 150, 120}, {150, 150, 40});
  CHECK(onto.entity == 90 && onto.end.z > 64 && onto.end.z < 64.2f);
}

TEST(a_capsule_sits_lower_on_a_slope_than_its_box) {
  // A ramp rising along +x at 45 degrees, its face at height 64 over x = 0.
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-256, -256, -16}, hi[3] = {256, 256, 256};
  br::WorldBrush ramp = br::box_brush(lo, hi);
  const float n[3] = {-1, 0, 1};
  br::add_side(&ramp, n, 64 * 0.70710678f);
  world.models[0].push_back(ramp);
  std::vector<uint8_t> bytes;
  std::string why;
  br::Map map;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
  br::BrushTracer tracer(map);
  sv::RtcwSpace space;
  g3::space_clear(space, sv::rtcw_brush_collide(tracer));
  std::vector<sv::RtcwEnt> ents(gc::kRtcwMaxEntities);
  // A soldier dropped onto it: the box rests on its lower corner, about 106 over the face's foot;
  // the capsule it stands for rests on its lower half sphere, 10.5 lower.
  const sh::Vec3f mins{-18, -18, -24}, maxs{18, 18, 48};
  const sh::Vec3f from{0, 0, 240}, to{0, 0, 0};
  const sv::RtcwTrace box = g3::space_trace(space, ents.data(), from, mins, maxs, to,
                                            gc::kRtcwEntityNone, gc::kRtcwSolid);
  CHECK(box.entity == gc::kRtcwEntityWorld && box.end.z > 106 && box.end.z < 106.4f);
  const sv::RtcwTrace capsule = g3::space_trace_capsule(space, ents.data(), from, mins, maxs, to,
                                                        gc::kRtcwEntityNone, gc::kRtcwSolid);
  CHECK(capsule.entity == gc::kRtcwEntityWorld && capsule.end.z > 95.4f && capsule.end.z < 95.9f);
}

TEST(the_contents_at_a_point_are_the_maps_and_the_entities) {
  Hall hall;
  sv::RtcwEnt& zone = hall.ents[40];
  zone.r.mins = {-32, -32, 0};
  zone.r.maxs = {32, 32, 64};
  zone.r.contents = gc::kRtcwTrigger;
  zone.r.origin = {-100, -100, 0};
  zone.s.origin[0] = -100, zone.s.origin[1] = -100;
  g3::space_link(hall.space, zone);
  CHECK(g3::space_point_contents(hall.space, hall.ents.data(), {0, 0, -8}, gc::kRtcwEntityNone) ==
        gc::kRtcwSolid);
  CHECK((g3::space_point_contents(hall.space, hall.ents.data(), {-100, -100, 32},
                                  gc::kRtcwEntityNone) &
         gc::kRtcwBody) != 0);  // a box is a body to every trace and point
  CHECK(g3::space_point_contents(hall.space, hall.ents.data(), {100, 100, 32},
                                 gc::kRtcwEntityNone) == 0);
}

TEST(a_single_player_shot_also_stops_at_shot_clips) {
  CHECK((gc::rtcw_mask_shot(true) & gc::kRtcwClipShot) != 0);
  CHECK((gc::rtcw_mask_shot(false) & gc::kRtcwClipShot) == 0);
  CHECK((gc::rtcw_mask_missile_shot(false) & gc::kRtcwMissileClip) != 0);
  CHECK((gc::kRtcwMaskOpaque & gc::kRtcwSlime) == 0);
}
