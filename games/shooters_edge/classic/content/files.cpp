// The client's search path (files.hpp).
//
// ge:summary The client's search path over a game folder's loose files and numbered packs
// ge:keywords search-path pak open_game_dir find_file add_archive write_save read_save mod
// ge:skill classic vfs shooter
// ge:test tests/classic_content_files_test.cpp
#include "shooters_edge/classic/content/files.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <system_error>
#include <tuple>
#include <unordered_map>

#include "assets/pcx.hpp"
#include "console/cvar.hpp"
#include "core/read_file.hpp"
#include "save/file.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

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

bool rank_archives(SearchPath& path) {
  const ge::vfs::GameLayout& layout = path.layout;
  if (!layout.archives_over_loose || layout.pak_prefix) return false;
  const auto lower = [](std::string s) {
    for (char& c : s) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return s;
  };
  // A source's place: its folder as first mounted, the loose files, the archives by name, and over
  // them the program's own (`top_prefixes`).
  using Place = std::tuple<size_t, int, std::string>;
  auto& sources = path.vfs.sources;
  // Another game's and the other program's packs stay under them all.
  const size_t first = std::max(path.guest_sources, path.other_program);
  std::vector<std::string> folders;
  std::vector<std::pair<Place, size_t>> order;
  for (size_t i = first; i < sources.size(); i++) {
    const ge::vfs::Source& s = sources[i];
    const std::string folder = lower(s.game);
    const auto at = std::find(folders.begin(), folders.end(), folder);
    const size_t n = size_t(at - folders.begin());
    if (at == folders.end()) folders.push_back(folder);
    if (s.kind == ge::vfs::SourceKind::directory) {
      order.push_back({{n, 0, ""}, i});
      continue;
    }
    std::string name = lower(fs::path(s.path).filename().string());
    const bool top =
        std::any_of(layout.top_prefixes.begin(), layout.top_prefixes.end(),
                    [&name](const std::string& prefix) { return name.starts_with(prefix); });
    order.push_back({{n, top ? 2 : 1, std::move(name)}, i});
  }
  if (std::is_sorted(order.begin(), order.end())) return false;
  std::sort(order.begin(), order.end());
  std::vector<ge::vfs::Source> ranked;
  ranked.reserve(order.size());
  for (const auto& [place, i] : order) ranked.push_back(std::move(sources[i]));
  std::move(ranked.begin(), ranked.end(), sources.begin() + std::ptrdiff_t(first));
  // The index is made again as the sources are shut and opened.
  std::vector<bool> shut;
  shut.reserve(sources.size());
  for (const ge::vfs::Source& s : sources) shut.push_back(s.shut);
  ge::vfs::shut_sources(&path.vfs, std::vector<bool>(sources.size(), true));
  ge::vfs::shut_sources(&path.vfs, shut);
  if (path.own_shelf) path.own_shelf = std::make_shared<OwnShelf>();  // it refers to the sources
  return true;
}

namespace {

bool open_in_order(const std::string& basedir, const std::string& game, SearchPath& out,
                   std::string& error, const ge::classic::content::Profile& content,
                   bool multiplayer, bool whole) {
  const LoadOrder& order = load_order_of(content, multiplayer);
  std::shared_ptr<MapGroups> groups = std::move(out.groups);
  std::shared_ptr<FileLinks> links = std::move(out.links);
  std::vector<std::string> added = std::move(out.added);
  out = SearchPath{};
  if (groups) out.groups = std::move(groups);
  if (links) out.links = std::move(links);
  out.added = std::move(added);
  out.multiplayer = multiplayer && two_programs(content);
  out.tga_from_bottom = content.tga_from_bottom;
  const fs::path root = basedir.empty() ? "." : basedir;
  const std::string base(content.base_dir);
  std::error_code ec;
  // A game of one named archive needs no base folder: the archive lies under everything.
  const bool named = game == base && !content.archives.empty();
  const std::vector<FoundArchive> archives = find_archives(content, root);
  if (!content.archives.empty() && archives.empty()) {
    error = "the folder " + root.string() + " holds none of " + std::string(content.what) +
            "'s games. Point the game at the folder that holds " + archive_names(content) + ".";
    return false;
  }
  if (!named && !fs::is_directory(root / game, ec)) {
    error = "the game folder " + (root / game).string() +
            " does not exist. Point the game at the folder that holds " + base + "/" +
            ge::classic::content::pack_name(content, 0) + ".";
    return false;
  }
  std::string why;
  // A game's folder, then what we keep of it apart from the install (game_homes.hpp): downloads,
  // recordings and the rest answer over the install's own.
  const auto add_folder = [&](const std::string& name) {
    if (!(named && !fs::is_directory(root / name, ec)) &&
        !ge::vfs::add_game(&out.vfs, root.string(), name, &why, order.layout))
      return false;
    const fs::path at = root / name, kept = kept_path(at.string());
    if (kept == at) return true;
    fs::create_directories(kept, ec);  // what this run writes there is found too
    return !fs::is_directory(kept, ec) ||
           ge::vfs::add_game(&out.vfs, kept.parent_path().string(), name, &why, order.layout);
  };
  out.layout = order.layout;
  out.loose_first = !order.layout.archives_over_loose;
  if (!archives.empty()) {
    if (!ge::vfs::add_archive_file(&out.vfs, archives[0].path.string(), base, &why)) {
      error = why + ". Copy the file again from your own install, or move it out of the folder.";
      return false;
    }
  }
  // The archive at the install's root, under everything (Quake II's rerelease keeps one).
  if (const fs::path at = root / std::string(order.root_archive);
      !order.root_archive.empty() && fs::is_regular_file(at, ec)) {
    std::vector<uint8_t> bytes;
    if (!ge::core::read_file(at, bytes) || !add_archive(out, at.string(), std::move(bytes), error))
      return false;
  }
  // The other program's own packs, under everything this one plays.
  if (whole && two_programs(content))
    for (const std::string& folder : {base, game}) {
      for (const std::string& at : ge::vfs::game_archives(
               root.string(), folder, load_order_of(content, !multiplayer).layout)) {
        const std::string name = ge::console::lower(fs::path(at).filename().string());
        if (std::ranges::none_of(order.layout.off_prefixes,
                                 [&](const std::string& p) { return name.starts_with(p); }))
          continue;
        if (!ge::vfs::add_archive_file(&out.vfs, at, folder, &why)) {
          error = why + ". Replace the damaged archive, or move it out of the folder.";
          return false;
        }
      }
      if (game == base) break;
    }
  out.other_program = out.vfs.sources.size();
  // The base game under a mod: its files are the mod's unless the mod has its own.
  if (game != base && fs::is_directory(root / base, ec) && !add_folder(base)) {
    error =
        why + ". Replace the damaged archive, or move it out of " + (root / base).string() + ".";
    return false;
  }
  // The bundled client's folder between them, as its client plays it.
  if (const fs::path client = client_folder(root, content);
      !client.empty() && client.filename() != game && !add_folder(client.filename().string())) {
    error = why + ". Replace the damaged archive, or move it out of " + client.string() + ".";
    return false;
  }
  if (!add_folder(game)) {
    error =
        why + ". Replace the damaged archive, or move it out of " + (root / game).string() + ".";
    return false;
  }
  rank_archives(out);
  for (const std::string& at : out.added) {
    if (!ge::vfs::add_archive_file(&out.vfs, at, game, &why)) {
      error = why + ". Check the file named after -file, or start without it.";
      return false;
    }
  }
  // Packs kept from servers that play another version of one (map_version_name.hpp) are passed over
  // until such a server is joined.
  std::vector<bool> shut(out.vfs.sources.size());
  for (size_t n = 0; n < shut.size(); n++)
    shut[n] = out.vfs.sources[n].kind == ge::vfs::SourceKind::zip &&
              read_map_version_name(fs::path(out.vfs.sources[n].path).stem().string()).has_value();
  if (std::find(shut.begin(), shut.end(), true) != shut.end())
    ge::vfs::shut_sources(&out.vfs, shut);
  out.folder = (root / game).string();
  return true;
}

}  // namespace

bool open_game_dir(const std::string& basedir, const std::string& game, SearchPath& out,
                   std::string& error, const ge::classic::content::Profile& content,
                   bool multiplayer) {
  return open_in_order(basedir, game, out, error, content, multiplayer, false);
}

bool open_whole_game(const std::string& basedir, const std::string& game, SearchPath& out,
                     std::string& error, const ge::classic::content::Profile& content) {
  return open_in_order(basedir, game, out, error, content, false, true);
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

namespace {

// A folder's entries as listed once: each name folded to lower case, and its path.
struct Listed {
  std::vector<std::pair<std::string, fs::path>> entries;
};

// The listings this thread's hold keeps, by folder, while `holding`.
thread_local bool holding = false;
thread_local std::unordered_map<std::string, Listed> held_listings;

std::string folded_name(std::string t) {
  for (char& ch : t) ch = ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
  return t;
}

const Listed& listed(const fs::path& dir) {
  auto [it, fresh] = held_listings.try_emplace(dir.string());
  if (fresh) {
    std::error_code ec;
    for (const fs::directory_entry& e : fs::directory_iterator(dir, ec))
      it->second.entries.emplace_back(folded_name(e.path().filename().string()), e.path());
  }
  return it->second;
}

// The walk answered from the held listings, as the walk on disk answers it: the exact spelling
// when every part has it, else each part's first match in any case, in the folder's own order.
fs::path on_disk_held(const fs::path& dir, std::string_view name, bool exact) {
  fs::path at = dir;
  size_t from = 0;
  while (from <= name.size()) {
    size_t to = name.find('/', from);
    if (to == std::string_view::npos) to = name.size();
    const std::string_view part = name.substr(from, to - from);
    from = to + 1;
    if (part.empty()) continue;
    const std::string want = folded_name(std::string(part));
    const fs::path* next = nullptr;
    for (const auto& [low, path] : listed(at).entries)
      if (low == want && (!exact || path.filename().string() == part)) {
        next = &path;
        break;
      }
    if (next == nullptr) return {};
    at = *next;
  }
  return at;
}

}  // namespace

HoldFolderListings::HoldFolderListings() : outer_(!holding) { holding = true; }

HoldFolderListings::~HoldFolderListings() {
  if (!outer_) return;
  held_listings.clear();
  holding = false;
}

fs::path on_disk_any_case(const fs::path& dir, std::string_view name) {
  if (holding && name.find("./") == std::string_view::npos && !name.ends_with(".")) {
    if (fs::path at = on_disk_held(dir, name, true); !at.empty()) return at;
    fs::path at = on_disk_held(dir, name, false);
    // Found in another case: a folder that ignores case (macOS's, Windows') opens the name as
    // asked, and the walk on disk answers it so; one stat, only for such a find.
    std::error_code ec;
    if (const fs::path asked = dir / std::string(name); !at.empty() && fs::exists(asked, ec))
      return asked;
    return at;
  }
  std::error_code ec;
  if (const fs::path exact = dir / std::string(name); fs::exists(exact, ec)) return exact;
  const auto folded = folded_name;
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

bool pure_loose_kind(std::string_view name) {
  const size_t dot = name.rfind('.');
  if (dot == std::string_view::npos || name.find('/', dot) != std::string_view::npos) return false;
  std::string ext(name.substr(dot + 1));
  for (char& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  if (ext == "cfg" || ext == "menu" || ext == "game" || ext == "dat") return true;
  return ext.size() > 3 && ext.starts_with("dm_") &&
         std::all_of(ext.begin() + 3, ext.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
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
  const bool loose_ok = !path.pure || pure_loose_kind(name);
  // A loose file in the game folder, as it is on disk now (one written since the mount): first
  // where loose files win, else only when no archive holds the name.
  const auto loose = [&]() -> std::span<const uint8_t> {
    if (path.folder.empty() || !loose_ok) return {};
    const fs::path at = on_disk_any_case(path.folder, name);
    std::error_code ec;
    if (!at.empty() && fs::is_regular_file(at, ec) && ge::core::read_file(at, store)) return store;
    return {};
  };
  if (path.loose_first)
    if (const std::span<const uint8_t> b = loose(); !b.empty()) return b;
  const ge::vfs::FileRef* ref = ge::vfs::find(path.vfs, name);
  std::optional<ge::vfs::FileRef> packed;  // a pack's copy under a loose one passed over
  const auto is_dir = [&](const ge::vfs::FileRef& f) {
    return path.vfs.sources[f.source].kind == ge::vfs::SourceKind::directory;
  };
  if (ref != nullptr && !loose_ok && is_dir(*ref)) {
    packed = ge::vfs::find_below(path.vfs, name, ref->source);
    while (packed && is_dir(*packed)) packed = ge::vfs::find_below(path.vfs, name, packed->source);
    ref = packed ? &*packed : nullptr;
  }
  if (ref == nullptr) return path.loose_first ? std::span<const uint8_t>{} : loose();
  if (!path.loose_first && is_dir(*ref))
    if (const std::span<const uint8_t> b = loose(); !b.empty()) return b;
  if (const std::span<const uint8_t> v = ge::vfs::view(path.vfs, *ref); !v.empty()) return v;
  std::string why;
  if (!ge::vfs::read(path.vfs, *ref, &store, &why)) return {};
  return store;
}

ge::shooter::MapPackPlaces places_of(const SearchPath& path) {
  return {&path.vfs, path.folder.empty() ? "" : kept_path(path.folder), ".bsp"};
}

// A name nothing mounted holds, from the map pack.
std::span<const uint8_t> find_in_map_pack(const SearchPath& path, std::string_view name,
                                          std::vector<uint8_t>& store, bool peek) {
  if (!path.map_pack) return {};
  return ge::shooter::read_through_map_pack(*path.map_pack, places_of(path), name, store, peek);
}

std::span<const uint8_t> find_unlinked(const SearchPath& path, std::string_view name,
                                       std::vector<uint8_t>& store, bool peek) {
  if (const std::span<const uint8_t> b = find_mounted(path, name, store); !b.empty()) {
    // A map carrying its own files on its end opens them as its pack.
    if (!peek && path.map_pack)
      ge::shooter::note_map_read(*path.map_pack, places_of(path), name, b);
    return b;
  }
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

bool mod_file(const SearchPath& path, std::string_view name, std::string_view base,
              std::vector<uint8_t>& out) {
  const ge::vfs::FileRef* ref = ge::vfs::find(path.vfs, name);
  if (ref == nullptr) return false;
  const std::string& from = path.vfs.sources[ref->source].game;
  const auto lower = [](unsigned char c) { return std::tolower(c); };
  if (std::ranges::equal(from, base, {}, lower, lower)) return false;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> found = find_file(path, name, store);
  if (found.empty()) return false;
  out.assign(found.begin(), found.end());
  return true;
}

std::function<bool(std::string_view name, std::string& bytes)> file_reader(const SearchPath& path) {
  return [&path](std::string_view name, std::string& bytes) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> found = find_file(path, name, store);
    if (found.empty()) return false;
    bytes.assign(found.begin(), found.end());
    return true;
  };
}

std::span<const uint8_t> find_file(const SearchPath& path, std::string_view name,
                                   std::vector<uint8_t>& store) {
  return find_linked(path, name, store, false);
}

std::span<const uint8_t> peek_file(const SearchPath& path, std::string_view name,
                                   std::vector<uint8_t>& store) {
  return find_linked(path, name, store, true);
}

MapPackOpen open_map_pack_of(const SearchPath& path) {
  return path.map_pack ? ge::shooter::open_map_pack(*path.map_pack) : MapPackOpen{};
}

bool refresh_map_pack(const SearchPath& path, std::string_view map_file) {
  return path.map_pack && ge::shooter::refresh_map_pack(*path.map_pack, places_of(path), map_file);
}

ge::vfs::NamedFiles open_map_pack_files(const SearchPath& path) {
  return path.map_pack ? ge::shooter::map_pack_files(*path.map_pack) : ge::vfs::NamedFiles{};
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
      // The one that lies highest wins, whatever its ending: a player's .png over the packs' .tga.
      const ge::vfs::FileRef* won = nullptr;
      std::string at;
      for (const char* ext : {".png", ".tga", ".jpg", ".pcx"}) {
        const ge::vfs::FileRef* ref = ge::vfs::find(path.vfs, base + ext);
        if (ref == nullptr || (won != nullptr && ref->source <= won->source)) continue;
        won = ref;
        at = base + ext;
      }
      if (won == nullptr) continue;
      std::vector<uint8_t> store;
      const std::span<const uint8_t> bytes = find_file(path, at, store);
      if (bytes.empty()) continue;
      out->bytes[i].assign(bytes.begin(), bytes.end());
      out->paths[i] = at;
      // Its fellow in the game's colours, unless that is the one it stands in for.
      if (const auto* flat = ge::vfs::find(path.vfs, base + ".pcx");
          flat != nullptr && flat->source >= won->source) {
        std::vector<uint8_t> beside;
        const std::span<const uint8_t> own = find_file(path, base + ".pcx", beside);
        out->flat[i].assign(own.begin(), own.end());
      }
      found = true;
      break;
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
      // One in an archive's top folder names its map too (`maps.pak` holding `2forts5.pak`),
      // unless it was mounted as an archive of the game's files.
      const ge::vfs::Source& in = path.vfs.sources[l.ref.source];
      if (in.kind == ge::vfs::SourceKind::directory || stem.find('/') != std::string_view::npos)
        continue;
      const std::string inner = in.path + "/" + std::string(ge::vfs::stored_name(path.vfs, l.ref));
      const bool mounted = std::any_of(path.vfs.sources.begin(), path.vfs.sources.end(),
                                       [&](const ge::vfs::Source& s) { return s.path == inner; });
      if (!mounted) names.emplace(stem);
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

std::vector<std::string> files_below(const SearchPath& path, std::string_view dir,
                                     std::string_view ext) {
  const AssetKind kind{dir, ext};
  std::vector<std::string> out;
  for (const ge::vfs::Listed& l : ge::vfs::list(path.vfs))
    if (!asset_name(kind, l.name).empty()) out.emplace_back(l.name);
  return out;
}

std::vector<std::string> folders_in(const SearchPath& path, std::string_view dir) {
  const auto lower = [](std::string text) {
    for (char& c : text) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return text;
  };
  const std::string under = lower(std::string(dir));
  std::set<std::string> found;
  for (const ge::vfs::Listed& l : ge::vfs::list(path.vfs)) {
    const std::string name = lower(std::string(l.name));
    if (name.size() <= under.size() || !name.starts_with(under)) continue;
    const size_t slash = name.find('/', under.size());
    if (slash != std::string::npos && slash > under.size())
      found.insert(name.substr(under.size(), slash - under.size()));
  }
  return {found.begin(), found.end()};
}

std::vector<std::string> files_as_listed(const SearchPath& path, std::string_view dir,
                                         std::string_view ext, size_t first, size_t last) {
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
  for (size_t i = std::min(last, path.vfs.sources.size()); i-- > first;) {
    const ge::vfs::Source* src = &path.vfs.sources[i];
    if (src->shut) continue;
    switch (src->kind) {
      case ge::vfs::SourceKind::zip:
        for (const ge::vfs::ZipEntry& e : src->zip.entries) offer(e.name, 1);
        break;
      case ge::vfs::SourceKind::pack:
        for (const ge::vfs::PakEntry& e : src->pak.entries) offer(e.path, 1);
        break;
      case ge::vfs::SourceKind::lumps:
        for (const ge::vfs::Lump& e : src->lumps.lumps) offer(e.name, 0);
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
    } else if (it->kind == ge::vfs::SourceKind::lumps) {
      out += " (" + std::to_string(it->lumps.lumps.size()) + " files)";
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

namespace {

// Adds a mission pack's archive to `out`: a paletted pack's `pak<n>.pak`, or a full-colour pack's
// `pak<n>.pk3` (Team Arena's).
void add_numbered(const ge::vfs::Source& s, std::vector<std::span<const uint8_t>>& out) {
  const ge::classic::content::Profile& q1 = ge::classic::content::q1_profile();
  std::string n = fs::path(s.path).filename().string();
  for (char& c : n) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  const std::string_view ext = s.kind == ge::vfs::SourceKind::pack ? q1.pack_ext : q1.zip_ext;
  if (n.starts_with(q1.pack_stem) && n.ends_with(ext)) out.emplace_back(s.bytes);
}

}  // namespace

std::vector<std::span<const uint8_t>> content_packs(const SearchPath& path,
                                                    std::string_view base_dir) {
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
  // The base game's folder: the one named as the profile's base (`id1`, any case), else the first
  // mounted. Not simply the first: with the base game played as itself, the bundled client's
  // folder (`qw`) is mounted before it and holds no numbered packs.
  const auto folded = [](std::string_view t) {
    std::string out(t);
    for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return out;
  };
  std::string game = path.vfs.sources.front().game;
  for (const ge::vfs::Source& s : path.vfs.sources)
    if (folded(fs::path(s.game).filename().string()) == folded(base_dir)) {
      game = s.game;
      break;
    }
  std::vector<std::span<const uint8_t>> out;
  bool first = false;  // its first pack among them
  std::span<const uint8_t> zip;
  for (const ge::vfs::Source& s : path.vfs.sources) {
    if (s.game != game) continue;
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

std::vector<std::span<const uint8_t>> content_packs(const SearchPath& path) {
  return content_packs(path, ge::classic::content::q1_profile().base_dir);
}

std::vector<std::span<const uint8_t>> content_packs_with_mission(const SearchPath& path,
                                                                 const Profile& game,
                                                                 std::string_view folder) {
  std::vector<std::span<const uint8_t>> out = content_packs(path, game.base_dir);
  if (out.empty()) return out;
  for (const ge::vfs::Source& s : path.vfs.sources) {
    if (s.kind == ge::vfs::SourceKind::directory || find_pack(game, s.game) == nullptr) continue;
    if (folder.empty() || s.game == folder) add_numbered(s, out);
  }
  return out;
}

namespace {

// An archive a game came with: in a game's base folder or a mission pack's, its name ending in
// "pak" and a number.
bool game_pack(const ge::vfs::Source& s) {
  if (s.kind == ge::vfs::SourceKind::directory) return false;
  const auto folded = [](std::string t) {
    for (char& c : t) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return t;
  };
  std::string stem = folded(fs::path(s.path).stem().string());
  const size_t digits = stem.find_last_not_of("0123456789") + 1;
  if (digits == stem.size()) return false;
  stem.resize(digits);
  if (!stem.ends_with("pak")) return false;
  const std::string folder = folded(fs::path(s.game).filename().string());
  return std::ranges::any_of(ge::classic::content::kProfiles, [&](const Profile& p) {
    return folder == folded(std::string(p.base_dir)) || find_pack(p, folder) != nullptr;
  });
}

}  // namespace

bool stands_for_game_file(const SearchPath& path, std::string_view name) {
  const ge::vfs::FileRef* won = ge::vfs::find(path.vfs, name);
  if (won == nullptr || game_pack(path.vfs.sources[won->source])) return false;
  const auto theirs_of = [&](std::string_view file) {
    const ge::vfs::FileRef* first = ge::vfs::find(path.vfs, file);
    std::optional<ge::vfs::FileRef> at;
    if (first != nullptr) at = *first;
    while (at && !game_pack(path.vfs.sources[at->source]))
      at = ge::vfs::find_below(path.vfs, file, at->source);
    return at;
  };
  const std::optional<ge::vfs::FileRef> theirs = theirs_of(name);
  if (!theirs) {
    // A picture or a sound stands for the game's of another ending too: a .png over the packs'
    // .tga, a .ogg over their .wav.
    constexpr std::array<std::string_view, 4> kPictures = {".png", ".tga", ".jpg", ".pcx"};
    const size_t dot = std::min(name.rfind('.'), name.size());
    const std::string_view ends = name.substr(dot);
    const auto of_theirs = [&](std::string_view ending) {
      return theirs_of(std::string(name.substr(0, dot)).append(ending)).has_value();
    };
    if (std::ranges::find(kPictures, ends) != kPictures.end())
      return std::ranges::any_of(kPictures, of_theirs);
    return std::ranges::find(kMusicEndings, ends) != kMusicEndings.end() &&
           std::ranges::any_of(kMusicEndings, of_theirs);
  }
  if (theirs->size != won->size) return true;
  std::vector<uint8_t> a, b;
  std::string error;
  return !ge::vfs::read(path.vfs, *won, &a, &error) ||
         !ge::vfs::read(path.vfs, *theirs, &b, &error) || a != b;
}

bool plays_mission_pack(const SearchPath& path, const Profile& game) {
  return std::ranges::any_of(path.vfs.sources, [&](const ge::vfs::Source& s) {
    return find_pack(game, s.game) != nullptr;
  });
}

std::vector<std::span<const uint8_t>> content_packs_with_mission(const SearchPath& path) {
  std::vector<std::span<const uint8_t>> out = content_packs(path);
  if (out.empty()) return out;
  const auto mission = [](const std::string& folder) {
    for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
      if (ge::classic::content::find_pack(p, folder) != nullptr) return true;
    return false;
  };
  const std::string& game = path.vfs.sources.front().game;
  for (const ge::vfs::Source& s : path.vfs.sources) {
    if (s.game == game || s.kind == ge::vfs::SourceKind::directory || !mission(s.game)) continue;
    add_numbered(s, out);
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
  if (!ge::core::read_file(file, out)) {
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

std::shared_ptr<const ge::quakec::LocalizedText> localized_text(const SearchPath& path) {
  constexpr std::string_view kFile = "localization/loc_english.txt";
  std::vector<uint8_t> store;
  const std::span<const uint8_t> loose = find_file(path, kFile, store);
  auto table = std::make_shared<ge::quakec::LocalizedText>();
  if (!loose.empty()) {
    ge::quakec::read_localized(
        std::string_view(reinterpret_cast<const char*>(loose.data()), loose.size()), *table);
    return table;
  }
  if (path.folder.empty()) return nullptr;
  // The release's own archives (`*.kpf`, zips) beside the game folder: large and unchanging under a
  // running game, so read once, kept by the folder.
  const fs::path beside = fs::path(path.folder).parent_path();
  static std::string cached_folder;
  static std::shared_ptr<const ge::quakec::LocalizedText> cached;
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
    std::vector<uint8_t> bytes;
    ge::core::read_file(kpf, bytes);
    ge::vfs::Zip zip;
    std::string error;
    if (!ge::vfs::read_zip(bytes, &zip, &error)) continue;
    const ge::vfs::ZipEntry* e = ge::vfs::zip_find(zip, kFile);
    std::vector<uint8_t> text;
    if (e == nullptr || !ge::vfs::zip_unpack(bytes, *e, &text, &error)) continue;
    ge::quakec::read_localized(
        std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), *table);
    break;
  }
  if (table->words.empty()) return nullptr;
  cached = table;
  return cached;
}

}  // namespace ge::classic::content
