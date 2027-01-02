// THE LINES AND ROOMS IN PLAY: what happens when a line is crossed, used or shot, what each room
// kind does from the start and to who stands in it, teleports, and which sound goes with every
// move. The tables are line_rows.hpp, and a game's own after them. A level's order of things:
//
//   start_rooms           once, after every body is in
//   each tic:
//     room_hurts          in each player's thinking
//     the turns           bodies, movers and lights alike, by take_turns
//     end_rooms_tic       sliding walls and switches going back, before the clock goes up
//
// The rules keep the original's slips, since its recordings and its maps rest on them. What it
// leaves to chance memory is given a fixed answer here: stairs do no harm, a door that closes
// by itself after 30 seconds opens as any other when it is turned, a door by hand with no room
// behind it does nothing, and a platform with a picture that is sent back goes to where it began.
//
// ge:summary Lines set off, room kinds, teleports, keys, harm, and the sounds of what moves
// ge:keywords line cross use shoot switch door-by-hand key teleport secret damage-floor exit
// ge:keywords cross_line use_line shoot_line start_rooms room_hurts
// ge:keywords start_order room-kind sector-special nukage slime suit
// ge:skill gen1
// ge:test tests/gen1_stock_rooms_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "gen1/play.hpp"
#include "gen1/stock/line_rows.hpp"

namespace ge::gen1 {

// What the rest of the game does for the rooms. `game` is handed back; one left null does nothing,
// and answers no.
struct RoomHooks {
  void* game = nullptr;
  void (*sound)(void* game, std::string_view name, const SoundPlace& from) = nullptr;
  void (*grunt)(void* game, const Body& body, std::string_view name) = nullptr;
  void (*message)(void* game, const Body& player, std::string_view text) = nullptr;
  void (*exit)(void* game, bool secret) = nullptr;
  // A card or a skull of the colour.
  bool (*has_key)(void* game, const Body& player, Key key) = nullptr;
  bool (*has_suit)(void* game, const Body& player) = nullptr;
  // One of the missiles that set no line off.
  bool (*passes_lines)(void* game, const Body& body) = nullptr;
  void (*fog)(void* game, Fixed x, Fixed y, Fixed z) = nullptr;
  // Everyone at the goal dies of it on a level of monsters that arrive; elsewhere only of a player.
  bool (*others_telefrag)(void* game) = nullptr;
  void (*telefrag)(void* game, Body& by, Body& victim) = nullptr;
  // The body stands at the goal: a player's eye goes along and he is held for a while.
  void (*arrived)(void* game, Body& body) = nullptr;
  void (*secret)(void* game, const Body& player) = nullptr;
  int (*health)(void* game, const Body& player) = nullptr;
  // A room's harm, done by nobody.
  void (*hurt)(void* game, Body& player, int amount) = nullptr;
  void (*end_god_mode)(void* game, const Body& player) = nullptr;
};

// A game's or a level pack's own rows. A kind here goes before the table's; an order's number is
// `StockOrder::count` and up, by its place.
struct MoreRows {
  std::span<const LineRow> lines;
  std::span<const OrderRow> orders;
  std::span<const RoomRow> rooms;
};

struct StockRooms {
  Play* play = nullptr;
  RoomHooks hooks;
  MoreRows more;
  int teleport_mark = 14;  // `Body::kind` of the marks
  int secrets = 0;         // in the level from the start
  std::string error;       // a room kind there is none of: the level can not go on
};

// Takes the play's hooks for what moves and clicks; `rooms` stays where it is as long as `play`.
void start_rooms(StockRooms& rooms);
void end_rooms_tic(StockRooms& rooms);

void cross_line(StockRooms& rooms, int line, bool from_back, Body& by);
void shoot_line(StockRooms& rooms, int line, const Body& by);
// Looks for a line ahead of a player and uses it.
void use(StockRooms& rooms, Body& player);
// A monster uses a line it bumped into. True when it counts as used.
bool use_line(StockRooms& rooms, int line, bool from_back, Body& by);

// An order with no line: a boss's death gives one.
bool start_order(StockRooms& rooms, StockOrder order, const Given& by);

// What the room under a player's middle does to him, each tic.
void room_hurts(StockRooms& rooms, Body& player);

}  // namespace ge::gen1
