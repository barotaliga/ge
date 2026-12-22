// ge:summary A Quake III Arena level read out of a map file: the reader
// ge:keywords q3 level map-file bsp collision q3_read_map_level
// ge:skill shooter brush
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/q3/server/q3_map_level.hpp"

#include "brush/cells.hpp"
#include "brush/read.hpp"
#include "brush/rule_bits.hpp"
#include "shooters_edge/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/q3/server/q3_foreign_map.hpp"

namespace shooters_edge::server {

namespace br = ge::brush;

bool q3_read_map_level(std::span<const uint8_t> bytes, std::string_view name, Q3MapLevel& out,
                       std::string& error, bool remix) {
  out = {};
  std::string why;
  if (!br::read_bsp(bytes, &out.map, &why)) {
    error = "The map \"" + std::string(name) + "\" could not be read: " + why;
    return false;
  }
  if (out.map.family != br::Family::v46 && remix) {
    if (out.map.brushes.empty()) br::cells_as_brushes(out.map);
    br::rule_bits(out.map, br::Family::v46);
    std::string text;
    if (!q3_foreign_entities(out.map, out.map.family == br::Family::v38 ? "q2" : "q1", text, why) ||
        !br::parse_entities(text, &out.map.entities, &why)) {
      error = "The map \"" + std::string(name) + "\" could not be read: " + why;
      return false;
    }
    out.map.entity_text = std::move(text);
    out.remixed = true;
  } else if (out.map.family != br::Family::v46) {
    error = "The map \"" + std::string(name) + "\" is not a Quake III Arena map.";
    return false;
  }
  out.name = std::string(name);
  out.tracer = std::make_unique<br::BrushTracer>(out.map, br::TraceRules::q3);
  out.collide = q3_brush_collide(*out.tracer);
  return true;
}

}  // namespace shooters_edge::server
