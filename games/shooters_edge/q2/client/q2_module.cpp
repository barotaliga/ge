// QUAKE II'S ROW of the client's game module table (client/client_module.hpp): its answers for
// the shared client.
//
// ge:summary Quake II's row of the client's game module table
// ge:keywords q2 client-module module-table q2_client_module
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/q2/client/q2_look.hpp"
#include "shooters_edge/q2/client/q2_shells.hpp"
#include "shooters_edge/q2/server/q2_mvd2.hpp"

namespace shooters_edge::client {

namespace {

// A multiview recording (.mvd2): the lowest playing player's view, the recording kept to follow
// another.
int demo_unwrap(std::vector<uint8_t>& bytes, Demo& out, std::string& error) {
  if (!server::is_mvd2(bytes)) return 0;
  std::vector<uint8_t> view;
  if (!mvd2_view(bytes, -1, view, error, true)) {
    error = "the multiview recording does not open: " + error;
    return -1;
  }
  out.multiview_source = std::move(bytes);
  bytes = std::move(view);
  return 1;
}

bool demo_begin(std::span<const uint8_t> bytes, Demo& out) {
  if (!is_q2_demo(bytes)) return false;
  q2_stream_begin(out);
  return true;
}

}  // namespace

extern const ClientModule q2_client_module;
const ClientModule q2_client_module{
    .id = "q2",
    .flash_ejection = &q2_flash_ejection,
    .demo_unwrap = &demo_unwrap,
    .demo_begin = &demo_begin,
    .demo_next = &next_q2,
    .demo_follow = &mvd2_follow,
    .effects_missile = &q2_missile,
};

}  // namespace shooters_edge::client
