// WHAT FLIES LEAVES BEHIND in a Return to Castle Wolfenstein level: the smoke of a rocket, the
// ribbon of a thrown grenade, the dye of a marker, the flames of burning parts and fire columns,
// and the light each carries, kept from frame to frame.
//
//   step_rtcw_trails(trails, scene.flights, now_ms, dice, in_water);   // once a frame
//   ... trails.puffs (rtcw_puff.hpp), trails.lights
//   for (const RtcwRibbon& r : trails.ribbons) rtcw_ribbon_strip(r, eye, now_ms, corners);
//
// - **Laid by the clock.** Each kind drops a puff every so many milliseconds of the flight, placed
//   where the flight was at that moment, so a trail is the same at any frame rate.
// - **Quiet** while it lies still or is under water, a marker's dye and a jet's flame excepted.
// - A flight first told starts its trail then; one no longer told leaves its trail to fade.
// - **Ribbons** hang between joints that age as each says (a grenade's a second, widening from 2
//   to 20 units), fading; the newest joint is clear, and so is one the eye comes within 64 units
//   of. Sparks and chips of a blast (rtcw_hits.hpp) leave theirs here too.
//
// ge:summary Missiles' smoke, grenades' ribbons, markers' dye and flames laid as they fly
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_trails trail smoke rocket grenade ribbon dye
// ge:keywords marker airstrike dynamite light fire-column ramjet missile client
// ge:skill render
// ge:test tests/rtcw_trails_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <unordered_map>
#include <vector>

#include "core/prng.hpp"
#include "gen3/path.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_puff.hpp"

namespace shooters_edge::client {

enum class RtcwTrailKind : uint8_t {
  kNone,
  kSmoke,        // a rocket's
  kBurning,      // a barrel alight: smoke, and flame half the time
  kPart,         // the same, less of it
  kColumn,       // flame
  kSmokyColumn,  // flame, and smoke half the time
  kJet,          // flame and smoke where it stands
  kRibbon,       // a grenade's
  kDye,          // a marker's
};

// Something in flight as the scene is told of it.
struct RtcwSceneFlight {
  int32_t entity = 0;
  RtcwTrailKind trail = RtcwTrailKind::kNone;
  ge::gen3::Path path;
  float origin[3] = {};
  float weave = 0, weave_about[3] = {};  // it winds this far round its path, from these angles
  int32_t lasts_ms = 0;                  // a column's flames, 0: as they come
  float size = 0, grown = 0;
  float bubble = 0;   // half the size of the bubbles it leaves under water; 0: none
  bool blue = false;  // a marker's dye: the allies', else red
  float light[3] = {}, reach = 0;
  // Dynamite glows: counting down since `armed_ms`, or not yet armed at -1.
  bool charge = false;
  int32_t armed_ms = -1;
  int32_t worn = 0;  // sent by another game's weapon worn over this one, whose trail is its own
};

// Sparks and blood are drawn as one picture along the whole ribbon, the others by their joints'
// `along`; all but smoke however near. kJet and kCone: a flamethrower's
// (rtcw_flames.hpp); kBolt: lightning (rtcw_bolts.hpp); kSpirit: a
// spirit's (rtcw_spirits.hpp), drawn like blood's.
enum class RtcwRibbonLook : uint8_t { kSmoke, kSpark, kBlood, kJet, kCone, kBolt, kSpirit, kRail };
inline constexpr size_t kRtcwRibbonLooks = 8;

struct RtcwRibbon {
  struct Joint {
    float at[3] = {};
    int32_t made_ms = 0;
    float along = 0;  // how far along its picture
    bool clear = false;
    // How it ages: how long, how wide and how strong at each end of that.
    int32_t for_ms = 1000;
    float wide = 2, widened = 20, strength = 0.3f, faded = 0;
  };
  std::vector<Joint> joints;  // the oldest first
  RtcwRibbonLook look = RtcwRibbonLook::kSmoke;
  float lean = 0;  // its side is tipped this much towards the eye
};

struct RtcwTrailLight {
  float at[3] = {}, colour[3] = {}, reach = 0;
  uint8_t times = 1;  // it is laid on the walls so often, and once on bodies
};

struct RtcwTrails {
  struct Laid {
    int32_t first_ms = 0, until_ms = 0;
    bool told = false;
    int32_t ribbon = -1;  // its row of `ribbons`
  };
  std::vector<RtcwPuff> puffs;
  std::vector<RtcwRibbon> ribbons;  // one with no joints is free
  std::vector<RtcwTrailLight> lights;
  std::unordered_map<int32_t, Laid> laid;  // by entity
  int32_t now_ms = -1;
  float wind = 2;  // the way dye drifts, -1 .. 1; 2: not drawn yet
};

// Bubbles strung from `from` to `to` through water, rising slowly.
void add_rtcw_bubbles(RtcwTrails& trails, const float (&from)[3], const float (&to)[3], float half,
                      ge::core::Rng& dice);

// The most puffs kept; past it the oldest go.
inline constexpr size_t kRtcwMostPuffs = 1024;

void step_rtcw_trails(RtcwTrails& trails, std::span<const RtcwSceneFlight> flights, int32_t now_ms,
                      ge::core::Rng& dice, const std::function<bool(const float (&)[3])>& in_water);

// One length of a ribbon as the eye sees it: its corners in turn, the end nearer the flight first.
struct RtcwRibbonPiece {
  float corners[4][3] = {};
  float along[2] = {};       // the picture's place at each end
  uint8_t strength[2] = {};  // 0 .. 255
  RtcwRibbonLook look = RtcwRibbonLook::kSmoke;
};

// A joint hung at `at` now, aging as `like` says, on the ribbon of row `*ribbon` (-1: a new one).
void add_rtcw_joint(RtcwTrails& trails, int32_t* ribbon, const float (&at)[3],
                    const RtcwRibbon::Joint& like, RtcwRibbonLook look = RtcwRibbonLook::kSmoke);

void rtcw_ribbon_strip(const RtcwRibbon& ribbon, const RtcwGlowEye& eye, int32_t now_ms,
                       std::vector<RtcwRibbonPiece>* out);

}  // namespace shooters_edge::client
