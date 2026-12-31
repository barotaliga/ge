// Our own things in Quake III Arena's window (games/q3/client/q3_own_items.hpp): each read by its
// name as one surface of ours, in a material that joins the read's scene, held, lying or as an
// item; and Quake's boxes, small maps, as one surface stood on their middle.
//
// ge:summary Tests our own things as Quake III's: by name, one surface, a material; Quake's boxes
// ge:keywords test q3 own-items q3_read_own_thing cr_items se things-frame material stage
// ge:keywords item-box q3_read_any_thing
// ge:skill render shooter testing
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/games/q3/client/q3_own_items.hpp"
#include "shooters_edge/games/q3/client/q3_worn_things.hpp"
#include "shooters_edge_q3_stage.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace cl = ge::classic;
namespace sc = shooters_edge::client;

namespace {

const cl::OwnItems* vitals() {
  std::string error;
  const cl::OwnItems* s = cl::own_items("se", &error);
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
    // Whole near by, and two coarser levels for where it is small.
    CHECK_MSG(t.model.levels.size() == 3 && t.model.levels[0].surfaces.size() == 1,
              std::string(name));
    const auto tris = [&](size_t level) { return t.model.levels[level].indices.size() / 3; };
    CHECK_MSG(tris(1) * 2 < tris(0) && tris(2) * 3 < tris(0),
              std::string(name) + ": " + std::to_string(tris(0)) + " " + std::to_string(tris(1)) +
                  " " + std::to_string(tris(2)));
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
        "health_large", "health_mega", "power_damage", "power_flight", "carry_door", "shells_small",
        "rockets_small", "cells_small"})
    read(item, sc::Q3OwnPlace::item);
  for (const char* shot : {"shot_rocket", "shot_bomb", "shot_grenade", "shot_nail", "shot_spike"})
    read(shot, sc::Q3OwnPlace::shot);
  sc::Q3Thing t;
  CHECK(!sc::q3_read_own_thing(r, "crossbow", sc::Q3OwnPlace::held, t));
  r.own_items = nullptr;
  CHECK(!sc::q3_read_own_thing(r, "health_mega", sc::Q3OwnPlace::item, t));  // the game's own
}

// Quake's health and ammunition boxes are small maps of their own: each is one surface in its
// textures' picture, stood on its middle as Quake III's items are.
TEST(a_box_that_is_a_map_is_read_as_one_surface_on_its_middle) {
  q3_stage::Stage st;
  CHECK(st.open());
  std::vector<uint8_t> box, pack;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &box, &error),
            error);
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"gfx/palette.lmp", std::vector<uint8_t>(768, 90)}, {"maps/b_box.bsp", box}};
  CHECK_MSG(ge::vfs::write_pak(files, &pack, &error), error);
  CHECK_MSG(ge::vfs::add_archive(&st.files.vfs, "/id1/pak0.pak", std::move(pack), "id1", &error),
            error);
  const sc::ThingsRead r = st.read();
  sc::Q3Thing t;
  CHECK(sc::q3_read_any_thing(r, "maps/b_box.bsp", t));
  const ge::morph::Model& m = t.model.levels[0];
  CHECK(m.surfaces.size() == 1 && m.vertex_count() > 0 && !m.indices.empty());
  const ge::morph::Frame& f = m.frames[0];
  CHECK(f.packed_normals.size() == m.vertex_count());
  CHECK(f.max[0] > 0 && std::fabs(f.min[0] + f.max[0]) < 0.01f);
  CHECK(f.max[1] > 0 && std::fabs(f.min[1] + f.max[1]) < 0.01f);
  CHECK(!sc::q3_read_any_thing(r, "maps/b_none.bsp", t));
}
