// kits/brush/app/bsp_fog.hpp: a classic map's own areas of fog. A `fog_volume` point entity
// is read into a volume in engine metres with its keys (the wind's axes turned to the engine's),
// a brush one into its model's box, and anything else, or one with no box, into none; the fog
// fixture's hall dust takes no light from the sky (its windows are in a wall) while a volume over
// its yard takes all of it; a pool of lava gets a glowing haze over its top and a pool of slime a
// faint green one, each switched off by its row; with the day's air handed in, a pool of water far
// warmer than a cold, windy night's air steams in rising wisps (indoors and out), one by a cold
// night's air does not, and without the air nothing is asked; a 46 map's fog brush is an even fog
// of its material's colour, opaque at its depth, and one with no depth or no script is none.
//
// ge:summary Tests for a classic map's own fog: entity keys, brush boxes, sky share, liquids' hazes
// ge:keywords test brush bsp fog fog-volume fog_volume sky-share lava-haze slime-haze pool_mist
// ge:keywords steam-fog climate brush_fogs fog-brush fogparms
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "brush/app/bsp_fog.hpp"
#include "brush/app/bsp_liquids.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace gr = ge::render;

bool near(double a, double b, double tol = 1e-4) { return std::fabs(a - b) <= tol; }

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// The fog fixture loaded as a scene (a grey palette).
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

ba::LiquidPatch pool(ba::Kind kind, double level, double x0, double z0, double x1, double z1) {
  ba::LiquidPatch p;
  p.kind = kind;
  p.level = level;
  p.box[0] = x0, p.box[1] = z0, p.box[2] = x1, p.box[3] = z1;
  p.area = (x1 - x0) * (z1 - z0);
  return p;
}

}  // namespace

TEST(a_point_fog_volume_is_read_with_its_keys) {
  const br::Map map;
  gr::FogVolume v;
  CHECK(ba::fog_volume_of(map,
                          entity({{"classname", "fog_volume"},
                                  {"origin", "40 -80 120"},
                                  {"size", "160 80 240"},
                                  {"density", "0.12"},
                                  {"albedo", "0.5 0.6 0.7"},
                                  {"glow", "1 2 3"},
                                  {"falloff", "0.3"},
                                  {"phase", "0.5"},
                                  {"wind", "1 2 3"},
                                  {"sky", "0.25"}}),
                          &v));
  // Map units at 0.025 m, z up: x stays, the map's y is the engine's z, its z the engine's y.
  CHECK(near(v.centre[0], 1) && near(v.centre[1], 3) && near(v.centre[2], -2));
  CHECK(near(v.half[0], 2) && near(v.half[1], 3) && near(v.half[2], 1));
  CHECK(near(v.density, 0.12) && near(v.falloff, 0.3) && near(v.phase, 0.5));
  CHECK(near(v.albedo[0], 0.5) && near(v.albedo[2], 0.7) && near(v.glow[1], 2));
  CHECK(near(v.wind[0], 1) && near(v.wind[1], 3) && near(v.wind[2], 2));
  CHECK(near(v.sky, 0.25));
  // Without a sky key it is left to be measured.
  CHECK(ba::fog_volume_of(
      map, entity({{"classname", "fog_volume"}, {"origin", "0 0 0"}, {"size", "8 8 8"}}), &v));
  CHECK(v.sky < 0);
}

TEST(a_brush_fog_volume_takes_its_models_box) {
  br::Map map;
  map.models.resize(2);
  map.models[1].mins[0] = 0, map.models[1].mins[1] = 0, map.models[1].mins[2] = 0;
  map.models[1].maxs[0] = 400, map.models[1].maxs[1] = 200, map.models[1].maxs[2] = 80;
  gr::FogVolume v;
  CHECK(ba::fog_volume_of(map, entity({{"classname", "fog_volume"}, {"model", "*1"}}), &v));
  CHECK(near(v.centre[0], 5) && near(v.centre[1], 1) && near(v.centre[2], 2.5));
  CHECK(near(v.half[0], 5) && near(v.half[1], 1) && near(v.half[2], 2.5));
  // The world's own model, a model the map lacks, another class and no box: none.
  CHECK(!ba::fog_volume_of(map, entity({{"classname", "fog_volume"}, {"model", "*0"}}), &v));
  CHECK(!ba::fog_volume_of(map, entity({{"classname", "fog_volume"}, {"model", "*7"}}), &v));
  CHECK(!ba::fog_volume_of(
      map, entity({{"classname", "light"}, {"origin", "0 0 0"}, {"size", "8 8 8"}}), &v));
  CHECK(!ba::fog_volume_of(map, entity({{"classname", "fog_volume"}, {"origin", "0 0 0"}}), &v));
}

TEST(the_halls_dust_takes_no_sky_and_the_yards_air_all_of_it) {
  const ba::Scene s = fixture_scene();
  ba::FogRows rows;
  const std::vector<gr::FogVolume> fog = ba::bsp_fog(s, rows);
  CHECK(fog.size() == 1);
  CHECK(near(fog[0].density, 0.07) && near(fog[0].phase, 0.6));
  CHECK(fog[0].sky == 0.0f);  // its windows are in its wall: straight up is its ceiling
  gr::FogVolume yard;
  yard.centre[0] = 8, yard.centre[1] = 2.5, yard.centre[2] = 20;
  yard.half[0] = 7, yard.half[1] = 2.4, yard.half[2] = 18;
  CHECK(near(ba::sky_share(s, yard), 1));
  rows.placed = false;
  CHECK(ba::bsp_fog(s, rows).empty());
}

TEST(lava_glows_through_its_haze_and_slime_faintly) {
  ba::Scene s = fixture_scene();
  s.liquids.push_back(pool(ba::kLava, -0.25, 5.6, -15.2, 10.4, -11.6));  // the store's pit
  s.liquids.push_back(pool(ba::kSlime, 0.0, 2, 4, 6, 8));                // out in the yard
  ba::FogRows rows;
  rows.placed = false;
  const std::vector<gr::FogVolume> fog = ba::bsp_fog(s, rows);
  CHECK(fog.size() == 2);
  const gr::FogVolume& lava = fog[0];
  CHECK(near(lava.centre[0], 8) && near(lava.centre[2], -13.4));
  CHECK(near(lava.centre[1] - lava.half[1], -0.25));  // its floor on the melt
  CHECK(near(2 * lava.half[1], rows.lava_height));
  CHECK(lava.glow[0] > lava.glow[1] && lava.glow[1] > lava.glow[2] && lava.glow[2] > 0);
  CHECK(lava.glow[0] <= 2000);  // brighter, a long pool's haze whites the whole view out
  CHECK(lava.flicker > 0 && lava.falloff > 0 && lava.wind[1] > 0);  // thinning as it rises
  CHECK(lava.sky == 0.0f);                                          // the store is closed
  const gr::FogVolume& slime = fog[1];
  CHECK(slime.glow[1] > slime.glow[0] && slime.glow[1] < lava.glow[0]);
  // Looked at across a pool, its light stays about a night room's: brighter, the ooze is hidden in
  // a flat neon green.
  CHECK(slime.glow[1] * slime.density * 10 < 2);
  CHECK(slime.sky == 1.0f);
  rows.lava = false;
  CHECK(ba::bsp_fog(s, rows).size() == 1);
  rows.slime = false;
  CHECK(ba::bsp_fog(s, rows).empty());
}

// A floor laid over the pool (x 20..30, z 20..30 m) `up` metres over its surface.
void floor_over(ba::Scene& s, double level, double up) {
  const uint32_t at = uint32_t(s.vertices.size());
  const float y = float(level + up);
  for (const auto& xz : {std::pair{19.0f, 19.0f}, {31.0f, 19.0f}, {31.0f, 31.0f}, {19.0f, 31.0f}}) {
    ba::DrawVertex v{};
    v.pos[0] = xz.first, v.pos[1] = y, v.pos[2] = xz.second;
    v.kind = ba::kSolid;
    s.vertices.push_back(v);
  }
  for (const uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + k);
}

TEST(a_haze_stays_under_a_floor_laid_over_its_lava) {
  ba::FogRows rows;
  rows.placed = false;
  ba::Scene low = fixture_scene();
  low.liquids.push_back(pool(ba::kLava, 40.0, 20, 20, 30, 30));  // high over the fixture's halls
  floor_over(low, 40.0, 1.0);                                    // lava run a metre under a walkway
  std::vector<gr::FogVolume> fog = ba::bsp_fog(low, rows);
  CHECK(fog.size() == 1);
  CHECK(fog[0].half[1] * 2 <= 0.5 + 1e-4);  // its top half a metre under the walkway
  ba::Scene shut = fixture_scene();
  shut.liquids.push_back(pool(ba::kLava, 40.0, 20, 20, 30, 30));
  floor_over(shut, 40.0, 0.4);  // lava 0.4 m under the floor: no haze, none bleeding through it
  CHECK(ba::bsp_fog(shut, rows).empty());
  ba::Scene open = fixture_scene();
  open.liquids.push_back(pool(ba::kLava, 40.0, 20, 20, 30, 30));
  fog = ba::bsp_fog(open, rows);
  CHECK(fog.size() == 1 && near(fog[0].half[1] * 2, rows.lava_height));  // an open pit's full haze
}

TEST(a_haze_glows_no_brighter_than_the_melt_its_game_draws) {
  // fact3: the 38 family's lava glows a fifth of the 29 family's, but its haze glowed as bright, so
  // a lake looked along was a white band with no crust in it.
  ba::FogRows rows;
  rows.placed = false;
  ba::Scene s = fixture_scene();
  s.liquids.push_back(pool(ba::kLava, 40.0, 20, 20, 30, 30));
  const auto glow = [&](ge::brush::Family family) {
    s.map.family = family;
    const std::vector<gr::FogVolume> fog = ba::bsp_fog(s, rows);
    return fog.empty() ? -1.0 : double(fog[0].glow[0]);
  };
  const double first = glow(ge::brush::Family::v29), second = glow(ge::brush::Family::v38);
  CHECK(first > 0 && second > 0);
  CHECK_MSG(second <= first * ba::lava_share(ge::brush::Family::v38),
            std::to_string(second) + " of " + std::to_string(first));
}

TEST(a_warm_pool_steams_on_a_cold_windy_night_and_a_cold_one_does_not) {
  ba::Scene s = fixture_scene();
  s.liquids.push_back(pool(ba::kWater, -0.1, 4.8, 14, 11.2, 22));  // the yard's pond
  ba::FogRows rows;
  rows.placed = false;
  CHECK(ba::bsp_fog(s, rows).empty());  // no air handed in: nothing asked
  ge::wind::Climate night;
  night.mean_c = 2;
  night.wind = 9;
  night.cloud = 0.9;
  night.water_c = 16;  // a pool far warmer than the night
  rows.air = &night;
  rows.hour = 22;
  std::vector<gr::FogVolume> fog = ba::bsp_fog(s, rows);
  CHECK(fog.size() == 1);
  const gr::FogVolume& steam = fog[0];
  CHECK(steam.density > 0 && steam.wind[1] > 0 && steam.falloff > 0);  // wisps, rising, thinning
  CHECK(near(steam.centre[1] - steam.half[1], -0.1) && near(steam.centre[0], 8));
  CHECK(steam.sky == 1.0f && steam.wind[0] > 0);  // out in the yard, drifting on the wind
  CHECK(ba::pool_mist(s.liquids[0], night, 22, 0).kind == ge::wind::MistKind::steam);  // indoors
  // Lava is its own haze's, never the air's.
  CHECK(ba::pool_mist(pool(ba::kLava, 0, 0, 0, 1, 1), night, 22, 1).kind ==
        ge::wind::MistKind::none);
  night.water_c = 3;  // a pool as cold as the night
  CHECK(ba::bsp_fog(s, rows).empty());
}

TEST(a_fog_brush_is_an_even_fog_of_its_materials_colour_and_depth) {
  const br::ScriptFile file{"scripts/f.shader", R"(
textures/sfx/fog_orange
{
	surfaceparm fog
	surfaceparm trans
	fogparms ( .75 .38 0 ) 800
}
textures/sfx/fog_none
{
	surfaceparm fog
}
)"};
  const br::MaterialBook book = br::read_materials({&file, 1});
  br::Map map;
  br::Fog f;
  f.material = "textures/sfx/fog_orange";
  f.mins[0] = 0, f.mins[1] = 0, f.mins[2] = -256;
  f.maxs[0] = 512, f.maxs[1] = 256, f.maxs[2] = -128;
  map.fogs.push_back(f);
  f.material = "textures/sfx/fog_none";  // no depth: the game draws no fog there either
  map.fogs.push_back(f);
  f.material = "textures/sfx/unknown";  // no script: none
  map.fogs.push_back(f);

  ba::FogRows rows;
  CHECK(ba::brush_fogs(map, rows).empty());  // without the book, nothing is read
  rows.book = &book;
  const std::vector<gr::FogVolume> v = ba::brush_fogs(map, rows);
  CHECK(v.size() == 1);
  if (v.empty()) return;
  // The box in metres, 512 x 256 x 128 units: the ratio of its sides holds whatever the scale.
  const double width = std::max(v[0].half[0], v[0].half[2]);
  const double tall = v[0].half[1];
  CHECK(near(width / tall, 4.0));
  // Opaque at its depth: extinction 3 over 800 units, in the same metres as the box's.
  const double metres_per_unit = tall * 2 / 128;
  CHECK(near(v[0].density * 800 * metres_per_unit, 3.0));
  // Its colour, red over green over none, and lit by it.
  CHECK(v[0].albedo[0] > v[0].albedo[1] && v[0].albedo[1] > 0 && v[0].albedo[2] == 0);
  const double share = ba::brush_glow_share(800);
  CHECK(near(v[0].glow[0], v[0].albedo[0] / rows.brush_albedo * rows.brush_glow * share));
  CHECK(v[0].sky == 0);
}

TEST(a_fog_ankle_deep_on_a_floor_is_no_volume) {
  // q3dm8's, 16 units deep: as a volume it showed the fog cells' rows as rings on the floor.
  const br::ScriptFile file{"scripts/f.shader",
                            "textures/sfx/fog_low\n{\nsurfaceparm fog\n"
                            "fogparms ( .7 .7 .6 ) 300\n}\n"};
  const br::MaterialBook book = br::read_materials({&file, 1});
  br::Map map;
  br::Fog f;
  f.material = "textures/sfx/fog_low";
  f.maxs[0] = 800, f.maxs[1] = 1100, f.maxs[2] = 16;
  map.fogs.push_back(f);
  ba::FogRows rows;
  rows.book = &book;
  CHECK(ba::thin_fog(f) && ba::brush_fogs(map, rows).empty());
  map.fogs[0].maxs[2] = 128;
  CHECK(!ba::thin_fog(map.fogs[0]) && ba::brush_fogs(map, rows).size() == 1);
}

TEST(a_fog_deeper_than_a_room_is_long_glows_less) {
  // A pit's fog glows whole; a hall's thin fog (1700 and 1800 units deep) stood as a white wall.
  CHECK(ba::brush_glow_share(128) > 0.95 && ba::brush_glow_share(400) > 0.95);
  CHECK(ba::brush_glow_share(1700) > 0.4 && ba::brush_glow_share(1700) < 0.5);
  CHECK(ba::brush_glow_share(800) > ba::brush_glow_share(1700));
  CHECK(ba::brush_glow_share(0) <= 1);
}

TEST(a_bridge_brought_out_over_a_haze_holds_it_under_itself) {
  // A slab 0.4 m thick laid 0.8 m over a haze's floor, over the first 2 m of its 4 m.
  br::Map map;
  map.models.resize(2);
  br::Model& slab = map.models[1];
  slab.mins[0] = 0, slab.mins[1] = -1000, slab.mins[2] = 32;
  slab.maxs[0] = 80, slab.maxs[1] = 1000, slab.maxs[2] = 48;
  gr::FogVolume v;
  v.centre[0] = 2, v.centre[1] = 0.8, v.centre[2] = 0;
  v.half[0] = 2, v.half[1] = 0.8, v.half[2] = 2;
  v.cover_nx = v.cover_nz = 8;
  v.cover.assign(64, gr::kFogCoverWhole);
  const std::vector<gr::FogVolume> made{v};
  ba::HazeLids lids;
  ba::Mover out;
  out.model = 1;
  out.offset[0] = 0;
  ba::lid_hazes(map, std::span<const ba::Mover>(&out, 1), made, lids);
  CHECK(lids.drawn.size() == 1);
  // Under the slab: no higher than its underside less the haze's reach past its cover.
  const uint8_t under = lids.drawn[0].cover[0];
  CHECK_MSG(under >= gr::fog_cover_cell(0.25) && under <= gr::fog_cover_cell(0.35),
            "the cell under the slab stands " + std::to_string(int(under)) + " steps");
  CHECK(lids.drawn[0].cover[7] == gr::kFogCoverWhole);  // 3.5 m along: open
  // Taken back into the wall: the haze stands whole again.
  out.offset[0] = -10;
  ba::lid_hazes(map, std::span<const ba::Mover>(&out, 1), made, lids);
  CHECK(lids.drawn[0].cover[0] == gr::kFogCoverWhole);
}

TEST(a_turned_door_holds_the_haze_under_it_as_turned) {
  // The bridge's slab (0..2 m along x, the whole width along z) turned a quarter about the
  // vertical: it now lies along x over half the haze's z instead.
  br::Map map;
  map.models.resize(2);
  br::Model& slab = map.models[1];
  slab.mins[0] = 0, slab.mins[1] = -1000, slab.mins[2] = 32;
  slab.maxs[0] = 80, slab.maxs[1] = 1000, slab.maxs[2] = 48;
  gr::FogVolume v;
  v.centre[0] = 0, v.centre[1] = 0.8, v.centre[2] = 0;
  v.half[0] = 2, v.half[1] = 0.8, v.half[2] = 2;
  v.cover_nx = v.cover_nz = 8;
  v.cover.assign(64, gr::kFogCoverWhole);
  const std::vector<gr::FogVolume> made{v};
  ba::HazeLids lids;
  ba::Mover door;
  door.model = 1;
  const float s = float(std::sqrt(0.5));
  door.rotation[0] = 0, door.rotation[1] = s, door.rotation[2] = 0, door.rotation[3] = s;
  ba::lid_hazes(map, std::span<const ba::Mover>(&door, 1), made, lids);
  const std::vector<uint8_t>& c = lids.drawn[0].cover;
  // Along the whole of x now, over one side of z alone.
  CHECK(c[0] != c[63]);
  CHECK(c[0] == c[7] && c[56] == c[63]);
}
