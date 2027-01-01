// THE PACKS A SERVER TELLS ITS CLIENTS for the level it starts, for every game of the third
// generation: the packs it mounted with those the level needs marked, whether a client is sent
// one it lacks and must prove its own, and the bytes a pack goes down from.
//
// THE LEVEL'S MAP PLAYED OUT OF ITS MAP PACK (genres/shooter/map_pack_slot.hpp), when nothing the
// server mounted holds the map: a zip pack is listed last under its alias in the game folder's top
// (gen3/packs.hpp `map_pack_alias`), wanted, so a client that lacks it fetches it and mounts it as
// its own; our client is told its path too (`sv_mapPack`) and keeps it beside the map. A pack of
// another kind is no pack to a client of these games, and is not told.
//
// A pure server whose packs hold no client programs checks nobody: the game's own words say so
// once (`PacksToTell::unchecked`).
//
// ge:summary A third-generation server's packs told for a level: wanted, pure, sent, map packs
// ge:keywords gen3 server packs told sv_pure sv_allowdownload map-pack sv_mappack pack_bytes
// ge:keywords gen3_tell_packs told-packs alias download
// ge:skill net gen3
// ge:test tests/shooters_edge_q3_packs_test.cpp
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/packs.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"

namespace shooters_edge::net {

// What a server keeps of the packs it told, while it runs.
struct ToldPacks {
  // The map packs levels were played out of, by the alias clients fetch them under (".pk3" on): a
  // pack going down to a client is sent from these bytes, so one is replaced only when the pack
  // itself changed.
  std::vector<std::pair<std::string, std::vector<uint8_t>>> map_packs;
  bool unchecked_said = false;
};

struct PacksToTell {
  const ge::gen3::PackGame& game;
  std::string_view base;              // the game's own folder ("baseq3")
  std::string_view folder;            // where a map pack's alias goes: the mod's folder, or `base`
  std::string_view map;               // the level's map, by name
  std::span<const std::string> read;  // the files the rules read since the level began
  bool pure = false, sends = false;   // sv_pure, sv_allowdownload
  std::string map_repo = {};          // the map repositories told (`PackList::map_repo`)
  std::string_view unchecked = {};    // said once when `pure` cannot be held
};

namespace packs_told_detail {

inline void tell_map_pack(ToldPacks& told, const PacksToTell& now,
                          const ge::classic::content::SearchPath& files, ge::gen3::PackList& list) {
  namespace content = ge::classic::content;
  list.map_pack.clear();
  std::string file = "maps/" + std::string(now.map) + ".bsp";
  for (char& c : file) c = char(std::tolower(uint8_t(c)));
  if (ge::vfs::find(files.vfs, file) != nullptr) return;
  const content::MapPackOpen open = content::open_map_pack_of(files);
  if (open.map != file || open.name.empty()) return;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = content::find_file(files, open.name, store);
  ge::gen3::Pack pack;
  if (!ge::gen3::pack_of_zip(now.game, ge::gen3::map_pack_alias(now.folder, now.map), bytes, pack))
    return;
  pack.wanted = true;
  const std::string alias = pack.name + std::string(ge::gen3::kPackEnding);
  auto kept = std::find_if(told.map_packs.begin(), told.map_packs.end(),
                           [&](const auto& p) { return p.first == alias; });
  if (kept == told.map_packs.end())
    told.map_packs.emplace_back(alias, std::vector<uint8_t>(bytes.begin(), bytes.end()));
  else if (!std::equal(bytes.begin(), bytes.end(), kept->second.begin(), kept->second.end()))
    kept->second.assign(bytes.begin(), bytes.end());
  list.map_pack = open.name;
  list.packs.push_back(std::move(pack));
}

}  // namespace packs_told_detail

// `list` made for the level: told as it starts, and again when its rules read more files.
inline void gen3_tell_packs(ToldPacks& told, const PacksToTell& now,
                            const ge::classic::content::SearchPath& files, ge::gen3::PackList& list,
                            std::vector<std::string>& said) {
  list.packs = ge::gen3::packs_mounted(now.game, files.vfs);
  // A version kept from another server is no pack of this one's.
  std::erase_if(list.packs, [](const ge::gen3::Pack& p) {
    return ge::classic::content::read_map_version_name(p.name).has_value();
  });
  ge::gen3::packs_want_read(now.game, list.packs, files.vfs, now.map, now.read, now.base);
  list.sends = now.sends;
  list.pure = now.pure && ge::gen3::packs_checkable(list.packs);
  if (now.pure && !list.pure && !told.unchecked_said) {
    told.unchecked_said = true;
    said.emplace_back(now.unchecked);
  }
  packs_told_detail::tell_map_pack(told, now, files, list);
  list.map_repo = now.map_repo;
}

// The bytes of the pack a client asks for by `name` ("<folder>/arena.pk3"), or none: what a server
// end's `pack_bytes` answers. They stay while the server runs.
inline std::span<const uint8_t> gen3_told_bytes(const ToldPacks& told,
                                                const ge::classic::content::SearchPath& files,
                                                std::string_view name) {
  for (const auto& [alias, bytes] : told.map_packs)
    if (ge::vfs::same_name(alias, name)) return bytes;
  return ge::gen3::pack_file(files.vfs, name);
}

}  // namespace shooters_edge::net
