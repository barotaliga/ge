// A game's letters traced into a cache of their own (letters_cache.hpp).
//
// ge:summary Finds a game's font sheets and outlined numbers and writes them traced, as the cache
// ge:keywords letters_cache write_letters conchars bigchars num_ wad pcx tga
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_letters_cache_test.cpp
#include "shooters_edge/classicenhance/letters_cache.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "assets/pcx.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classicenhance/letters.hpp"
#include "shooters_edge/classicenhance/pictures.hpp"
#include "vfs/wad.hpp"

namespace ge::classicenhance {

namespace {

namespace content = classic::content;

constexpr int kSheetSide = 128;       // a paletted game's font sheet: 16 x 16 cells of 8 x 8
constexpr uint8_t kClearIndex = 255;  // see-through in a paletted game's pictures

struct Letters {
  std::string name;  // as the cache names the picture
  assets::Image picture;
};

// The font sheet in the game's picture wad (raw indices, 0 see-through) and the status bar's
// numbers: paintings, which the cache has the grower draw, but whose outline a tracing sharpens.
void of_wad(const content::SearchPath& files, const content::Profile& game,
            std::vector<Letters>* out) {
  std::vector<uint8_t> pal_store, wad_store;
  const std::span<const uint8_t> colours = content::find_file(files, game.palette, pal_store);
  const std::span<const uint8_t> bytes = content::find_file(files, game.wad, wad_store);
  classic::Palette palette;
  vfs::Wad wad;
  std::string ignored;
  if (colours.size() != palette.rgb.size() || !vfs::read_wad(bytes, &wad, &ignored)) return;
  std::copy(colours.begin(), colours.end(), palette.rgb.begin());
  const vfs::WadEntry* e = vfs::wad_find(wad, "conchars");
  vfs::IndexedPicture sheet;
  if (e != nullptr &&
      vfs::read_raw_picture(vfs::wad_lump(bytes, *e), kSheetSide, kSheetSide, &sheet, &ignored))
    out->push_back({"conchars", picture_rgba(sheet, palette, 0)});
  for (const vfs::WadEntry& entry : wad.entries) {
    const std::string name = classic::content::folded(entry.name);
    vfs::IndexedPicture number;
    if ((name.starts_with("num_") || name.starts_with("anum_")) && !entry.compressed &&
        vfs::read_picture(vfs::wad_lump(bytes, entry), &number, &ignored))
      out->push_back({name, picture_rgba(number, palette, kClearIndex)});
  }
}

// Every lettering among the game's picture files, any folder deep below `dir`.
void of_files(const content::SearchPath& files, const std::string& dir, std::vector<Letters>* out) {
  for (const char* ext : {".pcx", ".tga", ".jpg"}) {
    for (const std::string& path : content::files_in(files, dir, ext)) {
      std::string name = path.substr(0, path.size() - 4);
      if (lettering_of(name) == Lettering::none) continue;
      if (path.ends_with(".pcx")) {
        std::vector<uint8_t> store;
        assets::IndexedImage img;
        std::string ignored;
        if (!assets::decode_pcx(content::find_file(files, path, store), path, &img, &ignored) ||
            img.palette.empty())
          continue;
        Letters l{std::move(name), {img.width, img.height, assets::pcx_rgba(img)}};
        for (size_t i = 0; i < img.indices.size(); ++i)
          if (img.indices[i] == kClearIndex) l.picture.rgba[i * 4 + 3] = 0;
        out->push_back(std::move(l));
      } else if (std::optional<assets::Image> img = content::open_picture(files, path)) {
        out->push_back({std::move(name), std::move(*img)});
      }
    }
  }
  for (const std::string& sub : content::folders_in(files, dir))
    of_files(files, dir + sub + "/", out);
}

}  // namespace

int write_letters(const content::SearchPath& files, const content::Profile& game,
                  const std::filesystem::path& dir, std::string* error, int scale) {
  std::vector<Letters> found;
  if (!game.wad.empty())
    of_wad(files, game, &found);
  else
    of_files(files, std::string(game.pictures.dir), &found);
  int written = 0;
  for (const Letters& l : found) {
    if (l.picture.width <= 0 || l.picture.height <= 0) continue;
    const bool sheet = lettering_of(l.name) == Lettering::sheet && l.picture.width % 16 == 0 &&
                       l.picture.height % 16 == 0;
    const assets::Image big =
        sheet ? trace_glyph_sheet(l.picture, scale) : trace_glyph(l.picture, scale);
    const std::filesystem::path at = dir / "pictures" / "enhanced" / (l.name + ".png");
    if (!classic::write_whole(at, lab::encode_png({big.width, big.height, big.rgba}))) {
      *error = "write_letters: cannot write " + at.string() +
               "; next: give a folder that can be written, or draw the packs' own letters";
      return written;
    }
    ++written;
  }
  return written;
}

}  // namespace ge::classicenhance
