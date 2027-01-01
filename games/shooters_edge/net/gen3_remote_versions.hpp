// A LEVEL IN THE SERVER'S VERSION, for every game of the third generation: these games tell a map's
// version by the pack it lies in (its id, among the packs the server's system info names).
//
// A pack the server has in another version than the window's is kept beside it under a version's
// name ("yard-v1a2b3c4d.pk3", the id; classic/content/map_version_name.hpp) and read only while a
// server that plays it is joined: `gen3_shut` says what is passed over meanwhile.
//
// THE PLAYER'S MAP SITES (`cl_map_sources`, map_sites.hpp) are asked when the window does not hold
// the level in the server's version and the server's own pack did not come (it sends none, or
// `cl_allowdownload` is 0): a pack of another version is passed over. Once a level, and never for
// one in the game's own packs.
//
// ge:summary A third-generation server's version of a level: known by its pack's id, fetched from
// ge:summary the player's map sites, kept beside his own, and which packs are passed over for it
// ge:keywords gen3-remote map-version pack-id version-pack gen3_shut gen3_sites_start
// ge:keywords gen3_sites_step gen3_level_right cl_map_sources map-sites
// ge:skill net gen3
// ge:test tests/shooters_edge_q3_map_version_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/packs.hpp"
#include "gen3/server_end.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"
#include "shooters_edge/net/map_sites.hpp"
#include "shooters_edge/net/remote.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {

// The sites asked for a joined level's map.
struct Gen3Sites {
  std::string map_sources;              // `cl_map_sources` at the connect
  ge::classic::content::WebConfig web;  // and how the web is asked
  ge::shooter::MapRepoFetch fetch;
  std::string asked_for;  // the level they were asked for: once each
  // The pack the server would not send while the level was not held, and its words ("" none).
  std::string refused, refused_why;
};

namespace gen3_remote_detail {

inline bool is_named(const std::vector<ge::gen3::NamedPack>& named, uint32_t id) {
  return std::any_of(named.begin(), named.end(),
                     [id](const ge::gen3::NamedPack& p) { return p.id == id; });
}

inline uint32_t source_id(const ge::gen3::PackGame& game, const ge::vfs::Source& source) {
  ge::gen3::Pack pack;
  return ge::gen3::pack_of_zip(game, "", source.bytes, pack) ? pack.id : 0;
}

inline std::string file_stem(std::string_view path) {
  path = path.substr(path.find_last_of("/\\") + 1);
  return std::string(path.substr(0, path.rfind('.')));
}

}  // namespace gen3_remote_detail

// A flag a source of `files`, for `Remote::shut_packs`: what a server that checks packs does not
// name; a version another server plays; and, when a pack the server names holds the level `map`,
// the player's own pack with the level in another version.
inline std::vector<bool> gen3_shut(const ge::gen3::PackGame& game, const ge::vfs::SearchPath& files,
                                   std::string_view system_info, const std::string& map) {
  using namespace gen3_remote_detail;
  std::vector<bool> shut = ge::gen3::packs_unlisted(files, system_info);
  if (!shut.empty()) return shut;  // the packs named alone: the versions are settled with them
  shut.resize(files.sources.size());
  const std::vector<ge::gen3::NamedPack> named = ge::gen3::packs_referenced(system_info);
  const std::string level = "maps/" + map + ".bsp";
  std::vector<size_t> own;
  bool served = false;
  for (size_t n = 0; n < files.sources.size(); n++) {
    const ge::vfs::Source& source = files.sources[n];
    if (source.kind != ge::vfs::SourceKind::zip) continue;
    const bool version =
        ge::classic::content::read_map_version_name(file_stem(source.path)).has_value();
    const bool holds = !map.empty() && ge::vfs::zip_find(source.zip, level) != nullptr;
    if (!version && !holds) continue;
    if (is_named(named, source_id(game, source)))
      served = served || holds;
    else if (version)
      shut[n] = true;
    else if (!game.stock(source.game + "/" + file_stem(source.path)))
      own.push_back(n);
  }
  if (served)
    for (const size_t n : own) shut[n] = true;
  return shut;
}

// The window holds the level as the server plays it: in the game's own packs or one the server
// names. One in another pack of the player's, or loose, may be another version.
inline bool gen3_level_right(const ge::gen3::PackGame& game, const Remote& r,
                             std::string_view system_info, const std::string& map) {
  using namespace gen3_remote_detail;
  if (r.packs_from == nullptr) return false;
  const ge::vfs::FileRef* at = ge::vfs::find(*r.packs_from, "maps/" + map + ".bsp");
  if (at == nullptr) return false;
  const ge::vfs::Source& source = r.packs_from->sources[at->source];
  return source.kind == ge::vfs::SourceKind::zip &&
         (game.stock(source.game + "/" + file_stem(source.path)) ||
          is_named(ge::gen3::packs_referenced(system_info), source_id(game, source)));
}

// The sites asked for the level `map`, `held` the packs the window has for it; true when they were.
inline bool gen3_sites_start(const ge::gen3::PackGame& game, Remote& r, Gen3Sites& q,
                             std::string_view system_info, const std::string& map,
                             std::span<const ge::gen3::Pack> held,
                             std::vector<std::string>& said) {
  if (q.asked_for == map || !r.keep_pack || gen3_level_right(game, r, system_info, map))
    return false;
  std::vector<uint32_t> wanted;
  for (const ge::gen3::NamedPack& told : ge::gen3::packs_referenced(system_info))
    if (!game.stock(told.name) &&
        std::none_of(held.begin(), held.end(),
                     [&](const ge::gen3::Pack& p) { return p.id == told.id; }))
      wanted.push_back(told.id);
  // Nothing named that is missing: only a level held nowhere is looked for, by its name alone, and
  // not for a server here, which plays what the window can draw.
  if (wanted.empty() && (r.packs_from == nullptr || ge::gen3::this_machine(r.server) ||
                         ge::vfs::find(*r.packs_from, "maps/" + map + ".bsp") != nullptr))
    return false;
  ge::shooter::MapRepoOptions o;
  o.accept_pack = [wanted, game](std::span<const uint8_t> bytes) {
    ge::gen3::Pack pack;
    return ge::gen3::pack_of_zip(game, "", bytes, pack) &&
           (wanted.empty() || std::find(wanted.begin(), wanted.end(), pack.id) != wanted.end());
  };
  if (!map_sites_ask(q.fetch, q.map_sources, map, q.web, std::move(o), double(r.now_us) * 1e-6))
    return false;
  q.asked_for = map;
  said.push_back("Looking for the server's " + map + " on your map sites");
  return true;
}

// One step of that: waiting, or over with the level's pack kept (`came`) or none to be had.
enum class SitesStep : uint8_t { waiting, came, nowhere };

inline SitesStep gen3_sites_step(const ge::gen3::PackGame& game, Remote& r, Gen3Sites& q,
                                 std::string_view system_info, std::vector<std::string>& said) {
  if (!ge::shooter::map_repo_step(q.fetch, double(r.now_us) * 1e-6)) return SitesStep::waiting;
  const ge::shooter::MapRepoFetch done = std::exchange(q.fetch, {});
  for (const std::string& line : done.said) said.push_back(line);
  std::string name, why;
  std::vector<uint8_t> bytes;
  ge::gen3::Pack pack;
  if (!ge::shooter::map_repo_file(done, &name, &bytes, &why) ||
      !ge::gen3::pack_of_zip(game, "", bytes, pack))
    return SitesStep::nowhere;
  // Under the server's name for it, in the game's folder when it named none.
  std::string file;
  for (const ge::gen3::NamedPack& told : ge::gen3::packs_referenced(system_info))
    if (told.id == pack.id) file = told.name;
  if (file.empty()) {
    for (const ge::vfs::Source& source : r.packs_from->sources)
      if (!source.game.empty()) file = source.game + "/" + q.asked_for;
  }
  if (!r.keep_pack(file + std::string(ge::gen3::kPackEnding), bytes, why)) {
    said.push_back(q.asked_for + " came but was not kept: " + why);
    return SitesStep::nowhere;
  }
  said.push_back(map_came_words(q.asked_for, ge::shooter::map_repo_page(done)));
  return SitesStep::came;
}

}  // namespace shooters_edge::net
