// THE RELAYS' RECORDINGS BY NAME (engine/hub/relay_demos.hpp): the QuakeWorld community's relays
// name each match they record `<mode>_<sides>[<map>]<date>-<time>` and an ending, with `_<n>`
// after the time when a name repeats: `4on4_red_vs_blue[dm3]20261019-1608.mvd`,
// `duel_milton_vs_bps[aerowalk]261019-2210.mvd`. Read into the hub's words:
//
// - THE MODE: the text before the first `_`, a duel (`duel`, and its `midair` and `bf` kinds,
//   whose word follows the first `_`) as `1on1`, else as written (`2on2`, `4on4`, `ctf`, `ffa`);
// - THE SIDES: what lies between the mode and the last `[`, split once on `_vs_`;
// - THE MAP: between the last `[` and the `]` after it;
// - THE DATE: the digits after `]`, `yymmdd` or `yyyymmdd`, `-`, then `hhmm`, read as UTC (a
//   relay's clock may be its own zone's: the date is a guide, the list's order the truth).
//
// A name that does not have that shape is false: the hub lists it by its name alone.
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
