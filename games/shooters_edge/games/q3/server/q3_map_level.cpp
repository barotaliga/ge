// ge:summary A Quake III Arena level read out of a map file: the reader
// ge:keywords q3 level map-file bsp collision q3_read_map_level
// ge:skill shooter bsp
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/games/q3/server/q3_map_level.hpp"

#include "bsp/cells.hpp"
#include "bsp/read.hpp"
#include "bsp/rule_bits.hpp"
#include "shooters_edge/classic/rtcw_map.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/server/q3_foreign_map.hpp"

namespace shooters_edge::server {

namespace br = ge::bsp;
namespace gc = ge::classic;

bool q3_read_map_level(std::span<const uint8_t> bytes, std::string_view name, Q3MapLevel& out,
                       std::string& error, bool remix, std::string_view script) {
  out = {};
  std::string why;
  if (!br::read_bsp(bytes, &out.map, &why)) {
    error = "The map \"" + std::string(name) + "\" could not be read: " + why;
    return false;
  }
  const bool wolf = out.map.family == br::Family::v46 && out.map.version == gc::kRtcwMapVersion;
  const std::string_view game = wolf                                ? "rtcw"
                                : out.map.family == br::Family::v46 ? "q3"
                                : out.map.family == br::Family::v38 ? "q2"
                                                                    : "q1";
  if (game != "q3" && remix) {
    if (out.map.brushes.empty()) br::cells_as_brushes(out.map);
    br::rule_bits(out.map, br::Family::v46);
    std::string text;
    if (std::string plain; wolf) {
      if (!gc::rtcw_map_entities({name, out.map.entity_text, script}, out.map, "q3", plain, why)) {
        error = "The map \"" + std::string(name) + "\" could not be read: " + why;
        return false;
      }
      out.map.entity_text = std::move(plain);
    }
    if (!q3_foreign_entities(out.map, game, text, why) ||
        !br::parse_entities(text, &out.map.entities, &why)) {
      error = "The map \"" + std::string(name) + "\" could not be read: " + why;
      return false;
    }
    out.map.entity_text = std::move(text);
    out.remixed = true;
  } else if (game != "q3") {
    error = "The map \"" + std::string(name) + "\" is not a Quake III Arena map.";
    return false;
  }
  out.name = std::string(name);
  out.tracer = std::make_unique<br::BrushTracer>(out.map, br::TraceRules::q3);
  out.collide = q3_brush_collide(*out.tracer);
  return true;
}

}  // namespace shooters_edge::server
