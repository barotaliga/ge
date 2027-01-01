// The pack's pictures (pictures.hpp).
//
// ge:summary Reads the pack's wad pictures and gfx/*.lmp files, colours them and draws them large
// ge:keywords enhance pictures wad lmp conchars palette transparent rgba enhance_picture
// ge:keywords glyph-sheet drawn alpha lettering_of
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_pictures_test.cpp
#include "shooters_edge/enhance/pictures.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "assets/pcx.hpp"
#include "shooters_edge/classic/letters_traced.hpp"
#include "vfs/pak.hpp"

namespace ge::enhance {

namespace {

constexpr int kSheetSide = 128;  // the wad's font sheet: 16 x 16 cells of 8 x 8

std::string lower(std::string s) {
  for (char& c : s) c = (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
  return s;
}

assets::Image drawn_large(const assets::Image& img, int scale, const EnhanceOptions& o) {
  blueprint::PictureOptions how;
  how.grow.scale = scale;
  how.grow.drawn = true;
  how.tiles_x = how.tiles_y = false;
  how.cut = true;
  blueprint::MapSet m = o.draw(img, how, {});
  return {m.w, m.h, std::move(m.colour)};
}

}  // namespace

bool pack_pictures(std::span<const uint8_t> pack_bytes, classic::Palette* palette,
                   std::vector<PackPicture>* out, std::string* error,
                   const classic::content::Profile& profile) {
  out->clear();
  vfs::Pak pak;
  if (!vfs::read_pak(pack_bytes, &pak, error)) return false;
  if (!classic::read_palette(profile, pak, pack_bytes, palette, error)) return false;
  const std::string wad_name(profile.wad);
  const vfs::PakEntry* wad_entry = wad_name.empty() ? nullptr : vfs::pak_find(pak, wad_name);
  if (!wad_name.empty() && wad_entry == nullptr) {
    *error = "the pack has no " + wad_name + ", where the status bar's pictures are; it is not " +
             std::string(profile.what) + "'s pack (profile " + std::string(profile.id) + ")";
    return false;
  }
  // A row with no wad (Quake II) keeps all its pictures as files.
  const std::span<const uint8_t> wad_bytes =
      wad_entry != nullptr ? vfs::pak_file(pack_bytes, *wad_entry) : std::span<const uint8_t>{};
  vfs::Wad wad;
  if (wad_entry != nullptr && !vfs::read_wad(wad_bytes, &wad, error)) {
    *error = wad_name + ": " + *error;
    return false;
  }
  for (const vfs::WadEntry& e : wad.entries) {
    PackPicture p;
    p.name = lower(e.name);
    p.from = wad_name;
    bool ok = false;
    if (e.compressed) continue;
    if (e.type == vfs::kPictureLump) {
      ok = vfs::read_picture(vfs::wad_lump(wad_bytes, e), &p.picture, error);
    } else if (p.name == "conchars") {
      ok = vfs::read_raw_picture(vfs::wad_lump(wad_bytes, e), kSheetSide, kSheetSide, &p.picture,
                                 error);
      p.transparent = 0;
    } else {
      continue;
    }
    if (!ok) {
      *error = wad_name + " lump '" + e.name + "': " + *error;
      return false;
    }
    out->push_back(std::move(p));
  }
  for (const vfs::PakEntry* e : classic::content::assets_of(pak, profile.pictures)) {
    PackPicture p;
    std::string ignored;
    if (profile.pictures.ext == ".pcx") {
      // A PCX picture, in the game's palette whatever its own (the palette file is one too).
      if (e->path == profile.palette) continue;
      assets::IndexedImage img;
      if (!assets::decode_pcx(vfs::pak_file(pack_bytes, *e), e->path, &img, &ignored)) continue;
      p.picture.width = img.width;
      p.picture.height = img.height;
      p.picture.indices = std::move(img.indices);
    } else {
      // The palette and the colour map are tables, not pictures: their sizes do not add up.
      if (!vfs::read_picture(vfs::pak_file(pack_bytes, *e), &p.picture, &ignored)) continue;
      if (size_t(8) + p.picture.indices.size() != e->size) continue;
    }
    p.name = lower(e->path.substr(0, e->path.size() - profile.pictures.ext.size()));
    p.from = e->path;
    out->push_back(std::move(p));
  }
  return true;
}

assets::Image picture_rgba(const vfs::IndexedPicture& picture, const classic::Palette& palette,
                           int transparent) {
  assets::Image img;
  img.width = picture.width;
  img.height = picture.height;
  img.rgba.resize(picture.indices.size() * 4);
  for (size_t i = 0; i < picture.indices.size(); ++i) {
    const uint8_t k = picture.indices[i];
    std::memcpy(&img.rgba[i * 4], &palette.rgb[size_t(k) * 3], 3);
    img.rgba[i * 4 + 3] = k == transparent ? 0 : 255;
  }
  return img;
}

Lettering lettering_of(std::string_view name) {
  const std::string_view stem = name.substr(name.rfind('/') + 1);  // npos + 1 is 0
  if (stem.ends_with("chars")) return Lettering::sheet;
  // The third family's proportional capitals (their glow, a blur, is no lettering), its menu fonts
  // and its status bar's numbers; Quake II's status bar's numbers, outlined a texel wide.
  if (stem.starts_with("font") && (stem.ends_with("_prop") || name.starts_with("fonts/")))
    return Lettering::loose;
  if (name.starts_with("gfx/2d/numbers/")) return Lettering::loose;
  if (name.starts_with("pics/num_") || name.starts_with("pics/anum_")) return Lettering::loose;
  return Lettering::none;
}

assets::Image enhance_picture(const PackPicture& p, const classic::Palette& palette,
                              const EnhanceOptions& o) {
  return enhance_picture(picture_rgba(p.picture, palette, p.transparent), lettering_of(p.name), o);
}

assets::Image enhance_picture(const assets::Image& img, Lettering letters,
                              const EnhanceOptions& o) {
  if (img.width <= 0 || img.height <= 0) return {};
  // The letters of a sheet of 8 px cells stand ten and more pixels a texel on a large screen.
  const int finer = letters == Lettering::sheet && img.width <= 128 ? 2 : 1;
  const int scale = fitted_scale(img.width, img.height, o.scale * finer);
  if (letters == Lettering::sheet && img.width % 16 == 0 && img.height % 16 == 0)
    return classic::trace_glyph_sheet(img, scale);
  if (letters != Lettering::none) return classic::trace_glyph(img, scale);
  return drawn_large(img, scale, o);
}

}  // namespace ge::enhance
