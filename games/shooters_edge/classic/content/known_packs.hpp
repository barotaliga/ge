// WHAT EACH GAME'S DATA IS MADE OF, told apart by what the files hold: the tables the finder
// (find_games.hpp) knows a pack by, whatever it or its folder is called, and the list it checks a
// found game against. A new game hands in its rows here (docs/porting/content.md).
//
// - `kKnownPacks`: the packs the releases ship, by size and SHA-256. A file of that size is taken
//   for that pack, and the digest says whether it is whole.
// - `kDataParts`: what a game's packs must hold between them, a row a part: the maps, and one more
//   file only that part has (`sign`). A pack of a size nobody listed (another release, a pack
//   somebody put together) is still known by it: it is the part whose maps it holds most of
//   (`parts_of`). A part found in no pack of a game is missing whole; a map of it that is nowhere
//   is missing by name. A part of no maps (`maps` empty) is known by its size or its name alone.
//
// ge:summary Every classic game's released packs by digest, and the files its data must hold
// ge:keywords known-packs released-packs sha256 data-parts needed-files missing-files edition demo
// ge:keywords shareware point-release identify known_packs data_parts parts_of game-finder
// ge:skill classic
// ge:test tests/classic_content_find_games_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/profile.hpp"

namespace ge::classic::content {

struct KnownPack {
  std::string_view game;     // the content row's id
  std::string_view folder;   // the folder it belongs in ("id1", "hipnotic")
  std::string_view name;     // as it is called there ("pak0.pak")
  std::string_view release;  // for people: "the shareware, 1.06"
  uint64_t size = 0;
  std::string_view sha256;
};

// What a part is for the game it belongs to.
enum class PartUse : uint8_t {
  need,         // the full game does not play without it
  demo,         // the free demo's: a game of its own kind, never one the full game lacks
  update,       // a later patch's: nice to have, never missed
  multiplayer,  // the multiplayer half of a game whose two halves are apart
  single,       // the single player half
};

struct DataPart {
  std::string_view game, folder, name;  // as KnownPack's
  PartUse use = PartUse::need;
  std::string_view what;  // for people: "episodes 2 to 4"
  std::string_view maps;  // the maps' names, a space between ("" none: size or name only)
  std::string_view sign;  // a file only this part has ("" none)
};

std::span<const KnownPack> known_packs();
std::span<const DataPart> data_parts();

// The released pack of `size` bytes; null when none. Sizes are all different.
const KnownPack* known_pack_of_size(uint64_t size);
// The part `name` in `folder` of `game` is ("" any use but the demo's first); null when none.
const DataPart* part_named(std::string_view game, std::string_view folder, std::string_view name);

// The words of `maps`.
std::vector<std::string_view> maps_of(const DataPart& part);

// The parts a pack is, of the files it lists (lower case, '/' between): each part at least
// `kPartShare` of whose maps it holds. A demo only when it is no full game's part, and a game's
// mission pack only when it is not that game's base too. Empty: a mod's, or nobody's.
inline constexpr double kPartShare = 0.6;
std::vector<const DataPart*> parts_of(std::span<const std::string> files);

}  // namespace ge::classic::content
