// `secli bots keys`: THE KEYS MODEL TRAINED on games recorded both ways (docs/goals/M82.md § M82f;
// client/demos/mvd_keys.hpp the model's view and its guess, kits/shooterbots/train/keys_train.py
// the trainer). A multiview recording (.mvd) shows every player but none of their commands; a
// client recording (.qwd) of the same game keeps its player's. With the model, `secli bots train
// --keys=<model>` reads every player of every multiview recording into training rows.
//
//   bots keys <folder>...   every multiview recording found (with its subfolders) and the client
//       recordings of the same game beside it, paired by name: a game `<name>.mvd` with
//       `<name>.qwd` and `<name>-<n>.qwd` (one a player who recorded it; a name taken by an exact
//       match first, then by the longest multiview name it extends). Each client recording's
//       player is found among the multiview's (client/demos/mvd_keys.hpp's `pair_truth`), his
//       stretches labelled with the commands that ran in them, and their keys rows written a file
//       a game (`--rows`, default `keys-rows/`; a game whose file is there is not read again,
//       `--fresh` reads it again). Then the trainer runs over the folder: whole games held out
//       (`--held`, default 0.2), the search's and the model's numbers on them printed and kept
//       (`<rows>/report.json`), the net written (`--out`, default `keys.genet`; `--all` trains
//       it on every game once scored).
//
// Skipped, with the reason: a spectator's client recording (its commands moved a watcher), one
// whose player is not found in the multiview (another game or level), a map the install and
// `--map-dirs` lack. `--every=<n>` keeps every n-th stretch (default 2: neighbours are alike),
// `--most=<n>` reads at most n games, `--no-train` writes the rows alone; `--python`, `--trainer`
// (the keys trainer; default beside the bots' trainer), `--epochs`, `--width`, `--depth`,
// `--device` as `bots train`'s.
//
// ge:summary secli bots keys: the keys model trained on games recorded as multiview and client's
// ge:keywords secli bots-keys keys-model mvd multiview qwd pairing keys-rows reverse-training
// ge:keywords key-recovery held-out-games bot-ml
// ge:skill agent-interface shooterbots bots
// ge:test tests/shooters_edge_mvd_keys_test.cpp
#pragma once

#include <functional>
#include <string>

#include "cli/game/gamecli.hpp"
#include "shooter/world.hpp"

namespace shooters_edge::cli {

// A map's world by name, as `bots train` finds it (its install and `--map-dirs`); null with the
// reason when it is not there.
using TrainMap = std::function<const ge::shooter::MoveWorld*(const std::string&, std::string&)>;

// `bots keys`, its maps found by `map` and its trainer at `trainer` ("" not found).
int run_bots_keys(ge::gamecli::Ctx& ctx, const TrainMap& map, const std::string& trainer);

// A game's multiview recording and its client recordings, paired by name (`bots keys`'s rule).
struct KeysGame {
  std::string name, mvd;
  std::vector<std::string> qwds;
};
std::vector<KeysGame> keys_games(const std::vector<std::string>& files);

}  // namespace shooters_edge::cli
