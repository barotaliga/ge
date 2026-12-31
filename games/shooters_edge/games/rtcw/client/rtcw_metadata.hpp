// RETURN TO CASTLE WOLFENSTEIN'S RECORDINGS READ INTO METADATA (client/demos/demo_metadata.hpp): a
// campaign's `.dm_49` and a match's `.dm_60` and its neighbours, one player's.
//
// A MATCH, Axis against Allies:
//
// - WHO DIED BY WHAT the game tells everyone as an event. A side's score is made of more than men
//   brought down (an objective pays too), so many a player's count does not come to his score, and
//   is then left out, as in every game.
// - THE SCORES are the board the server sends when it is asked and when a round ends; between them
//   only the recorder's own is known. The two sides' stand among the server's texts.
// - IT BEGINS when the level's clock starts with the round fought, and ends with the closing
//   screen. A round begun again on the same map is told by nothing but that clock.
// - THE WINNER is the side the server names: with an objective done the scores say nothing of it.
// - A STOPWATCH's two rounds are two matches, each with its number.
//
// A CAMPAIGN'S LEVEL is a match of one player with its skill, its secrets and how it ended.
//
// WHAT THE STANDARD HAS NO MEMBER FOR is written under names of our own: `x_ge_round`,
// `x_ge_objectives` (each with who held it at the end), a player's `x_ge_class`, a level's
// `x_ge_objectives_done`, `x_ge_objectives_total`, `x_ge_treasure` and `x_ge_treasure_total`. The
// other side's classes are not told to a player, so they are left out.
//
// ge:summary Return to Castle Wolfenstein's recordings read into demo metadata
// ge:keywords rtcw demo-metadata dm_49 dm_60 obituary-event scores warmup stopwatch round class
// ge:keywords objectives winner axis allies campaign level secrets treasure x_ge_class
// ge:skill shooter replay
// ge:test tests/rtcw_metadata_test.cpp
#pragma once

#include <memory>
#include <string_view>

#include "replay/metadata_index.hpp"

namespace shooters_edge::client {

class DemoWords;
struct Demo;

std::unique_ptr<DemoWords> rtcw_metadata_words(const Demo& d, std::string_view name);

extern const ge::replay::metadata::DemoReader kRtcwMetadataReader;

}  // namespace shooters_edge::client
