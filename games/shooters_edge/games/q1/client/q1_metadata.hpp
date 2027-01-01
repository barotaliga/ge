// QUAKE'S RECORDINGS READ INTO METADATA (client/demos/demo_metadata.hpp): `.dem`, as one player's
// game received it. The protocol sends every player's name, colours and frags, but no server
// settings and no clock on the wall, so:
//
// - A LEVEL OF THE CAMPAIGN (one seat, or several and no deathmatch) is a match of mode `single` or
//   `coop` with its monsters and secrets. It was completed when its closing screen came or another
//   level followed, and failed when the same level began again.
// - A DEATHMATCH's scores are the frags the server sent; its deaths and weapons come from the
// lines.
//   Nothing says whether teams played: four players or more in just two colours of trousers are
//   taken for two teams named by them, and `sources` calls it a guess.
// - THE DAY is the file's name's, when that tells one.
//
// ge:summary Quake's .dem recordings read into demo metadata: campaign levels and deathmatches
// ge:keywords quake demo-metadata dem netquake campaign monsters secrets completed failed coop
// ge:keywords trouser-colours teams updatename updatefrags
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

// A QuakeWorld recording's game in the standard's words, and in a replay file's header.
inline constexpr std::string_view kQwRecordedGame = "quakeworld";

class DemoWords;

std::unique_ptr<DemoWords> q1_metadata_words(std::string_view name);

extern const ge::replay::metadata::DemoReader kQ1MetadataReader;

// Puts `demo`'s description inside `file`, a .dem, after its closing message
// (client/demos/demo_embed.hpp). False with a line, and `file` as it was.
bool q1_metadata_embed(std::vector<uint8_t>& file, std::string_view name,
                       const ge::replay::metadata::Demo& demo, std::string& error);

}  // namespace shooters_edge::client
