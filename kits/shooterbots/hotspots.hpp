// A MAP'S HOT SPOTS, READ OFF RECORDED GAMES: where players dealt damage and got kills, where they
// took damage and died (and of what, when no player did it: lava, slime, water), where a rocket
// jump took off and where it landed, and how long players stood in each part of the map and how
// fast they moved there. One file a map, `<map>.hot`, grown from one recording or hundreds (a
// game's reader fills the events, such as games/shooters_edge/client/demos/demo_hotspots.hpp); a
// bot reads it to know where a map is dangerous, where its fights are won from, where to look and
// which ledges a rocket jump reaches.
//
// THE FILE is text, a line a fact, positions in whole map units (x y z, the player's origin):
//
//   ge-hotspots 1
//   map dm3
//   game quake                                the family the recordings are of
//   source <seconds> <events> <name>          a recording read into it (its name ends the line)
//   hit  ax ay az  vx vy vz  damage weapon speed   A hurt V and both lived: damage is the health
//                                             and armour V lost, speed A's across the floor, u/s
//   kill ax ay az  vx vy vz  weapon speed     A killed V
//   hurt vx vy vz  damage cause               V lost it to no player found (`world`, a liquid;
//                                             `unknown`: the recording could not show who)
//   death vx vy vz cause                      V died by no player (lava slime water self world),
//                                             `player` (one the recording could not place),
//                                             or `unknown`: the recording did not show by whom
//   jump fx fy fz  tx ty tz  kind             a blast jump from f that landed at t (`rocket`)
//   stay x y z  seconds speed                 players stood `seconds` in the cube of `kStayCell`
//                                             units centred there, at this mean speed, u/s
//
// A weapon, a cause and a kind are one word of [a-z0-9_-] (`-`: not known). Lines starting `#`
// and empty lines are skipped; an unknown first word is refused with its line number.
//
// THE LAYERS a bot or a picture reads (`layer_points`): `attack` the attackers' ends of hits and
// kills (weight: the damage, a kill `kKillWeight`), `danger` the victims' ends and the hurts and
// deaths, `kills` and `deaths` each counted 1, `liquid` the deaths a liquid caused, `jump_from`
// and `jump_to`. THE SPOTS (`cluster_points`): a layer's points merged within `merge` units into
// circles, the heaviest first, each with its count, weight, spread and mean speed, so a thousand
// dots read as a few places. THE TIME SPENT (`stay_seconds`): how long players were within reach
// of a spot, so a spot's weight can be read per minute spent there (`rate_spots`): without it the
// layers mostly show where people walk. A CAMPING SPOT (`is_camp`): an attack spot with
// `kCampKills` or more kills from it whose attackers moved slower than `kCampSpeed` on average.
//
// Pure and deterministic (ordered maps, floats); allocates only its vectors.
//
// ge:summary A map's hot spots from recorded games: the .hot file, its layers, merged spots, rates
// ge:keywords hotspots hot-spots waypoints danger attack kills deaths damage rocket-jump landing
// ge:keywords liquid-deaths lava slime time-spent presence camping-spot camp average-speed
// ge:keywords read_hotspots write_hotspots merge_hotspots layer_points cluster_points stay_seconds
// ge:keywords rate_spots is_camp add_stay hot-file heat
// ge:skill shooterbots bots
// ge:test tests/shooterbots_hotspots_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::shooterbots {

inline constexpr int kHotVersion = 1;
inline constexpr float kStayCell = 64;     // the time spent is kept in cubes of this side, units
inline constexpr float kKillWeight = 100;  // a kill's or a death's weight among the damage
inline constexpr int kCampKills = 3;       // a camping spot: this many kills from it, at least
inline constexpr float kCampSpeed = 120;   // by attackers this slow on average, units/s

enum class HotKind : uint8_t { hit, kill, hurt, death, jump };

struct HotEvent {
  HotKind kind = HotKind::hit;
  shooter::Vec3f from;  // hit, kill: where the attacker stood; jump: the take-off
  shooter::Vec3f at;    // where the victim stood; jump: the landing
  int32_t damage = 0;   // hit, hurt
  float speed = 0;      // hit, kill: the attacker's speed across the floor, units/s
  std::string what;     // hit, kill: the weapon; hurt, death: the cause; jump: the kind
};

// The time players spent in one cube of `kStayCell` units.
struct HotStay {
  shooter::Vec3f at;  // the cube's centre
  float seconds = 0;
  float speed = 0;  // their mean speed across the floor there, units/s
};

struct HotSource {
  std::string name;
  double seconds = 0;
  int64_t events = 0;
};

struct HotSpots {
  std::string map, game;
  std::vector<HotSource> sources;
  std::vector<HotEvent> events;
  std::vector<HotStay> stays;  // one a cube, in the cubes' order (x, then y, then z)
};

// `seconds` at `at` moving at `speed` added to its cube.
void add_stay(HotSpots& h, shooter::Vec3f at, float seconds, float speed);

// The file's text, and it read back (false with the line and the next step).
std::string write_hotspots(const HotSpots& h);
bool read_hotspots(std::string_view text, HotSpots& out, std::string& error);

// `more` (the same map's) added to `into`. A recording read twice counts once: when `into`
// already names one of `more`'s sources nothing is added and the answer is false.
bool merge_hotspots(HotSpots& into, const HotSpots& more);

enum class HotLayer : uint8_t { attack, danger, kills, deaths, liquid, jump_from, jump_to };

struct HotPoint {
  shooter::Vec3f at;
  float weight = 1;
  float speed = 0;    // the attacker's (attack, kills); 0 elsewhere
  bool kill = false;  // a kill's or a death's end
};

std::vector<HotPoint> layer_points(const HotSpots& h, HotLayer layer);

struct HotSpot {
  shooter::Vec3f at;  // the weighted middle
  float radius = 0;   // the points' spread round it (root mean square), units
  int32_t count = 0;  // points merged
  int32_t kills = 0;  // of them kills (or deaths)
  float weight = 0;
  float speed = 0;    // the points' mean speed, units/s
  float seconds = 0;  // the time players spent within reach of it (`rate_spots`; 0: not asked)
  float rate = 0;     // weight a minute spent there (`rate_spots`)
};

// `points` merged within `merge` units, the heaviest spot first.
std::vector<HotSpot> cluster_points(std::span<const HotPoint> points, float merge);

// The seconds players spent within `reach` units of `at`.
float stay_seconds(const HotSpots& h, shooter::Vec3f at, float reach);

// Each spot's `seconds` (within `reach`, at least the spot's own radius) and its `rate`: weight a
// minute spent there; a spot nobody stood `least_s` at keeps rate 0. Sorted by rate, the highest
// first.
void rate_spots(const HotSpots& h, std::vector<HotSpot>& spots, float reach, float least_s);

// Whether an attack or kills spot is one players camp.
inline bool is_camp(const HotSpot& s) { return s.kills >= kCampKills && s.speed < kCampSpeed; }

const char* hot_kind_word(HotKind k);

}  // namespace ge::shooterbots
