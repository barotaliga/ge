// THE CHARTS SHIPPED (way_chart.hpp): every `bot/<game>/ways/<map>.way`, compiled in, so a bot
// plays a campaign by them from any directory. The table is written at configure time from the
// files that are there (bot/CMakeLists.txt): a new file needs a configure.
//
// ge:summary The campaign charts compiled in, by game and map
// ge:keywords way_book built_in_way chart waypoint-file way-file campaign embedded
// ge:skill shooterbots bots
// ge:test tests/bot_way_chart_test.cpp
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace ge::shooterbots {

struct BuiltInWay {
  const char* game;  // "q1", "q2"
  const char* map;
  const unsigned char* bytes;
  const std::size_t* size;
};

std::span<const BuiltInWay> built_in_ways();

// The chart of `map` in `game` as text; empty with none.
inline std::string_view built_in_way(std::string_view game, std::string_view map) {
  for (const BuiltInWay& w : built_in_ways())
    if (game == w.game && map == w.map) return {reinterpret_cast<const char*>(w.bytes), *w.size};
  return {};
}

}  // namespace ge::shooterbots
