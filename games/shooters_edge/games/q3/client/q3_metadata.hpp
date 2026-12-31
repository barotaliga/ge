// QUAKE III ARENA'S RECORDINGS READ INTO METADATA (client/demos/demo_metadata.hpp): `.dm_68` and
// its neighbours, one player's.
//
// - WHO DIED BY WHAT the game tells everyone as an event, so nothing is read off its lines.
// - THE SCORES are the list the server sends when it is asked and when a level ends; between them
//   the recorder's own are known, and the two sides' in a team game.
// - A MATCH begins when its warmup does not run (or is over), and ends with the closing screen.
// - THE SERVER'S SETTINGS are all in the recording. The day is the replay file's, or as a guess the
//   file's name's.
//
// ge:summary Quake III Arena's recordings read into demo metadata
// ge:keywords quake3 demo-metadata dm_68 dm_66 dm_67 obituary-event scores warmup game-type
// ge:keywords tournament captures bots handicap colour-codes
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_games_test.cpp
#pragma once

#include <memory>
#include <string_view>

#include "replay/metadata_index.hpp"

namespace shooters_edge::client {

class DemoWords;
struct Demo;

std::unique_ptr<DemoWords> q3_metadata_words(const Demo& d, std::string_view name);

extern const ge::replay::metadata::DemoReader kQ3MetadataReader;

}  // namespace shooters_edge::client
