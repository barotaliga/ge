// The squad's map read from its bytes (bot/squad/squad_map.hpp).
//
// ge:summary The squad's map file read into its brush map, clip hulls and spec, without the game
// ge:keywords read_squad_map
// ge:skill bots
#include "bot/squad/squad_map.hpp"

#include <memory>

#include "brush/read.hpp"

namespace shooters_edge::net {

bool read_squad_map(std::span<const uint8_t> bytes, const std::string& name, SquadMap& out,
                    std::string& error) {
  namespace br = ge::brush;
  out = SquadMap{};
  out.name = name;
  out.file.assign(bytes.begin(), bytes.end());
  std::string why;
  if (!br::read_bsp(out.file, &out.map, &why)) {
    error = "maps/" + name + ".bsp: " + why;
    return false;
  }
  out.spec.name = name;
  out.spec.entities = out.map.entity_text;
  if (out.map.family != br::Family::v29 && out.map.family != br::Family::bsp2) {
    // Brushes, not clip hulls: the spec views the map kept in `out` (no ownership).
    out.spec.brushes = std::shared_ptr<const br::Map>(std::shared_ptr<const br::Map>{}, &out.map);
    return true;
  }
  if (!ge::shooter::bsp_world(out.map, &out.world, &why)) {
    error = "maps/" + name + ".bsp: " + why;
    return false;
  }
  out.spec.models = out.world.models;
  return true;
}

}  // namespace shooters_edge::net
