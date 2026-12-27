// THE RELAYS' RECORDINGS BY NAME (engine/hub/relay_demos.hpp): the QuakeWorld community's relays
// name each match they record by its mode, sides, map and date, `4on4_red_vs_blue[dm3]
// 20261019-1608.mvd` (classic/content/recording_name.hpp reads it), put into the hub's words here.
// A name of another shape is false: the hub lists it by its name alone.
//
// ge:summary The QuakeWorld relays' recording names read into mode, sides, map and date for the hub
// ge:keywords hub relay-demos mvd demo-name duel 4on4 sides map date qtv recordings
// ge:skill net
// ge:test tests/shooters_edge_hub_relay_names_test.cpp
#pragma once

#include <string_view>

#include "hub/relay_demos.hpp"

namespace shooters_edge::hub {

bool relay_demo_name(std::string_view name, ge::hub::RelayDemoRow& out);

}  // namespace shooters_edge::hub
