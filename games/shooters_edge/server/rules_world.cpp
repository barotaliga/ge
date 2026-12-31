// The rules' world every runner shares (rules_world.hpp): a static entity's row, and the loop's
// pool rewritten from the rows of rules that keep their own world.
//
// ge:summary The rules' world: a static entity's row, the loop's pool from the rules' rows
// ge:keywords rules-world world_static pool_from_rows static-entity edict-pool
// ge:skill quakec shooter
// ge:test tests/shooters_edge_rules_world_test.cpp
#include "shooters_edge/server/rules_world.hpp"

#include <algorithm>

#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {

WorldStatic world_static(const StaticEntity& st) {
  WorldStatic w{st.modelindex,
                static_cast<int>(st.frame),
                static_cast<int>(st.colormap),
                static_cast<int>(st.skin),
                st.origin,
                st.angles,
                st.extras.has_alpha ? st.extras.alpha : 1.0f};
  if (st.extras.has_colormod)
    for (int i = 0; i < 3; i++) w.colormod[i] = st.extras.colormod[i];
  w.scale = st.scale;
  return w;
}

void pool_from_rows(const RulesWorld& w, sh::Server& sv) {
  const size_t rows = std::min(w.entities.size(), sv.edicts.size());
  sv.num_edicts = static_cast<int>(rows);
  for (size_t i = 0; i < rows; i++) {
    const WorldEntity& row = w.entities[i];
    sh::Edict& e = sv.edicts[i];
    // Free on both sides and standing where it stood (most of a map's rows): nothing to mirror. At
    // the world's origin, where a slot never mirrored stands too, the model tells them apart.
    if (row.free && e.free && row.origin.x == e.origin.x && row.origin.y == e.origin.y &&
        row.origin.z == e.origin.z &&
        (row.origin.x != 0 || row.origin.y != 0 || row.origin.z != 0 ||
         row.modelindex == e.modelindex))
      continue;
    e.free = row.free;
    e.origin = row.origin;
    e.velocity = row.velocity;
    e.angles = row.angles;
    e.v_angle = row.view_angles;
    e.mins = row.mins;
    e.maxs = row.maxs;
    e.size = row.maxs - row.mins;
    e.absmin = row.absmin;
    e.absmax = row.absmax;
    e.flags = row.flags;
    e.waterlevel = row.waterlevel;
    e.watertype = row.watertype;
    e.health = row.health;
    e.modelindex = row.modelindex;
    e.solid = sh::kSolidNot;
  }
}

}  // namespace shooters_edge::server
