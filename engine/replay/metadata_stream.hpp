// A `.ged` AS METADATA (metadata.hpp), whichever game made it: what the recorder's generic words
// say (docs/hub.md § The archive: the map, the mode, the server, the players, the scores of the
// final meta) and the match's report. A recording whose final meta holds the word `metadata` says
// it all in the standard's own form (metadata_own.hpp), and that is taken as it stands.
//
// A game's own reader asks this first and then adds what only it can tell from the tracks.
//
// ge:summary What a .ged says about itself, by its generic words, as demo metadata
// ge:keywords demo-metadata ged replay-file stream header trailer final-meta report
// ge:keywords add_match demo_of_stream stream_reader metadata-word
// ge:skill replay
// ge:test tests/replay_metadata_index_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "net/report.hpp"
#include "replay/metadata_index.hpp"
#include "replay/metadata_own.hpp"
#include "replay/stream.hpp"

namespace ge::replay::metadata {

// `game` is the header's own word for the game; one that writes another name than the standard's
// changes it. False with a line when it is no `.ged` or is damaged.
bool demo_of_stream(std::span<const uint8_t> file, Demo& out, std::string& error);

// What a header's words say, added where the demo does not say it: a recording that ended before
// its match did still tells its map and its players.
void add_header(Demo& demo, const StreamHeader& header);

// A game's name in the plain letters the standard asks for (docs/demo-metadata § 6.1); null: its
// names are plain already.
using PlainName = std::string (*)(std::string_view raw);
std::string plain_name(std::string_view raw, PlainName plain);

// `raw`, a name as the game has it, given to a player, a team or a server (`name`, `raw_name`), and
// asked of one: two whose plain letters are the same are still two.
template <class T>
void give_name(T& to, std::string_view raw, PlainName plain) {
  std::string name = plain_name(raw, plain);
  to.raw_name.reset();
  if (plain != nullptr)
    if (std::string bytes = raw_text(raw); bytes != name) to.raw_name = std::move(bytes);
  to.name = std::move(name);
}
template <class T>
bool is_named(const T& it, std::string_view raw, PlainName plain) {
  if (plain == nullptr) return it.name == raw;
  return it.raw_name.value_or(it.name) == raw_text(raw);
}

// A new player of the demo, with the next number.
Player& add_player(Demo& demo, std::string_view raw, PlainName plain);

// A match a server reported, added to the demo with its teams, players, mode and winner: `players`
// has the report's, in its order. Somebody of the demo with the same name is the same player.
Match& add_match(Demo& demo, const net::MatchReport& report, PlainName plain = nullptr);

// The reader for a `.ged` of a game that brings none of its own: the last in a list of readers.
const DemoReader& stream_reader();

}  // namespace ge::replay::metadata
