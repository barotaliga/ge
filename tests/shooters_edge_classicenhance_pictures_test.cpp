// The pack's 2D pictures enhanced (games/shooters_edge/classicenhance/pictures.hpp's
// `enhance_picture`), on pictures made here: the result is `scale` times the size; see-through
// texels stay see-through away from the drawing and opaque ones opaque; a stroke one texel wide
// comes out one to one and a half wide; the see-through index's colour never bleeds into an edge; the font
// sheet's cells are kept apart, so a glyph that fills its cell does not reach into its
// neighbour.
//
// ge:summary Tests the 2D pictures drawn large: size, see-through kept, stroke width, cells apart
// ge:keywords test classicenhance pictures enhance_picture alpha stroke glyph-sheet conchars bleed
// ge:skill classicenhance testing
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/pcx.hpp"
#include "check.hpp"
#include "shooters_edge/classicenhance/pictures.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "vfs/pak.hpp"

namespace ce = ge::classicenhance;

namespace {

// Grey ramp palette, with the see-through index 255 a loud magenta that must never show.
ge::classic::Palette palette() {
  ge::classic::Palette p;
  for (int i = 0; i < 256; i++) {
    p.rgb[size_t(i) * 3] = uint8_t(i);
    p.rgb[size_t(i) * 3 + 1] = uint8_t(i);
    p.rgb[size_t(i) * 3 + 2] = uint8_t(i);
  }
  p.rgb[size_t{255} * 3 + 1] = 0;  // 255, 0, 255
  return p;
}

int px(const ge::assets::Image& img, int x, int y, int c) {
  return img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4 + size_t(c)];
}

// A `w` x `h` picture all see-through (255) but for a vertical stroke of index 200 at column `sx`.
ce::PackPicture stroke(int w, int h, int sx) {
  ce::PackPicture p;
  p.name = "stroke";
  p.picture.width = w;
  p.picture.height = h;
  p.picture.indices.assign(size_t(w) * size_t(h), 255);
  for (int y = 1; y < h - 1; y++) p.picture.indices[size_t(y) * size_t(w) + size_t(sx)] = 200;
  return p;
}

}  // namespace

TEST(picture_comes_out_scale_times_the_size) {
  const ce::PackPicture p = stroke(12, 10, 5);
  ce::EnhanceOptions o;
  o.scale = 4;
  const ge::assets::Image big = ce::enhance_picture(p, palette(), o);
  CHECK(big.width == 48 && big.height == 40);
  CHECK(big.rgba.size() == size_t{48} * 40 * 4);
}

TEST(picture_keeps_its_see_through_texels_and_a_strokes_width) {
  const ce::PackPicture p = stroke(12, 10, 5);
  ce::EnhanceOptions o;
  o.scale = 4;
  const ge::assets::Image big = ce::enhance_picture(p, palette(), o);
  // Far from the stroke: see-through. In its middle: opaque.
  CHECK(px(big, 2, 20, 3) == 0 && px(big, 45, 20, 3) == 0);
  CHECK(px(big, 22, 20, 3) >= 250);
  // Across a middle row the opaque run (alpha at least a half) is a source texel, a line's outline
  // drawn round it at most: 4 pixels to 6.
  int run = 0;
  for (int x = 0; x < big.width; x++) run += px(big, x, 20, 3) >= 128 ? 1 : 0;
  CHECK_MSG(run >= 4 && run <= 6, std::to_string(run));
  // No magenta anywhere a pixel shows: the stroke's grey was spread into the see-through texels.
  for (int y = 0; y < big.height; y++) {
    for (int x = 0; x < big.width; x++) {
      if (px(big, x, y, 3) == 0) continue;
      CHECK(std::abs(px(big, x, y, 0) - px(big, x, y, 1)) < 24);
    }
  }
}

TEST(picture_opaque_stays_opaque_to_its_edges) {
  ce::PackPicture p;
  p.name = "sbar";
  p.picture.width = 8;
  p.picture.height = 4;
  p.picture.indices.assign(32, 100);
  ce::EnhanceOptions o;
  o.scale = 2;
  const ge::assets::Image big = ce::enhance_picture(p, palette(), o);
  for (size_t i = 3; i < big.rgba.size(); i += 4) CHECK(big.rgba[i] == 255);
  // A flat picture stays its colour, edges included (padded, not wrapped).
  CHECK(std::abs(px(big, 0, 0, 0) - 100) <= 2 && std::abs(px(big, 15, 7, 0) - 100) <= 2);
}

TEST(glyph_sheet_s_cells_are_kept_apart) {
  // The sheet: cell 0 filled with a bright index, every other cell see-through (index 0).
  ce::PackPicture p;
  p.name = "conchars";
  p.transparent = 0;
  p.picture.width = p.picture.height = 128;
  p.picture.indices.assign(size_t{128} * 128, 0);
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++) p.picture.indices[size_t(y) * 128 + size_t(x)] = 220;
  ce::EnhanceOptions o;
  o.scale = 4;
  o.draw = ge::test::quick_drawer;  // the cells are cut apart whatever draws them
  const ge::assets::Image big = ce::enhance_picture(p, palette(), o);
  CHECK(big.width == 512 && big.height == 512);
  // The filled cell is opaque to its right edge; its neighbour is clear from its left edge.
  CHECK(px(big, 31, 16, 3) == 255 && px(big, 32, 16, 3) == 0);
  CHECK(px(big, 16, 31, 3) == 255 && px(big, 16, 32, 3) == 0);
}

TEST(q2_pictures_are_its_pcx_files_with_no_wad) {
  const ge::classic::content::Profile& q2 = *ge::classic::content::find_profile("q2");
  ge::assets::IndexedImage pic;
  pic.width = 4, pic.height = 2;
  pic.indices = {1, 2, 255, 4, 5, 6, 7, 8};
  pic.palette.assign(768, 9);
  ge::assets::IndexedImage pal = pic;
  for (size_t i = 0; i < pal.palette.size(); i++) pal.palette[i] = uint8_t(i);
  std::vector<uint8_t> pack;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{std::string(q2.palette), ge::assets::encode_pcx(pal)},
                                {"pics/inventory.pcx", ge::assets::encode_pcx(pic)}},
                               &pack, &error),
            error);
  ge::classic::Palette palette;
  std::vector<ce::PackPicture> out;
  CHECK_MSG(ce::pack_pictures(pack, &palette, &out, &error, q2), error);
  // The palette's own picture is a table here, not art: left out.
  CHECK(out.size() == 1);
  if (out.size() == 1) {
    CHECK(out[0].name == "pics/inventory" && out[0].from == "pics/inventory.pcx");
    CHECK(out[0].picture.width == 4 && out[0].picture.indices[2] == 255);
    CHECK(ce::picture_rgba(out[0].picture, palette, out[0].transparent).rgba[2 * 4 + 3] == 0);
  }
}
