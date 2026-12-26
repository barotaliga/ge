// kits/brush/lights.hpp: a map's light entities read once (place, value, reach, colour by kind,
// style), entities that are not lights or have no origin skipped, and each as a bake's light at
// the real-time path's strength; the fall-off kinds (`delay`), `_color`, the floors and surface
// templates skipped, and the spots aimed by `mangle` or a `target`; a 38 map's lamp panels as
// lights.
//
// ge:summary Test: a brush map's light entities and their bake lights
// ge:keywords test bsp brush light-entity bake-light light_entities bake_light_of delay falloff
// ge:keywords spotlight mangle cone color-key q3map surfacelight sun sky v46 panel_lights v38
// ge:skill brush
#include "brush/lights.hpp"

#include <algorithm>
#include <cmath>

#include "check.hpp"

using namespace ge::brush;

namespace {

Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  Entity e;
  e.pairs = std::move(pairs);
  return e;
}

}  // namespace

TEST(light_entities_reads_place_value_reach_colour_and_style) {
  Map m;
  m.entities.push_back(entity({{"classname", "worldspawn"}}));
  m.entities.push_back(
      entity({{"classname", "light"}, {"origin", "40 80 120"}, {"light", "200"}, {"wait", "2"}}));
  m.entities.push_back(
      entity({{"classname", "light_torch_small_walltorch"}, {"origin", "0 0 0"}, {"style", "6"}}));
  m.entities.push_back(entity({{"classname", "light_fluoro"}, {"origin", "1 2 3"}}));
  m.entities.push_back(entity({{"classname", "light"}}));  // no origin: skipped
  m.entities.push_back(entity({{"classname", "light_flame_large_yellow"}, {"origin", "0 0 0"}}));
  m.entities.push_back(entity({{"classname", "light_flame_small_white"}, {"origin", "0 0 0"}}));
  const std::vector<LightEntity> ls = light_entities(m);
  CHECK(ls.size() == 5);
  // A large flame (a brazier's) is told from a small one and from a torch.
  CHECK(ls[3].flame && ls[3].large && !ls[3].torch);
  CHECK(ls[4].flame && !ls[4].large && !ls[1].large);
  double want[3];
  const float at[3] = {40, 80, 120};
  to_engine(at, want);
  for (int k = 0; k < 3; ++k) CHECK(ls[0].pos[k] == want[k]);
  CHECK(ls[0].value == 200);
  CHECK(std::fabs(ls[0].reach - 200 / 2.0 * kUnitM) < 1e-12);
  CHECK(!ls[0].flame && !ls[0].torch);
  CHECK(ls[1].flame && ls[1].torch && ls[1].style == 6 && ls[1].value == 300);
  // A flame is warm, a tube cool; each colour has a luminance of one.
  CHECK(ls[1].colour[0] > ls[1].colour[2]);
  CHECK(ls[2].colour[2] > ls[2].colour[0]);
  for (const LightEntity& l : ls) {
    CHECK(std::fabs(0.2126 * l.colour[0] + 0.7152 * l.colour[1] + 0.0722 * l.colour[2] - 1) <
          1e-12);
  }
}

TEST(bake_light_of_matches_the_real_time_strength) {
  LightEntity l;
  l.value = 300;
  l.reach = 7.5;
  const ge::bake::Light b = bake_light_of(l, 2);
  const double half = 300 * kUnitM / 2;
  // Matched at half its reach: the near limit's share added to the distance's square there.
  CHECK(std::fabs(b.core - half * 0.70710678118654752) < 1e-12);
  CHECK(std::fabs(b.colour[1] - 300 / 256.0 * half * half * 1.5 * 2) < 1e-9);
  CHECK(std::fabs(b.colour[1] / (half * half + b.core * b.core) - 300 / 256.0 * 2) < 1e-9);
  CHECK(std::fabs(b.reach - 7.5 * 1.5) < 1e-12);
  CHECK(b.radius == 0.2);
  Map m;
  m.entities.push_back(entity({{"classname", "light"}, {"origin", "0 0 0"}}));
  CHECK(map_bake_lights(m).size() == 1);
}

TEST(a_light_on_a_wall_lights_it_no_more_than_three_times_its_light_at_half_its_reach) {
  // A wall torch's light (value 200) 8 units off its wall: the classic's straight fall-off gives
  // the wall about twice its light at half the reach, a bare inverse square more than a hundred.
  LightEntity l;
  l.value = 200;
  l.reach = 200 * kUnitM;
  const ge::bake::Light b = bake_light_of(l);
  const double half = 200 * kUnitM / 2, d = 8 * kUnitM;
  const double near = std::max(b.radius, b.core);
  const double at_wall = b.colour[1] / (d * d + near * near);
  const double at_half = b.colour[1] / (half * half + near * near);
  CHECK(std::fabs(at_half - 200 / 256.0) < 1e-9);
  CHECK(at_wall / at_half > 2.5 && at_wall / at_half < 3.0);
}

TEST(a_falling_light_is_matched_at_its_distance_not_grown_as_the_cube_of_its_value) {
  Map m;
  // A bright inverse-square light and one of no fall-off, as a modern compiler's maps use them.
  m.entities.push_back(entity({{"classname", "light"},
                               {"origin", "0 0 0"},
                               {"light", "1000"},
                               {"wait", "0.5"},
                               {"delay", "5"}}));
  m.entities.push_back(
      entity({{"classname", "light"}, {"origin", "0 0 0"}, {"light", "2500"}, {"delay", "3"}}));
  m.entities.push_back(entity({{"classname", "light"}, {"origin", "0 0 0"}, {"light", "300"}}));
  const std::vector<LightEntity> ls = light_entities(m);
  CHECK(ls.size() == 3);
  // The strength a metre off, as the real-time path and the bake take it.
  const auto at1 = [](const LightEntity& l) {
    const double half = l.value * kUnitM / 2;
    return l.value / 256.0 * half * half * l.gain;
  };
  // Each falling light gives its value (of 128) at 128 / wait units, by an inverse square.
  for (int i = 0; i < 2; ++i) {
    const double units = i == 0 ? 256 : 128;
    const double d = units * kUnitM;
    CHECK(std::fabs(at1(ls[size_t(i)]) / (d * d) - ls[size_t(i)].value / 128) < 1e-9);
  }
  CHECK(ls[0].soft_m > 0 && ls[1].soft_m == 0);
  // One of no fall-off is no brighter than a lightmap holds.
  CHECK(ls[1].value == 255);
  // A straight light is as it was; the 2500 is no longer hundreds of times the 300.
  CHECK(ls[2].gain == 1);
  CHECK(at1(ls[1]) < 40 * at1(ls[2]));
  CHECK(ls[0].reach < 64 && ls[1].reach < 64);
}

TEST(a_bright_falling_light_is_no_ball_of_light_metres_wide) {
  Map m;
  const auto light = [&m](const char* value, const char* delay, const char* target) {
    m.entities.push_back(entity({{"classname", "light"},
                                 {"origin", "0 0 0"},
                                 {"light", value},
                                 {"delay", delay},
                                 {"target", target}}));
  };
  light("2500", "3", "");
  light("300", "3", "tube");
  light("2500", "2", "");
  light("300", "2", "");
  m.entities.push_back(
      entity({{"classname", "info_null"}, {"origin", "0 -40 0"}, {"targetname", "tube"}}));
  const std::vector<LightEntity> ls = light_entities(m);
  CHECK(ls.size() == 4);
  if (ls.size() != 4) return;
  const auto given = [&ls](size_t i, double units) {
    const ge::bake::Light b = bake_light_of(ls[i]);
    const double d = units * kUnitM;
    return 128 * (0.2126 * b.colour[0] + 0.7152 * b.colour[1] + 0.0722 * b.colour[2]) /
           (d * d + b.core * b.core);
  };
  // No fall-off: its value at its match, and level from there back to it.
  CHECK(std::fabs(given(0, 128) - 255) < 1e-6 && given(0, 0) < 2.01 * 255);
  CHECK(std::fabs(given(1, 40) - 255) < 1e-6 && given(1, 0) < 2.01 * 255);
  CHECK(std::fabs(bake_light_of(ls[1]).core - 40 * kUnitM) < 1e-9);
  // An inverse square: far off it falls as its value says, however bright it is.
  CHECK(std::fabs(given(2, 2000) / given(3, 2000) / (2500.0 / 300) - 1) < 0.35);
  CHECK(bake_light_of(ls[2]).core < 300 * kUnitM);
}

TEST(a_pale_flame_and_the_aimed_light_by_it_burn_in_a_flames_hue) {
  Map m;
  const auto light = [&m](const char* cls, const char* origin, const char* colour,
                          const char* mangle) {
    m.entities.push_back(
        entity({{"classname", cls}, {"origin", origin}, {"_color", colour}, {"mangle", mangle}}));
  };
  light("light_torch_small_walltorch", "0 0 0", "255 251 184", "");
  light("light", "-38 -38 12", "255 243 222", "45 0 0");
  light("light", "-900 0 12", "255 243 222", "45 0 0");  // by no flame
  light("light_torch_small_walltorch", "500 0 0", "40 80 255", "");
  const std::vector<LightEntity> ls = light_entities(m);
  CHECK(ls.size() == 4);
  if (ls.size() != 4) return;
  CHECK(ls[0].colour[0] > 3 * ls[0].colour[2] && ls[1].colour[0] > 3 * ls[1].colour[2]);
  CHECK(ls[2].colour[0] < 1.3 * ls[2].colour[2]);
  CHECK(ls[3].colour[2] > 3 * ls[3].colour[0]);
}

TEST(floors_and_surface_templates_are_not_lights) {
  Map m;
  m.entities.push_back(entity({{"classname", "light"}, {"origin", "0 0 0"}, {"delay", "4"}}));
  m.entities.push_back(
      entity({{"classname", "light"}, {"origin", "0 0 0"}, {"_surface", "window02_1"}}));
  m.entities.push_back(entity({{"classname", "light"}, {"origin", "0 0 0"}}));
  CHECK(light_entities(m).size() == 1);
}

TEST(a_colour_given_is_the_lights_own_at_a_luminance_of_one) {
  Map m;
  m.entities.push_back(
      entity({{"classname", "light"}, {"origin", "0 0 0"}, {"_color", "255 147 147"}}));
  m.entities.push_back(
      entity({{"classname", "light"}, {"origin", "0 0 0"}, {"_color", "0.2 0.4 1"}}));
  const std::vector<LightEntity> ls = light_entities(m);
  CHECK(ls.size() == 2);
  CHECK(ls[0].colour[0] > ls[0].colour[1] && std::fabs(ls[0].colour[1] - ls[0].colour[2]) < 1e-12);
  CHECK(ls[1].colour[2] > ls[1].colour[1] && ls[1].colour[1] > ls[1].colour[0]);
  for (const LightEntity& l : ls)
    CHECK(std::fabs(0.2126 * l.colour[0] + 0.7152 * l.colour[1] + 0.0722 * l.colour[2] - 1) <
          1e-12);
}

TEST(a_light_with_mangle_or_a_target_is_a_spot) {
  Map m;
  // Straight down by its pitch; along +x at a target; and a plain light.
  m.entities.push_back(entity(
      {{"classname", "light"}, {"origin", "0 0 100"}, {"mangle", "0 -90 0"}, {"angle", "60"}}));
  m.entities.push_back(entity({{"classname", "light"}, {"origin", "0 0 0"}, {"target", "spot1"}}));
  m.entities.push_back(
      entity({{"classname", "info_null"}, {"origin", "64 0 0"}, {"targetname", "spot1"}}));
  m.entities.push_back(entity({{"classname", "light"}, {"origin", "0 0 0"}, {"angle", "90"}}));
  const std::vector<LightEntity> ls = light_entities(m);
  CHECK(ls.size() == 3);
  double down[3], along[3];
  const float o[3] = {0, 0, 0}, z[3] = {0, 0, -1}, x[3] = {1, 0, 0};
  double zero[3];
  to_engine(o, zero);
  to_engine(z, down);
  to_engine(x, along);
  double dn = 0, al = 0;
  for (int k = 0; k < 3; ++k) {
    dn += (down[k] - zero[k]) * ls[0].dir[k];
    al += (along[k] - zero[k]) * ls[1].dir[k];
  }
  CHECK(ls[0].spot && dn > 0 && std::fabs(dn / kUnitM - 1) < 1e-6);
  CHECK(ls[1].spot && std::fabs(al / kUnitM - 1) < 1e-6);
  // The cone: its angle the whole cone, the full light inside three quarters of it.
  CHECK(std::fabs(ls[0].cone_cos[1] - std::cos(30 * 3.14159265358979323846 / 180)) < 1e-12);
  CHECK(ls[0].cone_cos[0] > ls[0].cone_cos[1]);
  CHECK(ls[1].cone_cos[1] < ls[1].cone_cos[0]);  // 40 when unset
  CHECK(!ls[2].spot);                            // a plain light's `angle` is not a cone
  // The bake takes the same spot.
  const ge::bake::Light b = bake_light_of(ls[0]);
  CHECK(b.kind == ge::bake::LightKind::spot && b.cone_cos[1] == ls[0].cone_cos[1]);
}

namespace {

// A 46 map: a 256-unit square floor facing up (texture 0) and a sky face (texture 1).
Map lit_46() {
  Map m;
  m.family = Family::v46;
  m.textures.resize(2);
  m.textures[0].name = "textures/base_light/floor";
  m.textures[1].name = "textures/skies/sky";
  const float corners[6][3] = {{0, 0, 0},   {256, 0, 0},  {256, 256, 0},
                               {0, 0, 512}, {64, 0, 512}, {64, 64, 512}};
  for (const auto& c : corners) {
    Vertex v;
    for (int k = 0; k < 3; ++k) v.pos[k] = c[k];
    v.nrm[2] = 1;
    m.vertices.push_back(v);
  }
  m.vertices.push_back(m.vertices[0]);
  m.vertices.back().pos[1] = 256;
  m.indices = {0, 1, 2, 0, 2, 6, 3, 4, 5};
  Surface floor;
  floor.texture = 0;
  floor.first = 0;
  floor.count = 6;
  Surface sky;
  sky.texture = 1;
  sky.first = 6;
  sky.count = 3;
  sky.kind = SurfaceKind::sky;
  m.surfaces = {floor, sky};
  m.entities.push_back(entity({{"classname", "light"}, {"origin", "128 128 100"}}));
  m.entities.push_back(entity(
      {{"classname", "light"}, {"origin", "0 0 100"}, {"light", "600"}, {"spawnflags", "1"}}));
  return m;
}

}  // namespace

TEST(a_46_map_is_lit_by_its_entities_its_lit_faces_its_sky_and_its_sun) {
  const Map m = lit_46();
  SurfaceLight by_texture[2];
  by_texture[0].strength = 100;
  by_texture[1].strength = 200;
  by_texture[1].sky = true;
  Sun sun;
  sun.set = true;
  sun.colour[0] = sun.colour[1] = sun.colour[2] = 1;
  sun.intensity = 100;
  sun.elevation = 90;
  const Map46Lights out = map46_bake_lights(m, by_texture, &sun);
  CHECK(out.entities == 2 && out.backsplash == 1);
  // The floor cut into pieces no longer than kPieceUnits: at least eight of them.
  CHECK(out.pieces >= 8);
  CHECK(out.lights.size() == 2 + out.pieces + 1 + 1);
  // The plain light falls as the square (unit 300 default); the straight one has a reach.
  const ge::bake::Light& plain = out.lights[0];
  CHECK(plain.kind == ge::bake::LightKind::point && plain.colour[0] > 0);
  CHECK(out.lights[1].reach > 0);
  // The pieces face up (the engine's +y) and carry strength x area x 1/4 between them: against
  // the plain light's 300 x 7500, 100 x 65536 / 4 is 0.728178 of it.
  double sum = 0;
  for (uint32_t i = 0; i < out.pieces; ++i) {
    const ge::bake::Light& p = out.lights[2 + i];
    CHECK(p.kind == ge::bake::LightKind::spot && p.dir[1] > 0.999);
    sum += p.colour[0];
  }
  CHECK(std::fabs(sum / plain.colour[0] - (100.0 * 65536 / 4) / (300.0 * 7500)) < 1e-9);
  // The sky lights through the sky, not as pieces; the sun overhead shines straight down.
  CHECK(out.sky[0] > 0 && out.sky[0] == out.sky[2]);
  const ge::bake::Light& s = out.lights.back();
  CHECK(s.kind == ge::bake::LightKind::sun && s.dir[1] < -0.999);
  // No surface light: the faces light nothing.
  const Map46Lights dark = map46_bake_lights(m, {}, nullptr);
  CHECK(dark.pieces == 0 && dark.backsplash == 0 && dark.lights.size() == 2 && dark.sky[0] == 0);
}

namespace {

// What `l` gives a face turned to it `units` off, in lightmap bytes.
double bytes_at(const ge::bake::Light& l, double units) {
  const double d = units * kUnitM;
  return 128 * l.colour[1] / (d * d + l.core * l.core);
}

}  // namespace

// A version 47 map's lights: straight unless bit 1 is set, `fade`, the cone of either kind, and the
// ones that light no wall left out.
TEST(a_version_47_maps_lights_are_read_by_its_own_rules) {
  Map m;
  m.family = Family::v46;
  m.version = 47;
  const auto put = [&m](std::vector<std::pair<std::string, std::string>> more,
                        const char* kind = "light") {
    std::vector<std::pair<std::string, std::string>> pairs = {
        {"classname", kind}, {"origin", "0 0 0"}, {"_color", "1 1 1"}};
    pairs.insert(pairs.end(), more.begin(), more.end());
    m.entities.push_back(entity(pairs));
  };
  put({{"light", "250"}});
  put({{"light", "20"}, {"spawnflags", "1"}});
  put({{"light", "80"}, {"fade", "0,25"}});
  put({{"light", "300"}, {"target", "floor"}, {"radius", "48"}});
  put({{"light", "250"}}, "lightJunior");
  put({{"light", "250"}, {"spawnflags", "8"}});                       // takes light away
  put({{"light", "250"}, {"spawnflags", "4"}, {"target", "floor"}});  // so does a cone
  m.entities.push_back(
      entity({{"classname", "target_position"}, {"targetname", "floor"}, {"origin", "0 0 -64"}}));
  const Map46Lights out = map46_bake_lights(m, {}, nullptr);
  const std::vector<LightEntity> read = light_entities(m);
  CHECK(out.entities == 4 && out.lights.size() == 4 && read.size() == 4);
  if (out.lights.size() != 4 || read.size() != 4) return;
  // Straight: half of what it starts with (0.9375 of its value) half way to its end.
  CHECK(std::fabs(bytes_at(out.lights[0], 117.1875) - 117.1875) < 0.1);
  CHECK(std::fabs(read[0].reach - 234.375 * kUnitM) < 1e-6);
  // By the square: value x 7500 / distance^2.
  CHECK(std::fabs(bytes_at(out.lights[1], 128) - 20 * 7500 / 16384.0) < 0.2);
  // `fade` a quarter: from 75 to nothing at 300 units, a decimal comma read as a point.
  CHECK(std::fabs(bytes_at(out.lights[2], 150) - 37.5) < 0.1);
  CHECK(std::fabs(read[2].reach - 300 * kUnitM) < 1e-6);
  // Aimed: 64 units wide at the target 64 off, both readings the same.
  CHECK(out.lights[3].kind == ge::bake::LightKind::spot && read[3].spot);
  CHECK(std::fabs(out.lights[3].cone_cos[1] - std::sqrt(0.5)) < 1e-9);
  CHECK(read[3].cone_cos[1] == out.lights[3].cone_cos[1]);
  // The same light by either road.
  for (size_t i : {size_t{0}, size_t{2}, size_t{3}})
    CHECK(std::fabs(bytes_at(ge::brush::bake_light_of(read[i]), 100) -
                    bytes_at(out.lights[i], 100)) < 0.1);
  // As version 46 the first is by the square, and all seven are lights.
  m.version = 46;
  CHECK(map46_bake_lights(m, {}, nullptr).entities == 7);
}

namespace {

// A version 38 ceiling at z 256 with three lamp squares facing down (two side by side, one far
// off), a lamp in the sky and a lamp on the water: only the ceiling's are panels.
Map lamp_38() {
  Map m;
  m.family = Family::v38;
  m.textures.resize(3);
  m.textures[0].name = "e2u3/ceil1_4";
  m.textures[0].lamp = 10000;
  m.textures[1].name = "e2u3/sky1";
  m.textures[1].lamp = 400;
  m.textures[1].sky = true;
  m.textures[2].name = "e2u3/bluwter";
  m.textures[2].lamp = 100;
  m.textures[2].liquid = Liquid::water;
  const auto square = [&](float x, float y, float z, uint32_t texture) {
    const auto first = uint32_t(m.vertices.size());
    const float c[4][2] = {{x, y}, {x, y + 16}, {x + 16, y + 16}, {x + 16, y}};
    for (const auto& q : c) {
      Vertex v;
      v.pos[0] = q[0];
      v.pos[1] = q[1];
      v.pos[2] = z;
      v.nrm[2] = -1;  // facing down into the room
      m.vertices.push_back(v);
    }
    Surface s;
    s.texture = texture;
    s.first = uint32_t(m.indices.size());
    s.count = 6;
    m.indices.insert(m.indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
    m.surfaces.push_back(s);
  };
  square(0, 0, 256, 0);
  square(32, 0, 256, 0);
  square(1024, 0, 256, 0);
  square(0, 512, 256, 1);
  square(0, 1024, 0, 2);
  Model world;
  world.first_surface = 0;
  world.surface_count = uint32_t(m.surfaces.size());
  m.models.push_back(world);
  return m;
}

}  // namespace

TEST(a_38_maps_lamp_panels_are_lights_out_in_front_of_them) {
  const std::vector<PanelLight> panels = panel_lights(lamp_38());
  // The two near squares joined, the far one its own; the sky and the water are no panels.
  CHECK(panels.size() == 2);
  CHECK(panels[0].faces == 2 && panels[1].faces == 1);
  CHECK(std::fabs(panels[0].area - 512) < 1e-6 && panels[0].texture == 0);
  // Their middle, kPanelOutUnits under the ceiling (the engine's y is the file's z).
  double at[3];
  const float mid[3] = {24, 8, float(256 - kPanelOutUnits)};
  to_engine(mid, at);
  for (int k = 0; k < 3; ++k) CHECK(std::fabs(panels[0].light.pos[k] - at[k]) < 1e-6);
  // The value: kPanelScale of sqrt(strength x area), held between the least and the most.
  CHECK(std::fabs(panels[0].light.value - kPanelScale * std::sqrt(10000.0 * 512)) < 1e-9);
  CHECK(std::fabs(panels[0].light.reach - panels[0].light.value * kUnitM) < 1e-12);
  CHECK(panels[1].light.value == std::max(kPanelLeast, kPanelScale * std::sqrt(10000.0 * 256)));
  // A map lit by its entities alone has none.
  Map plain = lamp_38();
  for (Texture& t : plain.textures) t.lamp = 0;
  CHECK(panel_lights(plain).empty());
}
