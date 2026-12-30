// The fine letters' cells set apart and the files packed (fine_sheet.hpp).
//
// ge:summary Fine letter sheets: each cell copied into its own rim, the skin's PNG files packed
// ge:keywords hub pack_fine_skin rimmed_letters cell rim packed png files
// ge:skill net
// ge:test tests/hub_skin_test.cpp
#include "hub/fine_sheet.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "hub/skin.hpp"
#include "lab/png.hpp"

namespace ge::hub {
namespace {

bool whole(const CardPicture& p) {
  return p.width > 0 && p.height > 0 && p.rgba.size() == size_t(p.width) * size_t(p.height) * 4;
}

int rim_of(int cell) { return std::max(1, cell / kRimPart); }

std::vector<uint8_t> packed(CardPicture& p) {
  if (!whole(p)) return {};
  // The colour carried under what is seen through is let go: nobody sees it, and it packs badly.
  for (size_t i = 0; i + 3 < p.rgba.size(); i += 4)
    if (p.rgba[i + 3] == 0) p.rgba[i] = p.rgba[i + 1] = p.rgba[i + 2] = 0;
  return lab::encode_png_rgba(p.width, p.height, p.rgba);
}

}  // namespace

CardPicture rimmed_letters(const CardPicture& sheet) {
  if (!whole(sheet) || sheet.width % 16 != 0 || sheet.height % 16 != 0) return sheet;
  const int cw = sheet.width / 16, ch = sheet.height / 16;
  const int rx = rim_of(cw), ry = rim_of(ch);
  const int ow = cw + 2 * rx, oh = ch + 2 * ry;
  CardPicture apart{ow * 16, oh * 16, std::vector<uint8_t>(size_t(ow) * size_t(oh) * 256 * 4)};
  for (int y = 0; y < apart.height; y++) {
    const int sy = y / oh * ch + std::clamp(y % oh - ry, 0, ch - 1);
    for (int x = 0; x < apart.width; x++) {
      const int sx = x / ow * cw + std::clamp(x % ow - rx, 0, cw - 1);
      std::memcpy(&apart.rgba[(size_t(y) * size_t(apart.width) + size_t(x)) * 4],
                  &sheet.rgba[(size_t(sy) * size_t(sheet.width) + size_t(sx)) * 4], 4);
    }
  }
  return apart;
}

void pack_fine_skin(GameSkin& skin) {
  const int width = skin.letters.width, height = skin.letters.height;
  for (auto& [name, picture] : skin.pictures) {
    // A picture as large as the letters is a second sheet of them (BoardItem::sheet).
    if (picture.width == width && picture.height == height) picture = rimmed_letters(picture);
    skin.files["p/" + name + ".png"] = packed(picture);
  }
  skin.letters = rimmed_letters(skin.letters);
  skin.files["letters.png"] = packed(skin.letters);
  const int cell = width / 16;
  if (skin.letters.width != width) skin.pitch = float(cell + 2 * rim_of(cell)) / float(cell);
}

}  // namespace ge::hub
