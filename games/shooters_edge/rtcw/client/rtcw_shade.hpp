// THE SHADE UNDER A BODY IN RETURN TO CASTLE WOLFENSTEIN, and the ripple round one who wades.
//
//   RtcwShadeBody body;  // where it stands and where its feet and its middle are now
//   shade_rtcw_body(body, ground, eye, &asked);     // each a mark for the frame alone
//   ripple_rtcw_body(at, world, &ripples);
//
// - Close by, each foot has a shade of its own and the body another, darker the nearer they come
//   to the ground, so a step shows in them. From 250 units off they give way to one round shade,
//   full at 512 and gone at 1024.
// - The shade lies on the floor under the body's middle, up to 64 units down; one that hangs
//   higher, the dead, and in the campaign one that sank half into the ground have none.
// - The campaign's grows with the body and is half as dark as a match's; a body nothing bumps into
//   has none. Its viewer sees only what he looks at through binoculars or a scope.
// - A body with its feet in a liquid and its head out of it has a ripple on the surface.
//
// ge:summary Return to Castle Wolfenstein's shadows under feet and body, and the wader's ripple
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shade shadow blob-shadow foot-shadow wake
// ge:keywords ripple wading client
// ge:skill render
// ge:test tests/rtcw_shade_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "gen3/figure.hpp"
#include "shooters_edge/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

struct RtcwShadeJoint {
  std::array<float, 3> at{};  // in the world
  ge::gen3::FigureAxes axes{};
};

struct RtcwShadeBody {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  std::array<float, 3> at{};
  float girth = 1;       // against a common body's; 0: nothing bumps into it
  bool dead = false;     // or gone
  bool looking = false;  // through a glass or a scope, itself
  bool own = false;      // the viewer's
  std::array<std::optional<RtcwShadeJoint>, 2> feet{};
  std::optional<RtcwShadeJoint> middle{};
};

// The floor within `kRtcwShadeDeep` under it: `share` of the way down, 1: none.
inline constexpr float kRtcwShadeDeep = 64;
struct RtcwShadeGround {
  float share = 1;
  std::array<float, 3> at{}, way{0, 0, 1};
};

struct RtcwShadeEye {
  std::array<float, 3> at{}, ahead{1, 0, 0};
  bool looking = false;  // the viewer, through a glass or a scope
};

enum class RtcwShadeKind : uint8_t { kFoot, kBody };
inline constexpr size_t kRtcwShadeKinds = 2;

struct RtcwShade {
  RtcwShadeKind kind = RtcwShadeKind::kFoot;
  std::array<float, 3> at{}, way{0, 0, 1};
  float turn = 0;  // degrees about `way`
  float half = 0;
  float dark = 0;  // 0 .. 1
};

void shade_rtcw_body(const RtcwShadeBody& body, const RtcwShadeGround& ground,
                     const RtcwShadeEye& eye, std::vector<RtcwShade>* out);

// Where the liquid's surface meets the one who stands at `at`; nothing while he is dry or under.
inline constexpr float kRtcwRippleHalf = 32;
std::optional<std::array<float, 3>> ripple_rtcw_body(const std::array<float, 3>& at,
                                                     const RtcwHitWorld& world);

}  // namespace shooters_edge::client
