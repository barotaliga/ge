// The lamps that glow to the eye (games/shooters_edge/client/lamp_glows.hpp): which kinds each
// game's row lets glow and that a bare light never does; a lit panel found from its glowing texels,
// one glow a lamp and a row of them along a tube, coloured as the lamp is; a panel asked to have a
// light in front of it; what stands in a glow's way (walls, a door shut and slid open, a body
// drawn, never the body round the eye); and a new place shown as it is, with no fade.
//
// ge:summary Tests: which lamps of a map glow, where on their faces, and what hides them
// ge:keywords test lamp-glow glow r_lamp_glows eye_lamps lamp_line_clear glow_body torch panel door
// ge:skill shooter render testing
#include "shooters_edge/client/lamp_glows.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace cl = shooters_edge::client;
namespace gr = ge::render;
namespace pf = shooters_edge::profiles;
using Kind = cl::EyeLamp::Kind;

constexpr pf::GlowLamps kPanels{.panels = true};

bool near(double a, double b, double by = 1e-3) { return std::fabs(a - b) < by; }

// A wall `wide` by 64 units at y 0, facing +y, in a lamp's picture: 64 by 64 texels, dark but for
// an orange square of 16 in its middle, once every 64 units along the wall.
ba::Scene lamp_wall(float wide) {
  ba::Scene s;
  br::Map& m = s.map;
  m.family = br::Family::v38;
  br::Texture lamp;
  lamp.name = "lamp";
  lamp.width = lamp.height = 64;
  lamp.lamp = 1000;
  m.textures = {lamp};
  br::Surface face;
  face.texture = 0;
  face.count = 1;  // its first corner tells where its picture lies
  m.vertices.resize(1);
  m.indices = {0};
  m.surfaces = {face};
  s.textures.width = s.textures.height = 64;
  s.textures.levels.resize(1);
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      const bool lit = x >= 24 && x < 40 && y >= 24 && y < 40;
      for (const int v : {lit ? 255 : 20, lit ? 160 : 20, lit ? 60 : 20, lit ? 255 : 0})
        s.textures.levels[0].push_back(static_cast<uint8_t>(v));
    }
  const float corners[4][2] = {{0, 0}, {wide, 0}, {wide, 64}, {0, 64}};
  for (const auto& c : corners) {
    ba::DrawVertex v{};
    v.pos[0] = float(c[0] * br::kUnitM), v.pos[1] = float(c[1] * br::kUnitM);
    v.nrm[2] = 1;
    v.st[0] = c[0], v.st[1] = c[1];
    v.rect[2] = v.rect[3] = 64;
    s.vertices.push_back(v);
  }
  s.indices = {0, 1, 2, 0, 2, 3};
  s.face_runs = {{0, 6}};
  return s;
}

ba::Scene torches() {
  ba::Scene s;
  ba::PointLight torch, bare, globe;
  torch.flame = true;
  torch.fire = ba::Fire::wall_torch;
  torch.pos[2] = 5;
  bare.pos[2] = 6;
  globe.globe = true;
  globe.pos[2] = 7;
  s.lights = {torch, bare, globe};
  return s;
}

// The two halls with a door as model 1: a slab across the hall, x 300 to 316.
br::Map halls_with_a_door(br::Family family) {
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map m;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), family, &bytes, &error), error);
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  const float open_at[3] = {256, 192, 32}, solid_at[3] = {256, 192, 4096};
  const auto open = -1 - static_cast<int32_t>(br::leaf_at(m, open_at));
  const auto solid = -1 - static_cast<int32_t>(br::leaf_at(m, solid_at));
  br::Model door;
  door.head_node = static_cast<int32_t>(m.nodes.size());
  const float lo[3] = {300, 0, 0}, hi[3] = {316, 384, 128};
  for (int k = 0; k < 3; ++k) {
    door.mins[k] = lo[k], door.maxs[k] = hi[k];
    for (const bool low : {true, false}) {
      br::Plane p;
      for (int c = 0; c < 3; ++c) p.n[c] = c == k ? 1.0f : 0.0f;
      p.d = low ? lo[k] : hi[k];
      br::Node n;
      n.plane = static_cast<uint32_t>(m.planes.size());
      m.planes.push_back(p);
      const bool last = k == 2 && !low;
      const int32_t in = last ? solid : static_cast<int32_t>(m.nodes.size()) + 1;
      n.child[low ? 0 : 1] = in;
      n.child[low ? 1 : 0] = open;
      m.nodes.push_back(n);
    }
  }
  m.models.push_back(door);
  return m;
}

void at_units(double x, double y, double z, double out[3]) {
  const float u[3] = {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
  br::to_engine(u, out);
}

}  // namespace

TEST(a_games_row_names_the_lamps_that_glow_and_a_bare_light_never_does) {
  const ba::Scene s = torches();
  const auto both = cl::eye_lamps(s, {.fires = true, .globes = true});
  CHECK(both.size() == 2);
  CHECK(both[0].kind == Kind::fire && both[0].light == 0);
  CHECK(both[1].kind == Kind::globe && both[1].light == 2);
  CHECK(cl::eye_lamps(s, {.fires = true}).size() == 1);
  CHECK(cl::eye_lamps(s, {}).empty());
}

TEST(a_flame_with_its_own_place_glows_there_in_a_flames_colour) {
  ba::Scene s = torches();
  ba::PointLight& l = s.lights[0];  // the room's light by it, teal and higher up
  l.colour[0] = 0.1, l.colour[2] = 0.8;
  l.pos[1] = 1;
  l.fire_placed = true;
  l.fire_at[2] = 4;
  const auto lamps = cl::eye_lamps(s, {.fires = true});
  CHECK(lamps[0].at[1] == 0 && lamps[0].at[2] == 4);
  CHECK(lamps[0].colour[0] == 1 && lamps[0].colour[2] < 0.3f);
}

TEST(a_panel_glows_at_its_lit_texels_in_its_own_colour) {
  const auto lamps = cl::eye_lamps(lamp_wall(64), kPanels);
  CHECK(lamps.size() == 1);
  // The middle of the lit square, just out of the wall, facing the room.
  CHECK(near(lamps[0].at[0], 32 * br::kUnitM, 0.03));
  CHECK(near(lamps[0].at[1], 32 * br::kUnitM, 0.03));
  CHECK(lamps[0].at[2] > 0.01 && lamps[0].at[2] < 0.2);
  CHECK(near(lamps[0].way[2], 1));
  CHECK(near(lamps[0].colour[0], 1));
  CHECK(lamps[0].colour[1] > lamps[0].colour[2]);
  CHECK(lamps[0].colour[2] < 0.6f);
}

TEST(two_lamps_on_one_face_are_two_glows_and_a_tube_is_a_row) {
  CHECK(cl::eye_lamps(lamp_wall(192), kPanels).size() == 3);
  // The same wall lit from end to end.
  ba::Scene tube = lamp_wall(320);
  for (size_t i = 3; i < tube.textures.levels[0].size(); i += 4) tube.textures.levels[0][i] = 255;
  CHECK(cl::eye_lamps(tube, kPanels).size() == 4);
  // And one whose picture marks nothing as glowing: the map's word that it is a lamp is enough.
  for (size_t i = 3; i < tube.textures.levels[0].size(); i += 4) tube.textures.levels[0][i] = 0;
  CHECK(cl::eye_lamps(tube, kPanels).size() == 4);
  tube.map.textures[0].lamp = 0;
  CHECK(cl::eye_lamps(tube, kPanels).empty());
}

TEST(a_fitted_panel_needs_a_light_in_front_of_it) {
  constexpr pf::GlowLamps kFitted{.panels = true, .fitted = true};
  ba::Scene s = lamp_wall(64);
  CHECK(cl::eye_lamps(s, kFitted).empty());
  br::Entity light;
  light.pairs = {{"classname", "light"}, {"origin", "32 24 32"}};
  s.map.entities = {light};
  CHECK(cl::eye_lamps(s, kFitted).size() == 1);
  s.map.entities[0].pairs[1].second = "32 -24 32";  // behind the wall
  CHECK(cl::eye_lamps(s, kFitted).empty());
}

TEST(a_maps_own_flares_are_one_glow_a_lamp) {
  ba::Scene s;
  s.map.family = br::Family::v46;
  br::Flare a, b, far;
  a.colour[0] = b.colour[0] = far.colour[0] = 1;
  b.origin[0] = 8;
  far.origin[0] = 900;
  far.normal[2] = 1;
  s.map.flares = {a, b, far};
  const auto lamps = cl::eye_lamps(s, {.flares = true});
  CHECK(lamps.size() == 2);
  CHECK(lamps[1].kind == Kind::flare && near(lamps[1].way[1], 1));
  CHECK(cl::eye_lamps(s, kPanels).empty());
}

TEST(walls_and_a_shut_door_hide_a_lamp_and_an_open_door_does_not) {
  for (const br::Family family : {br::Family::v29, br::Family::bsp2}) {
    const br::Map m = halls_with_a_door(family);
    double eye[3], lamp[3], above[3];
    at_units(256, 192, 32, eye);
    at_units(400, 192, 40, lamp);
    at_units(256, 192, 4096, above);
    CHECK(cl::lamp_line_clear(m, nullptr, {}, eye, lamp));
    CHECK(!cl::lamp_line_clear(m, nullptr, {}, eye, above));
    ba::Mover door;
    door.model = 1;
    CHECK(!cl::lamp_line_clear(m, nullptr, {&door, 1}, eye, lamp));
    door.offset[1] = 3.5;  // slid up out of the way
    CHECK(cl::lamp_line_clear(m, nullptr, {&door, 1}, eye, lamp));
    door.offset[1] = 0;
    door.hidden = true;
    CHECK(cl::lamp_line_clear(m, nullptr, {&door, 1}, eye, lamp));
  }
}

TEST(a_figure_is_a_body_and_an_item_or_a_ship_is_not) {
  gr::GlowBody body;
  const float lo[3] = {-0.4f, 0, -0.4f}, man[3] = {0.4f, 1.4f, 0.4f}, box[3] = {0.4f, 0.4f, 0.4f},
              ship[3] = {9, 4, 9};
  CHECK(cl::glow_body(lo, man, body));
  CHECK(near(body.middle[1], 0.7) && body.half[0] < 0.4);
  CHECK(!cl::glow_body(lo, box, body));
  CHECK(!cl::glow_body(lo, ship, body));
}

TEST(a_body_between_hides_a_glow_and_the_body_round_the_eye_does_not) {
  const ba::Scene s = torches();
  cl::LampGlows glows;
  cl::begin_lamp_glows(glows, s, {.fires = true});
  gr::FrameView view;  // looking along +z from the origin
  view.fov_y = 1;
  std::vector<gr::SpriteDraw> out;
  const auto seen = [&](std::vector<gr::GlowBody> bodies) {
    out.clear();
    view.eye[0] = view.eye[0] == 0 ? 0.01 : 0;
    view.time_s += 10;  // long past any fade
    const cl::LampLook look{.view = view, .movers = {}, .bodies = bodies};
    cl::lamp_glow_sprites(glows, s, look, 0, 64, out);
    view.time_s += 10;
    out.clear();
    cl::lamp_glow_sprites(glows, s, look, 0, 64, out);
    return !out.empty();
  };
  gr::GlowBody between, own;
  between.middle[2] = 2.5;
  between.half[0] = between.half[1] = between.half[2] = 0.5;
  own.half[0] = own.half[1] = own.half[2] = 0.4;
  CHECK(seen({}));
  CHECK(!seen({between}));
  CHECK(seen({own}));
}

TEST(a_new_place_shows_its_lamps_at_once) {
  const ba::Scene s = torches();
  cl::LampGlows glows;
  cl::begin_lamp_glows(glows, s, {.fires = true});
  gr::FrameView view;
  view.fov_y = 1;
  view.eye[2] = 9;  // past the torch, which is then behind
  std::vector<gr::SpriteDraw> out;
  cl::lamp_glow_sprites(glows, s, {.view = view, .movers = {}, .bodies = {}}, 0, 64, out);
  CHECK(out.empty());
  view.eye[2] = 0;
  view.time_s = 0.01;
  cl::lamp_glow_sprites(glows, s, {.view = view, .movers = {}, .bodies = {}}, 0, 64, out);
  CHECK(out.size() == 1);
  CHECK(glows.glows.known[0].strength > 0.99f);
}
