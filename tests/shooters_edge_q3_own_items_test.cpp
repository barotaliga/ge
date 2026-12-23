// Our own armour and health in Quake III Arena's window (q3/client/q3_own_items.hpp): each of the
// game's armour and health files read as one surface of ours, in a material that joins the read's
// scene, and drawn by the item's place in the list as the game's own would be.
//
// ge:summary Tests our own items as Quake III's things: every file, one surface, a material
// ge:keywords test q3 own-items q3_read_own_item r_item_models vitals things-frame material stage
// ge:skill render shooter testing
#include <cstdint>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/own_items.hpp"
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

TEST(each_of_the_games_files_is_one_surface_of_ours) {
  q3_stage::Stage st;
  CHECK(st.open());
  sc::ThingsRead r = st.read();
  r.own_items = vitals();
  int seen = 0;
  for (const cl::OwnItemRow& row : cl::own_item_rows()) {
    if (!row.path.ends_with(".md3")) continue;
    sc::Q3Thing t;
    CHECK_MSG(sc::q3_read_own_item(r, row.path, 0, t), std::string(row.path));
    CHECK_MSG(t.model.levels.size() == 1 && t.model.levels[0].surfaces.size() == 1,
              std::string(row.path));
    const ge::morph::Model& m = t.model.levels[0];
    CHECK_MSG(m.frames[0].packed_normals.size() == m.vertex_count(), std::string(row.path));
    // Its material knows what it is made of, for a look that lights it as that.
    CHECK_MSG(r.scene->materials[t.look.rows[0][0]].surface >= 0, std::string(row.path));
    seen++;
  }
  CHECK(seen == 7);
}

TEST(the_games_own_are_read_without_a_set_and_for_any_other_file) {
  q3_stage::Stage st;
  CHECK(st.open());
  sc::ThingsRead r = st.read();
  sc::Q3Thing t;
  CHECK(!sc::q3_read_own_item(r, "models/powerups/armor/shard.md3", 0, t));
  r.own_items = vitals();
  CHECK(!sc::q3_read_own_item(r, "models/powerups/instant/quad.md3", 0, t));
  CHECK(t.model.levels.empty());
}
