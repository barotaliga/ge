// WHAT THE GENERATION'S LINES AND ROOMS DO, AS TABLES: each kind of line with how it is set off, by
// whom and what it starts; each order its doors, lifts, floors and crushers are given, for the
// machine (orders.hpp); and each kind of room with its light, its harm and the door it waits with.
// The generation's games share them.
//
// Kinds that are missing (78, 85 and what lies outside 1 to 141) start nothing, but end a use all
// the same. A game or a level pack adds its own rows after these (`StockRooms::more`, rooms.hpp).
// The speeds are units a tic, the waits tics, 35 a second.
//
// ge:summary The line kinds, orders and room kinds the first generation's games share, as rows
// ge:keywords line-kind linedef special door lift floor ceiling crusher stairs key table room-kind
// ge:keywords line_row order_row room_row stock_switches switch-list trigger walk use shoot nukage
// ge:skill gen1
// ge:test tests/gen1_stock_rooms_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "gen1/orders.hpp"

namespace ge::gen1 {

enum class StockOrder : uint8_t {
  none,
  door_wait,  // opens, waits, closes
  door_wait_fast,
  door_open,  // opens and stays
  door_open_fast,
  door_close,
  door_close_fast,
  door_close_30,  // closes, and opens again after 30 seconds
  lift,
  lift_fast,
  endless,
  platform_next,  // the platforms that take the picture in front
  platform_24,
  platform_32,
  floor_to_highest,
  floor_to_lowest,
  floor_near_highest,
  floor_to_ceiling,
  floor_crush,
  floor_next,
  floor_next_fast,
  floor_24,
  floor_512,
  floor_24_takes,
  floor_by_picture,
  floor_to_lowest_takes,
  crusher,
  crusher_silent,
  crusher_fast,
  ceiling_near_floor,
  ceiling_to_floor,
  ceiling_to_highest,
  stairs_8,
  stairs_16,
  ring_rises,
  middle_sinks,
  count,  // the first number of an added one
};

// What is stopped and woken together, and what its sounds go by.
enum class Family : uint8_t { door, platform, floor, ceiling };

struct OrderRow {
  StockOrder order = StockOrder::none;
  bool fast = false;    // a door with the fast sounds
  bool silent = false;  // a crusher heard only at its ends
  int rise = 0;         // stairs: how much higher each step is
  MoveOrder move{};
};
const OrderRow& order_row(StockOrder order);

enum class SetOff : uint8_t {
  never,
  crossed,
  used,
  hand,  // used, and the door is the room behind the line
  shot,
};

enum class Does : uint8_t {
  nothing,
  move,
  stairs,
  ring,
  teleport,
  exit,
  secret_exit,
  light_brightest,
  light_darkest,
  light_full,
  light_dim,
  light_blink,
  stop_platforms,
  stop_ceilings,
  slide,
};

enum class Key : uint8_t { none, blue, yellow, red };

enum class Who : uint8_t {
  player,
  anyone,
  others,  // everyone but players
};

struct LineRow {
  int kind = 0;
  SetOff set_off = SetOff::never;
  bool again = false;  // as often as one likes; otherwise its kind is cleared
  Does does = Does::nothing;
  StockOrder order = StockOrder::none;
  Key key = Key::none;
  Who who = Who::player;
};
// The row of a kind; one that does nothing for a kind there is none of.
const LineRow& line_row(int kind);

inline constexpr int kSlide = 48;
inline constexpr int kMostPlatforms = 30;
inline constexpr int kMostCeilings = 30;

// A room's kind, which it has from the level's start. One without harm, secret or end is cleared
// once it has been started.
struct RoomRow {
  enum class Light : uint8_t { none, flicker, blink, blink_in_step, glow, fire };
  enum class Door : uint8_t { none, closes_after_30_seconds, opens_after_5_minutes };
  int kind = 0;
  Light light = Light::none;
  int dark_for = 0;  // a blink's
  Door door = Door::none;
  int harm = 0;  // every 32nd tic to a player on its floor
  bool suit_helps = true;
  bool suit_leaks = false;  // now and then a suit does not help
  bool secret = false;
  bool ends_level = false;  // ends god mode, and the level at 10 health
};
// The row of a kind, or null: a level with another kind under a player can not go on.
const RoomRow* room_row(int kind);

// The endings of the switches' pictures: "SW1" and "SW2" stand before each. The editions of one
// episode and of four know the first `kFirstSwitches`; the second game adds its own after these.
std::span<const std::string_view> stock_switches();
inline constexpr size_t kFirstSwitches = 19;

}  // namespace ge::gen1
