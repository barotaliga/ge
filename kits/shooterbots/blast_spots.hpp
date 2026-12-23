// BLASTS TO COME: a grenade at rest or rolling, a charge with a burning fuse, a shell called
// down on a place. A bot in its reach leaves it, and one outside does not walk in until it has
// gone off.
//
// - **The spots** (`BlastSpot`) are the game's to say each turn: where each will burst (a rolling
//   one flown to its end), how far it reaches and when. One further off in time than a bot needs
//   to be clear of it, and `BlastRules::spare` more, is not due yet: it is crossed at a run.
// - **A bot inside** (`BlastStep::leave`): the directions round it are walked in thought
//   (`BlastAsk::room`: how far the ground lets it go that way) and the one that leaves it furthest
//   from every burst is taken; a place the game says is sheltered from a burst counts as out of
//   it. With no room anywhere it goes on as it meant to.
// - **A bot outside** (`BlastStep::wait`): its next steps lead into the reach of one that goes off
//   before it would be through: it stops short.
// - What an earlier burst makes safe again is no longer in the list: the game leaves it out.
//
// ge:summary Blasts to come: a bot in a charge's reach leaves it, one outside waits
// ge:keywords bot-danger blast-spots blast-due grenade-near dynamite avoid-blast blast-reach leave-blast
// ge:keywords dangerous-ground wait-for-blast refuge run-from-charge blast_step blast_refuge
// ge:skill shooterbots bots
// ge:test tests/shooterbots_blast_spots_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "shooter/vec.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

struct BlastSpot {
  int32_t id = 0;      // the game's number for the thing
  Vec3f at = {};       // where it bursts
  float reach = 0;     // how far it hurts a body's middle
  float blows_at = 0;  // on the clock `BlastAsk::now` is on
};

struct BlastRules {
  float speed = 320;   // units a second a bot runs
  float spare = 0.8f;  // seconds kept over the run out before a blast is due
  float margin = 24;   // units kept over its reach
  float ahead = 0.5f;  // seconds of its way looked along
};

struct BlastAsk {
  std::span<const BlastSpot> spots = {};
  Vec3f at = {};    // the bot's middle
  Vec3f want = {};  // the way it means to go (any length; 0: it stands)
  float now = 0;
  // How far it can go from `at` along the flat unit `dir`, at most `most`.
  std::function<float(Vec3f dir, float most)> room = {};
  // Whether `place` is behind something from a burst at `spot.at` (empty: nothing shelters).
  std::function<bool(const BlastSpot& spot, Vec3f place)> sheltered = {};
};

struct BlastStep {
  enum class Do : uint8_t { go, leave, wait };
  Do what = Do::go;
  Vec3f dir = {};     // leaving: the flat way to run
  int32_t spot = -1;  // whose burst decided it (its id)
};

BlastStep blast_step(const BlastAsk& ask, const BlastRules& rules = {});

// Whether a walk over the points of `way` (their first where the bot is) meets a burst: the first
// such spot's index, or -1. For a route weighed before it is taken.
int32_t blast_on_route(const BlastAsk& ask, std::span<const Vec3f> way,
                       const BlastRules& rules = {});

// ANOTHER GOAL: a game whose bots go from goal to goal takes leaving as one of them. No goal is
// taken where a blast due reaches (`blast_reaching`), and the place to run to is the one it is
// soonest at of `directions` ways on each ring round the burst (`blast_refuge`).

// The first spot that goes off within `soon` seconds and reaches `place`: its index, or -1.
int32_t blast_reaching(std::span<const BlastSpot> spots, Vec3f place, float now, float soon);

struct RefugeAsk {
  std::span<const BlastSpot> spots = {};
  int32_t from = 0;  // the index of the one run from
  float now = 0;
  float soon = 8;                     // seconds within which a burst makes its ground no refuge
  std::span<const float> rings = {};  // times the reach (empty: 1.1 and 1.6)
  int32_t directions = 12;            // evenly round, the first along +x
  bool in_time = true;                // one it is at before the burst goes before one it is not
  std::function<bool(Vec3f&)> ground = {};  // puts a place on the ground; false: there is none
  std::function<float(Vec3f)> way = {};     // seconds of way to it, below 0: none
};

struct Refuge {
  bool found = false;
  Vec3f at = {};
  float seconds = 0;
};

Refuge blast_refuge(const RefugeAsk& ask);

}  // namespace ge::shooterbots
