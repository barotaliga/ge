// kits/brush/app/bsp_liquids.hpp's `eye_water_body`: the water body an eye is under, which the
// water's view from below (Snell's window onto the world over the surface) is drawn for. An eye in
// a water leaf under a pool's level is in that pool; an eye in a lava or a slime leaf is under no
// water, even with a pool's level over it elsewhere on the map (the window was drawn in the lava
// and the slime); an eye in the air is in none.
//
// ge:summary Tests for the water body an eye is under: water's leaves only, never lava or slime
// ge:keywords test brush bsp liquids eye_water_body under-water snell-window lava slime eye-in
// ge:keywords air_tops lid_air mover_lids lava-air smoke-through-floor
// ge:keywords pool_in_view mirror-pick move_liquids moving-pool func_water rising-lava
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_liquids.hpp"
#include "brush/app/bsp_pool_air.hpp"
#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "render/fog.hpp"
#include "render/lava_air.hpp"
#include "render/view.hpp"
#include "water/optics.hpp"

namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;

// The fog fixture loaded as a scene (a grey palette): its store room's pit is the place the eye is.
ba::Scene fixture_scene() {
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(br::fog_fixture(), br::Family::v29, &map, &error), error);
  ba::Pack pack;
  pack.bytes = map;
  pack.files.push_back({"maps/fog.bsp", 0, uint32_t(map.size())});
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < palette.size(); i++) palette[i] = uint8_t(i / 3);
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/fog.bsp", palette, &s, &error), error);
  return s;
}

// The eye in the pit (map units 320 -536 -16; engine metres x, up, z = x, map z, map y).
constexpr double kEye[3] = {8.0, -0.4, -13.4};

// One water body whose level (0 m) stands over the eye, its box round the eye's plan.
ba::LiquidWorld one_pool_over_the_eye() {
  ba::LiquidWorld w;
  ge::water::Body b;
  b.level = 0;
  b.box[0] = 5, b.box[1] = -16, b.box[2] = 11, b.box[3] = -11;
  w.world.bodies.push_back(b);
  w.kinds.push_back(ba::kWater);
  return w;
}

// The eye's leaf given `contents` (the version 29 numbers: -1 empty, -3 water, -4 slime, -5 lava).
int body_with_contents(int contents) {
  ba::Scene s = fixture_scene();
  const float p[3] = {320, -536, -16};
  s.map.leaves[br::leaf_at(s.map, p)].contents = contents;
  return ba::eye_water_body(s.map, one_pool_over_the_eye(), kEye);
}

TEST(an_eye_in_water_under_a_pools_level_is_in_that_pool) { CHECK(body_with_contents(-3) == 0); }

TEST(an_eye_in_lava_or_slime_is_under_no_water) {
  CHECK(body_with_contents(-5) == -1);
  CHECK(body_with_contents(-4) == -1);
}

TEST(an_eye_in_the_air_is_in_no_body) { CHECK(body_with_contents(-1) == -1); }

}  // namespace

TEST(a_map_with_many_pools_has_water_in_every_one) {
  // Pools broken up by pillars come as dozens of pieces; a piece left out is a bare floor.
  ba::Scene s = fixture_scene();
  ba::LiquidPatch piece;  // a piece of the store room's pit
  piece.box[0] = 7, piece.box[1] = -14, piece.box[2] = 9, piece.box[3] = -12;
  piece.area = piece.largest = 4;
  piece.centre[0] = 8, piece.centre[1] = -13;
  s.liquids.assign(90, piece);
  CHECK(ba::liquid_world(s, ba::LiquidRows{}).world.bodies.size() == 90);
}

TEST(a_pool_fills_the_view_only_where_it_is_looked_at_and_no_wall_hides_it) {
  // Niclas, 2026-12-21 (dm2): bright flat patches on the water below the red armour. The frame's
  // one mirror went to the pool nearest the eye, which lay behind him past a wall.
  ba::Scene s = fixture_scene();
  const float p[3] = {320, -536, -16};
  s.map.leaves[br::leaf_at(s.map, p)].contents = -3;
  const float box[4] = {2, -19, 14, -8};
  const auto seen = [&](double x, double y, double z, double heading, double pitch) {
    ge::render::FrameView v;
    v.eye[0] = x, v.eye[1] = y, v.eye[2] = z;
    v.heading = heading, v.pitch = pitch;
    const ge::render::CameraMatrices m = ge::render::camera_matrices(v, 16.0 / 9);
    return ba::pool_in_view(s.map, ba::pool_surface(s.map, box, 0), m.view_proj.m, v.eye);
  };
  const double kUp = 1.2;  // m: an eye over the pit's rim
  CHECK_MSG(seen(kEye[0], kUp, kEye[2], 0, -1.4) > 0.01, "looking down at the pool");
  CHECK_MSG(seen(kEye[0], kUp, kEye[2], 0, 1.4) == 0, "looking up from over it");
  // The same look from far past the room's walls: they stand between.
  CHECK_MSG(seen(kEye[0], kUp + 40, kEye[2], 0, -1.4) == 0, "through the ceiling");
}

TEST(a_pool_past_the_views_side_or_out_of_the_visible_set_may_not_show) {
  ba::Scene s = fixture_scene();
  const float box[4] = {2, -19, 14, -8};
  const auto may = [&](const br::Map& map, double y, double pitch) {
    ge::render::FrameView v;
    v.eye[0] = kEye[0], v.eye[1] = y, v.eye[2] = kEye[2];
    v.pitch = pitch;
    const ge::render::CameraMatrices m = ge::render::camera_matrices(v, 16.0 / 9);
    return ba::pool_may_show(map, ba::pool_surface(map, box, 0), m.view_proj.m, v.eye);
  };
  CHECK_MSG(may(s.map, 1.2, -1.4), "looking down at the pool");
  CHECK_MSG(!may(s.map, 1.2, 1.57), "looking straight up from over it");
  // The same look down where the map's visibility says the eye's room sees nothing.
  br::Map blind = s.map;
  if (blind.clusters > 0) {
    std::fill(blind.pvs.begin(), blind.pvs.end(), uint8_t{0});
    CHECK_MSG(!may(blind, 1.2, -1.4), "out of the visible set");
  }
}

TEST(a_pool_is_in_the_set_of_an_eye_that_sees_the_air_over_it) {
  br::Map m = fixture_scene().map;
  const float box[4] = {2, -19, 14, -8};
  const double kDown = -2;  // m: a level under the floor, the pit's air over it
  CHECK(ba::pool_surface(m, box, kDown, 6).clusters.size() >=
        ba::pool_surface(m, box, kDown).clusters.size());
  const ba::PoolSurface pool = ba::pool_surface(m, box, 0, 3);
  CHECK(ba::pool_in_set(m, pool, kEye));
  if (m.clusters > 0) {
    std::fill(m.pvs.begin(), m.pvs.end(), uint8_t{0});
    CHECK(!ba::pool_in_set(m, pool, kEye));
  }
  m.clusters = 0;  // no visibility: everything may be seen
  CHECK(ba::pool_in_set(m, pool, kEye));
}

TEST(a_pools_air_stands_over_its_liquid_and_not_over_the_floor_round_it) {
  // Niclas, 2026-12-17 (e1m1): "the slime fog rises up THROUGH FLOOR". The pit's leaf made slime,
  // its top at the room's floor (0 m), and a pool's box reaching well past the pit: the air's
  // cover is open over the pit and shut over the floor round it.
  ba::Scene s = fixture_scene();
  const float p[3] = {320, -536, -16};
  s.map.leaves[br::leaf_at(s.map, p)].contents = -4;
  ba::LiquidPatch patch;
  patch.kind = ba::kSlime;
  patch.level = 0;
  patch.box[0] = 2, patch.box[1] = -19, patch.box[2] = 14, patch.box[3] = -8;
  const ge::render::LiquidCover c = ba::air_cover(s.map, patch);
  CHECK(c.nx > 0 && c.nz > 0);
  CHECK(c.open.size() == size_t(c.nx) * size_t(c.nz));
  const auto at = [&](double x, double z) {
    const int i = int((x - patch.box[0]) / (patch.box[2] - patch.box[0]) * c.nx);
    const int j = int((z - patch.box[1]) / (patch.box[3] - patch.box[1]) * c.nz);
    return c.open[size_t(j) * size_t(c.nx) + size_t(i)];
  };
  CHECK_MSG(at(kEye[0], kEye[2]) == 1, "no air over the pit's slime");
  size_t open = 0;
  for (const uint8_t o : c.open) open += o;
  CHECK_MSG(open > 0 && open < c.open.size(), "the cover is all one way: " + std::to_string(open) +
                                                  " of " + std::to_string(c.open.size()) + " open");
}

TEST(a_hazes_cover_stands_only_as_high_as_the_room_over_its_liquid) {
  // Niclas, 2026-12-18/19 (dm2, e1m1): the haze over lava and slime glowed up through the floors
  // laid over them. Its cover holds, cell by cell, how high it may stand: its whole height where
  // the room over the liquid is taller, the room less the bleed under a ceiling, none off it.
  ba::Scene s = fixture_scene();
  const float p[3] = {320, -536, -16};
  s.map.leaves[br::leaf_at(s.map, p)].contents = -4;
  ba::LiquidPatch patch;
  patch.kind = ba::kSlime;
  patch.level = 0;
  patch.box[0] = 2, patch.box[1] = -19, patch.box[2] = 14, patch.box[3] = -8;
  const ba::HazeCover low = ba::haze_cover(s.map, patch, 0.3, 0.5);
  CHECK(low.nx > 0 && low.nz > 0 && low.cells.size() == size_t(low.nx) * size_t(low.nz));
  size_t whole = 0, none = 0;
  for (const uint8_t c : low.cells) whole += c == ge::render::kFogCoverWhole, none += c == 0;
  CHECK_MSG(whole > 0, "a low haze stands nowhere its whole height over the pit");
  CHECK_MSG(none > 0, "the floor round the pit is covered");
  // Asked to stand 100 m high, it meets the hall's ceiling everywhere: never whole, held under it.
  const ba::HazeCover tall = ba::haze_cover(s.map, patch, 100, 0.5);
  size_t held = 0;
  for (const uint8_t c : tall.cells) {
    CHECK(c != ge::render::kFogCoverWhole);
    held += c > 0;
  }
  CHECK_MSG(held > 0, "no haze under the hall's ceiling at all");
}

// The pit's leaf made lava, and a pool whose box reaches well past it, its top at `level`.
ba::LiquidPatch lava_in_the_pit(ba::Scene& s, double level) {
  const float p[3] = {320, -536, -16};
  s.map.leaves[br::leaf_at(s.map, p)].contents = -5;
  ba::LiquidPatch patch;
  patch.kind = ba::kLava;
  patch.level = level;
  patch.box[0] = 2, patch.box[1] = -19, patch.box[2] = 14, patch.box[3] = -8;
  return patch;
}

// The cell of `t` an engine place (x, z) lies in.
size_t top_at(const ba::AirTops& t, const ba::LiquidPatch& p, double x, double z) {
  const int i = int((x - p.box[0]) / (p.box[2] - p.box[0]) * t.nx);
  const int j = int((z - p.box[1]) / (p.box[3] - p.box[1]) * t.nz);
  return size_t(j) * size_t(t.nx) + size_t(i);
}

TEST(the_smoke_over_a_lava_stands_to_the_ceiling_over_it_and_nowhere_off_it) {
  ba::Scene s = fixture_scene();
  const ba::LiquidPatch patch = lava_in_the_pit(s, 0);
  const ba::AirTops t = ba::air_tops(s.map, patch);
  CHECK(t.nx > 0 && t.nz > 0 && t.cells.size() == size_t(t.nx) * size_t(t.nz));
  // The room over the pit, stepped up to its ceiling as an independent measure.
  double room = 0.02;
  while (room < 20 && ba::cell_of(s.map, kEye[0], room, kEye[2]) != br::Cell::solid) room += 0.01;
  const int stands = t.cells[top_at(t, patch, kEye[0], kEye[2])];
  const int want = ba::air_top_cell(room);
  CHECK_MSG(std::abs(stands - want) <= 1, "the smoke stands " + std::to_string(stands) +
                                              " steps under a ceiling at " + std::to_string(want));
  CHECK_MSG(t.cells[top_at(t, patch, 2.2, -8.2)] == 0, "smoke off the lava");
  CHECK(ba::air_top_cell(ge::render::kAirTop) == ge::render::kAirOpen);
  CHECK(ba::air_top_cell(-1) == 0 && ba::air_top_cell(0.51) == 10);
}

TEST(the_smoke_stays_under_a_bridge_brought_out_over_its_lava) {
  // A slab 1 m over the melt across the pit's middle, 0.4 m thick.
  ba::Scene s = fixture_scene();
  const ba::LiquidPatch patch = lava_in_the_pit(s, 0);
  br::Model slab{};
  slab.mins[0] = 300, slab.mins[1] = -1000, slab.mins[2] = 40;
  slab.maxs[0] = 340, slab.maxs[1] = 1000, slab.maxs[2] = 56;
  s.map.models.push_back(slab);
  ba::Mover bridge;
  bridge.model = uint32_t(s.map.models.size()) - 1;
  ba::AirTops t = ba::air_tops(s.map, patch);
  std::vector<ba::LidBox> lids;
  const auto stands = [&](const ba::LiquidPatch& p) {
    ba::mover_lids(s.map, std::span<const ba::Mover>(&bridge, 1), lids);
    const bool changed = ba::lid_air(p, lids, t);
    return std::pair{changed, int(t.stands()[top_at(t, p, kEye[0], kEye[2])])};
  };
  CHECK(stands(patch) == std::pair(true, 20));  // under it, no higher than its underside
  const size_t beside = top_at(t, patch, 6.5, kEye[2]);
  CHECK(t.stands()[beside] == t.cells[beside]);  // clear of it, untouched
  bridge.offset[1] = -1.2f;                      // down into the melt: none where it stands
  CHECK(stands(patch).second == 0);
  bridge.offset[1] = 0, bridge.offset[0] = -20;  // back into the wall
  const int open = t.cells[top_at(t, patch, kEye[0], kEye[2])];
  CHECK(open > 20 && stands(patch) == std::pair(true, open));
  CHECK(stands(patch) == std::pair(false, open));  // nothing moved: nothing to hand on
  // A lava that is itself a model (a pool a map raises) is no lid over itself.
  bridge.offset[0] = 0;
  ba::LiquidPatch own = patch;
  own.model = bridge.model;
  CHECK(stands(own) == std::pair(false, open));
}

TEST(a_haze_stays_under_a_grate_no_brush_makes_solid) {
  // q3dm15: a floor grate 0.4 m over the lava, its faces lit and see-through, nothing solid: the
  // haze stood on it as a glowing cloud.
  ba::Scene s = fixture_scene();
  const float p[3] = {320, -536, -16};
  s.map.leaves[br::leaf_at(s.map, p)].contents = -4;
  ba::LiquidPatch patch;
  patch.kind = ba::kSlime;
  patch.level = 0;
  patch.box[0] = 2, patch.box[1] = -19, patch.box[2] = 14, patch.box[3] = -8;
  const auto most = [&] {
    uint8_t top = 0;
    for (const uint8_t c : ba::haze_cover(s.map, patch, 0.3, 0.5).cells) top = std::max(top, c);
    return top;
  };
  CHECK(most() == ge::render::kFogCoverWhole);
  br::Texture grate;
  grate.name = "textures/t/grate";
  grate.clear = true;
  s.map.textures.push_back(grate);
  br::Surface face;
  face.texture = uint32_t(s.map.textures.size()) - 1;
  face.first = uint32_t(s.map.indices.size());
  face.count = 6;
  const auto base = uint32_t(s.map.vertices.size());
  const float at[4][2] = {{-2000, -2000}, {2000, -2000}, {2000, 2000}, {-2000, 2000}};
  for (const float* c : at) {
    br::Vertex v{};
    v.pos[0] = c[0], v.pos[1] = c[1], v.pos[2] = 8;
    s.map.vertices.push_back(v);
  }
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.map.indices.push_back(base + i);
  s.map.surfaces.push_back(face);
  CHECK_MSG(most() == ge::render::kFogCoverWhole, "a beam's unlit face holds the haze down");
  s.map.surfaces.back().lightmap = 0;
  CHECK_MSG(most() == 0, "the haze stands through the grate");
}

TEST(a_third_family_maps_water_is_clear_and_its_slime_bright_green) {
  // Its deep pools drew black over a lit bed, and its slime a dull khaki.
  const ba::LiquidRows first = ba::rows_of(br::Family::v29);
  const ba::LiquidRows third = ba::rows_of(br::Family::v46);
  const ge::water::Constituents* before = ge::water::find_look(first.water_look);
  const ge::water::Constituents* now = ge::water::find_look(third.water_look);
  CHECK(before && now);
  // The daylight left on a bed ten metres down (400 units), there and back.
  const double left = ge::water::optics(*now).kd.g, was = ge::water::optics(*before).kd.g;
  CHECK_MSG(std::exp(-2 * 10 * left) > 0.2 && std::exp(-2 * 10 * was) < 0.1,
            "kd " + std::to_string(left) + " /m, before " + std::to_string(was));
  CHECK_MSG(third.opaque_water_look == third.water_look, "one water, opaque or not");
  CHECK_MSG(third.slime_grime.light.g > 5 * third.slime_grime.light.r &&
                third.slime_grime.light.g > 5 * third.slime_grime.light.b,
            "the slime's own light is not green");
  CHECK(third.slime_grime.light.g * third.slime_grime.glow >
        2 * first.slime_grime.light.g * first.slime_grime.glow);
  CHECK(third.lava_emissivity < first.lava_emissivity);
}

// Two rectangles of one pool and a third of another level, each with its own share of sky.
TEST(one_pools_rectangles_share_one_light) {
  ba::LiquidWorld lw;
  const auto add = [&](double level, double x0, double x1, double open, double light) {
    ba::LiquidPatch p;
    p.kind = ba::kSlime;
    p.level = level;
    p.box[0] = x0, p.box[2] = x1, p.box[3] = 1;
    p.area = x1 - x0;
    ba::PoolSite site;
    for (double& l : site.light) l = light;
    lw.kinds.push_back(p.kind);
    lw.open.push_back(open);
    lw.sites.push_back(site);
    lw.patches.push_back(p);
  };
  add(0, 0, 3, 0, 0.1);
  add(0, 3, 4, 1, 0.5);  // waste1's strip under the sky, beside the pool's roofed middle
  add(2, 3, 4, 1, 0.5);
  ba::share_pool_light(lw);
  CHECK_MSG(lw.open[0] == lw.open[1] && std::fabs(lw.open[0] - 0.25) < 1e-9,
            std::to_string(lw.open[0]) + " and " + std::to_string(lw.open[1]));
  CHECK(std::fabs(lw.sites[1].light[0] - 0.2) < 1e-9);
  CHECK(lw.open[2] == 1);  // another level's pool keeps its own
}

TEST(a_slime_takes_the_colour_its_map_paints_it) {
  // One top, its texture dull red with a few bright green veins: the veins' green, not the mean.
  ba::Scene s;
  s.map.textures.resize(1);
  const float corners[3][2] = {{0, 0}, {40, 0}, {0, 40}};
  for (const auto& c : corners) {
    ge::brush::Vertex v;
    v.pos[0] = c[0], v.pos[1] = c[1];
    s.map.indices.push_back(uint32_t(s.map.vertices.size()));
    s.map.vertices.push_back(v);
  }
  ge::brush::Surface sf;
  sf.count = 3;
  s.map.surfaces.push_back(sf);
  ba::DrawVertex dv{};
  dv.rect[2] = 4, dv.rect[3] = 1;
  s.vertices.push_back(dv);
  s.textures.width = 4, s.textures.height = 1;
  s.textures.levels = {{60, 20, 20, 255, 60, 20, 20, 255, 60, 20, 20, 255, 40, 200, 20, 255}};
  ba::LiquidPatch p;
  p.kind = ba::kSlime;
  p.box[2] = p.box[3] = 1;
  const ge::water::Rgb c = ba::paint_of(s, p);
  CHECK_MSG(c.g > 5 * c.r && c.g > 5 * c.b && c.g > 0.4,
            std::to_string(c.r) + " " + std::to_string(c.g) + " " + std::to_string(c.b));
  CHECK(ba::rows_of(ge::brush::Family::v38).slime_painted);
  CHECK(!ba::rows_of(ge::brush::Family::v29).slime_painted);
}

namespace {

// The sample halls as a version 38 map, the first one's floor lava and that floor a brush model of
// its own (`*1`, the kind a map raises and drains) when `moves`.
ba::Scene lava_floor_scene(bool moves) {
  br::Fixture f = br::sample_fixture();
  f.rooms[0].floor = "*lava1";
  std::vector<uint8_t> file;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v38, &file, &error), error);
  br::Map map;
  CHECK_MSG(br::read_bsp(file, &map, &error), error);
  if (moves) {
    int32_t floor = -1;
    for (size_t i = 0; i < map.surfaces.size(); ++i)
      if (map.textures[map.surfaces[i].texture].liquid == br::Liquid::lava) floor = int32_t(i);
    CHECK(floor >= 0);
    // A second row in the models' lump: its box, its origin, its head node, its one face.
    constexpr size_t kModels = 8 + 13 * 8, kRow = 48;
    int32_t at = 0;
    std::memcpy(&at, &file[kModels], 4);
    const std::vector<uint8_t> world(file.begin() + at, file.begin() + at + long(kRow));
    const int32_t moved = int32_t(file.size()), bytes = int32_t(2 * kRow), one = 1;
    file.insert(file.end(), world.begin(), world.end());
    file.insert(file.end(), world.begin(), world.end());
    uint8_t* row = &file[file.size() - kRow];
    const br::FixtureRoom& r = f.rooms[0];
    const float box[6] = {float(r.min[0]), float(r.min[1]), float(r.min[2]) - 64,
                          float(r.max[0]), float(r.max[1]), float(r.min[2])};
    std::memcpy(row, box, sizeof box);
    std::memcpy(row + 40, &floor, 4);
    std::memcpy(row + 44, &one, 4);
    std::memcpy(&file[kModels], &moved, 4);
    std::memcpy(&file[kModels + 4], &bytes, 4);
  }
  ba::Pack pack;
  pack.bytes = file;
  pack.files.push_back({"maps/vat.bsp", 0, uint32_t(file.size())});
  std::vector<uint8_t> palette(768, 90);
  ba::Scene s;
  CHECK_MSG(ba::load_scene(pack, "maps/vat.bsp", palette, &s, &error), error);
  return s;
}

}  // namespace

TEST(a_lava_a_map_raises_and_drains_is_a_pool_that_goes_with_its_model) {
  // Quake II's fact1: the factory's lava kept the pack's picture in the modern look, since only
  // the world's own tops were made pools.
  const ba::Scene s = lava_floor_scene(true);
  CHECK(s.liquids.size() == 1);
  if (s.liquids.size() != 1) return;
  const ba::LiquidPatch& p = s.liquids[0];
  CHECK(p.kind == ba::kLava);
  CHECK(p.model == 1);
  CHECK(s.model_pools.size() == 2 && s.model_pools[0] == 0 && s.model_pools[1] == 1);

  const ba::LiquidRows rows;
  ba::LiquidWorld world = ba::liquid_world(s, rows);
  CHECK(world.world.bodies.size() == 1);
  CHECK(std::abs(world.sites[0].depth - 64 * br::kUnitM) < 1e-6);
  ge::render::Liquids liquids;
  liquids.bodies.resize(1);
  liquids.bodies[0].floor = p.level - 1;
  ba::BspDraw draw;
  draw.mover_rows.resize(2);
  draw.mover_rows[1].offset[1] = -1.5f;
  draw.mover_rows[1].offset[0] = 2;
  ba::move_liquids(draw, liquids, world, rows);
  const auto near = [](double a, double b) { return std::abs(a - b) < 1e-4; };
  CHECK(near(world.world.bodies[0].level, p.level - 1.5));
  CHECK(near(double(liquids.bodies[0].staged.info[0]), p.level - 1.5));
  CHECK(near(liquids.bodies[0].floor, p.level - 2.5));
  CHECK(near(double(liquids.bodies[0].staged.box[0]), p.box[0] + 2));
  CHECK(near(double(liquids.bodies[0].staged.box[1]), p.box[1]));
  CHECK(!liquids.bodies[0].hidden);
  draw.mover_rows[1].range[2] = 1;  // the game hides the model
  ba::move_liquids(draw, liquids, world, rows);
  CHECK(liquids.bodies[0].hidden);
  CHECK(near(liquids.bodies[0].floor, p.level - 2.5));  // the same place again moves nothing
}

TEST(a_liquid_painted_on_a_floor_the_player_stands_on_is_a_pool) {
  // Quake III's q3dm8: its floor's lava channels are the tops of plain solid brushes, and with
  // neither a pool nor a painted face they were not there at all.
  const ba::Scene s = lava_floor_scene(false);
  CHECK(s.liquids.size() == 1);
  if (s.liquids.empty()) return;
  CHECK(s.liquids[0].kind == ba::kLava && s.liquids[0].model == 0);
}

TEST(a_channel_of_lava_is_as_wide_as_its_channel_however_long_it_runs) {
  const auto pool = [](double x, double z, double area) {
    ba::LiquidPatch p{};
    p.box[2] = x;
    p.box[3] = z;
    p.area = area;
    return ba::pool_width(p);
  };
  const double narrow = ba::rows_of(br::Family::v46).lava_narrow;
  // Channels half a metre wide: a straight one and one bent round a corner. Then an open pool.
  CHECK(std::abs(pool(12, 0.5, 6) - 0.48) < 0.01 && pool(12, 0.5, 6) < narrow);
  CHECK(pool(6, 6, 5.75) < narrow);
  CHECK(pool(8, 5, 40) > narrow);
  CHECK(pool(0, 0, 0) == 0);
}

TEST(a_shallow_water_of_a_clear_look_holds_silt_and_a_deep_one_none) {
  const ba::LiquidRows rows = ba::rows_of(br::Family::v46);
  const ge::water::Constituents* clear = ge::water::find_look(rows.water_look);
  const auto held = [&](double deep) { return ba::thin_water(rows.water_look, deep, rows); };
  const auto hand = held(0.1), knee = held(0.4);
  CHECK(hand && knee && clear);
  if (!hand || !knee || !clear) return;
  CHECK(hand->sediment > knee->sediment && knee->sediment > clear->sediment);
  CHECK(!held(1.6) && !held(0));
  // Version 29's own look is murky enough: no depth changes it.
  CHECK(!ba::thin_water(rows.water_look, 0.1, ba::rows_of(br::Family::v29)));
}

TEST(a_game_that_paints_its_water_gives_it_a_share_of_the_beds_light) {
  ba::LiquidWorld lw;
  lw.kinds = {ba::kWater, ba::kSlime};
  lw.sites.resize(2);
  for (ba::PoolSite& site : lw.sites)
    for (double& channel : site.light) channel = 0.5;
  ge::render::Water water;
  ge::render::Liquids liquids;
  water.bodies.resize(1);
  liquids.bodies.resize(1);
  ba::LiquidRows rows;
  ba::light_rooms(water, liquids, lw, rows, 0, 1);
  CHECK(std::abs(water.bodies[0].draw.room - 0.5) < 1e-6);
  rows.water_lit = 0.2;
  ba::light_rooms(water, liquids, lw, rows, 0, 1);
  CHECK(std::abs(water.bodies[0].draw.room - 0.1) < 1e-6);
  CHECK(water.bodies[0].staged.emission[3] == float(water.bodies[0].draw.room));
  // Slime has a light of its own: the share is the water's alone.
  CHECK(std::abs(liquids.bodies[0].staged.flow[3] - 0.5) < 1e-6);
}
