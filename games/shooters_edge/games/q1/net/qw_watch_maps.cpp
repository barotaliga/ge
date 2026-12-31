// The watcher's maps found (qw_watch_maps.hpp).
//
// ge:summary The watcher's maps looked for in folders and packs, a refused version passed over
// ge:keywords watch-maps map-check checksum folders packs refused
// ge:skill net vfs
// ge:test tests/shooters_edge_qw_watch_maps_test.cpp
#include "shooters_edge/games/q1/net/qw_watch_maps.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>
#include <utility>

#include "shooters_edge/games/q1/net/qw_mapsum.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {

namespace fs = std::filesystem;

namespace {

constexpr size_t kMostKept = 4;

// "maps/<name>.bsp" with nothing in it that climbs: the server chose it.
bool map_path(const std::string& path) {
  return path.starts_with("maps/") && path.ends_with(".bsp") && path.size() > 9 &&
         path.find("..") == std::string::npos && path.find_first_of("\\:") == std::string::npos;
}

bool taken(const WatchMaps& m, const std::string& path, const std::vector<uint8_t>& bytes) {
  const MapChecksums sums = map_checksums(bytes);
  return sums.ok && std::find(m.refused.begin(), m.refused.end(), sent_checksum(path, sums)) ==
                        m.refused.end();
}

bool pack_name(const fs::path& p) {
  std::string end = p.extension().string();
  for (char& c : end) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  return end == ".pak" || end == ".pk3";
}

// The map in one folder: loose, in its own pack, then in the folder's packs, the last named first
// (as the game lays them over one another).
std::vector<uint8_t> in_folder(const WatchMaps& m, const fs::path& dir, const std::string& path) {
  std::vector<uint8_t> bytes;
  if (std::ifstream in(dir / path, std::ios::binary); in) {
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (taken(m, path, bytes)) return bytes;
  }
  const std::string stem = path.substr(0, path.size() - 4);
  std::vector<fs::path> packs;
  std::error_code ec;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
    if (pack_name(it->path())) packs.push_back(it->path());
  std::sort(packs.begin(), packs.end());
  packs.push_back(dir / (stem + ".pk3"));
  packs.push_back(dir / (stem + ".pak"));
  for (auto p = packs.rbegin(); p != packs.rend(); ++p) {
    std::error_code gone;
    if (!fs::is_regular_file(*p, gone)) continue;
    std::string why;
    if (ge::vfs::read_from_pack(p->string(), path, &bytes, &why) && taken(m, path, bytes))
      return bytes;
  }
  return {};
}

}  // namespace

std::vector<uint8_t> watch_map_file(const WatchMaps& m, const std::string& gamedir,
                                    const std::string& path) {
  if (!map_path(path)) return {};
  if (const auto it = m.kept.find(path); it != m.kept.end() && taken(m, path, it->second))
    return it->second;
  std::vector<std::string> under = {""};
  if (!gamedir.empty() && gamedir[0] != '.' && gamedir.find_first_of("/\\:") == std::string::npos)
    under.push_back(gamedir);
  for (const char* base : {"qw", "id1"})
    if (gamedir != base) under.emplace_back(base);
  for (const std::string& folder : m.folders) {
    if (folder.empty()) continue;
    for (const std::string& sub : under) {
      std::vector<uint8_t> bytes =
          in_folder(m, sub.empty() ? fs::path(folder) : fs::path(folder) / sub, path);
      if (!bytes.empty()) return bytes;
    }
  }
  return {};
}

void watch_map_keep(WatchMaps& m, const std::string& path, const std::vector<uint8_t>& bytes) {
  if (!map_path(path)) return;
  if (m.kept.size() >= kMostKept && !m.kept.contains(path)) m.kept.clear();
  m.kept[path] = bytes;
}

}  // namespace shooters_edge::net
