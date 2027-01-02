// A LEVEL THAT PLAYS: the level with its bodies, what moves and changes in it, the one list of
// turns, the clock and the chances, in one value. The lines and rooms that set things going
// (orders.hpp, lines.hpp, switches.hpp) all take it.
//
// What moves is the shared machine's (sectors/movers.hpp, sectors/lights.hpp). Here it meets this
// generation's bodies: each time a room moves, every body near it is settled (fit.hpp) and the
// ones that no longer fit are handed to the game (`PlayHooks::squeezed`).
//
// A mover or a light takes its turn among the bodies, by the order they were made in, and its
// first turn in the tic it is made. The clock goes up when everything has had its turn.
//
// ge:summary A level in play with its movers, lights, switches, turns, clock and chances
// ge:keywords play level movers lights turns clock tic squeezed crush actor make_play start_mover
// ge:keywords start_light act_room squash
// ge:skill gen1
// ge:test tests/gen1_orders_test.cpp
#pragma once

#include <deque>
#include <vector>

#include "gen1/level.hpp"
#include "gen1/numbers.hpp"
#include "gen1/order.hpp"
#include "sectors/lights.hpp"
#include "sectors/movers.hpp"

namespace ge::gen1 {

// Kinds of Actor.
inline constexpr int kBodyTurn = 0;
inline constexpr int kMoverTurn = 1;
inline constexpr int kLightTurn = 2;

struct Play;

// Where a sound comes from: a place, or nowhere, which is heard at full loudness.
struct SoundPlace {
  bool placed = false;
  sectors::Corner at;
};

// `game` is handed back. One left null does nothing.
struct PlayHooks {
  void* game = nullptr;
  // A body that no longer fits. `harms`: the room presses it. True when it counts as fitting after
  // all: it is no matter to the room, or is gone.
  bool (*squeezed)(void* game, Play& play, Body& body, bool harms) = nullptr;
  void (*moved)(void* game, Play& play, sectors::Mover& mover, sectors::MoverEvent event) = nullptr;
  void (*clicked)(void* game, Play& play, const SoundPlace& from) = nullptr;  // a switch
};

// A switch pressed for a while: what goes back where, and when.
struct Pressed {
  int line = kNone;
  sectors::Part part = sectors::Part::middle;
  int picture = 0;
  int count = 0;  // none when the place is free
};

// Pictures of a switch: out and in.
using SwitchPictures = std::pair<int, int>;

struct Play {
  Level level;
  Chance chance;
  std::vector<Actor> turns;
  int clock = 0;
  sectors::Movers movers;
  std::deque<sectors::Light> lights;
  std::vector<int> sliding;  // lines whose front slides
  std::vector<Pressed> pressed;
  std::vector<SwitchPictures> switches;  // the earlier ones are looked for first
  std::vector<Fixed> picture_heights;    // by picture number; [0] is taken for no picture
  PlayHooks hooks;
};

Play make_play(Level level);

// Puts one in and gives it the last turn. A mover takes the room it is in.
int start_mover(Play& play, const sectors::Mover& mover);
void start_light(Play& play, const sectors::Light& light);

// The turn of a mover or a light: false when it is done.
bool act_room(Play& play, const Actor& actor);

// What is left of a dead body a room closes on: no size, and nothing stops at it.
void squash(Body& body);

// The middle of a room, where its sounds come from.
inline SoundPlace room_sound(const Play& play, int room) {
  return {true, play.level.map.form.room_groups[size_t(room)].middle};
}

}  // namespace ge::gen1
