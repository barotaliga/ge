// QUAKE II'S RECORDINGS READ INTO METADATA (client/demos/demo_metadata.hpp): `.dm2`, one player's,
// and
// `.mvd2`, a server's of everyone.
//
// - THE SCORES: every frame's where the recording has everyone's; else the rows of the scoreboard
//   the server put up, which it does for everybody when a level ends, and between them the
//   recorder's own.
// - A MATCH is a level of deathmatch, or what our servers say of one in the file (warmup, play,
//   end). A CAMPAIGN'S LEVEL is one of mode `single` or `coop`; it was finished when another
//   followed. The settings tell which it is, else the seats and the status bar, which counts frags
//   in a deathmatch only.
// - CAPTURE THE FLAG: the sides are the skins', their scores the captures of the bar.
// - THE DAY is the replay file's, or as a guess the file's name's.
//
// ge:summary Quake II's .dm2 and .mvd2 recordings read into demo metadata
// ge:keywords quake2 demo-metadata dm2 mvd2 scoreboard layout campaign deathmatch ctf captures
// ge:keywords match-status status-bar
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
inline constexpr std::string_view kQ2RecordedGame = "quake2";

class DemoWords;
struct Demo;

std::unique_ptr<DemoWords> q2_metadata_words(const Demo& d, std::string_view name);

extern const ge::replay::metadata::DemoReader kQ2MetadataReader;

// Puts `demo`'s description inside `file`, a .dm2, after its end mark
// (client/demos/demo_embed.hpp). False with a line, and `file` as it was.
bool q2_metadata_embed(std::vector<uint8_t>& file, std::string_view name,
                       const ge::replay::metadata::Demo& demo, std::string& error);

}  // namespace shooters_edge::client
