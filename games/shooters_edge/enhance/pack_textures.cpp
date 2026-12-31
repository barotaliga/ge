// The textures the pipeline enhances, read out of a game's packs (pipeline.hpp's `pack_textures`
// and `files_textures`).
//
// ge:summary Every drawn texture of every map in a game's packs, once each by name
// ge:keywords pack_textures files_textures map-textures wal palette full-colour never_drawn
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_pipeline_test.cpp
#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/wal.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/enhance/pipeline.hpp"
#include "vfs/pak.hpp"

namespace ge::enhance {

namespace {

std::string lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

}  // namespace

bool pack_textures(std::span<const uint8_t> pack_bytes, classic::Palette* palette,
                   std::vector<PackTexture>* out, std::string* error,
                   const classic::content::Profile& profile, std::span<const std::string> maps) {
  out->clear();
  vfs::Pak pak;
  if (!vfs::read_pak(pack_bytes, &pak, error)) return false;
  if (!classic::read_palette(profile, pak, pack_bytes, palette, error)) return false;
  std::set<std::string> seen;
  for (const vfs::PakEntry* e : classic::content::assets_of(pak, profile.maps)) {
    const std::string map_name(classic::content::asset_name(profile.maps, e->path));
    if (!maps.empty() && std::ranges::find(maps, map_name) == maps.end()) continue;
    bsp::Map map;
    if (!bsp::read_bsp(vfs::pak_file(pack_bytes, *e), &map, error)) {
      *error = e->path + ": " + *error;
      return false;
    }
    // A texture some face is drawn with: a family that keeps its pictures outside lists every
    // brush side's texture, the clip and trigger brushes' among them, and draws none of those.
    std::vector<bool> drawn(map.textures.size(), false);
    for (const bsp::Surface& s : map.surfaces) {
      if (s.texture < drawn.size()) drawn[s.texture] = true;
    }
    for (const bsp::Texture& t : map.textures) {
      if (never_drawn(t.name) || seen.count(t.name) != 0) continue;
      const TextureMarks marks{.sky = t.sky, .liquid = t.liquid != bsp::Liquid::none};
      if (!t.indexed.empty()) {
        seen.insert(t.name);
        out->push_back({t.name, map_name, int(t.width), int(t.height), t.indexed, marks, {}, {}});
        continue;
      }
      // Its own wall texture file (Quake II's). A sky face shows the sky box, never this.
      if (t.sky || !drawn[size_t(&t - map.textures.data())]) continue;
      const vfs::PakEntry* file = vfs::pak_find(pak, bsp::wal_path(t.name));
      if (file == nullptr) file = vfs::pak_find(pak, bsp::wal_path(lower_ascii(t.name)));
      bsp::MapPicture pic;
      std::string why;
      if (file == nullptr ||
          !bsp::read_wal(vfs::pak_file(pack_bytes, *file), file->path, &pic, &why)) {
        continue;  // drawn as the game draws a texture it cannot find
      }
      seen.insert(t.name);
      const size_t texels = size_t(pic.width) * size_t(pic.height);
      out->push_back({t.name,
                      map_name,
                      int(pic.width),
                      int(pic.height),
                      std::vector<uint8_t>(pic.level[0], pic.level[0] + texels),
                      marks,
                      {},
                      {}});
    }
  }
  return true;
}

bool files_textures(const classic::content::SearchPath& files,
                    const classic::content::Profile& profile, std::vector<PackTexture>* out,
                    std::string* error, std::span<const std::string> maps) {
  out->clear();
  std::set<std::string> seen;
  for (const std::string& map : classic::content::map_names(files, profile)) {
    if (!maps.empty() && std::find(maps.begin(), maps.end(), map) == maps.end()) continue;
    std::vector<uint8_t> map_store;
    const std::span<const uint8_t> file = classic::content::find_file(
        files, classic::content::asset_path(profile.maps, map), map_store);
    if (file.empty()) {
      *error = "map '" + map + "' is listed but does not read; check the packs are whole";
      return false;
    }
    std::vector<uint8_t> store;
    bsp::MaterialOptions reads;
    reads.rules = classic::content::material_rules_of_map(profile, map);
    for (bsp::MapPicture& pic :
         classic::content::map_textures(files, map, file, store, true, reads)) {
      if (pic.hidden || pic.rgba.empty() || never_drawn(pic.name) || seen.count(pic.name) != 0)
        continue;
      seen.insert(pic.name);
      PackTexture t;
      t.name = pic.name;
      t.map = map;
      t.width = int(pic.rgba_width);
      t.height = int(pic.rgba_height);
      t.marks = marks_by_name(pic.name);
      t.rgba = {t.width, t.height, std::move(pic.rgba)};
      t.glow = std::move(pic.glow);
      out->push_back(std::move(t));
    }
  }
  return true;
}

}  // namespace ge::enhance
