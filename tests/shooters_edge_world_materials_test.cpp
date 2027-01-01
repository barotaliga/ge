// games/shooters_edge/client/world/world_materials.hpp: a map of another family asks nothing of its
// materials; a 46 map read for either look gives a picture for each of its textures and its
// scene reads; the loaded game's things are made with the scene of either look; a frame's eye is
// turned into a map's (units, degrees, both fields of view); a frame's doors and lifts stand
// where its entities have them, in their order, and one no entity holds is left out; a game's
// adapter is asked how its map's scripts are read, over the rules its content row gives.
//
// ge:summary Tests for the window's 46 maps: the read for each look, the eye's conversion
// ge:keywords test shooters-edge world-materials read_materials materials_view v46 classic-picture
// ge:keywords place_brush_models doors lifts placed-model material_options material-rules
// ge:skill render bsp testing
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bsp/app/bsp_sky.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/world/world_materials.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace br = ge::bsp;
namespace sc = shooters_edge::client;

struct Set {
  cc::SearchPath files;
  std::vector<uint8_t> map_file;
  br::Map map;
};

bool open(Set& set) {
  std::string error;
  auto files = cc::q3_set_fixture(error);
  for (const auto& f : files)
    if (f.first == std::string("maps/") + cc::kFixtureMap + ".bsp") set.map_file = f.second;
  return !set.map_file.empty() &&
         cc::add_archive(set.files, "pak0.pk3", ge::vfs::write_stored_zip(files), error) &&
         br::read_bsp(set.map_file, &set.map, &error);
}

// A game's things that draw nothing, and what the read handed them.
int things_made = 0;
bool things_whole = false;

class NoThings final : public sc::WorldThings {
 public:
  ge::bsp::app::MeshRoom room() const override { return {}; }
  sc::ThingsDrawn frame(const sc::ThingsFrame&) override { return {}; }
  bool stood_in() const override { return false; }
};

std::unique_ptr<sc::WorldThings> make_no_things(const sc::ThingsRead& read) {
  ++things_made;
  things_whole = read.files != nullptr && read.scene != nullptr && read.book != nullptr &&
                 read.pictures != nullptr && read.map != nullptr && read.figures.size() == 2;
  return std::make_unique<NoThings>();
}

// What a game's adapter was asked about its map's scripts.
std::string options_map;
ge::bsp::MaterialRules options_rules = ge::bsp::MaterialRules::rtcw_multi;
int options_asked = 0;

void note_options(const sc::GameAdapter&, const cc::SearchPath&, std::string_view map,
                  ge::bsp::MaterialOptions& options) {
  ++options_asked;
  options_map = map;
  options_rules = options.rules;
  options.colour_bits = 16;
}

}  // namespace

TEST(a_games_adapter_is_asked_how_its_maps_scripts_are_read) {
  Set set;
  CHECK(open(set));
  const shooters_edge::profiles::GameProfile* q3 = shooters_edge::profiles::find_game("q3");
  CHECK(q3 != nullptr);
  if (q3 == nullptr) return;
  sc::GameAdapter game;
  game.game = q3;
  game.material_options = note_options;
  sc::MaterialsReadPtr read =
      sc::read_materials(set.files, cc::kFixtureMap, set.map_file, true, 1.0f, {}, &game);
  CHECK(read != nullptr);
  CHECK(options_asked == 2);
  CHECK(options_map == cc::kFixtureMap);
  CHECK(options_rules == ge::bsp::MaterialRules::q3);
  // No game: the first rules, and no adapter asked.
  read = sc::read_materials(set.files, cc::kFixtureMap, set.map_file, true, 1.0f);
  CHECK(read != nullptr);
  CHECK(options_asked == 2);
}

TEST(a_map_of_another_family_asks_nothing_of_its_materials) {
  std::vector<uint8_t> file;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v38, &file, &error));
  const cc::SearchPath files;
  CHECK(sc::read_materials(files, "halls", file, true, 1.0f) == nullptr);
  CHECK(sc::read_materials(files, "halls", file, false, 1.0f) == nullptr);
}

TEST(a_46_map_is_read_for_either_look) {
  Set set;
  CHECK(open(set));
  for (const bool classic : {true, false}) {
    sc::MaterialsReadPtr read =
        sc::read_materials(set.files, cc::kFixtureMap, set.map_file, classic, 1.0f);
    CHECK(read != nullptr);
    if (!read) continue;
    CHECK(sc::materials_pictures(*read).size() == set.map.textures.size());
    ge::bsp::app::SkyPick sky;
    std::string error;
    CHECK(sc::read_materials_scene(*read, set.files, set.map, sky, error));
    CHECK(error.empty());
  }
}

TEST(the_games_things_are_made_with_the_scene_of_either_look) {
  Set set;
  CHECK(open(set));
  const std::vector<std::string> figures = {"sarge/default", ""};
  for (const bool classic : {true, false}) {
    sc::MaterialsReadPtr read =
        sc::read_materials(set.files, cc::kFixtureMap, set.map_file, classic, 1.0f);
    CHECK(read != nullptr);
    if (!read) continue;
    things_made = 0;
    things_whole = false;
    ge::bsp::app::SkyPick sky;
    std::string error;
    CHECK(sc::read_materials_scene(*read, set.files, set.map, sky, error, make_no_things, figures));
    CHECK(things_made == 1);
    CHECK(things_whole);
  }
}

TEST(a_frames_eye_is_a_maps_in_units_and_degrees) {
  ge::render::FrameView view;
  view.eye[0] = 1.0;   // 40 units along the map's x
  view.eye[1] = 0.5;   // 20 units up
  view.eye[2] = -2.0;  // 80 units back along the map's y
  view.heading = 0;    // toward the world's +z: the map's +y, a yaw of 90
  view.pitch = 0.1;    // up: a map's pitch is positive down
  view.fov_y = 2.0 * std::atan(0.75);
  view.time_s = 3.5;
  view.near_m = 0.1;
  const ge::bsp::app::MaterialView eye = sc::materials_view(view, 640, 480);
  CHECK(std::fabs(eye.eye[0] - 40) < 1e-3f && std::fabs(eye.eye[1] + 80) < 1e-3f &&
        std::fabs(eye.eye[2] - 20) < 1e-3f);
  CHECK(std::fabs(eye.yaw - 90) < 1e-3f);
  CHECK(std::fabs(eye.pitch + 0.1f * 57.29578f) < 1e-3f);
  CHECK(std::fabs(eye.fov_y - 73.7398f) < 1e-2f && std::fabs(eye.fov_x - 90) < 1e-2f);
  CHECK(eye.seconds == 3.5f && std::fabs(eye.near_units - 4) < 1e-4f);
}

TEST(a_frames_doors_and_lifts_stand_where_its_entities_have_them) {
  sc::WorldModels models;
  // The list: nothing, the map, a figure's model, then inline models 1, 2 and 3 of the map's 5.
  models.brush_of = {0, 0, 0, 1, 2, 3};
  models.brushes = 6;
  std::vector<sc::Placed> frame(4);
  frame[0].modelindex = 5;  // a lift, risen and turned
  frame[0].origin = {8, -16, 96};
  frame[0].angles = {10, 90, -5};
  frame[1].modelindex = 2;  // no brush model: a figure
  frame[2].modelindex = 3;  // a door where the map built it
  frame[3].modelindex = 9;  // past the list
  // Where the map built each: 4 and 5 are in no entry of the list yet.
  std::vector<ge::bsp::app::PlacedModel> rest(5);
  for (uint32_t n = 0; n < 5; ++n) rest[n].model = n + 1, rest[n].origin[2] = float(n + 1);
  std::vector<ge::bsp::app::PlacedModel> out(7);  // what the frame before left is dropped
  sc::place_brush_models(models, frame, rest, out);
  // Inline model 2 is listed and in no entity: not drawn. 4 and 5 are not listed: at rest.
  CHECK(out.size() == 4);
  if (out.size() != 4) return;
  CHECK(out[0].model == 3 && out[1].model == 1);  // the entities' order, not the models'
  CHECK(out[0].origin[0] == 8 && out[0].origin[1] == -16 && out[0].origin[2] == 96);
  CHECK(out[0].pitch == 10 && out[0].yaw == 90 && out[0].roll == -5);
  CHECK(out[1].origin[0] == 0 && out[1].origin[2] == 0 && out[1].yaw == 0);
  CHECK(out[2].model == 4 && out[2].origin[2] == 4 && out[3].model == 5);
  // A frame that holds none of them draws none the list names.
  sc::place_brush_models(models, {}, rest, out);
  CHECK(out.size() == 2 && out[0].model == 4);
  sc::place_brush_models(models, {}, {}, out);
  CHECK(out.empty());
  // The modern look's movers the same: 1 and 3 by their entities, 2 gone, 4 and 5 at rest.
  std::vector<ge::bsp::app::Mover> movers;
  sc::place_brushes(models, frame, rest, true, 0, movers);
  CHECK(movers.size() == 5);
  if (movers.size() != 5) return;
  CHECK(!movers[0].hidden && movers[1].hidden && !movers[2].hidden && !movers[3].hidden);
  CHECK(std::fabs(movers[2].offset[1] - 96 * ge::bsp::kUnitM) < 1e-6);
  CHECK(std::fabs(movers[4].offset[1] - 5 * ge::bsp::kUnitM) < 1e-6);
  // The map alone: every one where the map built it.
  sc::place_brushes(models, {}, rest, false, 0, movers);
  for (const ge::bsp::app::Mover& mv : movers) CHECK(!mv.hidden);
}

TEST(quake_iii_arenas_light_settings_make_the_look_a_map_is_read_with) {
  ge::classic::Q3FxSwitches on;
  // The defaults are the look every map has been read with.
  ge::bsp::app::MaterialLook look = sc::q3_material_look(on);
  const ge::bsp::app::MaterialLook plain;
  CHECK(look.light_bits == plain.light_bits && look.display_bits == plain.display_bits);
  CHECK(look.light_scale == plain.light_scale && look.patch_detail == plain.patch_detail);
  CHECK(look.picture_gamma == 1);
  on.picture_gamma = 1.3f;
  CHECK(sc::q3_material_look(on).picture_gamma == 1.3f);
  // Nothing past white on the screen: the map's two bits go into its light, white is white.
  on.bright_bits = 0;
  look = sc::q3_material_look(on);
  CHECK(look.display_bits == 0 && look.light_bits == 2 && look.light_scale == 1.0f);
  // The screen takes two bits at most, and the light never shifts down.
  on.bright_bits = 5;
  on.map_bright_bits = 1;
  on.curve_error = -1;
  look = sc::q3_material_look(on);
  CHECK(look.display_bits == 2 && look.light_bits == 0 && look.light_scale == 0.25f);
  CHECK(look.patch_detail == -1);
  CHECK(!look.vertex_light && look.detail_stages);
  on.vertex_light = true, on.detail_stages = false;  // r_vertexLight 1, r_detailtextures 0
  look = sc::q3_material_look(on);
  CHECK(look.vertex_light && !look.detail_stages);
  on.ambient_scale = 0, on.directed_scale = 2, on.lod_scale = 1, on.lod_bias = -1;
  look = sc::q3_material_look(on);
  CHECK(look.ambient_scale == 0 && look.directed_scale == 2);
  CHECK(look.lod_scale == 1 && look.lod_bias == -1);
}

// A blast's light in the modern look reaches as far as the game says it does and adds as much again
// of the wall's own light; cut to half its reach, a rocket left the floor under it dark.
TEST(a_blast_lights_the_room_out_to_its_whole_reach_in_the_modern_look) {
  ge::bsp::app::MovingLight blast;
  blast.radius = 300;
  blast.colour[0] = 1, blast.colour[1] = 0.75f, blast.colour[2] = 0;
  const ge::bsp::app::DynamicLight lit = sc::things_light(blast);
  CHECK(lit.radius == 300 * br::kUnitM);
  CHECK(lit.of_wall && lit.boost * 0.2 == 1);  // r_fx_lights stands at 0.2
  CHECK(lit.colour[0] == 1 && lit.colour[1] == 0.75 && lit.colour[2] == 0);
}

// A light that takes light away, such as a spirit's gloom, never lights the room in the modern
// look: its colour is what it takes, and added it made the dark place glow. It darkens instead.
TEST(a_gloom_never_lights_the_room_in_the_modern_look) {
  ge::bsp::app::MovingLight frame[3];
  frame[0].radius = 200, frame[0].darkens = true;
  frame[1].radius = 300;
  frame[2].radius = 0;  // a light that reaches nothing
  std::vector<ge::bsp::app::DynamicLight> lit(5);
  std::vector<ge::bsp::app::DarkLight> dark(5);
  frame[0].colour[0] = 0.5f;
  sc::things_lit(frame, lit, dark);
  CHECK(lit.size() == 1);
  CHECK(lit[0].radius == 300 * br::kUnitM);
  CHECK(dark.size() == 1);
  CHECK(dark[0].radius == 200 * br::kUnitM && dark[0].takes[0] == 0.5);
  CHECK(dark[0].fall == ge::bsp::app::DarkFall::pool);
}

// A moment's light of a negative colour (Ground Zero's tracker) is taken out of those added and
// darkens by as much; with none about, the lights are handed on untouched.
TEST(a_light_below_nothing_darkens_in_the_modern_look) {
  namespace ba = ge::bsp::app;
  std::vector<ba::DynamicLight> lights(3), left;
  std::vector<ba::DarkLight> dark;
  for (int k = 0; k < 3; ++k) lights[0].colour[k] = lights[1].colour[k] = lights[2].colour[k] = 1;
  CHECK(sc::part_dark(lights, 1, left, dark).data() == lights.data() && dark.empty());
  for (double& c : lights[1].colour) c = -1.5;
  lights[1].radius = 4;
  CHECK(sc::part_dark(lights, 1, left, dark).size() == 2);
  CHECK(dark.size() == 1 && dark[0].takes[2] == 1.5 * shooters_edge::effects::kDarkHold &&
        dark[0].radius == 4);
  CHECK(dark[0].fall == ba::DarkFall::straight);
  dark.clear();
  CHECK(sc::part_dark(lights, 0, left, dark).size() == 2 && dark.empty());  // r_dynamic 0
}

// A frame draws the nearest four, none far past its reach and none that takes nothing.
TEST(the_nearest_dark_lights_are_drawn) {
  namespace ba = ge::bsp::app;
  std::vector<ba::DarkLight> all(8);
  for (size_t i = 0; i < all.size(); ++i) all[i].pos[0] = 30 - 3.0 * double(i);
  all[6].takes[0] = all[6].takes[1] = all[6].takes[2] = 0;
  all[7].pos[0] = 500;
  const double eye[3] = {0, 0, 0};
  const std::vector<ba::DarkLight> kept = ba::nearest_dark(all, eye);
  CHECK(kept.size() == size_t(ba::kDarkLights));
  CHECK(kept[0].pos[0] == 15 && kept[3].pos[0] == 24);
}
