// A game's own pictures by name (known_pictures.hpp).
//
// ge:summary Reads the names and sizes of a game's textures, pictures and skins off its packs
// ge:keywords known_pictures place_of without_map_ending letters_place miptex lump pcx wal mdl
// ge:skill classic
// ge:test tests/classic_content_own_packs_test.cpp
#include "shooters_edge/classic/content/known_pictures.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/own_pictures.hpp"
#include "vfs/wad.hpp"

namespace ge::classic::content {

namespace {

using Bytes = std::span<const uint8_t>;

uint32_t u32(Bytes b, size_t at) {
  if (at > b.size() || b.size() - at < 4) return 0;
  return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 |
         uint32_t(b[at + 3]) << 24;
}
int u16(Bytes b, size_t at) { return at + 2 <= b.size() ? b[at] | b[at + 1] << 8 : 0; }

// A name held in a field of `most` bytes, up to its first zero.
std::string name_in(Bytes b, size_t at, size_t most) {
  std::string out;
  for (size_t i = at; i < b.size() && i < at + most && b[i] != 0; ++i) out += char(b[i]);
  return out;
}

// The textures inside a map of the first family: its third lump, a table of offsets to each.
void map_textures_of(Bytes map, const std::string& of, KnownPictures& out) {
  constexpr size_t kLump = 4 + 2 * 8;
  const size_t from = u32(map, kLump), size = u32(map, kLump + 4);
  if (from > map.size() || size > map.size() - from) return;
  const Bytes lump = map.subspan(from, size);
  const size_t n = std::min<size_t>(u32(lump, 0), size / 4);
  for (size_t i = 0; i < n; ++i) {
    const size_t at = u32(lump, 4 + i * 4);
    if (at >= lump.size() || lump.size() - at < 24) continue;
    const std::string name = own_key(name_in(lump, at, 16));
    if (name.empty()) continue;
    PictureSize& p = out.try_emplace("textures/" + name,
                                     PictureSize{int(u32(lump, at + 16)), int(u32(lump, at + 20))})
                         .first->second;
    if (p.maps.empty() || p.maps.back() != of) p.maps.push_back(of);
  }
}

std::string stem_of(std::string_view name) {
  const size_t dot = name.rfind('.');
  const bool ends = dot != std::string_view::npos && name.find('/', dot) == std::string_view::npos;
  return std::string(ends ? name.substr(0, dot) : name);
}

std::string_view last_part(std::string_view path) {
  const size_t cut = path.rfind('/');
  return cut == std::string_view::npos ? path : path.substr(cut + 1);
}

void wad_pictures(Bytes bytes, KnownPictures& out) {
  vfs::Wad wad;
  std::string why;
  if (!vfs::read_wad(bytes, &wad, &why)) return;
  for (const vfs::WadEntry& e : wad.entries) {
    const std::string name = own_key(e.name);
    if (name == "conchars") {
      out["textures/charsets/conchars"] = {128, 128};
      out["gfx/conchars"] = {128, 128};
      continue;
    }
    const Bytes lump = vfs::wad_lump(bytes, e);
    const int w = int(u32(lump, 0)), h = int(u32(lump, 4));
    if (w > 0 && h > 0 && uint64_t(w) * uint64_t(h) + 8 <= lump.size())
      out["textures/wad/" + name] = {w, h};
  }
}

// A source of the game's own: one of its numbered packs, or its folder's loose files.
bool of_the_game(const vfs::Source& s, const Profile& content) {
  if (s.kind == vfs::SourceKind::directory) return true;
  const std::string file = own_key(std::filesystem::path(s.path).filename().string());
  const auto numbered = [&](std::string_view stem) {
    return file.starts_with(stem) && file.size() > stem.size() && file[stem.size()] >= '0' &&
           file[stem.size()] <= '9';
  };
  return numbered(content.pack_stem) ||
         std::any_of(content.more_stems.begin(), content.more_stems.end(), numbered);
}

void one_file(const SearchPath& files, const Profile& content, const vfs::FileRef& ref,
              const std::string& key, KnownPictures& out) {
  std::vector<uint8_t> store;
  const auto bytes_of = [&]() -> Bytes {
    if (const Bytes b = vfs::view(files.vfs, ref); !b.empty()) return b;
    std::string why;
    return vfs::read(files.vfs, ref, &store, &why) ? Bytes(store) : Bytes();
  };
  const std::string stem = stem_of(key);
  if (key.ends_with(".bsp") && key.starts_with("maps/")) {
    if (!content.wad.empty()) map_textures_of(bytes_of(), std::string(last_part(stem)), out);
  } else if (!content.wad.empty() && key == content.wad) {
    wad_pictures(bytes_of(), out);
  } else if (key.ends_with(".lmp") && key.starts_with("gfx/")) {
    const Bytes b = bytes_of();
    const int w = int(u32(b, 0)), h = int(u32(b, 4));
    if (w > 0 && h > 0 && uint64_t(w) * uint64_t(h) + 8 == b.size()) out[stem] = {w, h};
  } else if (key.ends_with(".mdl") && key.starts_with("progs/")) {
    const Bytes b = bytes_of();
    const uint32_t skins = std::min<uint32_t>(u32(b, 48), 64);
    const PictureSize size{int(u32(b, 52)), int(u32(b, 56))};
    for (uint32_t k = 0; k < skins; ++k) {
      out[key + "_" + std::to_string(k)] = size;
      out["textures/models/" + std::string(last_part(stem)) + "_" + std::to_string(k)] = size;
    }
  } else if (key.ends_with(".wal")) {
    const Bytes b = bytes_of();
    out[stem] = {int(u32(b, 32)), int(u32(b, 36))};
  } else if (key.ends_with(".pcx")) {
    const Bytes b = bytes_of();
    out[stem] = {u16(b, 8) - u16(b, 4) + 1, u16(b, 10) - u16(b, 6) + 1};
  } else if (key.ends_with(".tga") || key.ends_with(".jpg")) {
    out.try_emplace(stem);
  }
}

}  // namespace

KnownPictures known_pictures(const SearchPath& files, const Profile& content) {
  KnownPictures out;
  // Two games keep their pictures in files of their own palette, so a full-colour one in a folder
  // is a player's there; the others' own are full-colour, and only in their packs.
  const bool coloured = content.palette.empty();
  for (uint32_t s = 0; s < files.vfs.sources.size(); ++s) {
    const vfs::Source& source = files.vfs.sources[s];
    const bool folder = source.kind == vfs::SourceKind::directory;
    if (!of_the_game(source, content) || (folder && coloured)) continue;
    const auto each = [&](size_t i, std::string_view name) {
      const std::string key = own_key(name);
      const bool full = key.ends_with(".tga") || key.ends_with(".jpg");
      if (full && !coloured && (folder || !key.starts_with("env/"))) return;
      one_file(files, content, vfs::FileRef{s, uint32_t(i), 0}, key, out);
    };
    if (source.kind == vfs::SourceKind::pack)
      for (size_t i = 0; i < source.pak.entries.size(); ++i) each(i, source.pak.entries[i].path);
    else if (source.kind == vfs::SourceKind::zip)
      for (size_t i = 0; i < source.zip.entries.size(); ++i) each(i, source.zip.entries[i].name);
    else
      for (size_t i = 0; i < source.files.size(); ++i) each(i, source.files[i]);
  }
  return out;
}

std::string_view without_map_ending(std::string_view stem) {
  constexpr std::array<std::string_view, 9> kEndings = {
      "_norm", "_normal", "_bump", "_height", "_gloss", "_rough", "_roughness", "_luma", "_glow"};
  for (const std::string_view e : kEndings)
    if (stem.size() > e.size() && stem.ends_with(e)) return stem.substr(0, stem.size() - e.size());
  return stem;
}

std::string_view letters_place(const Profile& content) {
  if (content.id == "q1") return "textures/charsets/conchars";
  if (content.id == "q2") return "pics/conchars";
  return "gfx/2d/bigchars";
}

std::string place_of(const KnownPictures& known, const Profile& content, std::string_view path) {
  const std::string key = own_key(path);
  // From the folder `folder` of its path on, where it has one.
  const auto from = [&](std::string_view folder) {
    size_t at = key.find(folder);
    while (at != std::string::npos && at > 0 && key[at - 1] != '/') at = key.find(folder, at + 1);
    return at == std::string::npos ? std::string() : key.substr(at);
  };
  if (content.id == "q1")
    for (const std::string_view folder : {"charsets/", "wad/"})
      if (const std::string at = from(folder); !at.empty()) return "textures/" + at;
  for (const std::string_view folder : {"gfx/env/", "crosshairs/", "env/"})
    if (std::string at = from(folder); !at.empty()) return at;
  std::string said = own_place_of(key);
  if (!said.starts_with("textures/") || !from("textures/").empty()) return said;
  // Nothing in its path says where: by its name, where the game has one of it. A texture in a
  // folder keeps the folder, which may be a map's.
  const std::string stem = stem_of(key), ending = key.substr(stem.size());
  const std::string file(last_part(stem));
  const bool alone = file == stem;
  for (const std::string_view in :
       {"textures/", "textures/wad/", "gfx/", "pics/", "progs/", "textures/models/"}) {
    if (in == "textures/" && !alone) continue;
    const std::string at = std::string(in) + file;
    if (known.contains(at) || known.contains(without_map_ending(at))) return at + ending;
  }
  return said;
}

}  // namespace ge::classic::content
