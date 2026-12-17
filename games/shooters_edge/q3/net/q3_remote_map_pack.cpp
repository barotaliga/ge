// The window joined to a server of Quake III Arena (q3_remote.hpp): a level played out of its
// map pack, held or kept beside the map.
//
// ge:summary The window's packs for a Quake III level played out of its map pack, and where a
// ge:summary fetched one is kept
// ge:keywords q3 map-pack sv_mappack alias q3_window_packs q3_kept_pack_name keep beside-the-map
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_packs_test.cpp
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/q3/net/q3_packs.hpp"
#include "shooters_edge/q3/net/q3_remote.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"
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

std::vector<Q3Pack> q3_window_packs(const Remote& r, std::string_view system_info,
                                    std::string_view map) {
  std::vector<Q3Pack> packs;
  if (r.packs_from == nullptr) return packs;
  const ge::vfs::SearchPath& files = *r.packs_from;
  packs = q3_packs_mounted(files);
  if (map.empty() || q3_info_value(system_info, "sv_mapPack").empty()) return packs;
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
      Q3Pack pack;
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
  if (q3_info_value(system_info, "sv_mapPack").empty() || map.empty()) return fetched;
  const std::string_view of = q3_map_pack_of_alias(fetched);
  if (of.empty() || lower(of) != lower(map)) return fetched;
  const size_t slash = fetched.find('/');
  if (slash == std::string::npos) return fetched;
  return fetched.substr(0, slash) + "/maps/" + lower(map) + ".pk3";
}

}  // namespace shooters_edge::net
