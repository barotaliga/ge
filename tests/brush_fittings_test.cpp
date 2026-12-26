// kits/brush/fittings.hpp: a light hanging in a box room gets a lamp on the ceiling and moves into
// it; under a sky or far below the ceiling the wall beside it takes the lamp, at least a head's
// height over the floor; a light by a lamp texture, a dim one and an aimed one stay; lights side by
// side share one lamp; a map its faces light gets fewer; none hangs at a map's own model or flame.
//
// ge:summary Test: places for lamps where a map's lights hang unseen, the lights moved there
// ge:keywords test fit_lamps fitting ceiling-lamp wall-lamp r_lamps fitted-key
// ge:skill brush
#include "brush/fittings.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "brush/lights.hpp"
#include "check.hpp"

using namespace ge::brush;

namespace {

void quad(Map& m, uint32_t texture, SurfaceKind kind, const float c[4][3], const float n[3]) {
  Surface s;
  s.texture = texture;
  s.kind = kind;
  s.first = uint32_t(m.indices.size());
  const auto base = uint32_t(m.vertices.size());
  for (int i = 0; i < 4; ++i) {
    Vertex v;
    for (int k = 0; k < 3; ++k) v.pos[k] = c[i][k], v.nrm[k] = n[k];
    m.vertices.push_back(v);
  }
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(base + i);
  s.count = 6;
  m.surfaces.push_back(s);
}

constexpr uint32_t kWall = 0, kSky = 1, kLamp = 2;

// A room 640 x 640 map units, its floor at 0 and its ceiling (of `lid`) at `high`.
Map room(float high, uint32_t lid = kWall) {
  Map m;
  m.textures.resize(3);
  m.textures[kWall].name = "wall";
  m.textures[kSky].name = "sky1";
  m.textures[kSky].sky = true;
  m.textures[kLamp].name = "tlight";
  const float r = 320;
  const float up[3] = {0, 0, 1}, down[3] = {0, 0, -1};
  const float floor[4][3] = {{-r, -r, 0}, {r, -r, 0}, {r, r, 0}, {-r, r, 0}};
  const float top[4][3] = {{-r, -r, high}, {r, -r, high}, {r, r, high}, {-r, r, high}};
  quad(m, kWall, SurfaceKind::planar, floor, up);
  quad(m, lid, lid == kSky ? SurfaceKind::sky : SurfaceKind::planar, top, down);
  for (int side = 0; side < 4; ++side) {
    const float s = side % 2 == 0 ? r : -r;
    const float n[3] = {side < 2 ? -s / r : 0, side < 2 ? 0 : -s / r, 0};
    float c[4][3];
    for (int i = 0; i < 4; ++i) {
      const float along = i == 0 || i == 3 ? -r : r;
      c[i][0] = side < 2 ? s : along;
      c[i][1] = side < 2 ? along : s;
      c[i][2] = i < 2 ? 0 : high;
    }
    quad(m, kWall, SurfaceKind::planar, c, n);
  }
  Model world;
  world.surface_count = uint32_t(m.surfaces.size());
  m.models.push_back(world);
  return m;
}

void light(Map& m, const std::string& origin, const std::string& value,
           const std::string& target = "") {
  Entity e;
  e.pairs = {{"classname", "light"}, {"origin", origin}, {"light", value}};
  if (!target.empty()) e.pairs.push_back({"mangle", target});
  m.entities.push_back(e);
}

const std::vector<TextureGlow>& glows() {
  static const std::vector<TextureGlow> g = [] {
    std::vector<TextureGlow> out(3);
    out[kLamp].share = 0.5;
    for (double& c : out[kLamp].colour) c = 0.9;
    return out;
  }();
  return g;
}

}  // namespace

TEST(a_light_in_the_air_moves_into_a_lamp_on_the_ceiling) {
  Map m = room(200);
  light(m, "0 0 120", "200");
  const auto lamps = fit_lamps(&m, glows());
  CHECK(lamps.size() == 1);
  if (lamps.size() != 1) return;
  CHECK(lamps[0].ceiling);
  CHECK(std::fabs(lamps[0].pos[1] - 200 * kUnitM) < 1e-3);
  CHECK(lamps[0].normal[1] == -1);
  const auto lights = light_entities(m);
  CHECK(lights.size() == 1 && lights[0].fitted);
  CHECK(std::fabs(lights[0].pos[1] - (200 * kUnitM - kFitOutM)) < 1e-3);
  CHECK(fit_lamps(&m, glows()).empty());  // once
}

TEST(under_the_sky_a_wall_takes_it_over_a_head) {
  Map m = room(400, kSky);
  light(m, "260 0 40", "200");
  const auto lamps = fit_lamps(&m, glows());
  CHECK(lamps.size() == 1);
  if (lamps.size() != 1) return;
  CHECK(!lamps[0].ceiling);
  CHECK(lamps[0].normal[0] < -0.999);
  CHECK(lamps[0].pos[1] >= kFitHeadM - 1e-6);
}

TEST(a_light_with_a_lamp_a_dim_one_and_one_out_of_reach_stay) {
  Map lit = room(200, kLamp);
  light(lit, "0 0 180", "200");
  CHECK(fit_lamps(&lit, glows()).empty());
  Map dim = room(200);
  light(dim, "0 0 120", "40");
  CHECK(fit_lamps(&dim, glows()).empty());
  Map open = room(2000, kSky);
  light(open, "0 0 900", "200");
  CHECK(fit_lamps(&open, glows()).empty());
  CHECK(!light_entities(open)[0].fitted);
}

TEST(lights_side_by_side_share_a_lamp) {
  Map m = room(200);
  light(m, "0 0 150", "200");
  light(m, "40 0 150", "150");
  const auto lamps = fit_lamps(&m, glows());
  CHECK(lamps.size() == 1 && lamps[0].lights == 2);
}

TEST(a_castles_light_moves_into_a_torch_on_a_wall) {
  Map m = room(200);
  light(m, "200 0 120", "200");
  light(m, "200 90 120", "150");  // beside it: the same torch's
  const auto torches = fit_lamps(&m, glows(), Fitting::torch);
  CHECK(torches.size() == 1);
  if (torches.size() != 1) return;
  CHECK(torches[0].torch && !torches[0].ceiling && torches[0].lights == 2);
  CHECK(std::fabs(torches[0].pos[0] - 320 * kUnitM) < 1e-3);
  for (const LightEntity& l : light_entities(m)) {
    CHECK(l.fitted && l.torch && l.flame);
    CHECK(l.colour[0] > 2 * l.colour[2]);  // a flame's
  }
}

// Water up to 100 units: a light in it glows softly with no torch over it, and one over it gets a
// torch that burns clear of it.
TEST(no_torch_burns_under_water) {
  Map m = room(200);
  Plane level;
  level.n[2] = 1, level.d = 100;
  m.planes.push_back(level);
  Node split;
  split.child[0] = -1, split.child[1] = -2;
  m.nodes.push_back(split);
  m.leaves.resize(2);
  m.leaves[0].contents = -1;
  m.leaves[1].contents = -3;
  light(m, "200 0 60", "200");
  light(m, "-200 0 104", "200");
  const auto torches = fit_lamps(&m, glows(), Fitting::torch);
  CHECK(torches.size() == 1);
  if (torches.size() != 1) return;
  CHECK(torches[0].pos[0] < 0 && torches[0].pos[1] > 110 * kUnitM);
  CHECK(m.entities[0].get("classname") == "_soft:light");
  CHECK(light_entities(m).size() == 1);
}

TEST(no_torch_is_hung_by_one_of_the_maps_own) {
  Map m = room(200);
  light(m, "200 0 120", "200");
  Entity own;
  own.pairs = {{"classname", "light_torch_small_walltorch"}, {"origin", "300 60 120"}};
  m.entities.push_back(own);
  CHECK(fit_lamps(&m, glows(), Fitting::torch).empty());
  Map far = room(200);
  light(far, "0 0 120", "200");  // out of reach of every wall
  CHECK(fit_lamps(&far, glows(), Fitting::torch).empty());
}

// Under Hang::likely a lamp hangs as high over the floor as the map's own do, a ceiling higher than
// theirs takes none, and a light with no wall in reach goes out and is told of by `lights_off`.
TEST(a_likely_lamp_hangs_as_high_as_the_maps_own) {
  Map m = room(400);
  light(m, "200 0 260", "200");
  for (const char* at : {"-300 -200 60", "-300 0 64", "-300 200 68"}) {
    Entity own;
    own.pairs = {{"classname", "light_torch_small_walltorch"}, {"origin", at}};
    m.entities.push_back(own);
  }
  Map strange = m;
  const auto every = fit_lamps(&strange, glows(), Fitting::torch);
  CHECK(every.size() == 1 && every[0].pos[1] > 4);
  const auto torches = fit_lamps(&m, glows(), Fitting::torch, Hang::likely);
  CHECK(torches.size() == 1);
  if (torches.size() != 1) return;
  CHECK(std::fabs(torches[0].pos[0] - 320 * kUnitM) < 1e-3);
  CHECK(torches[0].pos[1] > 1.5 && torches[0].pos[1] < 1.9);
  CHECK(lights_off(m).entities.empty());
}

TEST(a_light_nobody_would_hang_a_lamp_for_goes_out) {
  Map m = room(200);
  light(m, "0 0 120", "200");  // under a ceiling 5 m up, 8 m from every wall
  light(m, "200 0 120", "200");
  light(m, "0 0 100", "200");  // the game switches it
  m.entities.back().pairs.push_back({"style", "33"});
  const auto lamps = fit_lamps(&m, glows(), Fitting::torch, Hang::likely);
  CHECK(lamps.size() == 1);
  const auto left = light_entities(m);
  CHECK(left.size() == 2 && left[0].fitted && left[1].style == 33);
  const auto off = light_entities(lights_off(m));
  CHECK(off.size() == 1 && off[0].value == 200 && off[0].pos[0] == 0);
}

// With no lamp a light in the air shines no more, and one at a lamp's texture does.
TEST(a_light_with_nothing_to_show_is_softened) {
  Map m = room(400, kLamp);
  light(m, "0 0 380", "200");
  light(m, "200 0 40", "200");  // further from the lamp over it than it reaches
  CHECK(soften_unseen(&m, glows()) == 1);
  const auto left = light_entities(m);
  CHECK(left.size() == 1 && std::fabs(left[0].pos[1] - 380 * kUnitM) < 1e-3);
  CHECK(lights_off(m).entities.empty());
}

// 38: its faces light it, so its faint lights stay and one lamp serves those a room apart.
TEST(a_map_lit_by_its_faces_gets_fewer_lamps) {
  Map m = room(200);
  m.family = Family::v38;
  light(m, "0 0 150", "200");
  light(m, "150 0 150", "150");  // 3.75 m off
  light(m, "-200 -200 120", "70");
  const auto lamps = fit_lamps(&m, glows());
  CHECK(lamps.size() == 1 && lamps[0].lights == 2);
}

// 46: a model by the light is the mapper's own lamp; a deep blue is no torch's.
TEST(a_light_at_a_model_or_in_a_teams_colour_stays) {
  Map m = room(200);
  m.family = Family::v46;
  light(m, "200 0 120", "50");
  CHECK(fit_lamps(&m, glows(), Fitting::torch).size() == 1);

  Map blue = room(200);
  blue.family = Family::v46;
  light(blue, "200 0 120", "50");
  blue.entities[0].pairs.push_back({"_color", "0.3 0.5 1"});
  CHECK(fit_lamps(&blue, glows(), Fitting::torch).empty());

  Map held = room(200);
  held.family = Family::v46;
  light(held, "200 0 120", "50");
  const float r[4][3] = {{210, 0, 110}, {214, 0, 110}, {214, 0, 114}, {210, 0, 114}};
  const float n[3] = {0, 1, 0};
  quad(held, kWall, SurfaceKind::mesh, r, n);
  CHECK(fit_lamps(&held, glows(), Fitting::torch).empty());
}

TEST(no_torch_is_hung_by_a_flame_the_map_shows) {
  Map m = room(200);
  m.family = Family::v46;
  light(m, "200 0 120", "50");
  m.textures.push_back({});
  m.textures.back().name = "textures/sfx/flame1";
  m.textures.back().clear = true;
  const float r[4][3] = {{310, 60, 110}, {318, 60, 110}, {318, 60, 130}, {310, 60, 130}};
  const float n[3] = {0, 1, 0};
  quad(m, uint32_t(m.textures.size() - 1), SurfaceKind::planar, r, n);
  CHECK(fit_lamps(&m, glows(), Fitting::torch).empty());
}

// 47: its lights read by that version's rules, and one with a `corona` by it is seen already.
TEST(a_version_47_maps_lamps_go_by_what_its_lights_give) {
  const auto lit = [](const char* value, const char* fade, const char* corona) {
    Map m = room(200);
    m.family = Family::v46;
    m.version = 47;
    light(m, "0 0 150", value);
    m.entities.back().pairs.emplace_back("fade", fade);
    if (*corona != 0) {
      Entity e;
      e.pairs = {{"classname", "corona"}, {"origin", corona}};
      m.entities.push_back(e);
    }
    return fit_lamps(&m, glows()).size();
  };
  CHECK(lit("250", "1", "") == 1);
  CHECK(lit("100", "1", "") == 0);     // ends before it reaches a room
  CHECK(lit("100", "0.25", "") == 1);  // goes four times as far
  CHECK(lit("250", "1", "20 0 150") == 0);
  CHECK(lit("250", "1", "100 0 40") == 1);
}

// 47: nothing is bolted to a crate, a window or a wall behind a banner.
TEST(a_version_47_maps_props_take_no_lamp) {
  const auto lit = [](const char* wall, bool banner) {
    Map m = room(400);
    m.family = Family::v46;
    m.version = 47;
    m.textures[kWall].name = wall;
    if (banner) {
      m.textures.push_back({});
      m.textures.back().name = "textures/props/flag_l_m01";
      m.textures.back().clear = true;
      const float c[4][3] = {{312, -120, 0}, {312, 120, 0}, {312, 120, 300}, {312, -120, 300}};
      const float n[3] = {-1, 0, 0};
      quad(m, 3, SurfaceKind::planar, c, n);
      m.models[0].surface_count = uint32_t(m.surfaces.size());
    }
    light(m, "260 0 60", "250");
    return fit_lamps(&m, std::vector<TextureGlow>(m.textures.size())).size();
  };
  CHECK(lit("textures/stone/wall", false) == 1);
  CHECK(lit("textures/props/box_m01", false) == 0);
  CHECK(lit("textures/lights_off/window_m02", false) == 0);
  CHECK(lit("textures/stone/wall", true) == 0);
}

// 47: a light within 110 units of a lamp the map shows is that lamp's.
TEST(a_version_47_maps_own_lamps_need_no_other) {
  const auto lit = [](const char* name, SurfaceKind kind, float x) {
    Map m = room(200);
    m.family = Family::v46;
    m.version = 47;
    m.textures.push_back({});
    m.textures.back().name = name;
    const float c[4][3] = {{x, -8, 180}, {x + 16, -8, 180}, {x + 16, 8, 180}, {x, 8, 180}};
    const float n[3] = {0, 0, -1};
    quad(m, 3, kind, c, n);
    m.models[0].surface_count = uint32_t(m.surfaces.size());
    light(m, "0 0 150", "250");
    return fit_lamps(&m, std::vector<TextureGlow>(m.textures.size())).size();
  };
  CHECK(lit("models/mapobjects/light/pendant2", SurfaceKind::mesh, 90) == 0);
  CHECK(lit("textures/lights/mlight_10k", SurfaceKind::planar, 90) == 0);
  CHECK(lit("models/mapobjects/light/pendant2", SurfaceKind::mesh, 200) == 1);
  CHECK(lit("models/mapobjects/tree/pine", SurfaceKind::mesh, 90) == 1);
}
