// WHEN A KILL CAN BE SEEN: the instant of a moment whose picture shows who it happened to. A
// rocket sent round a corner, or a kill behind the back, makes a picture of smoke and a wall; so
// every kill of a moment is looked at through its player's eyes, from just after it back to a
// little before, and the first instant where the other stands inside the middle of the view with no
// wall of the map between is its picture's. Near ones are worth more: a small picture shows
// somebody far off as a few dots.
//
// Plain data in and out: no files, no GPU.
//
// ge:summary The instant of a demo's kill where its victim is in view; moments that have one
// ge:keywords moment-sight kill_seen seen_moments victim in-view line-of-sight picture highlight
// ge:keywords thumbnail
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_own_pictures_test.cpp
#pragma once

#include <functional>
#include <optional>

#include "replay/highlights.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"

namespace shooters_edge::client {

inline constexpr double kSeenAfterS = 0.12;   // the blow is in the picture
inline constexpr double kSeenBeforeS = 0.35;  // and no earlier than this before it
inline constexpr float kSeenFar = 1400;       // units: past this nobody is made out

// Whether nothing of the map stands between two places (units).
using ClearBetween =
    std::function<bool(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to)>;

struct SeenKill {
  double at_s = 0;     // the picture's instant on the timeline
  float distance = 0;  // eye to victim then, units
};
// `scan` with its tracks kept. None: the victim is in view at no instant near the kill.
std::optional<SeenKill> kill_seen(const DemoScan& scan, const DemoKill& kill,
                                  const ClearBetween& clear);

// The moments of `found` with a kill that can be seen, each with the instant of its picture as its
// one beat and a score by how near the victim is; the rest are left out.
ge::replay::Highlights seen_moments(const DemoScan& scan, const ge::replay::Highlights& found,
                                    const ClearBetween& clear);

}  // namespace shooters_edge::client
