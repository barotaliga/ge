// Tests: the brush trace by Quake III's rules (kits/brush/trace.hpp, `TraceRules::q3`) and the
// rules kept apart from the map's format, over brush worlds written as version 46 and 38 maps
// (write_brush_world). A 46 world reads back its brushes (the six axial sides first), its models'
// runs and its patches' solids; a box falling on a floor stops 1/8 above it with the floor's plane,
// surface flags and contents; a box touching a brush is inside it; the mask picks the brushes; a
// brush model is traced through its own run; the contents at a point are the brushes holding it;
// a curved patch stops a box and a line from its front, lets them through from behind and holds a
// box standing in it; one world written both ways answers the same bits by either rules; Quake
// II's rules trace a 46 world, patches and all, stopping 1/32 short; and seeded traces by both
// rules hold golden (tests/golden/brush_trace_q3.txt; rewrite it with GE_GOLDEN_WRITE=1 when the
// trace deliberately changes). A capsule meets a floor as its box does and a slope and a patch
// lower, lying along x it falls to its radius; held solids' contents can be kept quiet.
//
// ge:summary Test: the trace by Quake III's rules, patches, and either rules on either map format
// ge:keywords test brush trace q3 rules v46 patch facet position-test epsilon mask surface-flags
// ge:keywords set_rules format brush-model point-contents golden
// ge:keywords capsule trace_capsule held-contents
// ge:skill brush testing
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "core/prng.hpp"
#include "golden.hpp"

namespace {

namespace br = ge::brush;
namespace core = ge::core;

constexpr const char* kGolden = "tests/golden/brush_trace_q3.txt";
constexpr int32_t kSolid = 1, kWater = 0x20, kPlayerClip = 0x10000;
constexpr int32_t kPlayerSolid = 0x1 | 0x10000 | 0x2000000;
constexpr int32_t kMetal = 0x1000, kSlick = 0x2;  // surface flags
const float kMins[3] = {-15, -15, -24}, kMaxs[3] = {15, 15, 32}, kZero[3] = {0, 0, 0};

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1,
                   int32_t contents = kSolid, const std::string& tex = "world/floor",
                   int32_t flags = 0) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  br::WorldBrush b = br::box_brush(lo, hi, contents, tex);
  for (br::WorldSide& s : b.sides) s.flags = flags;
  return b;
}

// A floor of metal, a wall, a pool of water over its own floor, a ramp rising toward +y, a player
// clip, and a door (model 1); with `patches`, an arch lying on the floor along y (its crest 48
// up, slick) and a sheet over the door.
br::BrushWorld world(bool patches) {
  br::BrushWorld w;
  w.models.resize(2);
  auto& m = w.models[0];
  m.push_back(box(-256, -512, -16, 512, 512, 0, kSolid, "world/floor", kMetal));
  m.push_back(box(256, -512, 0, 272, 512, 256, kSolid, "world/wall"));
  m.push_back(box(-512, -512, -128, -256, 512, -16, kWater, "world/water"));
  m.push_back(box(-512, -512, -144, -256, 512, -128));
  br::WorldBrush ramp = box(-128, 0, 0, 0, 128, 64, kSolid, "world/ramp");
  const float up[3] = {0, -1, 2};  // rises 1 in 2 toward +y
  br::add_side(&ramp, up, 0, "world/ramp");
  m.push_back(ramp);
  m.push_back(box(100, 100, 0, 140, 140, 200, kPlayerClip, ""));
  w.models[1].push_back(box(400, -32, 0, 416, 32, 128, kSolid, "door/metal"));
  br::Entity door;
  door.pairs = {{"classname", "func_door"}, {"model", "*1"}};
  w.entities.push_back(door);
  if (patches) {
    w.patches.resize(2);
    br::WorldPatch arch;
    for (int j = 0; j < 3; ++j) {
      const float y = -450 + float(j) * 100;
      arch.points.insert(arch.points.end(), {86, y, 0, 150, y, 96, 214, y, 0});
    }
    arch.flags = kSlick;
    w.patches[0].push_back(arch);
    br::WorldPatch sheet;
    for (int j = 0; j < 3; ++j) {
      for (int i = 0; i < 3; ++i)
        sheet.points.insert(sheet.points.end(), {400 + float(i) * 8, -32 + float(j) * 32, 140});
    }
    sheet.texture = "door/top";
    w.patches[1].push_back(sheet);
  }
  return w;
}

br::Map read_world(const br::BrushWorld& w, br::Family family = br::Family::v46) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error, family), error);
  br::Map m;
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  return m;
}

br::Trace sweep(br::BrushTracer& t, float x0, float y0, float z0, float x1, float y1, float z1,
                const float* mins = kMins, const float* maxs = kMaxs, int32_t mask = kPlayerSolid,
                uint32_t model = 0) {
  const float a[3] = {x0, y0, z0}, b[3] = {x1, y1, z1};
  return t.trace(a, b, mins, maxs, mask, model);
}

const std::string& name_of(const br::Map& m, const br::Trace& r) {
  static const std::string none;
  return r.texture < 0 ? none : m.textures[size_t(r.texture)].name;
}

uint64_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return uint64_t(u);
}

TEST(a_46_world_reads_back_its_brushes_runs_and_patch_solids) {
  const br::Map m = read_world(world(true));
  CHECK(m.family == br::Family::v46 && br::map_rules(m.family) == br::TraceRules::q3);
  CHECK(m.brushes.size() == 7 && m.models.size() == 2);
  if (m.brushes.size() != 7 || m.models.size() != 2) return;
  // A brush's first six sides: low then high on x, y and z.
  for (const br::Brush& b : m.brushes) {
    CHECK(b.sides >= 6);
    for (uint32_t k = 0; k < 6 && k < b.sides; ++k) {
      const br::Plane& p = m.planes[m.brush_sides[b.first_side + k].plane];
      CHECK(p.n[k / 2] == (k & 1 ? 1.0f : -1.0f));
    }
  }
  CHECK(m.brushes[4].sides == 7 && m.brushes[2].contents == kWater);
  // The floor's sides carry its surface flags; the clip's have a shader with none.
  const br::BrushSide& floor_top = m.brush_sides[m.brushes[0].first_side + 5];
  CHECK(floor_top.flags == kMetal && m.textures[size_t(floor_top.texture)].name == "world/floor");
  // A model's own run of brushes and surfaces.
  CHECK(m.models[0].first_brush == 0 && m.models[0].brush_count == 6);
  CHECK(m.models[1].first_brush == 6 && m.models[1].brush_count == 1);
  CHECK(m.models[0].surface_count == 1 && m.models[1].surface_count == 1);
  // The patches: a solid each, the arch cut into several facets, listed by the leaves it touches.
  CHECK(m.patch_solids.size() == 2 && m.patch_grids.size() == 2);
  if (m.patch_solids.size() != 2) return;
  CHECK(m.patch_solids[0].facets.size() > 1 && m.patch_solids[1].facets.size() == 1);
  CHECK(m.surfaces[m.patch_grids[0].surface].patch == 0);
  const br::Texture& curve = m.textures[m.surfaces[m.patch_grids[0].surface].texture];
  CHECK(curve.name == "world/curve" && curve.flags == uint32_t(kSlick) && curve.contents == kSolid);
  size_t marked = 0;
  for (const br::Leaf& l : m.leaves) marked += l.marks;
  CHECK(marked >= 1);
}

TEST(a_box_falling_on_the_floor_stops_an_8th_above_it) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  CHECK(t.rules() == br::TraceRules::q3);
  const br::Trace r = sweep(t, 0, -200, 100, 0, -200, 0);
  CHECK(!r.start_solid && !r.all_solid);
  // The box about its middle (4 up, 28 either way): d1 = 104 − 28, d2 = 4 − 28.
  CHECK_BITS(r.fraction, float((76.0 - 0.125) / 100.0));
  CHECK_BITS(r.end[2], 100.0f + r.fraction * -100.0f);
  CHECK(r.end[2] > 24.12f && r.end[2] < 24.13f);
  CHECK(r.plane.n[2] == 1 && r.plane.d == 0);
  CHECK(r.contents == kSolid && r.flags == kMetal && name_of(m, r) == "world/floor");
  // From there, a trace that does not move is clear; a box touching the floor is inside it.
  CHECK(!sweep(t, 0, -200, r.end[2], 0, -200, r.end[2]).start_solid);
  const br::Trace on = sweep(t, 0, -200, 24, 0, -200, 24);
  CHECK(on.start_solid && on.all_solid && on.fraction == 0 && on.contents == kSolid);
}

TEST(a_box_inside_a_brush_is_start_solid_and_all_solid_at_fraction_0_when_it_stays) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  const br::Trace stay = sweep(t, 0, 0, -8, 10, 0, -8, kZero, kZero);
  CHECK(stay.start_solid && stay.all_solid && stay.fraction == 0 && stay.contents == kSolid);
  const br::Trace leave = sweep(t, 0, -200, -8, 0, -200, 100, kZero, kZero);
  CHECK(leave.start_solid && !leave.all_solid);
}

TEST(the_mask_picks_the_brushes) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  const br::Trace dive = sweep(t, -400, 0, 64, -400, 0, -200, kZero, kZero);
  CHECK(dive.contents == kSolid && dive.end[2] > -128 && dive.end[2] < -127.8f);
  const br::Trace wet = sweep(t, -400, 0, 64, -400, 0, -200, kZero, kZero, kWater);
  CHECK(wet.contents == kWater && wet.end[2] > -16.0f && wet.end[2] < -15.8f);
  // The player clip stops the player and not a shot.
  const br::Trace walk = sweep(t, 0, 120, 100, 200, 120, 100);
  CHECK(walk.fraction < 1 && walk.contents == kPlayerClip && walk.texture >= 0);
  CHECK(sweep(t, 0, 120, 100, 200, 120, 100, kZero, kZero, kSolid).fraction == 1);
}

TEST(a_slanted_side_is_hit_with_its_own_normal) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  const br::Trace r = sweep(t, -64, 64, 200, -64, 64, 0, kZero, kZero);
  CHECK(r.fraction < 1 && r.plane.n[0] == 0 && r.plane.n[1] < 0 && r.plane.n[2] > 0);
  CHECK(name_of(m, r) == "world/ramp" && r.end[2] > 32 && r.end[2] < 32.2f);
}

TEST(a_brush_model_is_traced_through_its_own_run) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  // The door is not in the world's tree.
  CHECK(sweep(t, 300, 0, 64, 500, 0, 64, kZero, kZero).fraction == 1);
  const br::Trace r = sweep(t, 300, 0, 64, 500, 0, 64, kZero, kZero, kPlayerSolid, 1);
  CHECK(r.fraction < 1 && r.plane.n[0] == -1 && name_of(m, r) == "door/metal");
  CHECK(r.end[0] > 399.8f && r.end[0] < 400);
  // Inside the door: a position test through the model's run.
  const br::Trace in = sweep(t, 408, 0, 64, 408, 0, 64, kZero, kZero, kPlayerSolid, 1);
  CHECK(in.all_solid && in.start_solid);
  // The sheet over the door stops a line falling on it, by its own surface.
  const br::Trace top = sweep(t, 408, 0, 200, 408, 0, 130, kZero, kZero, kPlayerSolid, 1);
  CHECK(top.fraction < 1 && name_of(m, top) == "door/top" && top.end[2] > 140 &&
        top.end[2] < 140.2f);
}

TEST(the_contents_at_a_point_are_the_brushes_that_hold_it) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  const float air[3] = {0, -200, 50}, floor[3] = {0, -200, -8}, pool[3] = {-400, 0, -64};
  const float on_top[3] = {0, -200, 0}, door[3] = {408, 0, 64};
  CHECK(t.contents(air) == 0 && t.contents(floor) == kSolid && t.contents(pool) == kWater);
  CHECK(t.contents(on_top) == kSolid);  // a point on a side is inside
  CHECK(t.contents(door) == 0 && t.contents(door, 1) == kSolid);
  // The same under the other rules: the format answers.
  t.set_rules(br::TraceRules::q2);
  CHECK(t.contents(pool) == kWater && t.contents(door, 1) == kSolid);
}

TEST(a_patch_stops_a_box_and_a_line_from_its_front_and_holds_a_box_standing_in_it) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  // A line down onto the arch beside its crest (40.5 up there): stopped 1/8 short of a facet's
  // plane, with the patch's surface.
  const br::Trace line = sweep(t, 140, -350, 200, 140, -350, 10, kZero, kZero);
  CHECK(line.fraction < 1 && line.end[2] > 40.5f && line.end[2] < 40.7f);
  CHECK(line.plane.n[2] > 0.5f && line.flags == kSlick && line.contents == kSolid);
  CHECK(name_of(m, line) == "world/curve");
  // From under the arch a line goes out through its back.
  CHECK(sweep(t, 140, -350, 10, 140, -350, 200, kZero, kZero).fraction == 1);
  // A box lands on it above where the floor would stop it, and a box coming up from under does not
  // stop.
  const br::Trace land = sweep(t, 150, -350, 200, 150, -350, 24.5f);
  CHECK(land.fraction < 1 && land.end[2] > 60 && land.flags == kSlick && land.plane.n[2] > 0);
  // A box standing in the arch is held by it; a point there is not.
  const br::Trace in = sweep(t, 150, -350, 60, 150, -350, 60);
  CHECK(in.all_solid && in.start_solid && in.fraction == 0 && in.contents == kSolid);
  CHECK(!sweep(t, 150, -350, 30, 150, -350, 30, kZero, kZero).start_solid);
  // A mask the patch's contents miss passes it.
  CHECK(sweep(t, 140, -350, 200, 140, -350, 10, kZero, kZero, kWater).fraction == 1);
}

br::Trace capsule(br::BrushTracer& t, float x0, float y0, float z0, float x1, float y1, float z1,
                  const float* axis = nullptr, uint32_t model = 0) {
  const float a[3] = {x0, y0, z0}, b[3] = {x1, y1, z1};
  return t.trace_capsule(a, b, kMins, kMaxs, kPlayerSolid, model, axis);
}

TEST(a_capsule_meets_a_floor_as_its_box_does_and_a_slope_lower) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  // The player's box stands for a capsule of radius 15 whose half spheres sit 13 above and below
  // its middle: on a floor its lower half sphere stops where the box's bottom does.
  const br::Trace floor_box = sweep(t, 0, -200, 100, 0, -200, 0);
  const br::Trace floor_cap = capsule(t, 0, -200, 100, 0, -200, 0);
  CHECK_BITS(floor_cap.fraction, floor_box.fraction);
  CHECK(floor_cap.plane.n[2] == 1 && floor_cap.contents == kSolid && floor_cap.flags == kMetal);
  // On the ramp's slanted side the box's corner reaches further than the half sphere.
  const br::Trace ramp_box = sweep(t, -64, 64, 200, -64, 64, 0);
  const br::Trace ramp_cap = capsule(t, -64, 64, 200, -64, 64, 0);
  CHECK(name_of(m, ramp_box) == "world/ramp" && name_of(m, ramp_cap) == "world/ramp");
  CHECK(ramp_cap.plane.n[1] < 0 && ramp_cap.end[2] < ramp_box.end[2] - 5);
  CHECK(ramp_cap.end[2] > ramp_box.end[2] - 6.5f);
  // Standing where the box's corner is in the ramp, the capsule is clear of it.
  CHECK(sweep(t, -64, 64, 60, -64, 64, 60).start_solid);
  CHECK(!capsule(t, -64, 64, 60, -64, 64, 60).start_solid);
  CHECK(capsule(t, -64, 64, 50, -64, 64, 50).all_solid);
  // Lying along x, the capsule's sides are its half spheres: it falls to 15 below its middle.
  const float along_x[3] = {1, 0, 0};
  const br::Trace lying = capsule(t, 0, -200, 100, 0, -200, 0, along_x);
  CHECK(lying.fraction < 1 && lying.end[2] > 11.1f && lying.end[2] < 11.2f);
}

TEST(a_capsule_lands_on_a_patch_slope_lower_than_its_box_and_stands_in_it) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  const br::Trace box_on = sweep(t, 110, -350, 200, 110, -350, 24.5f);
  const br::Trace cap_on = capsule(t, 110, -350, 200, 110, -350, 24.5f);
  CHECK(box_on.fraction < 1 && cap_on.fraction < 1 && cap_on.flags == kSlick);
  CHECK(cap_on.end[2] < box_on.end[2] - 1);
  CHECK(capsule(t, 150, -350, 60, 150, -350, 60).all_solid);
}

TEST(held_contents_can_be_kept_quiet) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m);
  t.set_held_contents(false);
  // A sweep that never leaves the floor, and a box the arch holds: solid, no contents.
  const br::Trace stay = sweep(t, 0, 0, -8, 10, 0, -8, kZero, kZero);
  CHECK(stay.all_solid && stay.fraction == 0 && stay.contents == 0);
  const br::Trace in = sweep(t, 150, -350, 60, 150, -350, 60);
  CHECK(in.all_solid && in.contents == 0);
  // A brush holding a box where it stands still says what it is.
  CHECK(sweep(t, 0, -200, 24, 0, -200, 24).contents == kSolid);
  t.set_held_contents(true);
  CHECK(sweep(t, 0, 0, -8, 10, 0, -8, kZero, kZero).contents == kSolid);
}

// One world written as a 38 and as a 46 map: the rules, not the format, decide the answer.
TEST(either_rules_answer_the_same_bits_on_either_format) {
  const br::Map m38 = read_world(world(false), br::Family::v38);
  const br::Map m46 = read_world(world(false), br::Family::v46);
  CHECK(m38.family == br::Family::v38 && m46.family == br::Family::v46);
  for (const br::TraceRules rules : {br::TraceRules::q2, br::TraceRules::q3}) {
    br::BrushTracer a(m38, rules), b(m46, rules);
    CHECK(a.rules() == rules && b.rules() == rules);
    core::Rng rng = core::make_rng(46u);
    int hits = 0, solid = 0;
    for (int i = 0; i < 600; ++i) {
      const uint32_t model = i % 5 == 4 ? 1 : 0;
      float p[3], q[3];
      for (int k = 0; k < 3; ++k) {
        const int lo = model ? (k == 0 ? 340 : -100) : (k == 2 ? -150 : -520);
        const int hi = model ? (k == 0 ? 480 : 200) : (k == 2 ? 300 : 520);
        p[k] = float(core::range(rng, lo, hi));
        q[k] = i % 8 == 0 ? p[k] : float(core::range(rng, lo, hi));
      }
      const bool point = i % 3 == 0;
      const int32_t mask = i % 7 == 0 ? kWater : kPlayerSolid;
      const br::Trace x = a.trace(p, q, point ? kZero : kMins, point ? kZero : kMaxs, mask, model);
      const br::Trace y = b.trace(p, q, point ? kZero : kMins, point ? kZero : kMaxs, mask, model);
      CHECK_BITS(x.fraction, y.fraction);
      for (int k = 0; k < 3; ++k) CHECK_BITS(x.end[k], y.end[k]);
      CHECK(x.start_solid == y.start_solid && x.all_solid == y.all_solid);
      solid += x.all_solid ? 1 : 0;
      if (x.fraction < 1 && !x.start_solid) {
        for (int k = 0; k < 3; ++k) CHECK_BITS(x.plane.n[k], y.plane.n[k]);
        CHECK_BITS(x.plane.d, y.plane.d);
        // A side with no surface has no texture in a 38 map and the shader `noshader` in a 46.
        const std::string& n46 = name_of(m46, y);
        CHECK(x.contents == y.contents && x.flags == y.flags);
        CHECK(name_of(m38, x) == (n46 == "noshader" ? "" : n46));
        ++hits;
      }
    }
    CHECK(hits > 150 && solid > 5);
  }
}

TEST(quake_iis_rules_trace_a_46_world_and_its_patches_a_32nd_short) {
  const br::Map m = read_world(world(true));
  br::BrushTracer t(m, br::TraceRules::q2);
  const float mins[3] = {-16, -16, -24}, maxs[3] = {16, 16, 32};
  // The floor, exactly as those rules stop on any map: (76 − 1/32) / 100.
  const br::Trace r = sweep(t, 0, -200, 100, 0, -200, 0, mins, maxs);
  CHECK_BITS(r.fraction, float((76.0 - 0.03125) / 100.0));
  CHECK(r.plane.n[2] == 1 && r.flags == kMetal && r.contents == kSolid && !r.start_solid);
  const br::Trace on = sweep(t, 0, -200, 24, 0, -200, 24, mins, maxs);
  CHECK(on.all_solid && on.fraction == 0);
  // The door's run, and the sheet over it.
  const br::Trace door = sweep(t, 300, 0, 64, 500, 0, 64, kZero, kZero, kPlayerSolid, 1);
  CHECK(door.fraction < 1 && door.plane.n[0] == -1 && door.end[0] > 399.9f && door.end[0] < 400);
  // The arch: a line and a box stop on it nearer than Quake III's rules stop them, the plane the
  // patch's own; from behind both pass; a box standing in it is held.
  br::BrushTracer q3(m);
  const br::Trace line = sweep(t, 140, -350, 200, 140, -350, 10, kZero, kZero);
  const br::Trace line3 = sweep(q3, 140, -350, 200, 140, -350, 10, kZero, kZero);
  CHECK(line.fraction < 1 && line3.fraction < 1 && line.end[2] < line3.end[2]);
  CHECK(line3.end[2] - line.end[2] < 0.2f && line.flags == kSlick &&
        name_of(m, line) == "world/curve");
  for (int k = 0; k < 3; ++k) CHECK_BITS(line.plane.n[k], line3.plane.n[k]);
  const br::Trace land = sweep(t, 150, -350, 200, 150, -350, 24.5f, mins, maxs);
  const br::Trace land3 = sweep(q3, 150, -350, 200, 150, -350, 24.5f, mins, maxs);
  CHECK(land.fraction < 1 && land3.fraction < 1 && land.end[2] < land3.end[2]);
  CHECK(land3.end[2] - land.end[2] < 0.3f && land.plane.n[2] > 0 && land.contents == kSolid);
  CHECK(sweep(t, 140, -350, 10, 140, -350, 200, kZero, kZero).fraction == 1);
  const br::Trace in = sweep(t, 150, -350, 60, 150, -350, 60, mins, maxs);
  CHECK(in.all_solid && in.start_solid && in.fraction == 0);
  CHECK(!sweep(t, 150, -350, 30, 150, -350, 30, kZero, kZero).start_solid);
  // The rules are the tracer's to change between traces.
  t.set_rules(br::TraceRules::q3);
  CHECK_BITS(sweep(t, 140, -350, 200, 140, -350, 10, kZero, kZero).fraction, line3.fraction);
}

TEST(seeded_traces_by_both_rules_hold_golden) {
  const br::Map m = read_world(world(true));
  std::string table =
      "# rules(0 q2, 1 q3) fraction end-xyz normal-xyz distance surface-flags "
      "flags (brush_trace_q3_test)\n";
  std::vector<std::vector<uint64_t>> rows;
  for (const br::TraceRules rules : {br::TraceRules::q2, br::TraceRules::q3}) {
    br::BrushTracer t(m, rules);
    core::Rng rng = core::make_rng(20261202u);
    for (int i = 0; i < 96; ++i) {
      float a[3], b[3];
      // Two in three anywhere; the third round the arch.
      const bool near = i % 3 == 2;
      for (int k = 0; k < 3; ++k) {
        const int lo = near ? (k == 0 ? 60 : k == 1 ? -470 : 0) : (k == 2 ? -40 : -520);
        const int hi = near ? (k == 0 ? 240 : k == 1 ? -230 : 140) : (k == 2 ? 300 : 520);
        a[k] = float(core::range(rng, lo, hi));
        b[k] = i % 16 == 5 ? a[k] : float(core::range(rng, lo, hi));
      }
      const bool point = i % 4 == 0;
      const br::Trace r = t.trace(a, b, point ? kZero : kMins, point ? kZero : kMaxs, kPlayerSolid);
      const uint64_t flags = (r.all_solid ? 1u : 0u) | (r.start_solid ? 2u : 0u) |
                             (uint64_t(uint32_t(r.contents)) << 2);
      std::vector<uint64_t> row = {rules == br::TraceRules::q3 ? 1u : 0u,
                                   bits(r.fraction),
                                   bits(r.end[0]),
                                   bits(r.end[1]),
                                   bits(r.end[2]),
                                   bits(r.plane.n[0]),
                                   bits(r.plane.n[1]),
                                   bits(r.plane.n[2]),
                                   bits(r.plane.d),
                                   uint64_t(uint32_t(r.flags)),
                                   flags};
      for (size_t k = 0; k < row.size(); ++k) {
        char word[24];
        std::snprintf(word, sizeof word, k >= 1 && k <= 8 ? "%08llx" : "%llx",
                      static_cast<unsigned long long>(row[k]));
        table += (k ? " " : "") + std::string(word);
      }
      table += "\n";
      rows.push_back(row);
    }
  }
  const char* write = std::getenv("GE_GOLDEN_WRITE");
  if (write && *write) {
    std::ofstream(ge::test::root_path(kGolden)) << table;
    std::printf("  wrote %s\n", kGolden);
    return;
  }
  const auto golden = ge::test::golden_rows(kGolden);
  CHECK(golden.size() == rows.size());
  for (size_t r = 0; r < golden.size() && r < rows.size(); ++r) CHECK(golden[r] == rows[r]);
}

}  // namespace
