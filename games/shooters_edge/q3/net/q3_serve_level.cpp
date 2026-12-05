// ge:summary A served Quake III Arena level read out of a map file: the start
// ge:keywords q3 serve level map-file bsp real-map collision entity-text visibility
// ge:skill net shooter brush
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/q3/net/q3_serve_level.hpp"

namespace shooters_edge::net {

bool q3_serve_start(Q3Serve& serve, const Q3ServeLevel& level) {
  return q3_serve_level(serve, level.name, level.map.entity_text, level.collide, &level.map);
}

}  // namespace shooters_edge::net
