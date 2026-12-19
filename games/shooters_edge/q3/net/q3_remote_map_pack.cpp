// The window joined to a server of Quake III Arena (q3_remote.hpp): a level played out of its
// map pack, held or kept beside the map; a map the window lacks fetched from the server's map
// repositories.
//
// ge:summary The window's packs for a Quake III level played out of its map pack, where a fetched
// ge:summary one is kept, and the level's map fetched from the server's map repositories
// ge:keywords q3 map-pack sv_mappack alias q3_window_packs q3_kept_pack_name keep beside-the-map
// ge:keywords sv_maprepo cl_map_repo map-repository q3_repo_start
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_packs_test.cpp
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/q3/net/q3_packs.hpp"
#include "shooters_edge/q3/net/q3_remote.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace shooters_edge::net {
namespace {

std::string lower(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

// The pack endings a client of this game mounts: zips.
constexpr std::array<std::string_view, 3> kZipEndings = {".pk3", ".pkz", ".zip"};

}  // namespace

std::vector<ge::gen3::Pack> q3_window_packs(const Remote& r, std::string_view system_info,
                                            std::string_view map) {
  std::vector<ge::gen3::Pack> packs;
  if (r.packs_from == nullptr) return packs;
  const ge::vfs::SearchPath& files = *r.packs_from;
  packs = q3_packs_mounted(files);
  if (map.empty() || ge::gen3::packet_info_value(system_info, "sv_mapPack").empty()) return packs;
  const std::string file = "maps/" + lower(map) + ".bsp";
  if (ge::vfs::find(files, file) != nullptr) return packs;  // a mounted pack's map
  // The map's pack beside it: one the mount listed, else one written since in a game folder
  // (the folders mounted, the last first), as the window opens it with its map.
  for (const std::string_view ending : kZipEndings) {
    const std::string name = "maps/" + lower(map) + std::string(ending);
    std::vector<std::vector<uint8_t>> candidates;
    std::string why;
    if (const ge::vfs::FileRef* at = ge::vfs::find(files, name); at != nullptr) {
      std::vector<uint8_t> bytes;
      if (ge::vfs::read(files, *at, &bytes, &why)) candidates.push_back(std::move(bytes));
    }
    for (size_t n = files.sources.size(); n-- > 0;) {
      const ge::vfs::Source& source = files.sources[n];
      if (source.kind != ge::vfs::SourceKind::directory) continue;
      const std::filesystem::path on_disk =
          ge::classic::content::on_disk_any_case(source.path, name);
      std::error_code ec;
      if (on_disk.empty() || !std::filesystem::is_regular_file(on_disk, ec)) continue;
      std::ifstream in(on_disk, std::ios::binary);
      candidates.emplace_back(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    for (const std::vector<uint8_t>& bytes : candidates) {
      ge::vfs::Zip zip;
      ge::gen3::Pack pack;
      if (!ge::vfs::read_zip(bytes, &zip, &why) || ge::vfs::zip_find(zip, file) == nullptr ||
          !q3_pack_of_zip("maps/" + lower(map), bytes, pack))
        continue;
      packs.push_back(std::move(pack));
      return packs;
    }
  }
  return packs;
}

std::string q3_kept_pack_name(std::string_view system_info, std::string_view map,
                              const std::string& fetched) {
  if (ge::gen3::packet_info_value(system_info, "sv_mapPack").empty() || map.empty()) return fetched;
  const std::string_view of = ge::gen3::map_pack_of_alias(fetched);
  if (of.empty() || lower(of) != lower(map)) return fetched;
  const size_t slash = fetched.find('/');
  if (slash == std::string::npos) return fetched;
  return fetched.substr(0, slash) + "/maps/" + lower(map) + ".pk3";
}

bool q3_repo_start(Remote& r, Q3Remote& q, std::string_view system_info,
                   std::vector<std::string>& said) {
  ge::shooter::map_repo_cancel(q.repo);
  q.repo = {};
  q.repo_game = ge::gen3::packet_info_value(system_info, "fs_game");
  const std::string told = ge::gen3::packet_info_value(system_info, "sv_mapRepo");
  if (told.empty() || q.loading.empty() || !r.keep_file || r.packs_from == nullptr) return false;
  if (r.setting && r.setting("cl_map_repo") == "0") return false;
  // Held already: the map in a mounted pack or loose, or its pack beside it.
  if (ge::vfs::find(*r.packs_from, "maps/" + lower(q.loading) + ".bsp") != nullptr ||
      q3_window_packs(r, system_info, q.loading).size() > q3_packs_mounted(*r.packs_from).size())
    return false;
  std::string game;
  std::vector<ge::shooter::MapRepo> repos;
  if (!ge::shooter::read_map_repo_told(told, &game, &repos)) return false;
  ge::shooter::map_repo_start(q.repo, std::move(repos), std::move(game), lower(q.loading), {},
                              double(r.now_us) * 1e-6);
  if (q.repo.state != ge::shooter::MapRepoState::running) {
    q.repo = {};
    return false;
  }
  said.push_back("Fetching " + q.loading + " from the server's map repository");
  return true;
}

bool q3_repo_step(Remote& r, Q3Remote& q, std::vector<std::string>& said) {
  if (!ge::shooter::map_repo_step(q.repo, double(r.now_us) * 1e-6)) return false;
  const ge::shooter::MapRepoFetch done = std::exchange(q.repo, {});
  for (const std::string& line : done.said) said.push_back(line);
  std::string name, why;
  std::vector<uint8_t> bytes;
  if (ge::shooter::map_repo_file(done, &name, &bytes, &why)) {
    r.keep_file(q.repo_game, name, bytes, nullptr);
    said.push_back(q.loading + " came from " + ge::shooter::map_repo_page(done));
  } else {
    said.push_back("No map repository gave " + q.loading + " (" +
                   (done.error.empty() ? why : done.error) + "): the server's own packs instead");
  }
  return true;
}

}  // namespace shooters_edge::net
