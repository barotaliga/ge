// The plan: each need looked up loose, in the map's own pack, then in the mounted archives.
//
// ge:summary plan_map_pack and loose_maps: a map's needs resolved against the search path
// ge:keywords map-pack plan_map_pack loose_maps map_needs repack
// ge:skill classic vfs brush
// ge:test tests/classic_content_map_pack_build_test.cpp
#include "shooters_edge/classic/content/map_pack_build.hpp"

#include <filesystem>
#include <set>
#include <system_error>

#include "brush/map.hpp"
#include "brush/map_needs.hpp"
#include "brush/read.hpp"

namespace ge::classic::content {
namespace {

namespace fs = std::filesystem;

struct Found {
  NeedState state = NeedState::missing;
  std::vector<uint8_t> bytes;
  std::string on_disk;  // a loose file's path, "" for a pack's
  std::string folder;   // the game folder a loose file is in
};

// Where `name` is: loose in a game folder (mounted, or written since), in an archive the game
// mounted, or (`own_pack`: the map came out of its pack, which is open) in the map's own pack.
Found resolve(const SearchPath& files, const std::string& name, bool own_pack) {
  Found f;
  std::string why;
  if (const ge::vfs::FileRef* ref = ge::vfs::find(files.vfs, name); ref != nullptr) {
    const ge::vfs::Source& src = files.vfs.sources[ref->source];
    if (src.kind != ge::vfs::SourceKind::directory) {
      f.state = NeedState::installed;
      return f;
    }
    if (ge::vfs::read(files.vfs, *ref, &f.bytes, &why)) {
      f.state = NeedState::packed;
      f.folder = src.path;
      f.on_disk =
          (fs::path(src.path) / std::string(ge::vfs::stored_name(files.vfs, *ref))).string();
      return f;
    }
  }
  std::error_code ec;
  if (!files.folder.empty())
    if (const fs::path at = on_disk_any_case(files.folder, name);
        !at.empty() && fs::is_regular_file(at, ec)) {
      std::vector<uint8_t> store;
      const std::span<const uint8_t> b = find_file(files, name, store);
      if (!b.empty()) {
        f.bytes.assign(b.begin(), b.end());
        f.state = NeedState::packed;
        f.folder = files.folder;
        f.on_disk = at.string();
        return f;
      }
    }
  std::vector<uint8_t> store;
  if (!own_pack) return f;
  if (const std::span<const uint8_t> b = find_file(files, name, store); !b.empty()) {
    f.bytes.assign(b.begin(), b.end());
    f.state = NeedState::packed;
    f.folder = files.folder;
  }
  return f;
}

}  // namespace

bool plan_map_pack(const SearchPath& files, const Profile& content, std::string_view map,
                   MapPackPlan& out, std::string& error) {
  out = MapPackPlan{};
  out.map_file = asset_path(content.maps, map);
  for (char& c : out.map_file) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  Found self = resolve(files, out.map_file, true);
  const bool own_pack = self.state == NeedState::packed && self.on_disk.empty();
  if (self.state == NeedState::installed) {
    error = out.map_file +
            " is in an archive the game already mounts, so it needs no map pack; "
            "next: pick a map that is a loose file (secli map pack --all lists them)";
    return false;
  }
  if (self.state == NeedState::missing) {
    error = "the game's files hold no " + out.map_file +
            "; next: put the map in the game folder's maps folder";
    return false;
  }
  ge::brush::Map bsp;
  std::string why;
  if (!ge::brush::read_bsp(self.bytes, &bsp, &why)) {
    error = out.map_file + " does not read: " + why;
    return false;
  }
  out.folder = self.folder;
  out.lines.push_back(
      {out.map_file, "map", "", NeedState::packed, false, uint64_t(self.bytes.size())});
  out.bytes = self.bytes.size();
  out.packed = 1;
  if (!self.on_disk.empty()) out.loose.push_back(self.on_disk);
  out.files.emplace_back(out.map_file, std::move(self.bytes));
  std::vector<std::string> shared;
  std::set<std::string> taken = {out.map_file};
  for (const ge::brush::MapNeed& need : ge::brush::map_needs(bsp, out.map_file)) {
    MapPackLine line;
    line.path = need.any_of.front();
    line.kind = std::string(ge::brush::need_name(need.kind));
    line.from = need.from;
    line.optional = need.optional;
    Found got;
    for (const std::string& at : need.any_of) {
      Found f = resolve(files, at, own_pack);
      if (f.state == NeedState::missing) continue;
      line.path = at;
      got = std::move(f);
      break;
    }
    line.state = got.state;
    if (got.state == NeedState::packed) {
      if (!taken.insert(line.path).second) continue;  // two needs met by one file
      line.size = got.bytes.size();
      out.bytes += line.size;
      ++out.packed;
      if (!got.on_disk.empty())
        (need.kind == ge::brush::NeedKind::beside ? out.loose : shared).push_back(got.on_disk);
      out.files.emplace_back(line.path, std::move(got.bytes));
    } else if (got.state == NeedState::installed) {
      ++out.installed;
    } else if (!need.optional) {
      ++out.missing;
    } else {
      continue;  // an optional need nothing holds is not worth a line
    }
    out.lines.push_back(std::move(line));
  }
  out.own_loose = out.loose.size();
  out.loose.insert(out.loose.end(), shared.begin(), shared.end());
  return true;
}

std::vector<std::string> loose_maps(const SearchPath& files, const Profile& content) {
  std::set<std::string> names;
  for (const ge::vfs::Listed& l : ge::vfs::list(files.vfs)) {
    if (files.vfs.sources[l.ref.source].kind != ge::vfs::SourceKind::directory) continue;
    const std::string_view n = asset_name(content.maps, l.name);
    if (!n.empty() && n.find('/') == std::string_view::npos) names.emplace(n);
  }
  return {names.begin(), names.end()};
}

}  // namespace ge::classic::content
