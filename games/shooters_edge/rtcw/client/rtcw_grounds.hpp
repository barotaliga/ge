// THE GROUNDS OF A MATCH'S OBJECTIVES: where a player is told what he is near ("You are near the
// Main Gate"). A server sends each as a thing of its own (type 13) that is a moving part of the
// map nobody sees, with the number of its name among the server's texts; which part a player
// stands in is his own machine's to find. Kept apart from the map, which is gone by then.
//
//   play.grounds = rtcw_grounds(map);                       // once a map
//   if (rtcw_in_ground(play.grounds, part, at, mins, maxs)) ...
//
// ge:summary Return to Castle Wolfenstein's objective grounds: whether a player's box is in one
// ge:keywords rtcw multiplayer objective-ground trigger_objective_info you-are-near rtcw_grounds
// ge:keywords rtcw_in_ground brush-part
// ge:skill shooter
// ge:test tests/rtcw_grounds_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace ge::brush {
struct Map;
}  // namespace ge::brush

namespace shooters_edge::client {

inline constexpr int32_t kRtcwMpTypeGround = 13;
inline constexpr int32_t kRtcwMpTextGrounds = 848;  // the first one's name, 16 in all
inline constexpr int32_t kRtcwMpMostGrounds = 16;

struct RtcwGroundPart {
  struct Side {
    std::array<float, 3> n{};
    float d = 0;
  };
  int32_t part = 0;                       // the map's moving part
  std::vector<std::vector<Side>> solids;  // each the room behind all its sides
};

// Those of `map`'s entities that are objectives' grounds.
std::vector<RtcwGroundPart> rtcw_grounds(const ge::brush::Map& map);

// Whether the box `mins`..`maxs` round `at` reaches into the ground that is `part`.
bool rtcw_in_ground(const std::vector<RtcwGroundPart>& grounds, int32_t part, const float (&at)[3],
                    const float (&mins)[3], const float (&maxs)[3]);

}  // namespace shooters_edge::client
