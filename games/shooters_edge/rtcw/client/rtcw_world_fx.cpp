// RETURN TO CASTLE WOLFENSTEIN'S ROW IN THE WORLD'S EFFECTS (client/world_fx.hpp's FxModule): the
// game draws its own characters and things; every other effect answers "not its own".
//
// ge:summary The effects' row of Return to Castle Wolfenstein: its things' maker
// ge:keywords rtcw return-to-castle-wolfenstein fx-module make_things world-fx client
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/rtcw/client/gpu_rtcw_things.hpp"

namespace shooters_edge::client {

extern const FxModule rtcw_fx_module;
const FxModule rtcw_fx_module = [] {
  FxModule row = no_fx();
  row.id = "rtcw";
  row.make_things = &make_rtcw_things;
  return row;
}();

}  // namespace shooters_edge::client
