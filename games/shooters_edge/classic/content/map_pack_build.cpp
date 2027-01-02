// The plan: each need looked up loose, in the map's own pack, then in the mounted archives.
//
// ge:summary plan_map_pack and loose_maps: a map's needs resolved against the search path
// ge:keywords map-pack plan_map_pack loose_maps map_needs repack material-needs shader-scripts
// ge:keywords write_planned_map_pack pk3
// ge:skill classic vfs bsp
// ge:test tests/classic_content_map_pack_build_test.cpp
#include "shooters_edge/classic/content/map_pack_build.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <system_error>

#include "audio/sound_file.hpp"
#include "bsp/map.hpp"
#include "bsp/map_needs.hpp"
#include "bsp/material.hpp"
#include "bsp/read.hpp"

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

std::string lower(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

// A sound's places with the other endings it may have, the one the game would play first.
std::vector<std::string> under_any_ending(const SearchPath& files,
                                          const std::vector<std::string>& any_of) {
  std::vector<std::string> out;
  for (const std::string& at : any_of) {
    std::vector<std::string> names = ge::audio::sound_names(at);
    if (const int plays = ge::vfs::find_any(files.vfs, names, nullptr); plays > 0)
      std::rotate(names.begin(), names.begin() + plays, names.begin() + plays + 1);
    out.insert(out.end(), names.begin(), names.end());
  }
  return out;
}

// One thing a 46 map's materials need, beside what the map names itself.
struct MaterialNeed {
  std::string kind;  // "material" (its script) or "picture"
  std::string from;  // the material that asks for it
  std::vector<std::string> any_of;
};

// The places a picture written as `name` is read from: the name itself, and a `.tga` also as
// the `.jpg` of the same name; a name with no picture's ending as either (a plain material).
std::vector<std::string> picture_places(std::string_view name) {
  const std::string n = lower(name);
  const size_t dot = n.rfind('.');
  const std::string ending = dot == std::string::npos || n.find('/', dot) != std::string::npos
                                 ? std::string()
                                 : n.substr(dot);
  if (ending == ".tga") return {n, n.substr(0, dot) + ".jpg"};
  if (ending == ".jpg" || ending == ".pcx" || ending == ".bmp" || ending == ".png") return {n};
  return {n + ".tga", n + ".jpg"};
}

// A 46 map's materials followed (M76): every name its surfaces and fog volumes give, to the
// script that defines it and every picture that definition draws (its stages' frames, its sky
// box's sides), or, with no definition, the plain picture of that name. The scripts are the
// game's listing, then (`own_pack`) the map's own pack's, as the game reads them.
std::vector<MaterialNeed> material_needs(const SearchPath& files, const ge::bsp::Map& bsp,
                                         bool own_pack) {
  std::vector<MaterialNeed> out;
  if (bsp.family != ge::bsp::Family::v46) return out;
  std::vector<std::string> names;
  std::set<std::string> named;
  const auto name = [&](std::string_view n) {
    const std::string key = ge::bsp::material_key(n);
    if (!key.empty() && key != "noshader" && named.insert(key).second) names.push_back(key);
  };
  for (const ge::bsp::Texture& t : bsp.textures) name(t.name);
  for (const ge::bsp::Fog& f : bsp.fogs) name(f.material);
  if (names.empty()) return out;
  std::vector<ge::bsp::ScriptFile> scripts;
  std::set<std::string> listed;
  for (const std::string& path : files_as_listed(files, "scripts/", ".shader")) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_file(files, path, store);
    listed.insert(lower(path));
    scripts.push_back({lower(path), std::string(bytes.begin(), bytes.end())});
  }
  if (own_pack)
    for (auto& [path, bytes] : open_map_pack_files(files)) {
      const std::string low = lower(path);
      if (low.starts_with("scripts/") && low.ends_with(".shader") && listed.insert(low).second)
        scripts.push_back({low, std::string(bytes.begin(), bytes.end())});
    }
  const ge::bsp::MaterialBook book = ge::bsp::read_materials(scripts);
  for (const std::string& key : names) {
    const ge::bsp::Material* m = book.find(key);
    if (m == nullptr || m->file.empty()) {  // a plain material: the picture of its name
      out.push_back({"picture", key, picture_places(key)});
      continue;
    }
    out.push_back({"material", key, {lower(m->file)}});
    for (const ge::bsp::Stage& stage : m->stages)
      for (const ge::bsp::Layer& layer : stage.layers)
        for (const ge::bsp::Picture& p : layer.frames)
          if (p.kind == ge::bsp::PictureKind::file && !p.name.empty())
            out.push_back({"picture", key, picture_places(p.name)});
    for (const std::string* base : {&m->sky_outer, &m->sky_inner})
      if (!base->empty())
        for (int side = 0; side < 6; side++)
          out.push_back({"picture", key, picture_places(ge::bsp::sky_side(*base, side))});
  }
  return out;
}

}  // namespace

bool plan_map_pack(const SearchPath& files, const Profile& content, std::string_view map,
                   MapPackPlan& out, std::string& error) {
  out = MapPackPlan{};
  const HoldFolderListings
      listings;  // a thousand pictures looked up on disk: list each folder once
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
  ge::bsp::Map bsp;
  std::string why;
  if (!ge::bsp::read_bsp(self.bytes, &bsp, &why)) {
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
  // Every need of the map's own (its entities, sky, textures, the files beside it), then its
  // materials' scripts and pictures (a 46 map's).
  struct Asked {
    std::string kind, from;
    std::vector<std::string> any_of;
    bool optional = false, beside = false;
  };
  std::vector<Asked> asked;
  for (const ge::bsp::MapNeed& need : ge::bsp::map_needs(bsp, out.map_file))
    asked.push_back({std::string(ge::bsp::need_name(need.kind)), need.from,
                     under_any_ending(files, need.any_of), need.optional,
                     need.kind == ge::bsp::NeedKind::beside});
  std::set<std::string> lined;  // a file many materials draw gets one line
  for (MaterialNeed& need : material_needs(files, bsp, own_pack))
    if (lined.insert(need.any_of.front()).second)
      asked.push_back({std::move(need.kind), std::move(need.from), std::move(need.any_of)});
  for (const Asked& need : asked) {
    MapPackLine line;
    line.path = need.any_of.front();  // what the map asks for, when nothing holds it
    line.kind = need.kind;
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
      if (!got.on_disk.empty()) (need.beside ? out.loose : shared).push_back(got.on_disk);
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

bool write_planned_map_pack(const MapPackPlan& plan, const Profile& content,
                            ge::vfs::MapPackWritten* out, std::string& error) {
  if (content.pack_ext != content.zip_ext || content.zip_ext.empty())
    return ge::vfs::write_map_pack(plan.folder, plan.files, plan.map_file, out, &error);
  // The map first, the rest by folded name, each once.
  ge::vfs::NamedFiles ordered;
  std::vector<const std::pair<std::string, std::vector<uint8_t>>*> rest;
  std::set<std::string> seen;
  for (const auto& file : plan.files) {
    if (!seen.insert(lower(file.first)).second) continue;
    if (lower(file.first) == lower(plan.map_file))
      ordered.push_back(file);
    else
      rest.push_back(&file);
  }
  if (ordered.empty()) {
    error = "the plan holds no " + plan.map_file + "; next: plan the map again";
    return false;
  }
  std::sort(rest.begin(), rest.end(),
            [](const auto* a, const auto* b) { return lower(a->first) < lower(b->first); });
  for (const auto* file : rest) ordered.push_back(*file);
  const std::vector<uint8_t> bytes = ge::vfs::write_stored_zip(ordered);
  const std::string name = ge::vfs::map_pack_name(lower(plan.map_file), content.zip_ext);
  const fs::path at = fs::path(plan.folder) / name;
  std::error_code ec;
  fs::create_directories(at.parent_path(), ec);
  fs::path part = at;
  part += ".tmp";
  {
    std::ofstream file(part, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    if (!file.good()) ec = std::make_error_code(std::errc::io_error);
  }
  if (!ec) fs::rename(part, at, ec);
  if (ec) {
    fs::remove(part, ec);
    error = "could not write " + at.string() + "; next: check the game folder is writable";
    return false;
  }
  // The pack archive a build for another game may have left (the kind the engine also writes).
  if (const std::string beside = ge::vfs::map_pack_name(lower(plan.map_file), ".pak");
      !beside.empty() && beside != name)
    fs::remove(fs::path(plan.folder) / beside, ec);
  out->on_disk = at.string();
  out->zip = true;
  out->files = uint32_t(ordered.size());
  out->bytes = bytes.size();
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
