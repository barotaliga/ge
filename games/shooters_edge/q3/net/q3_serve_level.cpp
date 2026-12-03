// ge:summary A served Quake III Arena level read out of a map file: the reader and the start
// ge:keywords q3 serve level map-file bsp real-map collision entity-text visibility
// ge:skill net shooter brush
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/q3/net/q3_serve_level.hpp"

#include "brush/read.hpp"
#include "shooters_edge/q3/server/q3_brush_collide.hpp"

namespace shooters_edge::net {

namespace br = ge::brush;

bool q3_serve_read_level(std::span<const uint8_t> bytes, std::string_view name, Q3ServeLevel& out,
                         std::string& error) {
  out = {};
  std::string why;
  if (!br::read_bsp(bytes, &out.map, &why)) {
    error = "The map \"" + std::string(name) + "\" could not be read: " + why;
    return false;
  }
  if (out.map.family != br::Family::v46) {
    error = "The map \"" + std::string(name) + "\" is not a Quake III Arena map.";
    return false;
  }
  out.name = std::string(name);
  out.tracer = std::make_unique<br::BrushTracer>(out.map, br::TraceRules::q3);
  out.collide = server::q3_brush_collide(*out.tracer);
  return true;
}

bool q3_serve_start(Q3Serve& serve, const Q3ServeLevel& level) {
  return q3_serve_level(serve, level.name, level.map.entity_text, level.collide, &level.map);
}

}  // namespace shooters_edge::net
