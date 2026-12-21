// WHERE TO HOLD OR GO NEXT (the where head; docs/goals/M82.md § M82n): a small trained net that
// reads a player's view of the map's key areas by KIND (the red armour, the launcher, the quad:
// never a place by name, so one net serves every map that has them) and says which kind of area
// he holds 10 s on, or that he roams. Trained on people's recorded team matches (the se-roles lab's
// `--rows`, kits/shooterbots/train/where_train.py); a bot asks it what to claim (mind.hpp).
//
// THE VIEW (`where_view`, `kWhereInputs` floats, version `kWhereViewVersion`; a change to any of
// it is a new version, and a net trained on another is refused):
// - per kind (`kWhereKinds`, in `kWhereKindNames` order): the distance to its nearest area over
//   2048 units (2 when the map has none), the teammates holding one of its areas over 4, and 1 when
//   the player stands within one's radius;
// - the kind he holds now (a one-hot of 9: the kinds, then roaming);
// - his team's plan (a one-hot of 3: free, take, camp) and the kind of its first area (9).
// THE ANSWER (`kWhereOutputs` scores): one per kind, then roaming; `where_pick` takes the best.
//
// The rows a trainer reads and a bot's beliefs fill the same `WhereSeen`, so the two cannot
// drift. The item clocks and teammates' words were measured as extra inputs and left out: over 174
// recorded matches they moved the share of right answers when a player moves on from 41.6% to
// 43.1% and the whole from 82.3% to 82.4%.
//
// ge:summary The where head: a player's view of the key areas by kind, and the kind its net picks
// ge:keywords where-head where-to-go key-areas claim hold roam where_view where_pick genet m82n
// ge:skill shooterbots bots
// ge:test tests/shooterbots_where_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "shooterbots/net.hpp"

namespace ge::shooterbots {

inline constexpr int kWhereKinds = 8;
inline constexpr const char* kWhereKindNames[kWhereKinds] = {"ra",   "ya",   "rl",   "lg",
                                                             "quad", "pent", "ring", "mh"};
inline constexpr int kWhereRoam = kWhereKinds;  // the kind index of roaming (and of "none")
inline constexpr uint32_t kWhereViewVersion = 1001;
inline constexpr int kWhereInputs = 3 * kWhereKinds + (kWhereKinds + 1) + 3 + (kWhereKinds + 1);
inline constexpr int kWhereOutputs = kWhereKinds + 1;

// The kind index of an area's or an item's call word ("ra", "quad"), kWhereRoam when none.
int where_kind(std::string_view call);

struct WhereSeen {
  std::array<float, kWhereKinds> distance{};  // to the nearest of each kind, units (<0: none)
  std::array<int, kWhereKinds> mates{};       // teammates holding one of each kind
  std::array<bool, kWhereKinds> within{};     // standing within one of each kind's radius
  int held = kWhereRoam;                      // the kind held now
  int plan = 0;                               // the team's plan: 0 free, 1 take, 2 camp
  int plan_kind = kWhereRoam;                 // the kind of the plan's first area
};

void where_view(const WhereSeen& seen, std::span<float, kWhereInputs> out);

// Whether `net` was trained on this view (its version, inputs and answers).
bool where_net_fits(const Net& net);

// The where head that ships with the bots (kits/shooterbots/nets/where.genet, compiled in): the
// net sebot plays with when given none, and the one a server refining its own starts from.
std::span<const uint8_t> where_net_shipped();

// The where head in the .genet file at `path`; null, with why in `error`, when it does not read
// or was trained on another view.
std::shared_ptr<const Net> where_net_load(const std::string& path, std::string& error);

// The kind the net picks for `seen` (kWhereRoam: roam), with its share of the answer's weight
// (softmax) in `share` when given.
int where_pick(const Net& net, const WhereSeen& seen, NetScratch& scratch, float* share = nullptr);

}  // namespace ge::shooterbots
