// WHAT DEMOS SHOWS OF A RECORDING: its metadata (demo_metadata.hpp), the same the index files and
// the hub have, as the library's facts, with every name as the game writes it (its coloured
// letters kept). Of several matches the last that was played out is shown.
//
// A RECORDING THAT DESCRIBES ITSELF (engine/replay/metadata_own.hpp) is listed by its last bytes
// alone; any other is read to its end once. The library keeps the answer until the file changes.
//
// ge:summary A recording's metadata as DEMOS lists it, by its own description or read whole
// ge:keywords demo-facts list_demo_file list_demo_bytes listed_facts demo-metadata own-description
// ge:keywords recording-facts demo-library coloured-names other_game
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_library_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "replay/library_rows.hpp"
#include "replay/metadata.hpp"

namespace shooters_edge::client {

struct GameAdapter;

enum class ListedDemo : uint8_t {
  read,
  refused,     // `why` says it for a player
  other_game,  // whole, but another game's than asked for
};

// The file at `path`, packed or not: `game`'s own alone, or any game's this build plays (null). One
// that breaks on the way is listed by what was read. Any number of threads may read at once.
ListedDemo list_demo_file(const std::string& path, const GameAdapter* game,
                          ge::replay::RecordingFacts& out, std::string& why);
// The same of a recording's bytes, `name` its file's.
ListedDemo list_demo_bytes(std::vector<uint8_t> bytes, std::string_view name,
                           const GameAdapter* game, ge::replay::RecordingFacts& out,
                           std::string& why);
// Whether this build plays recordings of the game the metadata standard calls `game`.
bool plays_recordings_of(std::string_view game);
// The facts of a demo described: a clock without a zone is this machine's, so a day reads back as
// it was written.
ge::replay::RecordingFacts listed_facts(const ge::replay::metadata::Demo& demo);
// The same of each of its matches by itself, with the match's own length.
std::vector<ge::replay::RecordingFacts> match_facts(const ge::replay::metadata::Demo& demo);

}  // namespace shooters_edge::client
