// The client's search path (files.hpp).
//
// ge:summary The client's search path over a game folder's loose files and numbered packs
// ge:keywords search-path pak open_game_dir find_file add_archive write_save read_save mod
// ge:skill classic vfs shooter
// ge:test tests/classic_content_files_test.cpp
#include "shooters_edge/classic/content/files.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>

#include "assets/pcx.hpp"
#include "save/file.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

bool read_whole(const fs::path& p, std::vector<uint8_t>& out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  return true;
}

}  // namespace

bool add_archive(SearchPath& path, const std::string& name, std::vector<uint8_t> bytes,
                 std::string& error) {
  std::string why;
  if (!ge::vfs::add_archive(&path.vfs, name, std::move(bytes), "", &why)) {
    error = name + " is not an archive the game can read: " + why +
            ". Replace it with an undamaged copy, or move it out of the game folder.";
    return false;
  }
  return true;
}

bool open_game_dir(const std::string& basedir, const std::string& game, SearchPath& out,
                   std::string& error, const ge::classic::content::Profile& content) {
  std::shared_ptr<MapGroups> groups = std::move(out.groups);
  std::shared_ptr<FileLinks> links = std::move(out.links);
  out = SearchPath{};
  if (groups) out.groups = std::move(groups);
  if (links) out.links = std::move(links);
  const fs::path root = basedir.empty() ? "." : basedir;
  const std::string base(content.base_dir);
  std::error_code ec;
  if (!fs::is_directory(root / game, ec)) {
    error = "the game folder " + (root / game).string() +
            " does not exist. Point the game at the folder that holds " + base + "/" +
            ge::classic::content::pack_name(content, 0) + ".";
    return false;
  }
  std::string why;
  const LoadOrder& order = load_order_of(content);
  out.loose_first = !order.layout.archives_over_loose;
  // The archive at the install's root, under everything (Quake II's rerelease keeps one).
  if (const fs::path at = root / std::string(order.root_archive);
      !order.root_archive.empty() && fs::is_regular_file(at, ec)) {
    std::vector<uint8_t> bytes;
    if (!read_whole(at, bytes) || !add_archive(out, at.string(), std::move(bytes), error))
      return false;
  }
  // The base game under a mod: its files are the mod's unless the mod has its own.
  if (game != base && fs::is_directory(root / base, ec) &&
      !ge::vfs::add_game(&out.vfs, root.string(), base, &why, order.layout)) {
    error =
        why + ". Replace the damaged archive, or move it out of " + (root / base).string() + ".";
    return false;
  }
  // The bundled client's folder between them, as its client plays it.
  if (const fs::path client = client_folder(root, content);
      !client.empty() && client.filename() != game &&
      !ge::vfs::add_game(&out.vfs, root.string(), client.filename().string(), &why, order.layout)) {
    error = why + ". Replace the damaged archive, or move it out of " + client.string() + ".";
    return false;
  }
  if (!ge::vfs::add_game(&out.vfs, root.string(), game, &why, order.layout)) {
    error =
        why + ". Replace the damaged archive, or move it out of " + (root / game).string() + ".";
    return false;
  }
  out.folder = (root / game).string();
  return true;
}

fs::path client_folder(const fs::path& root, const ge::classic::content::Profile& content) {
  const std::string_view name = load_order_of(content).client_folder;
  if (name.empty()) return {};
  std::error_code ec;
  const auto lower = [](std::string t) {
    for (char& ch : t) ch = ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
    return t;
  };
  for (const fs::directory_entry& e : fs::directory_iterator(root, ec))
    if (lower(e.path().filename().string()) == lower(std::string(name)) &&
        fs::is_directory(e.path(), ec))
      return e.path();
  return {};
}

fs::path on_disk_any_case(const fs::path& dir, std::string_view name) {
  std::error_code ec;
  if (const fs::path exact = dir / std::string(name); fs::exists(exact, ec)) return exact;
  const auto folded = [](std::string t) {
    for (char& ch : t) ch = ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
    return t;
  };
  fs::path at = dir;
  size_t from = 0;
  while (from <= name.size()) {
    size_t to = name.find('/', from);
    if (to == std::string_view::npos) to = name.size();
    const std::string part = folded(std::string(name.substr(from, to - from)));
    from = to + 1;
    if (part.empty()) continue;
    fs::path next;
    for (const fs::directory_entry& e : fs::directory_iterator(at, ec))
      if (folded(e.path().filename().string()) == part) {
        next = e.path();
        break;
      }
    if (next.empty()) return {};
    at = next;
  }
  return at;
}

namespace {

// Two paths in the game, ignoring case.
bool same_name(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    const char x = a[i] >= 'A' && a[i] <= 'Z' ? char(a[i] - 'A' + 'a') : a[i];
    const char y = b[i] >= 'A' && b[i] <= 'Z' ? char(b[i] - 'A' + 'a') : b[i];
    if (x != y) return false;
  }
  return true;
}

// What the mounted sources and the game folder on disk hold of `name`; empty when neither does.
std::span<const uint8_t> find_mounted(const SearchPath& path, std::string_view name,
                                      std::vector<uint8_t>& store) {
  // A loose file in the game folder, as it is on disk now (one written since the mount): first
  // where loose files win, else only when no archive holds the name.
  const auto loose = [&]() -> std::span<const uint8_t> {
    if (path.folder.empty()) return {};
    const fs::path at = on_disk_any_case(path.folder, name);
    std::error_code ec;
    if (!at.empty() && fs::is_regular_file(at, ec) && read_whole(at, store)) return store;
    return {};
  };
  if (path.loose_first)
    if (const std::span<const uint8_t> b = loose(); !b.empty()) return b;
  const ge::vfs::FileRef* ref = ge::vfs::find(path.vfs, name);
  if (ref == nullptr) return path.loose_first ? std::span<const uint8_t>{} : loose();
  if (!path.loose_first && path.vfs.sources[ref->source].kind == ge::vfs::SourceKind::directory)
    if (const std::span<const uint8_t> b = loose(); !b.empty()) return b;
  if (const std::span<const uint8_t> v = ge::vfs::view(path.vfs, *ref); !v.empty()) return v;
  std::string why;
  if (!ge::vfs::read(path.vfs, *ref, &store, &why)) return {};
  return store;
}

std::string lower_name(std::string_view name) {
  std::string out(name);
  for (char& c : out) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

// `name` out of the pack `vfs`, copied into `store` (the pack may be swapped under a view).
std::span<const uint8_t> from_pack(const ge::vfs::SearchPath& vfs, std::string_view name,
                                   std::vector<uint8_t>& store) {
  const ge::vfs::FileRef* ref = ge::vfs::find(vfs, name);
  std::string why;
  if (ref == nullptr || !ge::vfs::read(vfs, *ref, &store, &why)) return {};
  return store;
}

// The map pack beside the map's file `map` (lower case) mounted into `out`; false when the files
// hold none that reads and holds the map. The mounted sources are asked for each ending by name;
// the game folder on disk (a pack written since the mount) is listed once.
bool mount_map_pack(const SearchPath& path, const std::string& map, std::string& pack_name,
                    ge::vfs::SearchPath& out) {
  std::string why;
  for (const std::string_view ending : ge::vfs::kMapPackEndings) {
    const std::string at = ge::vfs::map_pack_name(map, ending);
    if (at.empty()) return false;
    const ge::vfs::FileRef* ref = ge::vfs::find(path.vfs, at);
    std::vector<uint8_t> held;
    if (ref == nullptr || !ge::vfs::read(path.vfs, *ref, &held, &why)) continue;
    if (!ge::vfs::open_map_pack(at, std::move(held), map, &out, &why)) continue;
    pack_name = at;
    return true;
  }
  if (path.folder.empty()) return false;
  const size_t slash = map.rfind('/');
  const std::string dir_name = slash == std::string::npos ? std::string() : map.substr(0, slash);
  const fs::path dir =
      dir_name.empty() ? fs::path(path.folder) : on_disk_any_case(path.folder, dir_name);
  std::error_code ec;
  if (dir.empty() || !fs::is_directory(dir, ec)) return false;
  const std::string stem = ge::vfs::map_pack_name(map, "");
  // Every file there named as this map's pack, the ending looked for first first.
  std::vector<std::pair<size_t, fs::path>> found;
  for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
    const std::string file =
        lower_name(dir_name.empty() ? e.path().filename().string()
                                    : dir_name + "/" + e.path().filename().string());
    if (file.size() <= stem.size() || file.compare(0, stem.size(), stem) != 0) continue;
    for (size_t i = 0; i < ge::vfs::kMapPackEndings.size(); ++i)
      if (file.compare(stem.size(), std::string::npos, ge::vfs::kMapPackEndings[i]) == 0)
        found.emplace_back(i, e.path());
  }
  std::sort(found.begin(), found.end());
  for (const auto& [rank, at] : found) {
    std::vector<uint8_t> held;
    const std::string name = stem + std::string(ge::vfs::kMapPackEndings[rank]);
    if (!fs::is_regular_file(at, ec) || !read_whole(at, held)) continue;
    if (!ge::vfs::open_map_pack(name, std::move(held), map, &out, &why)) continue;
    pack_name = name;
    return true;
  }
  return false;
}

// A name nothing mounted holds, from the map pack: a map's file opens its pack (`peek`: reads it
// without), any other name is read from the pack open now.
std::span<const uint8_t> find_in_map_pack(const SearchPath& path, std::string_view name,
                                          std::vector<uint8_t>& store, bool peek) {
  if (!path.map_pack) return {};
  OpenMapPack& open = *path.map_pack;
  const std::scoped_lock held(open.lock);
  const bool is_map = name.size() > 4 && same_name(name.substr(name.size() - 4), ".bsp");
  if (!is_map)
    return open.map.empty() ? std::span<const uint8_t>{} : from_pack(open.vfs, name, store);
  const std::string map = lower_name(name);
  // The open pack's own map, or a map it holds as any other file (a model that is a map).
  if (!open.map.empty())
    if (const std::span<const uint8_t> b = from_pack(open.vfs, name, store); !b.empty()) return b;
  ge::vfs::SearchPath pack;
  std::string pack_name;
  if (!mount_map_pack(path, map, pack_name, pack)) return {};
  const std::span<const uint8_t> bytes = from_pack(pack, name, store);
  if (!peek && !bytes.empty()) {
    open.map = map;
    open.name = std::move(pack_name);
    open.vfs = std::move(pack);
  }
  return bytes;
}

std::span<const uint8_t> find_unlinked(const SearchPath& path, std::string_view name,
                                       std::vector<uint8_t>& store, bool peek) {
  if (const std::span<const uint8_t> b = find_mounted(path, name, store); !b.empty()) return b;
  return find_in_map_pack(path, name, store, peek);
}

std::span<const uint8_t> find_linked(const SearchPath& path, std::string_view name,
                                     std::vector<uint8_t>& store, bool peek) {
  if (!path.links ||
      (path.links->hard.empty() && path.links->soft.empty() && path.links->versions.empty()))
    return find_unlinked(path, name, store, peek);
  std::string at(name);
  for (const auto& [map, version] : path.links->versions)
    if (same_name(map, at)) {
      at = version;
      break;
    }
  if (const std::string hard = linked(path.links->hard, at); !hard.empty()) at = hard;
  if (const std::span<const uint8_t> b = find_unlinked(path, at, store, peek); !b.empty()) return b;
  const std::string soft = linked(path.links->soft, at);
  return soft.empty() ? std::span<const uint8_t>{} : find_unlinked(path, soft, store, peek);
}

}  // namespace

std::span<const uint8_t> find_file(const SearchPath& path, std::string_view name,
                                   std::vector<uint8_t>& store) {
  return find_linked(path, name, store, false);
}

std::span<const uint8_t> peek_file(const SearchPath& path, std::string_view name,
                                   std::vector<uint8_t>& store) {
  return find_linked(path, name, store, true);
}

MapPackOpen open_map_pack_of(const SearchPath& path) {
  if (!path.map_pack) return {};
  const std::scoped_lock held(path.map_pack->lock);
  return {path.map_pack->map, path.map_pack->name, path.map_pack->vfs.files};
}

bool refresh_map_pack(const SearchPath& path, std::string_view map_file) {
  if (!path.map_pack) return false;
  OpenMapPack& open = *path.map_pack;
  const std::scoped_lock held(open.lock);
  const std::string map = lower_name(map_file);
  ge::vfs::SearchPath pack;
  std::string name;
  const bool found = mount_map_pack(path, map, name, pack);
  open.map = found ? map : std::string();
  open.name = found ? std::move(name) : std::string();
  open.vfs = found ? std::move(pack) : ge::vfs::SearchPath{};
  return found;
}

ge::vfs::NamedFiles open_map_pack_files(const SearchPath& path) {
  ge::vfs::NamedFiles out;
  if (!path.map_pack) return out;
  const std::scoped_lock held(path.map_pack->lock);
  std::string why;
  for (const ge::vfs::Listed& l : ge::vfs::list(path.map_pack->vfs)) {
    std::vector<uint8_t> bytes;
    if (ge::vfs::read(path.map_pack->vfs, l.ref, &bytes, &why))
      out.emplace_back(std::string(l.name), std::move(bytes));
  }
  return out;
}

std::span<const uint8_t> game_palette(const SearchPath& path, std::vector<uint8_t>& store,
                                      const ge::classic::content::Profile& content) {
  return ge::classic::content::palette_of(content, find_file(path, content.palette, store));
}

std::vector<uint8_t> game_colormap(const SearchPath& path,
                                   const ge::classic::content::Profile& content) {
  constexpr size_t kRows = size_t(64) * 256;
  if (content.colormap.empty()) return {};
  std::vector<uint8_t> store;
  const std::span<const uint8_t> file = find_file(path, content.colormap, store);
  const std::string_view name = content.colormap;
  if (name.size() < 4 || name.substr(name.size() - 4) != ".pcx") {
    if (file.size() < kRows) return {};
    return {file.begin(), file.begin() + kRows};
  }
  ge::assets::IndexedImage image;
  if (file.empty() || !ge::assets::decode_pcx(file, name, &image, nullptr) || image.width != 256 ||
      image.indices.size() < kRows)
    return {};
  // A picture with 256 more rows carries the blend table under the light levels.
  constexpr size_t kBlend = size_t(256) * 256;
  const size_t take = image.indices.size() >= kRows + kBlend ? kRows + kBlend : kRows;
  return {image.indices.begin(), image.indices.begin() + take};
}

std::span<const uint8_t> map_lit(const SearchPath& path, std::string_view map,
                                 std::vector<uint8_t>& store, std::string* found,
                                 const ge::classic::content::Profile& content) {
  std::string beside = ge::classic::content::asset_path(content.maps, map);
  if (const size_t dot = beside.rfind('.'); dot != std::string::npos) beside.resize(dot);
  beside += ".lit";
  const std::string kept = "lits/" + std::string(map) + ".lit";
  const std::string under = "maps/lits/" + std::string(map) + ".lit";
  std::vector<std::string> places = {under, beside, kept};
  if (const std::string group = path.groups ? group_of(path.groups->maps, map, false) : "";
      !group.empty()) {  // the map group's (map_groups.hpp)
    places.push_back("maps/" + group + ".lit");
    places.push_back("lits/" + group + ".lit");
  }
  for (const std::string& at : places) {
    const std::span<const uint8_t> bytes = find_file(path, at, store);
    if (bytes.empty()) continue;
    if (found != nullptr) *found = at;
    return bytes;
  }
  return {};
}

bool sky_box_files(const SearchPath& path, std::string_view name, SkyBoxFiles* out,
                   std::string* missing) {
  static constexpr const char* kSuffixes[6] = {"rt", "bk", "lf", "ft", "up", "dn"};
  if (name.empty() || name.find_first_of("./\\") != std::string_view::npos) {
    if (missing != nullptr) *missing = kSuffixes[0];
    return false;
  }
  const std::string n(name);
  for (size_t i = 0; i < 6; ++i) {
    const std::string sfx = kSuffixes[i];
    bool found = false;
    for (const char* form : {"env/@", "gfx/env/@", "env/@_", "gfx/env/@_"}) {
      // The folder, the name, an underscore or none, then the suffix.
      std::string base(form);
      base.replace(base.find('@'), 1, n);
      base.append(sfx);
      for (const char* ext : {".tga", ".png", ".jpg", ".pcx"}) {
        std::vector<uint8_t> store;
        std::string at = base;
        at.append(ext);
        const std::span<const uint8_t> bytes = find_file(path, at, store);
        if (bytes.empty()) continue;
        out->bytes[i].assign(bytes.begin(), bytes.end());
        out->paths[i] = at;
        found = true;
        break;
      }
      if (found) break;
    }
    if (!found) {
      if (missing != nullptr) *missing = sfx;
      return false;
    }
  }
  return true;
}

std::vector<std::string> map_names(const SearchPath& path,
                                   const ge::classic::content::Profile& content) {
  const ge::classic::content::AssetKind& maps = content.maps;
  std::set<std::string> names;
  for (const ge::vfs::Listed& l : ge::vfs::list(path.vfs)) {
    const std::string_view n = ge::classic::content::asset_name(maps, l.name);
    if (!n.empty() && n.find('/') == std::string_view::npos) names.emplace(n);
    // A map pack beside where the map would be names its map (maps/<name>.pak).
    if (const std::string_view stem = ge::vfs::map_pack_stem(l.name); !stem.empty()) {
      const std::string as_map = std::string(stem) + std::string(maps.ext);
      const std::string_view m = ge::classic::content::asset_name(maps, as_map);
      if (!m.empty() && m.find('/') == std::string_view::npos) names.emplace(m);
    }
  }
  std::vector<std::string> out;
  if (names.erase(std::string(content.start_map)) > 0) out.emplace_back(content.start_map);
  out.insert(out.end(), names.begin(), names.end());
  return out;
}

std::vector<std::string> files_in(const SearchPath& path, std::string_view dir,
                                  std::string_view ext) {
  const AssetKind kind{dir, ext};
  std::vector<std::string> out;
  for (const ge::vfs::Listed& l : ge::vfs::list(path.vfs)) {
    const std::string_view n = asset_name(kind, l.name);
    if (!n.empty() && n.find('/') == std::string_view::npos) out.emplace_back(l.name);
  }
  return out;
}

std::vector<std::string> files_as_listed(const SearchPath& path, std::string_view dir,
                                         std::string_view ext) {
  const AssetKind kind{dir, ext};
  std::vector<std::string> out;
  std::set<std::string> seen;
  // One candidate of a source that reaches `deepest` folders below `dir`.
  const auto offer = [&](const std::string& file, size_t deepest) {
    const std::string_view below = asset_name(kind, file);
    if (below.empty() || size_t(std::count(below.begin(), below.end(), '/')) > deepest) return;
    std::string key(file);
    for (char& c : key) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    if (seen.insert(std::move(key)).second) out.push_back(file);
  };
  for (auto src = path.vfs.sources.rbegin(); src != path.vfs.sources.rend(); ++src) {
    switch (src->kind) {
      case ge::vfs::SourceKind::zip:
        for (const ge::vfs::ZipEntry& e : src->zip.entries) offer(e.name, 1);
        break;
      case ge::vfs::SourceKind::pack:
        for (const ge::vfs::PakEntry& e : src->pak.entries) offer(e.path, 1);
        break;
      case ge::vfs::SourceKind::directory:
        for (const std::string& file : src->files) offer(file, 0);
        break;
    }
  }
  return out;
}

std::vector<std::string> archive_paths(const SearchPath& path) {
  std::vector<std::string> out;
  for (const ge::vfs::Source& s : path.vfs.sources)
    if (s.kind != ge::vfs::SourceKind::directory) out.push_back(s.path);
  return out;
}

std::string search_path_text(const SearchPath& path, bool totals) {
  std::string out = "Current search path:\n";
  size_t packs = 0, zips = 0;
  for (auto it = path.vfs.sources.rbegin(); it != path.vfs.sources.rend(); ++it) {
    out += it->path;
    if (it->kind == ge::vfs::SourceKind::pack) {
      out += " (" + std::to_string(it->pak.entries.size()) + " files)";
      packs += it->pak.entries.size();
    } else if (it->kind == ge::vfs::SourceKind::zip) {
      out += " (" + std::to_string(it->zip.entries.size()) + " files)";
      zips += it->zip.entries.size();
    }
    out += '\n';
  }
  if (totals && packs > 0) out += std::to_string(packs) + " files in PAK files\n";
  if (totals && zips > 0) out += std::to_string(zips) + " files in PKZ files\n";
  return out;
}

std::vector<std::span<const uint8_t>> content_packs(const SearchPath& path) {
  const ge::classic::content::Profile& p = ge::classic::content::q1_profile();
  const auto name_of = [](const std::string& at) {
    std::string n = fs::path(at).filename().string();
    for (char& c : n) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return n;
  };
  // A numbered pack by its file name ("pak3.pak", any case); a stand-in pack is not one.
  const auto numbered = [&p](const std::string& n) {
    if (n.size() <= p.pack_stem.size() + p.pack_ext.size() || !n.starts_with(p.pack_stem) ||
        !n.ends_with(p.pack_ext))
      return false;
    const std::string_view digits = std::string_view(n).substr(
        p.pack_stem.size(), n.size() - p.pack_stem.size() - p.pack_ext.size());
    for (const char c : digits)
      if (c < '0' || c > '9') return false;
    return true;
  };
  if (path.vfs.sources.empty()) return {};
  // The base game's folder: the first mounted.
  const std::string& game = path.vfs.sources.front().game;
  std::vector<std::span<const uint8_t>> out;
  bool first = false;  // its first pack among them
  std::span<const uint8_t> zip;
  for (const ge::vfs::Source& s : path.vfs.sources) {
    if (s.game != game) break;
    const std::string n = name_of(s.path);
    if (s.kind == ge::vfs::SourceKind::pack && numbered(n)) {
      out.emplace_back(s.bytes);
      first = first || n == ge::classic::content::pack_name(p, 0);
    } else if (s.kind == ge::vfs::SourceKind::zip && n == ge::classic::content::zip_name(p, 0)) {
      zip = s.bytes;
    }
  }
  // No first pack: the content zip standing in for it (`pak0.pk3`) is the first, as the pipeline
  // takes it, keyed by the zip's own bytes.
  if (!first && !zip.empty()) out.insert(out.begin(), zip);
  return out;
}

std::vector<std::span<const uint8_t>> content_packs_with_mission(const SearchPath& path) {
  std::vector<std::span<const uint8_t>> out = content_packs(path);
  if (out.empty()) return out;
  const ge::classic::content::Profile& q1 = ge::classic::content::q1_profile();
  const ge::classic::content::Profile* q2 = ge::classic::content::find_profile("q2");
  const std::string& game = path.vfs.sources.front().game;
  for (const ge::vfs::Source& s : path.vfs.sources) {
    if (s.game == game || s.kind != ge::vfs::SourceKind::pack) continue;
    if (ge::classic::content::find_pack(q1, s.game) == nullptr &&
        (q2 == nullptr || ge::classic::content::find_pack(*q2, s.game) == nullptr))
      continue;
    std::string n = fs::path(s.path).filename().string();
    for (char& c : n) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    if (n.starts_with(q1.pack_stem) && n.ends_with(q1.pack_ext)) out.emplace_back(s.bytes);
  }
  return out;
}

namespace {

// The save's file, or "" with `error` when the name or the folder will not do.
fs::path save_file(const SearchPath& path, const std::string& name, bool classic,
                   std::string& error) {
  bool ok = !name.empty() && name.size() <= 64;
  for (const char c : name)
    ok = ok && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                c == '_' || c == '-');
  if (!ok) {
    error = "\"" + name + "\" can't be a save's name: use 1 to 64 letters, digits, _ or -";
    return {};
  }
  const std::string own = own_folder(path);
  if (own.empty()) {
    error = "There is no game folder to keep saves in (pick the game's folder first).";
    return {};
  }
  return classic ? fs::path(own) / (name + ".sav") : fs::path(own) / "saves" / (name + ".save");
}

}  // namespace

std::string own_folder(const SearchPath& path) { return path.own.empty() ? path.folder : path.own; }

bool write_save(const SearchPath& path, const std::string& name, std::span<const uint8_t> bytes,
                std::string& error, bool classic) {
  const fs::path file = save_file(path, name, classic, error);
  if (file.empty()) return false;
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  fs::path tmp = file;
  tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
    f.flush();
    if (!f) {
      error = "could not write " + tmp.string() +
              ". Check that the folder is writable and the disk has room.";
      return false;
    }
  }
  fs::rename(tmp, file, ec);
  if (ec) {
    error = "could not put the save at " + file.string() + ": " + ec.message() +
            ". Check that the folder is writable.";
    return false;
  }
  return true;
}

bool read_save(const SearchPath& path, const std::string& name, std::vector<uint8_t>& out,
               std::string& error, bool classic) {
  const fs::path file = save_file(path, name, classic, error);
  if (file.empty()) return false;
  if (!read_whole(file, out)) {
    error = "There is no save called \"" + name + "\" (" + file.string() + ").";
    return false;
  }
  return true;
}

bool classic_save_name(std::string& name) {
  constexpr std::string_view kExt = ".sav";
  if (name.size() <= kExt.size() || name.compare(name.size() - kExt.size(), kExt.size(), kExt) != 0)
    return false;
  name.resize(name.size() - kExt.size());
  return true;
}

std::string save_label(const SearchPath& path, const std::string& name) {
  std::string error;
  const fs::path ours = save_file(path, name, false, error);
  if (ours.empty()) return {};
  {
    std::ifstream f(ours, std::ios::binary);
    std::vector<uint8_t> head(ge::save::kPeekBytes);
    if (f) {
      f.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(head.size()));
      head.resize(static_cast<size_t>(f.gcount()));
      ge::save::Header h;
      ge::save::Meta m;
      if (ge::save::peek(head, h, m, error) && !m.title.empty()) return m.title;
    }
  }
  std::ifstream f(save_file(path, name, true, error));
  std::string line;
  if (!f || !std::getline(f, line) || !std::getline(f, line)) return {};
  if (!line.empty() && line.back() == '\r') line.pop_back();
  for (char& c : line) c = c == '_' ? ' ' : c;
  while (!line.empty() && line.back() == ' ') line.pop_back();  // the comment's padding
  return line;
}

std::shared_ptr<const ge::progs::LocalizedText> localized_text(const SearchPath& path) {
  constexpr std::string_view kFile = "localization/loc_english.txt";
  std::vector<uint8_t> store;
  const std::span<const uint8_t> loose = find_file(path, kFile, store);
  auto table = std::make_shared<ge::progs::LocalizedText>();
  if (!loose.empty()) {
    ge::progs::read_localized(
        std::string_view(reinterpret_cast<const char*>(loose.data()), loose.size()), *table);
    return table;
  }
  if (path.folder.empty()) return nullptr;
  // The release's own archives (`*.kpf`, zips) beside the game folder: large and unchanging under a
  // running game, so read once, kept by the folder.
  const fs::path beside = fs::path(path.folder).parent_path();
  static std::string cached_folder;
  static std::shared_ptr<const ge::progs::LocalizedText> cached;
  if (cached_folder == beside.string()) return cached;
  cached_folder = beside.string();
  cached = nullptr;
  std::error_code ec;
  std::vector<fs::path> archives;
  for (const fs::directory_entry& e : fs::directory_iterator(beside, ec)) {
    std::string ext = e.path().extension().string();
    for (char& c : ext) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    if (ext == ".kpf" && e.is_regular_file(ec)) archives.push_back(e.path());
  }
  std::sort(archives.begin(), archives.end());
  for (const fs::path& kpf : archives) {
    std::ifstream in(kpf, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                     std::istreambuf_iterator<char>());
    ge::vfs::Zip zip;
    std::string error;
    if (!ge::vfs::read_zip(bytes, &zip, &error)) continue;
    const ge::vfs::ZipEntry* e = ge::vfs::zip_find(zip, kFile);
    std::vector<uint8_t> text;
    if (e == nullptr || !ge::vfs::zip_unpack(bytes, *e, &text, &error)) continue;
    ge::progs::read_localized(
        std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), *table);
    break;
  }
  if (table->words.empty()) return nullptr;
  cached = table;
  return cached;
}

}  // namespace ge::classic::content
