// Our own things in Quake III Arena's window (q3/client/q3_own_items.hpp): each read by its name as
// one surface of ours, in a material that joins the read's scene, held, lying or as an item.
//
// ge:summary Tests our own things as Quake III's: by name, one surface, a material
// ge:keywords test q3 own-items q3_read_own_thing cr_items se things-frame material stage
// ge:skill render shooter testing
#include <cstdint>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/q3/client/q3_own_items.hpp"
#include "shooters_edge_q3_stage.hpp"

namespace cl = ge::classic;
namespace sc = shooters_edge::client;

namespace {

const cl::OwnItems* vitals() {
  std::string error;
  const cl::OwnItems* s = cl::own_items("vitals", &error);
  CHECK_MSG(s != nullptr, error);
  return s;
}

}  // namespace

// Ours by name, as the rules' `sv_wear se` names them: a weapon carried has its grip at the
// origin, the same one lying rests on the floor, and an ammunition box is an item.
TEST(ours_are_read_by_name_carried_lying_and_as_items) {
  q3_stage::Stage st;
  CHECK(st.open());
  std::string error;
  sc::ThingsRead r = st.read();
  r.own_items = vitals();
  r.own_weapons = cl::own_weapons(&error);
  CHECK_MSG(r.own_weapons != nullptr, error);
  const auto read = [&](const char* name, sc::Q3OwnPlace place) {
    sc::Q3Thing t;
    CHECK_MSG(sc::q3_read_own_thing(r, name, place, t), std::string(name));
    CHECK_MSG(t.model.levels.size() == 1 && t.model.levels[0].surfaces.size() == 1,
              std::string(name));
    const ge::morph::Model& m = t.model.levels[0];
    CHECK_MSG(m.frames[0].packed_normals.size() == m.vertex_count(), std::string(name));
    // Its material knows what it is made of, for a look that lights it as that.
    CHECK_MSG(r.scene->materials[t.look.rows[0][0]].surface >= 0, std::string(name));
    return m;
  };
  for (const char* gun :
       {"double_shotgun", "grenade_launcher", "rocket_launcher", "lightning_gun"}) {
    const ge::morph::Model held = read(gun, sc::Q3OwnPlace::held);
    const ge::morph::Model lying = read(gun, sc::Q3OwnPlace::weapon);
    CHECK_MSG(held.vertex_count() == lying.vertex_count(), std::string(gun));
  }
  for (const char* item :
       {"armour_shard", "armour_light", "armour_medium", "health_shard", "health_medium",
        "health_large", "health_mega", "shells_small", "rockets_small", "cells_small"})
    read(item, sc::Q3OwnPlace::item);
  for (const char* shot : {"shot_rocket", "shot_bomb", "shot_grenade", "shot_nail", "shot_spike"})
    read(shot, sc::Q3OwnPlace::shot);
  sc::Q3Thing t;
  CHECK(!sc::q3_read_own_thing(r, "crossbow", sc::Q3OwnPlace::held, t));
  r.own_items = nullptr;
  CHECK(!sc::q3_read_own_thing(r, "health_mega", sc::Q3OwnPlace::item, t));  // the game's own
}
