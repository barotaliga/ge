// A map's pack found and held open (map_pack_slot.hpp).
//
// ge:summary The map pack slot: the places searched in order, the open pack read and swapped
// ge:keywords map-pack slot find_map_pack read_through_map_pack archive-root on-disk any-case
// ge:skill shooter
// ge:test tests/shooter_map_pack_slot_test.cpp
#include "shooter/map_pack_slot.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace ge::shooter {

namespace fs = std::filesystem;

namespace {

std::string folded(std::string_view name) {
  std::string out(name);
  for (char& c : out) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

bool ends_in(std::string_view name, std::string_view ending) {
  return name.size() > ending.size() && name.substr(name.size() - ending.size()) == ending;
}

// The folder `name` ('/' separated, lower case) under `root` on disk, each part matched in any
// letter case; empty when there is none.
fs::path folder_any_case(const fs::path& root, std::string_view name) {
  fs::path at = root;
  std::error_code ec;
  for (size_t from = 0; from < name.size();) {
    size_t to = name.find('/', from);
    if (to == std::string_view::npos) to = name.size();
    const std::string_view part = name.substr(from, to - from);
    from = to + 1;
    if (part.empty()) continue;
    fs::path next;
    for (const fs::directory_entry& e : fs::directory_iterator(at, ec)) {
      if (folded(e.path().filename().string()) == part && e.is_directory(ec)) {
        next = e.path();
        break;
      }
    }
    if (next.empty()) return {};
    at = std::move(next);
  }
  return at;
}

// The candidate `held`, named `name`, tried as the pack of `map`.
bool take(const std::string& name, std::vector<uint8_t> held, const std::string& map,
          FoundMapPack* out) {
  std::string why;
  if (!ge::vfs::open_map_pack(name, std::move(held), map, &out->vfs, &why)) return false;
  out->name = name;
  out->from.clear();
  return true;
}

// Place 1 and 2: a mounted file named as the map's pack, beside the map and then (archives'
// entries only) in a top folder.
bool from_mounted(const ge::vfs::SearchPath& mounted, const std::string& map, FoundMapPack* out) {
  const size_t slash = map.rfind('/');
  std::string why;
  for (const bool top : {false, true}) {
    if (top && slash == std::string::npos) break;  // the map is in the top folder: tried already
    for (const std::string_view ending : ge::vfs::kMapPackEndings) {
      const std::string beside = ge::vfs::map_pack_name(map, ending);
      if (beside.empty()) return false;
      const std::string at = top ? beside.substr(slash + 1) : beside;
      const ge::vfs::FileRef* ref = ge::vfs::find(mounted, at);
      if (ref == nullptr) continue;
      if (top && mounted.sources[ref->source].kind == ge::vfs::SourceKind::directory) continue;
      std::vector<uint8_t> held;
      if (!ge::vfs::read(mounted, *ref, &held, &why)) continue;
      if (!take(beside, std::move(held), map, out)) continue;
      if (top) out->from = at;
      return true;
    }
  }
  return false;
}

// Place 3: the game folder on disk, the map's own folder listed once.
bool from_disk(const std::string& folder, const std::string& map, FoundMapPack* out) {
  if (folder.empty()) return false;
  const size_t slash = map.rfind('/');
  const std::string dir_name = slash == std::string::npos ? std::string() : map.substr(0, slash);
  const fs::path dir = folder_any_case(folder, dir_name);
  std::error_code ec;
  if (dir.empty() || !fs::is_directory(dir, ec)) return false;
  const std::string stem = ge::vfs::map_pack_name(map, "");
  if (stem.empty()) return false;
  const std::string_view file_stem =
      std::string_view(stem).substr(dir_name.empty() ? 0 : slash + 1);
  // Every file there named as this map's pack, the ending looked for first first.
  std::vector<std::pair<size_t, fs::path>> found;
  for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
    const std::string file = folded(e.path().filename().string());
    if (file.size() <= file_stem.size() || file.compare(0, file_stem.size(), file_stem) != 0) {
      continue;
    }
    for (size_t i = 0; i < ge::vfs::kMapPackEndings.size(); ++i) {
      if (file.compare(file_stem.size(), std::string::npos, ge::vfs::kMapPackEndings[i]) == 0) {
        found.emplace_back(i, e.path());
      }
    }
  }
  std::sort(found.begin(), found.end());
  for (const auto& [rank, at] : found) {
    if (!fs::is_regular_file(at, ec)) continue;
    std::ifstream f(at, std::ios::binary);
    if (!f) continue;
    std::vector<uint8_t> held((std::istreambuf_iterator<char>(f)),
                              std::istreambuf_iterator<char>());
    std::string name = stem;
    name += ge::vfs::kMapPackEndings[rank];
    if (take(name, std::move(held), map, out)) return true;
  }
  return false;
}

// `name` out of the pack `vfs`, copied into `store`.
std::span<const uint8_t> from_pack(const ge::vfs::SearchPath& vfs, std::string_view name,
                                   std::vector<uint8_t>& store) {
  const ge::vfs::FileRef* ref = ge::vfs::find(vfs, name);
  std::string why;
  if (ref == nullptr || !ge::vfs::read(vfs, *ref, &store, &why)) return {};
  return store;
}

}  // namespace

bool find_map_pack(const MapPackPlaces& places, const std::string& map, FoundMapPack* out) {
  if (places.mounted != nullptr && from_mounted(*places.mounted, map, out)) return true;
  return from_disk(places.folder, map, out);
}

namespace {

void hold(MapPackSlot& slot, const std::string& map, FoundMapPack&& found) {
  slot.map = map;
  slot.name = std::move(found.name);
  slot.from = std::move(found.from);
  slot.vfs = std::move(found.vfs);
}

}  // namespace

std::span<const uint8_t> read_through_map_pack(MapPackSlot& slot, const MapPackPlaces& places,
                                               std::string_view name, std::vector<uint8_t>& store,
                                               bool peek) {
  const std::scoped_lock held(slot.lock);
  const std::string map = folded(name);
  if (!ends_in(map, places.map_ending)) {
    if (slot.map.empty()) return {};
    if (!slot.from.empty() && map == slot.name && places.mounted != nullptr) {
      return from_pack(*places.mounted, slot.from, store);
    }
    return from_pack(slot.vfs, name, store);
  }
  // The open pack's own map, or a map it holds as any other file (a model that is a map).
  if (!slot.map.empty()) {
    if (const std::span<const uint8_t> b = from_pack(slot.vfs, name, store); !b.empty()) return b;
  }
  FoundMapPack found;
  if (!find_map_pack(places, map, &found)) return {};
  const std::span<const uint8_t> bytes = from_pack(found.vfs, name, store);
  if (!peek && !bytes.empty()) hold(slot, map, std::move(found));
  return bytes;
}

void note_map_read(MapPackSlot& slot, const MapPackPlaces& places, std::string_view name,
                   std::span<const uint8_t> bytes) {
  std::string map = folded(name);
  if (!ends_in(map, places.map_ending)) return;
  const std::scoped_lock held(slot.lock);
  if (slot.map == map) return;
  FoundMapPack found;
  if (!ge::vfs::open_appended_map_pack(map, bytes, &found.vfs)) return;
  found.name = map;
  hold(slot, map, std::move(found));
}

MapPackOpen open_map_pack(MapPackSlot& slot) {
  const std::scoped_lock held(slot.lock);
  return {slot.map, slot.name, slot.vfs.files};
}

bool refresh_map_pack(MapPackSlot& slot, const MapPackPlaces& places, std::string_view map_file) {
  const std::scoped_lock held(slot.lock);
  const std::string map = folded(map_file);
  FoundMapPack found;
  const bool any = find_map_pack(places, map, &found);
  if (!any) found = {};
  hold(slot, any ? map : std::string(), std::move(found));
  return any;
}

ge::vfs::NamedFiles map_pack_files(MapPackSlot& slot) {
  ge::vfs::NamedFiles out;
  const std::scoped_lock held(slot.lock);
  std::string why;
  for (const ge::vfs::Listed& l : ge::vfs::list(slot.vfs)) {
    std::vector<uint8_t> bytes;
    if (ge::vfs::read(slot.vfs, l.ref, &bytes, &why)) {
      out.emplace_back(std::string(l.name), std::move(bytes));
    }
  }
  return out;
}

}  // namespace ge::shooter
