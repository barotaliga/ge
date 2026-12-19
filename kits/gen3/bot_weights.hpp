// THE BOT LIBRARY'S FUZZY WEIGHTS: how much a bot wants an item or a weapon, given what it holds,
// read from its weight files as this generation's bots read and weigh them.
//
// - **The file**: `weight "name" switch(SLOT) { case N: ... default: ... }`, each case a
//   `return` of a value or of `balance(value, least, most)`, or a switch of its own; a plain
//   `return` with no switch is a weight that never changes. A switch with no default gets one that
//   weighs 0. A negative value is read as its size, with a warning.
// - **Weighing**: a switch looks at one slot of the bot's inventory and takes the first case whose
//   number is above what the slot holds (a case's number is where it stops holding); past the
//   last, the last case's own value. An undecided bot draws its value between a balance's least
//   and most instead, in the switch it starts at and in the first case's inner switches; a case
//   reached past the first weighs its inner switch decided, as this generation's bots do.
// - **Kept**: a file read is kept and handed out again (at most 128 files), unless the setting to
//   read characters again is on. At most 128 weights a file; more are left out with a warning.
// - **Breeding**: a weight file's balances can be nudged at random, scaled toward a share of their
//   range, their ranges scaled about their middles, or set to the mean of two files' of the same
//   shape.
//
// ge:summary The bot library's fuzzy weights: weight files read, weighed by inventory, bred
// ge:keywords fuzzy-weights weight-config inventory switch-case balance botfiles item-weights
// ge:keywords weapon-weights bot_weight bot_read_weights interbreed evolve
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "gen3/script_reader.hpp"

namespace ge::gen3 {

// A case holds while the slot it looks at is below `below`; it weighs `weight` (or draws between
// `least` and `most`), or the switch `inner` inside it.
struct BotWeightCase {
  int32_t below = 0;
  int32_t inner = -1;  // into BotWeights::switches, -1: none
  bool balance = false;
  float weight = 0, least = 0, most = 0;
};
struct BotWeightSwitch {
  int32_t slot = 0;  // the inventory slot looked at
  std::vector<BotWeightCase> cases;
};
struct BotWeight {
  std::string name;
  int32_t top = -1;  // its outer switch
};
struct BotWeights {
  std::string file;
  std::vector<BotWeight> weights;
  std::vector<BotWeightSwitch> switches;
};

struct BotWeightBook {
  ScriptOpen open;
  bool read_again = false;
  std::vector<std::shared_ptr<BotWeights>> kept;
  std::vector<std::string> notes;
};

// The weights of `file`, kept or read; null when it cannot be read (the notes say why).
std::shared_ptr<BotWeights> bot_read_weights(BotWeightBook& book, const std::string& file);
// The number of the weight named `name`, -1 when there is none.
int32_t bot_weight_index(const BotWeights& w, std::string_view name);
// Weight `n` for a bot holding `inventory`.
float bot_weight(const BotWeights& w, int32_t n, std::span<const int32_t> inventory);
// The same with the balances drawn at random.
float bot_weight_undecided(const BotWeights& w, int32_t n, std::span<const int32_t> inventory,
                           ge::core::Rng& rng);

// Every balance nudged at random: by up to its whole range once in a hundred, else half of it;
// its range grows to hold it.
void bot_weights_evolve(BotWeights& w, ge::core::Rng& rng);
// The balances of weight `name` set to (least + most) times `share` (held to 0..1), within range.
void bot_weights_scale(BotWeights& w, std::string_view name, float share);
// Every balance's range scaled about its middle by `scale` (held to 0..100).
void bot_weights_scale_range(BotWeights& w, float scale);
// `out`'s balances set to the mean of `a`'s and `b`'s (all three of one shape): false otherwise.
bool bot_weights_interbreed(const BotWeights& a, const BotWeights& b, BotWeights& out);

}  // namespace ge::gen3
