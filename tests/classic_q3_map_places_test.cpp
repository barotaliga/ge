// games/shooters_edge/classic/app/q3_map_places.hpp: an entity that names a brush model of its own
// stands it at its origin (the world and a model the map does not hold are passed over); a portal
// surface with no target mirrors; one with a target shows its camera, aimed at the camera's own
// target or by its angle, with its roll and its spin by its flags.
//
// ge:summary Tests for a 46 map's brush models and portal cameras at rest
// ge:keywords test classic q3 map-places q3_rest_models q3_rest_portals portal camera
// ge:keywords material-swap q3_swap_targets q3_read_swaps q3_swap_rows q3_swap_sources
// ge:skill classic testing
#include <cmath>
#include <vector>

#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "check.hpp"
#include "shooters_edge/classic/app/q3_map_places.hpp"

namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace app = ge::classic::app;

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

}  // namespace

TEST(a_brush_model_stands_at_its_entitys_origin) {
  br::Map map;
  map.models.resize(3);
  map.entities = {entity({{"classname", "worldspawn"}}),
                  entity({{"classname", "func_door"}, {"model", "*2"}, {"origin", "8 -16 24"}}),
                  entity({{"classname", "func_plat"}, {"model", "*1"}}),
                  entity({{"classname", "func_door"}, {"model", "*7"}}),  // not in the map
                  entity({{"classname", "misc_model"}, {"model", "models/x.md3"}})};
  const std::vector<ba::PlacedModel> placed = app::q3_rest_models(map);
  CHECK(placed.size() == 2);
  if (placed.size() != 2) return;
  CHECK(placed[0].model == 2 && placed[0].origin[0] == 8 && placed[0].origin[1] == -16 &&
        placed[0].origin[2] == 24);
  CHECK(placed[1].model == 1 && placed[1].origin[0] == 0 && placed[1].origin[2] == 0);
}

TEST(a_portal_surface_mirrors_or_shows_its_camera) {
  br::Map map;
  map.entities = {
      entity({{"classname", "misc_portal_surface"}, {"origin", "1 2 3"}}),
      entity({{"classname", "misc_portal_surface"}, {"origin", "10 0 0"}, {"target", "cam"}}),
      entity({{"classname", "misc_portal_camera"},
              {"targetname", "cam"},
              {"origin", "100 200 300"},
              {"target", "aim"},
              {"spawnflags", "1"},
              {"roll", "90"}}),
      entity({{"classname", "target_position"}, {"targetname", "aim"}, {"origin", "100 200 0"}}),
      entity({{"classname", "misc_portal_surface"}, {"origin", "20 0 0"}, {"target", "up"}}),
      entity({{"classname", "misc_portal_camera"},
              {"targetname", "up"},
              {"angle", "-1"},
              {"spawnflags", "4"}})};
  const std::vector<ba::PortalPlace> places = app::q3_rest_portals(map);
  CHECK(places.size() == 3);
  if (places.size() != 3) return;
  CHECK(places[0].mirror && places[0].origin[0] == 1 && places[0].origin[2] == 3);
  // The second looks straight down at its target, rolled a quarter turn, spinning slowly.
  CHECK(!places[1].mirror && places[1].camera[0] == 100 && places[1].camera[2] == 300);
  CHECK(std::fabs(places[1].look[2] + 1) < 1e-3f);
  CHECK(places[1].roll == 90 && places[1].spin == 25 && places[1].turn == ba::PortalTurn::spin);
  // The third looks straight up and holds still.
  CHECK(!places[2].mirror && std::fabs(places[2].look[2] - 1) < 1e-3f);
  CHECK(places[2].turn == ba::PortalTurn::still && places[2].spin == 0);
}

TEST(swap_targets_are_the_entities_new_names_and_team_pictures_on_team_textures) {
  br::Map map;
  map.entities = {entity({{"classname", "func_button"}, {"targetShaderNewName", "Gold/Wall.TGA"}}),
                  entity({{"classname", "func_door"}, {"targetshadernewname", "gold/wall"}})};
  const std::vector<std::string> team = {"team_icon/pagans_red", "team_icon/the fallen_blue"};
  std::vector<std::string> got = app::q3_swap_targets(map, team);
  CHECK(got.size() == 1 && got[0] == "gold/wall");  // once, lower case, no extension
  map.textures.resize(1);
  map.textures[0].name = "textures/ctf2/RedTeam01";
  got = app::q3_swap_targets(map, team);
  CHECK(got.size() == 3 && got[1] == "team_icon/pagans_red" &&
        got[2] == "team_icon/the fallen_blue");
}

TEST(swap_sources_are_the_textures_entities_name_and_the_team_textures) {
  br::Map map;
  map.entities = {entity({{"classname", "trigger_multiple"},
                          {"targetShaderName", "Proto2/RedLight_Off.tga"},
                          {"targetShaderNewName", "proto2/redlight_on"}})};
  map.textures.resize(4);
  map.textures[0].name = "proto2/wall";
  map.textures[1].name = "proto2/redlight_off";
  map.textures[2].name = "textures/ctf2/BlueTeam02";
  map.textures[3].name = "proto2/redlight_on";
  CHECK(app::q3_swap_sources(map) == (std::vector<uint32_t>{1, 2}));
}

TEST(the_servers_swap_text_is_read_piece_by_piece) {
  const std::vector<app::Q3MaterialSwap> got =
      app::q3_read_swaps("textures/a/b=Team_icon/The Fallen_red.tga:12.5@broken@=x:1@c/d=e/f:0@");
  CHECK(got.size() == 2);
  if (got.size() != 2) return;
  CHECK(got[0].from == "textures/a/b" && got[0].to == "team_icon/the fallen_red" &&
        got[0].since == 12.5f);
  CHECK(got[1].from == "c/d" && got[1].to == "e/f" && got[1].since == 0);
  CHECK(app::q3_read_swaps("").empty());
}

TEST(a_swap_becomes_rows_of_the_scene_only_when_its_target_is_held) {
  ba::MaterialScene scene;
  scene.materials.resize(4);
  scene.materials[0].material.name = "wall/red";
  scene.materials[1].material.name = "floor";
  scene.materials[2].material.name = "wall/red";  // a second row of the same name
  scene.materials[3].material.name = "wall/blue";
  scene.entity_materials = {{"Team_icon/Pagans_red", 1}};
  const std::vector<app::Q3MaterialSwap> swaps = {
      {"wall/red", "team_icon/pagans_red", 3}, {"floor", "wall/blue", 0}, {"floor", "not/held", 0}};
  const std::vector<ba::MaterialSwap> rows = app::q3_swap_rows(scene, swaps);
  CHECK(rows.size() == 3);
  if (rows.size() != 3) return;
  CHECK(rows[0].from == 0 && rows[0].to == 1 && rows[0].clock_from == 3);
  CHECK(rows[1].from == 2 && rows[1].to == 1);
  CHECK(rows[2].from == 1 && rows[2].to == 3);
}
