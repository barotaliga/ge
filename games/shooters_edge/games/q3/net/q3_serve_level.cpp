// ge:summary A served Quake III Arena level read out of a map file: the start
// ge:keywords q3 serve level map-file bsp real-map collision entity-text visibility
// ge:skill net shooter bsp
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"

#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace shooters_edge::net {

bool q3_serve_start(Q3Serve& serve, const Q3ServeLevel& level) {
  level.tracer->set_rules(server::q3_trace_rules(serve.game->set));  // `sv_physics`
  serve.game->set.remixed = level.remixed;
  return q3_serve_level(serve, level.name, level.map.entity_text, level.collide, &level.map);
}

}  // namespace shooters_edge::net
