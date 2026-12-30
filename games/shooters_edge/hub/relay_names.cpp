// ge:summary The QuakeWorld relays' recording names read into mode, sides, map and date for the hub
// ge:keywords hub relay-demos mvd demo-name sides map date
// ge:skill net
// ge:test tests/shooters_edge_hub_relay_names_test.cpp
#include "shooters_edge/hub/relay_names.hpp"

#include <utility>

#include "shooters_edge/classic/content/recording_name.hpp"

namespace shooters_edge::hub {

bool relay_demo_name(std::string_view name, ge::hub::RelayDemoRow& out) {
  // Only QuakeWorld's community has such relays, and their recordings are multiview ones.
  if (name.find(".mvd") != std::string_view::npos && name.find(".mvd2") == std::string_view::npos)
    out.game = "q1";
  ge::classic::RecordingNameParts p;
  if (!ge::classic::read_relay_name(name, p)) return false;
  out.mode = std::move(p.mode);
  out.map = std::move(p.map);
  out.sides = std::move(p.sides);
  out.time_s = p.time_s;
  return true;
}

}  // namespace shooters_edge::hub
