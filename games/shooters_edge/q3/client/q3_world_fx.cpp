// Quake III Arena's row of the effects' module table (shooters_edge/client/world_fx.hpp's
// FxModule): no effect of the shared loop is its own (its frame's effects come sorted in its
// scene, q3_scene.hpp), and what it stands in a map drawn by its materials is q3_things.hpp's.
//
// ge:summary Quake III's effects module row: its things in the classic picture, no loop effects
// ge:keywords q3 fx-module q3_fx_module make_things world-things module-table
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q3/client/q3_things.hpp"

namespace shooters_edge::client {

extern const FxModule q3_fx_module;
const FxModule q3_fx_module = [] {
  FxModule row = no_fx();  // every effect answers "not its own"
  row.id = "q3";
  row.make_things = &make_q3_things;
  return row;
}();

}  // namespace shooters_edge::client
