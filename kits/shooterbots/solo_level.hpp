// A SINGLE-PLAYER LEVEL AS THE BOT THAT PLAYS IT ALONE IS TOLD OF IT (solo_player.hpp): what a
// game hands in for each of his turns, and the keys he hands back. A game fills this from its own
// server; nothing in the solo files knows which game it is.
//
// - `SoloSelf`: himself.
// - `SoloThing`: everything else in the level that matters, in one list of one kind of row: who is
//   to be fought, what lies about, what is to be worked, what stands in the way, what takes him up,
//   what is only a place. A row says how a player sets it going (`SoloWork`) and how it stands now
//   (`SoloState`), and carries the level's own links as the map has them: its `name`, what it sets
//   off (`target`, `also`), what it asks for (`needs`: the name of a key that lies somewhere). From
//   those he works out for himself which of them opens what is shut.
// - `SoloGun`: what he carries to fight with, one row a gun, on the arsenal's own table
//   (bot_arsenal.hpp); a gun with a magazine says what is in it.
// - `WayLevel`: the level for the search of a way (way_level.hpp). A door that opens to him is an
//   `open` zone, one that does not a `bar`, and a zone's `thing` is the row's `id`.
// - `meets`: what a shot from here to there strikes first.
//
// An `id` is the game's own number for the thing and must stay the same through a save and a load.
//
// ge:summary What a game tells the bot that plays its single-player levels, and the keys back
// ge:keywords solo campaign single-player level tester bot foe lever door pickup lift exit thing
// ge:keywords solo_view solo_thing solo_gun solo_self solo_keys magazine reload link target key
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooterbots/bot_arsenal.hpp"
#include "shooterbots/way_feet.hpp"
#include "shooterbots/way_level.hpp"

namespace ge::shooterbots {

inline constexpr int32_t kSoloNobody = -1;  // no thing at all
inline constexpr int32_t kSoloWalls = -2;   // the level itself

enum class SoloKind : uint8_t {
  foe,
  ally,
  prize,  // lies about, taken by walking into it
  lever,  // works something else
  door,
  wall,  // breaks
  lift,  // a floor that moves
  zone,  // a place that does something when he is in it
  exit,  // and one that ends the level
};

enum class SoloWork : uint8_t {
  none,   // it only stands there, or passes on what reaches it (a relay, a counter)
  touch,  // his body against it
  hand,   // his use key, looking at it from near
  shot,
};

enum class SoloState : uint8_t {
  ready,  // at rest, and would answer
  going,  // on the move, or resting before it answers again
  done,   // open, pressed for good, used up
  off,    // asleep: it answers to nothing yet
  gone,   // not in the level any more
};

enum class SoloGive : uint8_t { nothing, health, armour, gun, rounds, key, other };

struct SoloThing {
  int32_t id = kSoloNobody;
  // Its class in the game, its name, and the links: the names it sets off and the key it asks for.
  std::string_view sort, name, target, also, needs;
  SoloKind kind = SoloKind::zone;
  SoloWork work = SoloWork::none;
  SoloState state = SoloState::ready;
  // Its box now (a foe's is his body), a point on it a shot or a look gets to, and how it moves.
  Vec3f lo, hi, mark, velocity;
  // A prize: what it gives and how much; a gun's bit, or those of the guns its rounds feed.
  SoloGive give = SoloGive::nothing;
  int32_t gun = 0;
  float amount = 0;
  // A foe: how far off to keep one who strikes with his hands, units; whether only a blast puts
  // him down for good; whether he is after the player. `health` a wall may have too.
  float health = 0, keep_off = 0;
  bool blast_only = false, awake = false;
  // A foe whose gun has to turn before it shoots, and it has come up to speed on him.
  bool spun_up = false;

  [[nodiscard]] Vec3f middle() const { return (lo + hi) * 0.5f; }
  [[nodiscard]] bool here() const { return state != SoloState::gone && state != SoloState::off; }
};

struct SoloGun {
  const BotWeapon* row = nullptr;
  float shots = 0;      // left altogether; a blade has 1
  float in_it = -1;     // of them in its magazine, -1: it has none
  float magazine = -1;  // and how many go into it
  float heat = 0;       // of a gun that runs hot: 1, and it stops until it has cooled
};

struct SoloSelf {
  Vec3f at, velocity;
  // `eyes`: over the origin, as he stands now.
  float eyes = 22, yaw = 0, pitch = 0;
  float health = 100, most_health = 100, armour = 0, most_armour = 100;
  // What he stands on, and the bit of the gun in his hand.
  int32_t on = kSoloNobody, gun = 0;
  // `under`: his head too. `held`: the game has hold of him, for a scene or a wait before the
  // level begins. `loading`: his gun is; `busy`: it can not fire yet.
  bool ground = false, water = false, under = false, dead = false, held = false;
  bool loading = false, busy = false;

  [[nodiscard]] Vec3f eye() const { return at + Vec3f{0, 0, eyes}; }
};

struct SoloView {
  double now = 0;  // the level's own clock, s: it goes back with a load
  // The level is as good as lost, though he lives: an alarm heard out, a charge that burns down.
  // No game is saved then.
  bool doomed = false;
  SoloSelf me;
  WayLevel way;
  WayWalker body;
  std::span<const SoloThing> things;
  std::span<const SoloGun> guns;
  const void* ctx = nullptr;
  // What a shot along this line strikes first: a thing's id, `kSoloWalls`, or `kSoloNobody` when it
  // gets there. It does not strike him.
  int32_t (*meets)(const void* ctx, Vec3f from, Vec3f to) = nullptr;

  [[nodiscard]] const SoloThing* find(int32_t id) const {
    for (const SoloThing& t : things)
      if (t.id == id) return &t;
    return nullptr;
  }
  // A shot from his eye gets to `to`, or strikes `id` first.
  [[nodiscard]] bool clear(Vec3f to, int32_t id = kSoloNobody) const {
    const int32_t met = meets(ctx, me.eye(), to);
    return met == kSoloNobody || (met == id && id >= 0);
  }
};

// His keys for one command: the way's (way_feet.hpp), turned to where he looks, and the rest.
struct SoloKeys : WayKeys {
  bool fire = false;
  bool use = false;
  bool reload = false;
  int gun = 0;  // the number he asks for (`BotWeapon::number`), 0: the one he has
};

// The gun rows of what a player carries, by the arsenal that read his numbers; how many of `out`.
size_t solo_guns(const Stats& st, std::span<SoloGun> out);

// The middle of the side of a box that stands free in the level, a little off it: where a shot at a
// lever set in a wall goes. The box's own middle when every side is walled in.
Vec3f solo_open_side(const WayLevel& level, Vec3f lo, Vec3f hi);

}  // namespace ge::shooterbots
