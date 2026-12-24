// WHAT THE SOLO PLAYER KEEPS IN MIND (solo_player.hpp), a group for each side of his play: the
// ground he has learnt, which outlives a load and is no part of him; how he plays; and, each a
// plain value that a copy of him takes along, the aim, the step, the foe, where he looks, the
// errand and the way he is on.
//
// ge:summary The solo player's memory in groups: ground learnt, habits, aim, step, foe, errand
// ge:keywords solo player memory state ground habits aim foe errand way solo_mind undoing
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "shooterbots/solo_level.hpp"
#include "shooterbots/way.hpp"

namespace ge::shooterbots {

// What a player has learnt of a level's ground: kept by who runs him, for all copies of him.
struct SoloGround {
  explicit SoloGround(const WayWalker& body)
      : memory(body), search(memory), let_through(body), beyond(let_through) {}
  SoloGround(const SoloGround&) = delete;
  SoloGround& operator=(const SoloGround&) = delete;

  WayMemory memory;
  WaySearch search;
  // The same ground with what stands shut let through, but for `walls`: to see what is in the way.
  WayMemory let_through;
  WaySearch beyond;
  std::vector<int32_t> walls;
  // The level's zones and moved things with the ways out he does not mean, for his turn.
  std::vector<WayZone> zones;
  std::vector<WayThing> things;
  // What shuts him off, looked for a little each turn, and for which player's question it is.
  WayBarAsk bars;
  uint32_t question = 0;
  int32_t about = kSoloNobody;  // the thing he wants to get to
  size_t asked = 0;             // ways looked for, over all
};

// How he plays, where a game or a level may want it otherwise.
struct SoloHabits {
  // How fast he turns, degrees a second; how near a thing his hand works; foes further off than
  // `sees` are not his affair, and beyond `stands_for` he shoots as he goes on (units).
  float turn = 720, hand_reach = 56, sees = 2200, stands_for = 450;
  // A foe he has done no harm for `unhurt` s is let be for `let_be`. What he set going has
  // `settles` s before he looks for ways anew; with nothing known to open his way he tries what he
  // finds after `strays_after`.
  float unhurt = 5, let_be = 40, settles = 1.5f, strays_after = 3;
  float hides_under = 0.25f;  // of his health
  // A foe out of sight for less than `blinks` s is still in the same fight.
  float blinks = 3;
  // Places looked at a turn for what shuts him off, and in all before it counts as out of reach.
  size_t looks_a_turn = 10000, looks_at_most = 1000000;
  // A look for a way over so many places is not had again within a second, whatever has stirred.
  size_t looks_large = 150000;
};

// One thing he wants to do, and for whose sake.
struct SoloAim {
  enum class How : uint8_t {
    body,   // against a box
    spot,   // at a place
    hand,   // near it, his hand on it
    shot,   // a line to it, and a shot
    fight,  // near enough to a foe to fight it
  };
  How how = How::spot;
  int32_t thing = kSoloNobody;
  Vec3f spot;
  float slack = 24;
  bool here = false;  // hand, shot: from `spot`
  const char* why = "";
};

namespace solo_mind {

struct Noted {
  int32_t thing;
  double until;
};
enum class Errand : uint8_t { none, prize, cover, dry };

// The step he is at.
struct Step {
  int32_t thing = kSoloNobody;                     // what it is about
  double began = 0, arrived = -1;                  // `arrived`: to stand there
  bool seen = false, ready = false, rode = false;  // it was there; would have answered; had him
  double sleeps = -1;  // it is asleep, and nothing he has not tried is known to wake it: since then
  double moved = -1;   // what he is to ride, last seen under way
};
// The foe he has: last seen, seen since, last hurt by him.
struct Foe {
  int32_t id = kSoloNobody;
  double seen = -100, since = 0, hurt = 0;
  double any_hurt = 0;          // and when he last did harm to anyone at all
  float health = 0, whole = 0;  // `whole`: what it had when he met it
  bool clear = false;
};
// Where he looks when it is not along his way, and what he presses once he does.
struct Look {
  float yaw = 0, pitch = 0, near = 3;  // degrees; as near as that
  bool taken = false, fires = false, uses = false;
};
// Something on the side: a thing to pick up, a corner to load behind.
struct Aside {
  Errand kind = Errand::none;
  int32_t thing = kSoloNobody;
  SoloAim aim;
  double until = 0, looked = 0;
};
// Where it did not hurt to stand: the last such place, and the next, which has to show it is one.
struct Dry {
  Vec3f at, next;
  double since = -1, pang = -100;  // `next` is held for one since; the last hurt from nobody
  int pangs = 0;                   // of those, one soon after another
  bool known = false;
};
// The way he is on, and when another is looked for.
struct Legs {
  Way way;
  SoloAim goal;
  bool found = false, stale = true;
  bool waits = false;             // for a door or a lift on it
  double opens = -1;              // he has been at what is in his way since then
  double asked = -1, press = -1;  // `press`: at its end, his body against the thing
  float again = 0;                // s before it is worth asking again
  int pressed = 0;                // so often in vain
  std::vector<Vec3f> in_vain;     // where that was
};
// A place that he set out for and did not get to, and how often.
struct Miss {
  Vec3f at;
  bool leap = false;
  bool learnt = false;    // the hard way, in a game he lost (`Undoing`)
  bool dead_end = false;  // and there was no going on from there
  int times = 0;
  double until = 0;
};
// What of the level itself, and no foe, cost him a game: a leap that fell short or that he could
// not come back from, or the place he was at; and what he had worked or fetched just before, if he
// had.
struct Undoing {
  Vec3f at;
  bool leap = false, cut_off = false;
  int32_t worked = kSoloNobody, fetched = kSoloNobody;
  int times = 1;
};
// A gun he takes in hand only to load it, and those that would not be.
struct Filling {
  int32_t gun = 0;
  double until = 0;
  std::vector<Noted> refused;
};

}  // namespace solo_mind

}  // namespace ge::shooterbots
