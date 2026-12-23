// A LEVEL AND A BODY, AS THE SEARCH FOR A WAY ASKS FOR THEM (way.hpp): what a game hands in so a
// way can be felt out through any level with nothing made ready for it beforehand.
//
// THE BODY (`WayWalker`): the player's box, standing and stooped, and what he can do with it: his
// step, his jump, his speeds, how he floats, how long he holds his breath, what a fall does to him.
// Every reach the search uses comes out of these numbers (how wide a gap he clears is the flight of
// his own jump at his own speed), so a game fills them once and tunes nothing else. A length is in
// units, a speed in units a second.
//
// THE LEVEL (`WayLevel`): three answers and three lists.
// - `sweep`: his box (standing, stooped, or a bare point) moved in a straight line: how far it
//   got, what it met. It leaves out other people, and whatever gives way to him by itself: a door
//   that opens as he comes, a board that breaks. Those are zones, so the way says where they are.
// - `liquid`: what is at a point.
// - `crosses` (may be null): whether a leg really goes through a zone whose shape is not its box.
// - `zones`: boxes a leg may cross at a price: `open` (it gives way: a door, a board, a grate; the
//   price is the time it takes), `risk` (a plate that springs a trap, a field that hurts; price
//   `kWayNever` for one that kills), `bar` (it stands shut: a locked door, a wall a switch moves).
//   The sweeps meet a bar as the wall it is, but for `barred_open`, which the search sets when it
//   is asked what shuts a place off.
// - `carries`: boxes that take him somewhere once he stands in them: a teleporter, a lift, a push.
//   One that comes and goes is a thing too, or the memory keeps what it led to.
// - `things`: what may move or change, with where it is now. The search compares them with the last
//   time and feels out anew only what a change can have touched (`WayMemory::watch`).
//
// Everything is a plain function over the caller's own pointer, asked for on the caller's thread.
// `way_world.hpp` fills one from the shooter kit's list of solids for a map of either brush family.
//
// ge:summary What a game hands the way search: the body's numbers, a sweep, liquids, zones,
// ge:summary carries
// ge:keywords way way-finding pathfinder level body sweep liquid zone door breakable barrier carry
// ge:keywords teleporter lift trap moved-things way_walker way_level way_zone way_carry way_thing
// ge:keywords no-bot-map
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#pragma once

#include <cstdint>
#include <limits>
#include <span>

#include "shooter/vec.hpp"
#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

inline constexpr float kWayNever = std::numeric_limits<float>::infinity();

struct WayWalker {
  Vec3f mins{-16, -16, -24}, maxs{16, 16, 32};
  float low_top = 32;       // the stooped box's top; the standing one's: he never stoops
  float eyes = 22;          // over the origin
  float step = 18;          // the rise he walks up
  float floor = 0.7f;       // the least upward part of a floor's normal he stands on
  float sure_floor = 0.7f;  // under this a floor he can stand on is walked only for want of better
  float gravity = 800;      // units/s^2
  float jump = 270;         // the speed a jump starts up with
  float jump_onto = 43;     // the highest ledge a jump puts him on
  float run = 320, low = 160;  // across the ground, standing and stooped
  float leap = 0;  // across, as he leaves the ground on a leap (a sprint kept for it); 0: `run`
  float air_gain = 1000;  // the most speed across he can still pick up off the ground
  float climb = 200, swim = 220;
  float run_up = 32;       // level floor behind him that takes him to a leap's full speed
  float waist = 4;         // liquid this far over the origin: he swims, else he wades
  float afloat = 14;       // the origin's depth, afloat with no key held
  float bank_up = 48;      // the highest floor over that he climbs out of the water onto
  float bank_lip = 8;      // the kick out of the water needs the bank's face so high over him
  bool low_in_air = true;  // he can stoop off the ground: a jump may end under a low roof
  float air_s = 12;        // how long he stays under
  float deepest = 1024;    // floors further down than this are no floors
  // The harm of coming down from rest over this height, in the same measure as his health.
  float (*fall_harm)(float height) = [](float height) { return height > 260 ? 5.f : 0.f; };

  [[nodiscard]] bool stoops() const { return low_top < maxs.z; }
  [[nodiscard]] float fastest() const { return leap > 0 ? leap : run; }
  [[nodiscard]] float half() const { return maxs.x; }
};

enum class WayPose : uint8_t { stand, low, point };
enum class WayLiquid : uint8_t { none, water, burning };

// Where a sweep ended.
struct WayTouch {
  float share = 1;  // of the line, 0..1
  Vec3f at;
  Vec3f normal;         // of what stopped it
  bool inside = false;  // it began in something solid
  bool rungs = false;   // what stopped it is a ladder
  bool slick = false;   // or a floor no foot holds on

  [[nodiscard]] bool free() const { return share >= 1 && !inside; }
};

enum class WayZoneKind : uint8_t { open, risk, bar };
struct WayZone {
  Vec3f lo, hi;
  float seconds = 0;  // what crossing it costs
  int32_t thing = 0;  // the game's name for it, handed back on the way
  WayZoneKind kind = WayZoneKind::open;
};

struct WayCarry {
  Vec3f lo, hi;  // his box in here is taken
  Vec3f to;      // to this origin
  float seconds = 0;
  int32_t thing = 0;
};

struct WayThing {
  int32_t id = 0;
  Vec3f lo, hi;       // its box now
  int32_t state = 0;  // anything else that changes what it stops: turned, shut, gone

  bool operator==(const WayThing&) const = default;
};

struct WayLevel {
  const void* ctx = nullptr;
  WayTouch (*sweep)(const void* ctx, Vec3f from, Vec3f to, WayPose pose,
                    bool barred_open) = nullptr;
  WayLiquid (*liquid)(const void* ctx, Vec3f p) = nullptr;
  bool (*crosses)(const void* ctx, const WayZone& zone, Vec3f from, Vec3f to,
                  WayPose pose) = nullptr;
  std::span<const WayZone> zones;
  std::span<const WayCarry> carries;
  std::span<const WayThing> things;
  bool barred_open = false;  // the search's own: set while it asks what shuts a place off
};

}  // namespace ge::shooterbots
