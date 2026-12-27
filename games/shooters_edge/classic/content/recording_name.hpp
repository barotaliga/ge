// WHAT A RECORDING'S FILE NAME SAYS OF ITS MATCH, for a recording known by its name alone (on a
// site that has not been fetched from). Two shapes are read:
//
// - THE COMMUNITY RELAYS': `<mode>_<sides>[<map>]<date>-<time>` and an ending, with `_<n>` after
//   the time when a name repeats: `4on4_red_vs_blue[dm3]20261019-1608.mvd`,
//   `duel_milton_vs_bps[aerowalk]261019-2210.mvd`. A duel (`duel`, and its `midair`, `bf` and
//   `dmm4` kinds, whose word follows the first `_`) is `1on1`. The date is `yymmdd` or `yyyymmdd`,
//   read as UTC (a relay's clock may be its own zone's: the date is a guide, the list's order the
//   truth).
// - OUR OWN (replay/demo_name.hpp's templates as they come): `2026-10-19_red_vs_blue_dm3_4on4` and
//   an ending, `_pov-<player>` or `_multiview` after it or not.
//
// A name of neither shape is false and leaves `out` alone.
//
// ge:summary A recording's file name read into its mode, sides, map and date
// ge:keywords demo-name mvd duel 4on4 sides map date relay recordings facts_from_name file-name
// ge:skill replay
// ge:test tests/shooters_edge_hub_relay_names_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "replay/library_rows.hpp"

namespace ge::classic {

struct RecordingNameParts {
  std::string mode, map, pov;
  std::vector<std::string> sides;  // the teams or the players; one where they are not two
  int64_t time_s = 0;              // Unix seconds, 0 not told
};
// The first shape alone.
bool read_relay_name(std::string_view name, RecordingNameParts& out);

bool facts_from_name(std::string_view name, ge::replay::RecordingFacts& out);

}  // namespace ge::classic
