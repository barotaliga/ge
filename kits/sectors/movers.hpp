// THE MACHINE THAT MOVES ROOMS: doors, lifts, crushers, rising floors and stairs are all one
// thing, a floor or a ceiling on its way between a low and a high place. Each tic it goes one step,
// the bodies in the room are asked whether they still fit, and what it does at either end or when
// a body is in its way is written in the mover, not in a kind of mover. What made it move, how
// fast, and what it sounds like are the game's.
//
// - **A step** goes the whole speed. A place is reached only when a step would pass it, so a way
//   that the speed divides evenly takes one tic more, in which nothing moves. A place on the wrong
//   side is reached at once, in one jump.
// - **A body in the way** counts only where the room closes (a floor rising, a ceiling coming
//   down) or a floor goes down: there the step is taken back and the bodies are asked again. A
//   harming mover keeps the step it took. A ceiling going up is held by nobody. A body never keeps
//   a mover from having reached its place, though the step is taken back then too.
// - **Who fits** is asked through `MoverHooks::fits`, so the same mover serves a game whose
//   bodies stand on the form itself and one whose bodies ride solids placed by it.
// - **A room's mover** is the last one made for it. The first mover of a room to end frees it for
//   a new one.
//
// ge:summary Moves floors and ceilings between two places: doors, lifts, crushers, stairs
// ge:keywords mover machine door lift platform plat crusher stairs elevator floor ceiling
// ge:keywords blocked reverse wait stop wake move_plane add_mover step_mover stop_movers
// ge:keywords wake_movers
// ge:skill sectors
// ge:test tests/sectors_movers_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <vector>

#include "sectors/change.hpp"

namespace ge::sectors {

enum class Way : uint8_t { down, up };

// What a mover does at an end of its way.
enum class AtEnd : uint8_t {
  done,  // it ends, and the room is free
  turn,  // back at once
  wait,  // back after `wait` tics
  hold,  // presses on there and keeps the room
};

// What it does when a body holds it while the room closes.
enum class WhenHeld : uint8_t {
  press,  // the same step again next tic
  turn,   // back the other way
  slow,   // presses on at `slow` until it has reached the end
};

inline constexpr int kUnchanged = -1;

struct Mover {
  int room = kNone;
  Plane plane = Plane::floor;
  Way way = Way::up;  // while it rests, the way it goes next
  Fixed low, high;
  Fixed speed;
  Fixed full, slow;           // for WhenHeld::slow
  bool low_is_floor = false;  // a ceiling's low place is the room's floor, wherever that is now
  bool picks_way = false;     // after a wait: up from the low place, down from anywhere else
  bool harms = false;         // told to `fits` while the room closes
  bool stopped = false;       // stands still until woken
  bool resting = false;       // counts down before it goes `way`
  bool listed = true;         // `stop_movers` finds it
  AtEnd at_low = AtEnd::done;
  AtEnd at_high = AtEnd::done;
  WhenHeld when_held = WhenHeld::press;
  int wait_low = 0, wait_high = 0;
  int count = 0;  // tics left to rest
  // The floor's picture and the room's kind when it is done.
  int picture = kUnchanged, kind = kUnchanged;
  // The game's: what sort it is (what is stopped and woken together), the tag it was started by,
  // and which of its orders made it.
  int family = 0, tag = 0, order = 0;
  bool live = false;
};

enum class MoverEvent : uint8_t {
  stepped,  // each tic it is on its way, held or not
  low,      // reached an end
  high,
  left,    // its wait is over; `way` says where to
  turned,  // a body sent it back
};

// `game` is handed back. `fits` asks every body in the room, whose plane has just moved, and
// answers whether all have room; `harms` is for it to act on.
struct MoverHooks {
  void* game = nullptr;
  bool (*fits)(void* game, int room, bool harms) = nullptr;
  // The mover may be changed here; what it does at an end is asked after it is told.
  void (*told)(void* game, Mover& mover, MoverEvent event) = nullptr;
};

// The movers of a level. One is named by its place in `movers`, which never moves it.
struct Movers {
  std::deque<Mover> movers;
  std::vector<int> spare;
  std::vector<int> of_room;  // a room's mover, or kNone
};

Movers make_movers(const Form& form);
inline bool is_moving(const Movers& all, int room) { return all.of_room[size_t(room)] != kNone; }

// Puts a mover in and gives it the room, whatever had it. Returns its place.
int add_mover(Movers& all, const Mover& mover);

// One tic. False when it is done: its place may then be used again.
bool step_mover(Movers& all, int mover, Form& form, Changes& changes, const MoverHooks& hooks);

// Stops the listed movers of a family with this tag where they stand; waking them lets them go on
// as they were.
void stop_movers(Movers& all, int family, int tag);
void wake_movers(Movers& all, int family, int tag);

enum class Went : uint8_t { on, reached, held };
// One step of a plane toward `goal`, by the rules above.
Went move_plane(Form& form, Changes& changes, int room, Plane plane, Way way, Fixed speed,
                Fixed goal, bool harms, const MoverHooks& hooks);

}  // namespace ge::sectors
