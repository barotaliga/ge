// THE SHADE UNDER A BODY IN RETURN TO CASTLE WOLFENSTEIN, and the ripple round one who wades: this
// game's numbers for the engine's soft shades (detail/shades.hpp) and wading rings
// (detail/wading.hpp), which lay them.
//
//   const gd::ShadeLaw law = rtcw_shade_law(release);
//   RtcwShadeBody body;   // where it stands and where its feet and its middle are now
//   RtcwShadeParts parts;
//   parts.count = shade_rtcw_body(body, eye, &parts.of);   // what gd::lay_shades takes
//   const gd::WadeLaw ripples = rtcw_wade_law();
//   gd::Wader wader = rtcw_wader(entity, at);              // and gd::step_wading
//
// - Close by, each foot has a shade of its own and the body another, darker the nearer they come
//   to the ground, so a step shows in them. From 250 units off they give way to one round shade,
//   full at 512 and gone at 1024.
// - The shade lies on the floor under the body's middle, up to 64 units down; one that hangs
//   higher, the dead, and in the campaign one that sank half into the ground have none.
// - The campaign's grows with the body and is half as dark as a match's; a body nothing bumps into
//   has none. Its viewer sees only what he looks at through binoculars or a scope.
// - A body with its feet in a liquid and its head out of it has a ripple on the surface. The
//   ripple's own material makes it swell and brighten.
//
// All lengths are the map's units; the engine's axes are the map's, turned (`rtcw_to_engine`).
//
// ge:summary Return to Castle Wolfenstein's shadows under feet and body, and the wader's ripple
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shade shadow blob-shadow foot-shadow wake
// ge:keywords ripple wading client shade_rtcw_body rtcw_shade_law rtcw_wade_law shade-law wade-law
// ge:skill render
// ge:test tests/rtcw_shade_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "detail/shades.hpp"
#include "detail/wading.hpp"
#include "gen3/figure.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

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

struct RtcwShadeEye {
  std::array<float, 3> at{}, ahead{1, 0, 0};
  bool looking = false;  // the viewer, through a glass or a scope
};

// The map's x is the engine's way ahead, its y the way right and its z up: a turn about the
// upright is then the same angle in both.
inline ge::detail::Vec3 rtcw_to_engine(const std::array<float, 3>& at) {
  return {static_cast<double>(at[1]), static_cast<double>(at[2]), static_cast<double>(at[0])};
}
inline std::array<float, 3> rtcw_of_engine(const ge::detail::Vec3& at) {
  return {static_cast<float>(at.z), static_cast<float>(at.x), static_cast<float>(at.y)};
}

// A shade's kind, its place in the law.
enum RtcwShadeKind : uint8_t { kRtcwFootShade, kRtcwMiddleShade, kRtcwRoundShade };
inline constexpr size_t kRtcwShadeKinds = 3;
ge::detail::ShadeLaw rtcw_shade_law(ge::classic::RtcwRelease release);

// The parts of `body` that may have a shade, how many: one round, two feet and the middle. All of
// them ask for the one floor under `body.at`.
inline constexpr size_t kRtcwShadeParts = 4;
size_t shade_rtcw_body(const RtcwShadeBody& body, const RtcwShadeEye& eye,
                       std::array<ge::detail::ShadePart, kRtcwShadeParts>* out);

ge::detail::WadeLaw rtcw_wade_law();
ge::detail::Wader rtcw_wader(int32_t entity, const std::array<float, 3>& at);
// The world's liquids for `step_wading`; `world` must outlive what it returns.
ge::detail::WadeWater rtcw_wade_water(const RtcwHitWorld& world);

}  // namespace shooters_edge::client
