// A game's materials from its files (materials.hpp).
//
// ge:summary Reads a game's material scripts from its search path into one material book
// ge:keywords open_materials material_files materials scripts has_picture has_video
// ge:skill classic brush
// ge:test tests/classic_content_materials_test.cpp
#include "shooters_edge/classic/content/materials.hpp"

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <utility>

#include "vfs/search.hpp"

namespace ge::classic::content {

namespace {

// How a video's file starts.
constexpr uint8_t kVideoMark[2] = {0x84, 0x10};

bool plays(const SearchPath& files, std::string_view name) {
  std::string path(name);
  if (name.find_first_of("/\\") == std::string_view::npos) path.insert(0, "video/");
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, path, store);
  return bytes.size() >= 2 && bytes[0] == kVideoMark[0] && bytes[1] == kVideoMark[1];
}

std::string folded(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

// "maps/<name>.bsp" of a map named either way ("q3ctfx" or "maps/q3ctfx.bsp"), lower case.
std::string map_file_of(std::string_view map) {
  std::string out = folded(map);
  if (!out.starts_with("maps/")) out.insert(0, "maps/");
  if (!out.ends_with(".bsp")) out += ".bsp";
  return out;
}

// The scripts of the map pack open now that the files' own listing lacks, by name (a pack fills
// in under the game: listed after every mounted script, so a definition the game has wins).
void add_pack_scripts(const SearchPath& files, std::string_view map,
                      std::vector<std::string>& out) {
  OpenMapPack& slot = *files.map_pack;
  const std::scoped_lock held(slot.lock);
  if (slot.map.empty() || (!map.empty() && slot.map != map_file_of(map))) return;
  std::set<std::string> listed;
  for (const std::string& path : out) listed.insert(folded(path));
  std::vector<std::string> more;
  for (const ge::vfs::Listed& l : ge::vfs::list(slot.vfs)) {
    const std::string name = folded(l.name);
    if (!name.starts_with("scripts/") || !name.ends_with(".shader")) continue;
    if (name.find('/', 8) != std::string::npos || !listed.insert(name).second) continue;
    more.emplace_back(l.name);
  }
  std::sort(more.begin(), more.end());
  out.insert(out.end(), more.begin(), more.end());
}

}  // namespace

brush::MaterialFiles material_files(const SearchPath& files) {
  brush::MaterialFiles out;
  out.has_picture = [&files](std::string_view name) {
    // The mounted files, then the map pack open now, whose pictures fill in what they lack.
    const auto held = [&files](std::string_view file) {
      if (ge::vfs::find(files.vfs, file) != nullptr) return true;
      OpenMapPack& slot = *files.map_pack;
      const std::scoped_lock lock(slot.lock);
      return !slot.map.empty() && ge::vfs::find(slot.vfs, file) != nullptr;
    };
    return !brush::picture_file(name, held).empty();
  };
  out.has_video = [&files](std::string_view name) { return plays(files, name); };
  return out;
}

MaterialSet open_materials(const SearchPath& files, const brush::MaterialOptions& options,
                           std::string_view map, const brush::MaterialOptions* guests) {
  MaterialSet out;
  // A guest's script is its own file of the name, also where the played game has one of the same
  // name over it (two games of one family share a dozen: "sky", "liquid", "common").
  const auto text_of = [&](const std::string& path, bool guest, std::vector<uint8_t>& store) {
    if (const auto below = guest ? ge::vfs::find_below(files.vfs, path, files.guest_sources)
                                 : std::optional<ge::vfs::FileRef>();
        below && ge::vfs::read(files.vfs, *below, &store, nullptr))
      return std::string(store.begin(), store.end());
    const std::span<const uint8_t> bytes = find_file(files, path, store);
    return std::string(bytes.begin(), bytes.end());
  };
  const auto read = [&](std::span<const std::string> scripts, bool guest,
                        const brush::MaterialOptions& as) {
    std::vector<brush::ScriptFile> texts;
    texts.reserve(scripts.size());
    for (const std::string& path : scripts) {
      std::vector<uint8_t> store;
      texts.push_back({path, text_of(path, guest, store)});
    }
    return brush::read_materials(texts, material_files(files), as);
  };
  out.scripts = files_as_listed(files, "scripts/", ".shader", files.guest_sources);
  add_pack_scripts(files, map, out.scripts);
  out.book = read(out.scripts, false, options);
  if (files.guest_sources == 0) return out;
  // Another game's scripts apart: in one text a definition of theirs would be met before the played
  // game's, and a brace one of them leaves open would hide every script after it.
  const std::vector<std::string> theirs =
      files_as_listed(files, "scripts/", ".shader", 0, files.guest_sources);
  out.book.fill_in(read(theirs, true, guests != nullptr ? *guests : options));
  out.scripts.insert(out.scripts.end(), theirs.begin(), theirs.end());
  return out;
}

brush::MaterialRules material_rules_of(const Profile& content, bool multiplayer) {
  if (content.id != "rtcw") return brush::MaterialRules::q3;
  return multiplayer ? brush::MaterialRules::rtcw_multi : brush::MaterialRules::rtcw_single;
}

bool multiplayer_map(std::string_view map) {
  if (const size_t slash = map.find_last_of("/\\"); slash != std::string_view::npos)
    map.remove_prefix(slash + 1);
  return map.size() >= 3 && (map[0] == 'm' || map[0] == 'M') && (map[1] == 'p' || map[1] == 'P') &&
         map[2] == '_';
}

brush::MaterialRules material_rules_of_map(const Profile& content, std::string_view map) {
  return material_rules_of(content, multiplayer_map(map));
}

}  // namespace ge::classic::content
