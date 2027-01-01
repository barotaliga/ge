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

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "replay/metadata_index.hpp"

namespace shooters_edge::client {

// Its recordings' game in the standard's words, and in a replay file's header.
inline constexpr std::string_view kQ3RecordedGame = "quake3";

class DemoWords;
struct Demo;

std::unique_ptr<DemoWords> q3_metadata_words(const Demo& d, std::string_view name);

// A name without its colour codes, in the letters a person types (`ServerGame::plain_name`).
std::string q3_plain_name(std::string_view raw);

extern const ge::replay::metadata::DemoReader kQ3MetadataReader;

// Puts `demo`'s description inside `file`, a .dm_66, .dm_67 or .dm_68, after its end mark
// (client/demos/demo_embed.hpp). False with a line, and `file` as it was.
bool q3_metadata_embed(std::vector<uint8_t>& file, std::string_view name,
                       const ge::replay::metadata::Demo& demo, std::string& error);

}  // namespace shooters_edge::client
