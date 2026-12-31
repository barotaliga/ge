// QUAKE II'S RECORDINGS (client/listen/listen_record.cpp asks through Quake II's row of the
// client's module table, client_module.hpp): the listen game under its rules kept in its own
// format, the player's view alone (`.dm2`) or, with company (coop on, or a companion seated), every
// player's view as its multiview recording (`.mvd2`), so a viewer follows any of them. A companion
// seated while the player's view alone is recorded ends that level's entry and starts a multiview
// one. And its `record [-z] [-e] [-s] <name>` on a joined server in its own words, and a
// recording's size as it says it.
//
// ge:summary Quake II's recordings: the listen game as .dm2 or .mvd2, its record command's words
// ge:keywords q2 record dm2 mvd2 multiview q2-coop-record companions-recorded q2_demo_size
// ge:keywords q2_listen_recording q2_joined_record game-recording client-module
// ge:skill shooter replay
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "console/console.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"

namespace shooters_edge::client {

// The listen game's recording when Quake II's rules play `l` (the map's place names `places`
// stuffed into its signon; null: none), begun now; null under other rules.
std::unique_ptr<GameRecording> q2_listen_recording(const Listen& l,
                                                   const ge::shooter::Locs* places);

// Quake II's `record [-z] [-e] [-s] <name>` on a joined server: the name gets `.dm2` (and `.gz`
// with -z, the file then written through gzip); a recording already going is left as it is.
void q2_joined_record(ge::console::Console& c, const ge::console::Args& a, JoinedRecord& j);

// A recording's size in Quake II's words: "1.2 MB", "345 kB", "12 bytes" (decimal units).
std::string q2_demo_size(int64_t bytes);

}  // namespace shooters_edge::client
