// A RECORDED GAME READ INTO ITS MAPS' HOT SPOTS (genres/shooterbots/hotspots.hpp: the `.hot` file
// a bot reads): one pass over any recording the demo reader opens (a single-player demo, a client
// recording, a multiview recording, Quake II's and Quake III Arena's, a replay file, a series),
// nothing drawn, on top of the scan's kills and flights (demo_scan.hpp).
//
// WHAT IS READ, every frame, for every player the recording shows:
// - DAMAGE: a live player's health and armour together fell by more than 1 and he lived. A
//   multiview recording carries every player's; any other only the recording player's own. THE
//   ATTACKER, in this order: the owner of a beam that ended within `kHotBeamNear` of him within
//   `kHotBlowS`; the shooter of a rocket or grenade (the scan's flights) that went within
//   `kHotBlastReach` of him within `kHotBlowS`; the other player who fired within `kHotFiredS`
//   and whose view's heading points at him within `kHotAimDeg` (the nearest heading wins; a
//   team-mate never). His own blast is no event. With an attacker it is a `hit` (both places, the
//   damage, the attacker's weapon in hand and speed); with none a `hurt` of cause `world`.
// - KILLS AND DEATHS: the scan's kills as `kill` (killer and victim's places, the weapon, the
//   killer's speed; `telefrag` for one); a death with no killer as `death`, cause `self` when his
//   own rocket or grenade went off within `kHotBlastReach` of him, else `world` (the caller names
//   the liquid when it has the map: livemap/hot_map.hpp's `name_liquids`). A single-player demo:
//   the recording player's own deaths.
// - ROCKET JUMPS: an explosion within `kHotOwnBlast` of a live player who fired within
//   `kHotFiredS`, after which he rises faster than `kHotJumpRise` within `kHotJumpS`. He is then
//   followed until he stops falling freely (his fall over the last `kHotLandS` gained less than
//   half of gravity's), dies or teleports; a landing `kHotJumpFar` across or `kHotJumpHigh` up or
//   down from the take-off is a `jump` (kind `rocket`, or `grenade` with that launcher in hand).
//   No map is read for it, so it holds for every game's recordings; HOW a jump was made (the
//   view, the keys, the run) is genres/shooterbots/rocket_jumps.hpp's reading, on a map's hulls.
// - TIME SPENT: each live player's frame time (at most `kHotStayGapS` a frame) and speed across
//   the floor into the cube he stands in; not during an intermission or a pause.
// A FIRED weapon is a muzzle flash, a sound on the player's weapon channel, or Quake II's gun
// flash. Speeds are read off positions `kHotSpeedS` apart.
//
// A recording of several levels gives one `HotSpots` a map, each naming the recording as its
// source with the seconds played on that map.
//
// ge:summary A demo read into hot spots: damage and its attacker, kills, deaths, rocket jumps and
// ge:summary the time spent per cube, one HotSpots a map; the map a recording opens on
// ge:keywords demo hotspots hot-spots demo_hotspots demo_first_map damage attacker hit hurt kill
// ge:keywords death rocket-jump landing time-spent stay speed waypoints demo-analysis hot-file
// ge:skill shooter replay bots
// ge:test tests/shooters_edge_demo_hotspots_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooterbots/hotspots.hpp"
#include "shooters_edge/client/demo.hpp"

namespace shooters_edge::client {

inline constexpr double kHotBlowS = 0.25;      // a blow and the damage read this close, s
inline constexpr float kHotBeamNear = 80;      // a beam ending this near him hit him, units
inline constexpr float kHotBlastReach = 200;   // a blast this near him hurt him, units
inline constexpr double kHotFiredS = 0.35;     // he fired this lately, s
inline constexpr float kHotAimDeg = 15;        // his heading this near the victim's bearing
inline constexpr float kHotOwnBlast = 130;     // his own blast went off this near him, units
inline constexpr float kHotJumpRise = 330;     // thrown up faster than a jump, units/s
inline constexpr double kHotJumpS = 0.2;       // that soon after the blast, s
inline constexpr double kHotLandS = 0.1;       // the fall is read over windows this long, s
inline constexpr double kHotJumpMostS = 6;     // a flight followed this long at most, s
inline constexpr float kHotJumpFar = 96;       // a jump worth keeping: this far across, units
inline constexpr float kHotJumpHigh = 48;      // or this far up or down
inline constexpr double kHotStayGapS = 0.25;   // a frame longer than this counts no time spent
inline constexpr double kHotSpeedS = 0.1;      // speeds are read off positions this far apart, s
inline constexpr int32_t kHotMostStack = 500;  // more health and armour is a warmup's: not read
inline constexpr float kHotGravity = 800;      // every game's here, units/s^2

struct HotRead {
  std::vector<ge::shooterbots::HotSpots> maps;  // one a map, in the order first played
  DemoFormat format = DemoFormat::single;
  double seconds = 0;  // the timeline's length
  int64_t frames = 0;
};

// `opened` (a demo as `open_demo` left it) read to its end; `name` is what each map's source is
// called. False with the reason and the next step when a frame does not read.
bool demo_hotspots(const Demo& opened, const std::string& name, HotRead& out, std::string& error);

// A WEAPON'S WORD in the other families. Quake II: by the view model in the hand, a file of the
// game's packs (`models/weapons/v_rail/tris.md2` is "rg"; a multiview recording knows every
// player's, a client recording its own player's). Quake III Arena: by the weapon's number in the
// recording player's state (1 the gauntlet to 9 the BFG). "" when not one of the game's.
const char* q2_weapon_word(std::string_view view_model);
const char* q3_weapon_word(int weapon);

// The map `opened` starts on, read off its first frames alone (the signon; "" when it names none).
std::string demo_first_map(const Demo& opened);

// The family a format's recordings are of: `quake`, `quake2`, `quake3`.
const char* demo_family(DemoFormat f);

}  // namespace shooters_edge::client
