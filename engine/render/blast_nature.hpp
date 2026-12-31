// HOW ONE BLAST DIFFERS FROM THE NEXT (docs/rendering.md § No two explosions alike): no two charges
// are made alike and no two go off alike, so each blast's look is its kind's with its own small
// differences, all dealt off its seed. The same seed gives the same blast, so every viewer and a
// recording see the same one.
//
// Two things set it apart as a real charge is set apart, and carry the rest with them: how MUCH
// powder it had (bigger, brighter, more and faster sparks), and how CLEANLY it burnt (starved of
// air it is redder and shorter and leaves more, blacker smoke; well mixed it is whiter and leaves
// little). The rest is chance: how long the flash lasts, how fast the fire dies, the smoke's tone,
// how long it hangs and where it drifts, how deep and how big its billows are, which way round it
// lies and how it turns, which side bulges and which burns hottest.
//
// `blast_seed` makes the seed from numbers every viewer was sent, never from a count of its own.
//
// ge:summary How one blast differs from the next: its charge, burn, smoke, turn, dealt off a seed
// ge:keywords render explosion blast variation unique random seed nature charge powder soot drift
// ge:keywords nature_of apply_nature blast_seed blast_nature deterministic
// ge:skill render
// ge:test tests/render_blast_room_test.cpp
#pragma once

#include <cstdint>
#include <span>

namespace ge::render {

struct BlastLook;

// The most any blast throws over its look's count.
inline constexpr double kMostThrown = 2;

struct BlastNature {
  // Factors on the look's numbers (1: as the look says), and what is added to them.
  double size = 1, grow = 1, smoke_grow = 1, rise = 1;
  double fire = 1, burn = 1, heat_k = 0, cool_k = 0, flash = 1, flash_long = 1;
  double smoke = 1, smoke_build = 1, smoke_long = 1, albedo = 1, warm = 0;
  double billows = 1, billow_size = 1, fray = 1, roll = 1;
  double sparks = 1, spark_speed = 1, debris = 1;
  // Its own shape and motion.
  double drift[2] = {0, 0};             // the way its smoke blows, x and z, radii a second
  double lean[6] = {1, 1, 1, 1, 1, 1};  // each side's length (BlastRoom's order), radii
  double hot[3] = {0, 0, 0};            // the way its fire burns hottest, and by how much
  double turn[4] = {0, 0, 0, 1};        // how its billows lie: a rotation (unit quaternion)
  double spin_axis[3] = {0, 1, 0};      // and turn
  double spin = 0;                      // rad/s
};

// The nature the seed deals, `vary` of it (0: none, every blast of a look alike; 1: as made).
BlastNature nature_of(uint32_t seed, double vary);
// The look as the blast of that nature has it.
BlastLook apply_nature(const BlastLook& look, const BlastNature& n);

// `n` made of what `whole` is made of: its heat, its tones and its smoke, the shape its own.
void made_of_the_same(BlastNature& n, const BlastNature& whole);

// A blast's seed from numbers every viewer has alike: the place as the server sent it, the moment
// (the server's time or frame), the shot's number. In the same order everywhere.
uint32_t blast_seed(std::span<const int32_t> sent);

}  // namespace ge::render
