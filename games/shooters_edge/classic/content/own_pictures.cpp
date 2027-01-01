// The player's own pictures (own_pictures.hpp).
//
// ge:summary The player's own pictures: the listing, the texture packs' paths, the lookup
// ge:keywords own-pictures texture-pack replacement-texture own_place_of find_own own_picture link
// ge:skill classic vfs
// ge:test tests/classic_content_own_pictures_test.cpp
#include "shooters_edge/classic/content/own_pictures.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <system_error>
#include <utility>

#include "assets/tga.hpp"
#include "bsp/jpeg.hpp"
#include "core/output.hpp"
#include "core/read_file.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/map_groups.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kUnder = "textures/";
// The folders at a game folder's root a texture pack may hold files for: a file in one of the
// others than `textures` may also be meant for a folder of that name under `textures/`.
constexpr std::array<std::string_view, 15> kRoots = {
    "textures", "progs", "models", "gfx",   "maps", "env",   "pics",      "sprites",
    "players",  "sound", "menu",   "icons", "ui",   "ui_mp", "levelshots"};
constexpr std::array<std::string_view, 3> kPictures = {".png", ".tga", ".jpg"};

bool is_root(std::string_view folder) {
  return std::find(kRoots.begin(), kRoots.end(), folder) != kRoots.end();
}

// `name` without its ending.
std::string stem_of(std::string_view name) {
  const size_t dot = name.rfind('.');
  const bool ends = dot != std::string_view::npos && name.find('/', dot) == std::string_view::npos;
  return std::string(ends ? name.substr(0, dot) : name);
}

// A pack lying in `textures/` itself and not turned off.
bool is_texture_pack(std::string_view key) {
  if (!key.starts_with(kUnder) || key.size() == kUnder.size()) return false;
  const std::string_view file = key.substr(kUnder.size());
  if (file[0] == '_' || file.find('/') != std::string_view::npos) return false;
  return file.ends_with(".pk3") || file.ends_with(".pak") || file.ends_with(".zip") ||
         file.ends_with(".pkz");
}

// The mount order of the game folder `game`, from 1; 0 for one not mounted.
size_t rank_of(const SearchPath& files, std::string_view game) {
  const auto& sources = files.vfs.sources;
  for (size_t i = 0; i < sources.size(); ++i)
    if (sources[i].game == game) return i + 1;
  return 0;
}

bool is_folder(const SearchPath& files, const vfs::FileRef& ref) {
  return files.vfs.sources[ref.source].kind == vfs::SourceKind::directory;
}

// The one folder every name lies in, "" when there is none.
std::string wrapper_of(const std::vector<std::string>& names) {
  std::string all;
  for (const std::string& n : names) {
    const size_t cut = n.find('/');
    if (cut == std::string::npos) return {};
    if (all.empty()) all = n.substr(0, cut);
    if (n.compare(0, cut, all) != 0) return {};
  }
  return all;
}

bool is_map_or_group(const SearchPath& files, const std::string& name) {
  if (vfs::find(files.vfs, "maps/" + name + ".bsp") != nullptr) return true;
  if (!files.groups) return false;
  return std::any_of(files.groups->maps.begin(), files.groups->maps.end(), [&](const MapGroup& g) {
    return own_key(g.name) == name || std::find(g.maps.begin(), g.maps.end(), name) != g.maps.end();
  });
}

// Where each file of the texture pack `source` belongs, into the listing.
void shelve_pack(const SearchPath& files, OwnListing& out, uint32_t source) {
  const vfs::Source& s = out.packs.sources[source];
  std::vector<std::string> names;
  if (s.kind == vfs::SourceKind::zip)
    for (const vfs::ZipEntry& e : s.zip.entries) names.push_back(own_key(e.name));
  else
    for (const vfs::PakEntry& e : s.pak.entries) names.push_back(own_key(e.path));
  const std::string wrapper = wrapper_of(names);
  const bool strip = !wrapper.empty() && !is_root(wrapper) && !is_map_or_group(files, wrapper);
  for (uint32_t i = 0; i < names.size(); ++i) {
    if (names[i].empty() || names[i].back() == '/') continue;
    vfs::FileRef ref;
    ref.source = source;
    ref.entry = i;
    const std::string at = own_place_of(names[i]);
    out.packed[at] = ref;
    // `models/player_0.png` in a pack may be the root's folder or the one under textures/.
    if (!at.starts_with(kUnder)) out.loosely[std::string(kUnder) + at] = ref;
    if (strip) out.loosely[own_place_of(names[i].substr(wrapper.size() + 1))] = ref;
  }
}

// The folders a search path reads, as one key.
std::string folders_of(const SearchPath& files) {
  std::string all = files.folder;
  for (const vfs::Source& s : files.vfs.sources)
    if (s.kind == vfs::SourceKind::directory) all.append("\n").append(s.path);
  return all;
}

// The texture packs found in one game folder, by name.
struct FolderPacks {
  std::string game;
  std::vector<std::string> at;
};

std::shared_ptr<const OwnListing> list_own(const SearchPath& files) {
  auto out = std::make_shared<OwnListing>();
  std::vector<FolderPacks> folders;
  FolderPacks played;  // the game folder's own, as it is on disk now
  for (const vfs::Source& s : files.vfs.sources) {
    if (s.kind != vfs::SourceKind::directory) continue;
    if (!files.folder.empty() && fs::path(s.path) == fs::path(files.folder)) {
      played.game = s.game;
      continue;
    }
    FolderPacks one{s.game, {}};
    for (const std::string& name : s.files)
      if (is_texture_pack(own_key(name))) one.at.push_back((fs::path(s.path) / name).string());
    folders.push_back(std::move(one));
  }
  if (!files.folder.empty()) {
    if (played.game.empty()) played.game = fs::path(files.folder).filename().string();
    const fs::path under = on_disk_any_case(files.folder, "textures");
    std::error_code ec;
    fs::recursive_directory_iterator it, end;
    if (!under.empty()) it = fs::recursive_directory_iterator(under, ec);
    for (; !ec && it != end; it.increment(ec)) {
      std::error_code no;
      if (!it->is_regular_file(no)) continue;
      const std::string key =
          std::string(kUnder) + own_key(it->path().lexically_relative(under).generic_string());
      if (is_texture_pack(key)) played.at.push_back(it->path().string());
      out->loose.emplace(key, it->path().string());
    }
    folders.push_back(std::move(played));
  }
  for (FolderPacks& f : folders) {
    std::sort(f.at.begin(), f.at.end(),
              [](const std::string& a, const std::string& b) { return own_key(a) < own_key(b); });
    for (const std::string& at : f.at) {
      const size_t before = out->packs.sources.size();
      std::string why;
      if (!vfs::add_archive_file(&out->packs, at, f.game, &why)) {
        std::string said = "content: the texture pack ";
        said.append(at).append(" did not read (").append(why);
        said += "); its textures are left out. next: put an undamaged copy there";
        core::output::status(said);
        out->refused.push_back(at);
        continue;
      }
      for (size_t s = before; s < out->packs.sources.size(); ++s)
        shelve_pack(files, *out, uint32_t(s));
    }
  }
  return out;
}

std::shared_ptr<const OwnListing> listing(const SearchPath& files, bool again) {
  if (!files.own_shelf) return nullptr;
  const std::string key = folders_of(files);
  if (!again) {
    const std::lock_guard held(files.own_shelf->lock);
    const auto it = files.own_shelf->by_folders.find(key);
    if (it != files.own_shelf->by_folders.end()) return it->second;
  }
  std::shared_ptr<const OwnListing> fresh = list_own(files);
  const std::lock_guard held(files.own_shelf->lock);
  files.own_shelf->by_folders[key] = fresh;
  return fresh;
}

// The file a `.link` text names, as a place with no ending; "" when it names none.
std::string linked_place(std::span<const uint8_t> text) {
  std::string line;
  for (const uint8_t c : text) {
    if (c < ' ' || line.size() > 256) break;
    line += char(c);
  }
  line.erase(line.find_last_not_of(' ') + 1);
  if (line.empty() || line.find("..") != std::string::npos) return {};
  std::string at = own_place_of(line);
  for (const std::string_view ext : kPictures)
    if (at.ends_with(ext)) return at.substr(0, at.size() - ext.size());
  return at;
}

// The picture at `place`, by the first of its endings that reads.
std::optional<assets::Image> read_place(const SearchPath& files, const std::string& place,
                                        std::string_view own, std::string_view over) {
  for (const std::string_view ext : kPictures) {
    std::string at = place;
    at += ext;
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = find_own(files, at, store, over);
    if (bytes.empty()) continue;
    std::string why = "it is not a PNG the game reads";
    std::optional<assets::Image> img;
    if (ext == ".png")
      img = assets::decode_png(bytes);
    else if (ext == ".tga")
      img = assets::decode_tga(
          bytes, &why,
          files.tga_from_bottom ? assets::TgaRows::from_bottom : assets::TgaRows::as_said);
    else
      img = bsp::decode_jpeg(bytes, &why);
    if (img && img->width > 0 && img->height > 0) return img;
    std::string line = "content: ";
    line.append(at).append(" did not read (").append(why).append("); ").append(own);
    core::output::status(line + " is drawn");
  }
  return std::nullopt;
}

// The mounted file a player's lookup may take: any where the packs' files are a player's too; a
// folder's loose one alone over a game's own full-colour picture.
std::optional<vfs::FileRef> mounted_own(const SearchPath& files, std::string_view key,
                                        bool loose_alone) {
  const vfs::FileRef* won = vfs::find(files.vfs, key);
  if (won == nullptr) return std::nullopt;
  std::optional<vfs::FileRef> at = *won;
  while (loose_alone && at && !is_folder(files, *at))
    at = vfs::find_below(files.vfs, key, at->source);
  return at;
}

}  // namespace

std::string own_key(std::string_view name) {
  std::string out(name);
  for (char& c : out) {
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    if (c == '\\') c = '/';
    if (c == '*') c = '#';
  }
  size_t from = 0;
  while (out.compare(from, 1, "/") == 0 || out.compare(from, 2, "./") == 0)
    from += out[from] == '/' ? 1 : 2;
  return out.substr(from);
}

std::string own_place_of(std::string_view path) {
  const std::string key = own_key(path);
  for (size_t from = 0, cut = key.find('/'); cut != std::string::npos; cut = key.find('/', from)) {
    if (is_root(std::string_view(key).substr(from, cut - from))) return key.substr(from);
    from = cut + 1;
  }
  return std::string(kUnder) + key;
}

void refresh_own(const SearchPath& files) { listing(files, true); }

std::vector<std::string> own_places(const SearchPath& files, std::string_view map,
                                    std::string_view name) {
  std::string own = own_key(name);
  if (own.starts_with(kUnder)) own.erase(0, kUnder.size());
  std::vector<std::string> folders;
  if (!map.empty()) {
    folders.push_back(own_key(map) + "/");
    const std::string group = files.groups ? group_of(files.groups->maps, map) : "";
    if (!group.empty()) folders.push_back(own_key(group) + "/");
  }
  folders.emplace_back();
  for (std::string& f : folders) f.insert(0, kUnder).append(own);
  return folders;
}

namespace {

// `where_own`, its loose file of the played folder aside when `unread` (one that would not read).
OwnWhere locate(const SearchPath& files, const std::string& key, std::string_view over,
                bool unread) {
  OwnWhere out;
  const bool stands_in = !over.empty();
  if (stands_in && (files.pure || !files.own_shelf)) return out;
  size_t least = 0;  // the folder whose picture it would stand in for
  if (stands_in)
    if (const vfs::FileRef* theirs = vfs::find(files.vfs, over))
      least = rank_of(files, files.vfs.sources[theirs->source].game);
  out.own = own_listing(files);
  const OwnListing* own = out.own.get();
  if (own != nullptr && !unread)
    if (const auto it = own->loose.find(key); it != own->loose.end()) {
      out.kind = OwnKind::loose;
      out.path = it->second;
      return out;
    }

  std::optional<vfs::FileRef> mounted = mounted_own(files, key, stands_in);
  const size_t mounted_rank =
      mounted ? rank_of(files, files.vfs.sources[mounted->source].game) : size_t{0};
  if (mounted_rank < least) mounted.reset();

  const vfs::FileRef* packed = nullptr;
  if (own != nullptr) {
    if (const auto it = own->packed.find(key); it != own->packed.end())
      packed = &it->second;
    else if (const auto kind = own->loosely.find(key); kind != own->loosely.end())
      packed = &kind->second;
  }
  if (packed != nullptr) {
    const size_t rank = rank_of(files, own->packs.sources[packed->source].game);
    const bool behind =
        mounted && (mounted_rank > rank || (mounted_rank == rank && is_folder(files, *mounted)));
    if (rank >= least && !behind) {
      out.kind = OwnKind::packed;
      out.file = *packed;
      return out;
    }
  }
  if (!mounted) return out;
  out.kind = OwnKind::mounted;
  out.file = *mounted;
  return out;
}

}  // namespace

std::shared_ptr<const OwnListing> own_listing(const SearchPath& files) {
  return files.pure ? nullptr : listing(files, false);
}

OwnWhere where_own(const SearchPath& files, std::string_view name, std::string_view over) {
  return locate(files, own_key(name), over, false);
}

std::span<const uint8_t> find_own(const SearchPath& files, std::string_view name,
                                  std::vector<uint8_t>& store, std::string_view over) {
  const std::string key = own_key(name);
  OwnWhere at = locate(files, key, over, false);
  if (at.kind == OwnKind::loose) {
    if (core::read_file(at.path, store) && !store.empty()) return store;
    at = locate(files, key, over, true);
  }
  if (at.kind == OwnKind::packed && vfs::read(at.own->packs, at.file, &store, nullptr) &&
      !store.empty())
    return store;
  if (over.empty()) return find_file(files, key, store);
  if (at.kind == OwnKind::mounted && vfs::read(files.vfs, at.file, &store, nullptr)) return store;
  return {};
}

std::optional<OwnPicture> own_picture(const SearchPath& files, std::span<const std::string> places,
                                      std::string_view own, std::string_view over) {
  for (std::string place : places) {
    // The place itself, then the one its link names.
    for (int hop = 0; hop < 2 && !place.empty(); ++hop) {
      if (std::optional<assets::Image> img = read_place(files, place, own, over))
        return OwnPicture{std::move(place), std::move(*img)};
      std::vector<uint8_t> store;
      place += ".link";
      place = linked_place(find_own(files, place, store, over));
    }
  }
  return std::nullopt;
}

std::string theirs_of(const SearchPath& files, std::string_view name) {
  const std::string stem = stem_of(name);
  std::string tga = stem + ".tga", jpg = stem + ".jpg";
  return vfs::find(files.vfs, tga) == nullptr && vfs::find(files.vfs, jpg) != nullptr ? jpg : tga;
}

bool own_stands_in(const SearchPath& files, std::string_view name) {
  const std::string stem = stem_of(name), over = theirs_of(files, name);
  std::vector<uint8_t> store;
  return std::any_of(kPictures.begin(), kPictures.end(), [&](std::string_view ext) {
    return !find_own(files, stem + std::string(ext), store, over).empty();
  });
}

}  // namespace ge::classic::content
