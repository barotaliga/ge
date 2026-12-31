// QUAKEWORLD'S RECORDINGS READ INTO METADATA (client/demos/demo_metadata.hpp): `.mvd` and `.qwd` of
// every age, with voice or without. What its servers and mods say of a match, from the plainest to
// KTX:
//
// - ITS BEGINNING: `//ktx matchstart`, "The match has begun!" (or the duel), the `status` setting
//   going to the minutes left. Before it, with the setting at Standby or Countdown, no match runs.
// - ITS END: "The match is over", the intermission; the setting back at Standby with neither said
//   is a match broken off.
// - THE DAY: the `matchdate:` or `matchkey:` line, the `epoch` setting, the hidden statistics;
//   else, as a guess, the server's name for its own recording, or the file's.
// - THE FIGURES, the better first: the statistics hidden in the file (ktx_stats.hpp), the tables
//   printed at the end (qw_tables.hpp), what is counted off the frag messages and, in a multiview
//   recording, off every player's health.
//
// ge:summary QuakeWorld's recordings read into demo metadata: match signals, day, mod, server
// ge:keywords quakeworld demo-metadata qwd mvd qwz status standby countdown matchdate
// ge:keywords matchkey epoch
// ge:keywords serverinfo ktxver kmod recorder
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "replay/metadata_index.hpp"

namespace shooters_edge::client {

class DemoWords;

// QuakeWorld's words (`ClientModule::metadata_words`); `name`: the file's.
std::unique_ptr<DemoWords> qw_metadata_words(std::string_view name);

extern const ge::replay::metadata::DemoReader kQwMetadataReader;

// Puts `demo`'s description inside `file`, a .qwd, in a record after its closing message
// (client/demos/demo_embed.hpp). False with a line, and `file` as it was.
bool qw_metadata_embed(std::vector<uint8_t>& file, std::string_view name,
                       const ge::replay::metadata::Demo& demo, std::string& error);

}  // namespace shooters_edge::client
