// games/shooters_edge/classic/app/q3_map_places.hpp: an entity that names a brush model of its own
// stands it at its origin (the world and a model the map does not hold are passed over); a portal
// surface with no target mirrors; one with a target shows its camera, aimed at the camera's own
// target or by its angle, with its roll and its spin by its flags.
//
// ge:summary Tests for a 46 map's brush models and portal cameras at rest
// ge:keywords test classic q3 map-places q3_rest_models q3_rest_portals portal camera
// ge:skill classic testing
#include <cmath>
#include <vector>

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
