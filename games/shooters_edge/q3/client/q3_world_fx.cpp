// Quake III Arena's row of the effects' module table (shooters_edge/client/world_fx.hpp's
// FxModule): no effect of the shared loop is its own (its frame's effects come sorted in its
// scene, q3_scene.hpp), and what it stands in a map drawn by its materials is q3_things.hpp's.
//
// ge:summary Quake III's effects module row: its things in the classic picture, no loop effects
// ge:keywords q3 fx-module q3_fx_module make_things world-things module-table q3_shared_fx
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/q3/client/q3_things.hpp"

namespace shooters_edge::client {

extern const FxModule q3_fx_module;
const FxModule q3_fx_module = [] {
  FxModule row = no_fx();  // every effect answers "not its own"
  row.id = "q3";
  row.make_things = &make_q3_things;
  row.shots_enhanced_only = true;  // its rockets and blasts are its drawer's in the classic look
  row.flash_case = &q3_flash_case;
  row.gibs_its_dead = true;  // its bodies gib by its own rules
  row.own_hand_fires = q3_hand_fires();
  row.own_arrivals = true;  // its teleport flash, unless r_warps draws the shared warp
  return row;
}();

Q3SharedFx q3_shared_fx(const ge::classic::look::Picture* picture, bool classic) {
  Q3SharedFx out;
  if (picture == nullptr || classic) return out;
  const FxSwitches on = fx_switches(*picture);  // all off in the classic look
  out.trails = on.trails;
  out.explosions = on.explosions;
  out.scorches = on.explosions && on.decals;
  out.hits = on.hits;
  out.holes = on.hits && on.decals;
  out.blood = on.blood;
  out.shells = on.shells;
  out.muzzles = on.muzzles;
  out.warps = on.warps;
  return out;
}

}  // namespace shooters_edge::client
