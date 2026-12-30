// Our own lamps (content/models/lamps, client/hung_lamps.hpp): the four of the set read from the
// content folder, flat-backed on their origin, small enough to hang anywhere the kit finds a place
// for one, light enough to draw many of, their glass marked as glowing; and each turned so that it
// shines the way its fitting looks.
//
// ge:summary Tests our hung lamps: the built set's size, back, triangles and glow, and their turn
// ge:keywords test r_lamps hung-lamp lamps placed_lamp with_lamps ceiling-lamp wall-lamp
// ge:skill classic testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/client/hung_lamps.hpp"

namespace cl = ge::classic;
using namespace shooters_edge::client;

namespace {

void check_set(const char* named) {
  std::string error;
  const cl::OwnItems* set = cl::own_items(named, &error);
  CHECK_MSG(set != nullptr, error);
  if (set == nullptr) return;
  for (const cl::OwnItem* i : {set->find("lamp_ceiling_warm_far"),
                               set->find("lamp_ceiling_cold_far"), set->find("lamp_wall_warm_far"),
                               set->find("lamp_wall_cold_far"), set->find("torch_wall_far")})
    CHECK(i != nullptr && i->body.indices.size() / 3 <= 320);
  for (const char* name : {"lamp_ceiling_warm", "lamp_ceiling_cold", "lamp_wall_warm",
                           "lamp_wall_cold", "torch_wall"}) {
    const cl::OwnItem* i = set->find(name);
    CHECK_MSG(i != nullptr, name);
    if (i == nullptr) continue;
    const auto& f = i->body.frames[0];
    CHECK_MSG(std::fabs(f.min[2]) < 0.5, name);  // its back on the wall
    // Map units: within the place fit_lamps holds clear, the light inside or just past the glass.
    if (std::string(name) == "torch_wall") {  // its foot hangs lower, its head round the light
      CHECK(f.max[0] <= 17.5f && std::max(f.max[1], -f.min[1]) <= 3 && f.max[2] <= 14.5f);
      CHECK(i->body.indices.size() / 3 <= 1400);
      continue;
    }
    const float side = std::string(name).find("wall") != std::string::npos ? 8.8f : 14.5f;
    CHECK_MSG(std::max(f.max[1], -f.min[1]) <= side, name);
    CHECK_MSG(std::max(f.max[0], -f.min[0]) <= 14.5f, name);
    CHECK_MSG(f.max[2] <= ge::brush::kFitOutM / ge::brush::kUnitM, name);
    CHECK_MSG(i->body.indices.size() / 3 <= 1400, name);
    const std::vector<uint8_t>& marks = set->pictures[i->picture].whole.marks;
    CHECK_MSG(std::count(marks.begin(), marks.end(), cl::kOwnGlow) > 1000, name);
  }
}

}  // namespace

TEST(every_games_lamps_are_built_to_the_brief) {
  for (const ge::classic::MapLook& row : ge::classic::map_looks()) check_set(row.lamps.set);
}

TEST(a_lamp_is_turned_the_way_its_fitting_looks) {
  ge::brush::LampFitting f;
  f.pos[0] = 1, f.pos[1] = 2, f.pos[2] = 3;
  const Placed up = placed_lamp(f, 2, {10}, true);
  CHECK(up.modelindex == 10 && up.entity == kHungLamp - 2 && up.hung);
  CHECK(std::fabs(up.origin.x - 40) < 1e-4 && std::fabs(up.origin.z - 80) < 1e-4);
  f.ceiling = false;
  f.cold = true;
  f.normal[0] = 0, f.normal[1] = 0, f.normal[2] = 1;
  // A game whose models tip nose-up is given the other sign: the same turn.
  CHECK(placed_lamp(f, 0, {10}, true).angles.x == -90);
  const Placed wall = placed_lamp(f, 0, {10}, false);
  CHECK(wall.modelindex == 13 && wall.angles.x == 90);
  CHECK(std::fabs(wall.angles.y - 90) < 1e-4);
  // The game's own torch stands upright at its light, near or far.
  f.torch = true;
  const Placed own = placed_lamp(f, 0, {10, 7}, true, true);
  CHECK(own.modelindex == 7 && own.angles.x == 0 && own.angles.y == 0);
  CHECK(std::fabs(own.origin.y - (3 + ge::brush::kFitOutM) / ge::brush::kUnitM) < 1e-3);
}

TEST(a_lamp_off_the_screen_is_left_out) {
  ge::render::FrameView v;
  v.fov_y = 1.0;
  const double aspect = 16.0 / 9;
  const double ahead[3] = {0, 2, 5}, behind[3] = {0, 2, -5}, beside[3] = {8, 2, 5};
  CHECK(lamp_in_view(v, aspect, ahead));
  CHECK(!lamp_in_view(v, aspect, behind));
  CHECK(!lamp_in_view(v, aspect, beside));
  v.heading = 1.5707963267948966;  // toward +x
  CHECK(!lamp_in_view(v, aspect, behind));
  CHECK(lamp_in_view(v, aspect, beside));
  // Looking down at a pool, the lamp overhead is in it.
  v.pitch = -0.6;
  const double over[3] = {1, 3, 0};
  CHECK(lamp_in_view(v, aspect, over));
}

TEST(a_lamp_changes_to_its_far_model_by_its_size_on_the_screen) {
  ge::render::FrameView v;
  v.fov_y = 1.0;
  const double small = lamp_far_m(v, 720);
  // Across a room it is still the detailed one, and farther yet on a larger screen or in a zoom.
  CHECK(small > 20 && small < 30);
  CHECK(std::fabs(lamp_far_m(v, 1440) - 2 * small) < 1e-9);
  v.fov_y = 0.25;
  CHECK(lamp_far_m(v, 720) > 4 * small);
}

TEST(only_a_base_gets_electric_lamps) {
  const auto map = [](const char* worldtype, const std::vector<const char*>& things) {
    ge::brush::Map m;
    m.entities.resize(1);
    m.entities[0].pairs = {{"classname", "worldspawn"}};
    if (worldtype != nullptr) m.entities[0].pairs.push_back({"worldtype", worldtype});
    for (const char* t : things) {
      m.entities.emplace_back();
      m.entities.back().pairs = {{"classname", t}};
    }
    return m;
  };
  CHECK(suits_lamps(map("2", {})));
  CHECK(!suits_lamps(map("0", {"light_fluoro"})));
  CHECK(!suits_lamps(map("1", {})));
  CHECK(suits_lamps(map(nullptr, {"light", "light_fluoro"})));
  CHECK(!suits_lamps(map(nullptr, {"light_fluoro", "light_torch_small_walltorch"})));
  CHECK(!suits_lamps(map(nullptr, {"light"})));
}

// A 38 map is a base; a 46 one is what most of its walls are named for.
TEST(a_maps_walls_say_what_is_hung) {
  ge::brush::Map m;
  m.entities.push_back({});
  m.family = ge::brush::Family::v38;
  CHECK(suits_lamps(m));
  m.family = ge::brush::Family::v46;
  m.textures.resize(2);
  m.textures[0].name = "textures/base_wall/metal";
  m.textures[1].name = "textures/gothic_block/blocks";
  const auto face = [&m](uint32_t texture, float size) {
    ge::brush::Surface s;
    s.texture = texture;
    s.first = uint32_t(m.indices.size());
    s.count = 3;
    const float at[3][3] = {{0, 0, 0}, {size, 0, 0}, {0, size, 0}};
    for (const auto& p : at) {
      ge::brush::Vertex v;
      for (int k = 0; k < 3; ++k) v.pos[k] = p[k];
      m.indices.push_back(uint32_t(m.vertices.size()));
      m.vertices.push_back(v);
    }
    m.surfaces.push_back(s);
  };
  face(0, 100);
  CHECK(suits_lamps(m));
  face(1, 200);
  CHECK(!suits_lamps(m));
  // A version 47 map's crypts are stone too, and the snow round a castle is neither.
  m.textures[1].name = "textures/crypt/wall_01";
  CHECK(suits_lamps(m));
  m.version = 47;
  CHECK(!suits_lamps(m));
  m.textures.push_back({});
  m.textures[2].name = "textures/snow_sd/ground";
  face(2, 900);
  CHECK(!suits_lamps(m));
}

// Under another game's rules nobody stands a model at a Quake map's torches: the window does.
TEST(a_maps_own_torches_stand_where_the_map_names_them) {
  ge::brush::Map map;
  const auto put = [&map](const char* name, const char* at) {
    map.entities.emplace_back().pairs = {{"classname", name}, {"origin", at}};
  };
  put("worldspawn", "");
  put("light_torch_small_walltorch", "0 200 40");
  put("light", "0 200 80");
  put("light_flame_large_yellow", "40 200 -20");
  put("light_flame_small_white", "0 -200 40");  // behind the eye
  map.planes.resize(1);
  map.nodes.push_back({0, {-1, -1}});
  map.leaves.resize(1);
  map.leaves[0].cluster = -1;  // the eye out of the map: it sees them all
  const std::vector<MapTorch> torches = map_torches(map);
  CHECK(torches.size() == 3);
  if (torches.size() != 3) return;
  CHECK(!torches[0].bowl && torches[0].frame == 0 && torches[0].at.y == 200);
  CHECK(torches[1].bowl && torches[1].frame == 1);
  CHECK(torches[2].bowl && torches[2].frame == 0);
  ge::render::FrameView view;  // from the middle, looking along the map's y
  view.fov_y = 1.2;
  std::vector<Placed> out;
  const std::vector<Placed> rules(2);
  const auto drawn = with_torches(map, torches, {7, 8}, view, 1.6, rules, out);
  CHECK_MSG(drawn.size() == 4, std::to_string(drawn.size()));
  if (drawn.size() != 4) return;
  // The nearest first, each upright at the map's own place, none a thing the rules have.
  CHECK(drawn[2].modelindex + drawn[3].modelindex == 15);
  for (const Placed& p : drawn.subspan(2)) {
    CHECK(p.entity <= kMapTorch && p.origin.y == 200);
    CHECK(p.angles.x == 0 && p.angles.y == 0 && p.angles.z == 0);
    CHECK(p.frame == (p.modelindex == 8 ? 1 : 0));
  }
  // A torch whose model the files lack is left out.
  CHECK(with_torches(map, torches, {ModelKind::kNone, 8}, view, 1.6, rules, out).size() == 3);
}
