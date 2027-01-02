// A LEVEL IN PLAY: the map whose rooms now move, and the bodies in it. A body is a square of
// `radius` each way round its middle with a height; it stands in one block of the map's grid, on
// a list with the newest arrival first. Every rule here asks bodies and lines in those lists'
// order, and the order decides what happens, so a body that moves goes to the front again even
// within its block.
//
// What a body is and what follows from a touch is the game's: it hands in `LevelHooks`. A hook
// left null does nothing. `Body::kind`, `target` and `player` mean what the game says; the kit asks
// only whether two kinds are the same, who a missile was thrown by and whether a player steers.
//
// Bodies are named by their place in `Level::bodies`, which never moves them. A removed body
// keeps its place until `release_body`, so that a walk over a list it was in goes on.
//
// ge:summary A level in play: bodies, their flags, the block lists, and what the game is told
// ge:keywords level body bodies mobj thing flags block-list link unlink hooks opening between-rooms
// ge:keywords add_body remove_body release_body next_pass first_ask opening_of
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <vector>

#include "gen1/map.hpp"
#include "gen1/numbers.hpp"
#include "sectors/change.hpp"

namespace ge::gen1 {

using sectors::Line;
using sectors::Room;

// Body flags.
inline constexpr uint32_t kSolid = 1;
inline constexpr uint32_t kShootable = 2;
inline constexpr uint32_t kTakeable = 4;  // taken by touch
inline constexpr uint32_t kTakes = 8;     // takes what it touches
inline constexpr uint32_t kGhost = 16;    // passes through walls and bodies
inline constexpr uint32_t kMissile = 32;
inline constexpr uint32_t kCharging = 64;   // flies at its victim until it hits something
inline constexpr uint32_t kFloats = 128;    // seeks its target's height
inline constexpr uint32_t kSteering = 256;  // a floater moving itself up or down this tic
inline constexpr uint32_t kFallsOff = 512;  // may step over a drop
inline constexpr uint32_t kWeightless = 1024;
inline constexpr uint32_t kOffGrid = 2048;  // on no block's list: nothing meets it
inline constexpr uint32_t kCorpse = 4096;
inline constexpr uint32_t kTeleporting = 8192;  // heights do not stop it
inline constexpr uint32_t kAmbush = 1 << 14;    // hears, and waits until it sees
inline constexpr uint32_t kJustHit = 1 << 15;   // shoots back at its first chance
inline constexpr uint32_t kJustShot = 1 << 16;  // walks before it shoots again
inline constexpr uint32_t kShadow = 1 << 17;    // half unseen: an aim at it strays

inline constexpr int kForEver = -1;  // ticks of a state that does not end

// The eight ways a monster walks, an eighth of a turn apart.
enum class Way : uint8_t {
  east,
  north_east,
  north,
  north_west,
  west,
  south_west,
  south,
  south_east,
  none
};

struct Body {
  Fixed x, y, z;  // z is the feet
  Fixed vx, vy, vz;
  Turn facing;
  Fixed radius, height;
  Fixed floor, ceiling;  // over the whole square, as last tried
  uint32_t flags = 0;
  int kind = 0;
  int player = kNone;
  int target = kNone;  // whom it is after; for a missile, who threw it
  int room = 0;
  int health = 0;
  // Its run of states and its mind (cast.hpp, monster.hpp).
  int state = kNone, ticks = kForEver;
  Way way = Way::east;  // it walks; what is just made faces east here whatever its facing
  int steps = 0;        // left to take that way
  int reaction = 0;     // tics of chase before it may shoot
  int threshold = 0;    // tics of chase it keeps to its target
  int last_looked = 0;  // the player it asked last
  // Kept by the level.
  int self = kNone;
  bool live = false;
  int block = kNone, next = kNone, previous = kNone;

  Fixed head() const { return z + height; }
  bool is(uint32_t any) const { return (flags & any) != 0; }
};

struct Level;

// What the game does when a body meets something. `game` is handed back.
struct LevelHooks {
  void* game = nullptr;
  bool (*same_kind)(void* game, const Body& a, const Body& b) = nullptr;
  void (*take)(void* game, Level& level, Body& item, Body& by) = nullptr;
  // A charging body or a missile met `into`: the harm.
  void (*charged)(void* game, Level& level, Body& body, Body& into) = nullptr;
  void (*struck)(void* game, Level& level, Body& missile, Body& into) = nullptr;
  void (*charge_ended)(void* game, Level& level, Body& body) = nullptr;
  // A missile stopped: its flag is off and it stands still.
  void (*burst)(void* game, Level& level, Body& missile) = nullptr;
  // The body's middle went over a line that has a kind; `from_back`: it came from the back.
  void (*crossed)(void* game, Level& level, int line, bool from_back, Body& body) = nullptr;
  // A shot met a line that has a kind, whether or not it goes on.
  void (*shot)(void* game, Level& level, int line, Body& shooter) = nullptr;
  // A player's feet were under a floor by `rise`; he came down at `speed` (below 0).
  void (*stepped_up)(void* game, Level& level, Body& body, Fixed rise) = nullptr;
  void (*landed)(void* game, Level& level, Body& body, Fixed speed) = nullptr;
};

// What the last try of a place found (fit.hpp).
struct Tried {
  Fixed floor, ceiling;  // the tightest over the square
  Fixed lowest;          // the lowest floor any line under it leads to
  int ceiling_line = kNone;
  bool height_fits = false;  // there is room between floor and ceiling, whatever else refused
  std::vector<int> lines;    // those with a kind, in the order met
};

// A line or a body a path goes over (path.hpp).
struct Crossing {
  Fixed at;  // part of the path
  int line = kNone, body = kNone;
  int order = 0;
};

struct Level {
  Map map;
  sectors::Changes changes;    // what moved in `map.form`, for whoever draws it
  bool charge_bounces = true;  // a charging body comes back up off the floor
  LevelHooks hooks;
  std::deque<Body> bodies;
  Tried tried;

  // Kept by the functions below.
  std::vector<int> spare;        // places in `bodies` to use again
  std::vector<int> block_first;  // a block's newest body
  std::vector<uint32_t> asked;   // the pass a line was last asked in
  uint32_t pass = 0;
  std::vector<Crossing> path_room;

  const Room& room(int i) const { return map.form.rooms[size_t(i)]; }
  const Line& line(int i) const { return map.form.lines[size_t(i)]; }
};

Level make_level(Map map);

// Puts a body in at its x and y: its room, and that room's floor and ceiling. Its z is the
// caller's to set.
Body& add_body(Level& level, const Body& body);
void remove_body(Level& level, Body& body);  // gone from every list; its place is still held
void release_body(Level& level, int body);   // the place may be used again
void link_body(Level& level, Body& body);    // finds its room and block anew
void unlink_body(Level& level, Body& body);

// The newest body in a block, or kNone; outside the grid there are none.
int first_in_block(const Level& level, int column, int row);

// A walk over blocks meets a line once: `next_pass` begins a walk, `first_ask` is true the first
// time a line is asked in it.
void next_pass(Level& level);
bool first_ask(Level& level, int line);

// The gap between a line's two rooms, and the lower of their floors. Without a back room, none.
struct Opening {
  Fixed top, bottom, lowest;
  Fixed size() const { return top - bottom; }
};
Opening opening_of(const Level& level, const Line& line);

}  // namespace ge::gen1
