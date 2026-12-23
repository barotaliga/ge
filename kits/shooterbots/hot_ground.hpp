// GROUND ABOUT TO BLOW: a grenade at rest or rolling, a charge with a burning fuse, a shell called
// down on a place. A bot in its reach leaves it, and one outside does not walk in until it has
// gone off.
//
// - **The spots** (`HotSpot`) are the game's to say each turn: where each will burst (a rolling
//   one flown to its end), how far it reaches and when. One further off in time than a bot needs
//   to be clear of it, and `HotRules::spare` more, is not hot yet: it is crossed at a run.
// - **A bot inside** (`HotStep::leave`): the directions round it are walked in thought
//   (`HotAsk::room`: how far the ground lets it go that way) and the one that leaves it furthest
//   from every burst is taken; a place the game says is sheltered from a burst counts as out of
//   it. With no room anywhere it goes on as it meant to.
// - **A bot outside** (`HotStep::wait`): its next steps lead into the reach of one that goes off
//   before it would be through: it stops short.
// - What an earlier burst makes safe again is not hot any more: the game leaves it out.
//
// ge:summary Ground about to blow: a bot in a charge's reach leaves it, one outside waits
// ge:keywords bot-danger hot-ground grenade-near dynamite avoid-blast blast-reach leave-blast
// ge:keywords dangerous-ground wait-for-blast hot_step
// ge:skill shooterbots bots
// ge:test tests/shooterbots_hot_ground_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "shooter/vec.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

struct HotSpot {
  int32_t id = 0;      // the game's number for the thing
  Vec3f at = {};       // where it bursts
  float reach = 0;     // how far it hurts a body's middle
  float blows_at = 0;  // on the clock `HotAsk::now` is on
};

struct HotRules {
  float speed = 320;   // units a second a bot runs
  float spare = 0.8f;  // seconds kept over the run out before a spot is hot
  float margin = 24;   // units kept over its reach
  float ahead = 0.5f;  // seconds of its way looked along
};

struct HotAsk {
  std::span<const HotSpot> spots = {};
  Vec3f at = {};    // the bot's middle
  Vec3f want = {};  // the way it means to go (any length; 0: it stands)
  float now = 0;
  // How far it can go from `at` along the flat unit `dir`, at most `most`.
  std::function<float(Vec3f dir, float most)> room = {};
  // Whether `place` is behind something from a burst at `spot.at` (empty: nothing shelters).
  std::function<bool(const HotSpot& spot, Vec3f place)> sheltered = {};
};

struct HotStep {
  enum class Do : uint8_t { go, leave, wait };
  Do what = Do::go;
  Vec3f dir = {};     // leaving: the flat way to run
  int32_t spot = -1;  // whose burst decided it (its id)
};

HotStep hot_step(const HotAsk& ask, const HotRules& rules = {});

// Whether a walk over the points of `way` (their first where the bot is) meets a burst: the first
// such spot's index, or -1. For a route weighed before it is taken.
int32_t hot_on_way(const HotAsk& ask, std::span<const Vec3f> way, const HotRules& rules = {});

}  // namespace ge::shooterbots
