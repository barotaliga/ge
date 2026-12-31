// A game's scoreboard drawn in the menu from a server's record (board_draw.hpp).
//
// ge:summary A board sheet's letters, pictures and fills as boxes of the 2D list
// ge:keywords scoreboard server-preview board-sheet draw_board read_board_pack indexed-picture
// ge:skill ui classic
// ge:test tests/shooters_edge_board_draw_test.cpp
#include "shooters_edge/client/hud/board_draw.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "shooters_edge/classic/content/open.hpp"
#include "vfs/palette.hpp"

namespace shooters_edge::client {

namespace ui = ge::ui;
using ge::hub::BoardItem;

namespace {

// What a caret and a digit in a tinted sheet's text paint the letters after them.
constexpr uint32_t kMarked[8] = {0x000000, 0xff0000, 0x00ff00, 0xffff00,
                                 0x0000ff, 0x00ffff, 0xff00ff, 0xffffff};

bool read_image(const SearchPath& files, const std::string& name, const HubBoardArt& art,
                ui::Image& out) {
  if (name.ends_with(".lmp")) {
    std::vector<uint8_t> store;
    std::string ignored;
    ge::vfs::IndexedPicture p;
    if (!ge::vfs::read_picture(find_file(files, name, store), &p, &ignored)) return false;
    out.width = p.width, out.height = p.height;
    for (const uint8_t i : p.indices) {
      const uint8_t* c = art.palette.data() + size_t{i} * 3;
      out.rgba.insert(out.rgba.end(), {c[0], c[1], c[2], 255});
    }
    return true;
  }
  auto image = ge::classic::content::open_picture(files, name);
  if (!image) return false;
  out.width = image->width, out.height = image->height;
  out.rgba = std::move(image->rgba);
  return true;
}

ui::Color colour(uint32_t rgb) { return ui::hex(rgb & 0xffffffu); }

}  // namespace

BoardPack read_board_pack(const GameAdapter& adapter, const SearchPath& files,
                          const ui::Image& glyphs) {
  BoardPack out;
  out.board = adapter.hub_board;
  if (out.board == nullptr) return out;
  std::vector<uint8_t> store;
  std::string ignored;
  ge::vfs::Palette pal;
  if (ge::vfs::read_palette(find_file(files, "gfx/palette.lmp", store), &pal, &ignored))
    std::copy_n(pal.rgb.begin(), out.art.palette.size(), out.art.palette.begin());
  for (const HubBoardPicture& p : out.board->pictures) {
    ui::Image image;
    if (!read_image(files, std::string(p.file), out.art, image)) continue;
    out.art.pictures[std::string(p.name)] = {static_cast<float>(image.width),
                                             static_cast<float>(image.height)};
    out.pictures[std::string(p.name)] = std::move(image);
  }
  if (const auto own = out.pictures.find(out.board->letters); own != out.pictures.end())
    out.letters = own->second;
  else if (out.board->sheet.empty() ||
           !read_image(files, std::string(out.board->sheet), out.art, out.letters))
    out.letters = glyphs;
  return out;
}

bool draw_board(ui::DrawList& list, const BoardPack& pack, const ge::net::Status& s,
                const ui::Rect& box, float shade) {
  ge::hub::BoardSheet sheet;
  if (pack.board == nullptr || !pack.board->layout(s, pack.art, sheet) || sheet.width <= 0 ||
      sheet.height <= 0)
    return false;
  const float w = static_cast<float>(sheet.width), h = static_cast<float>(sheet.height);
  const float k = std::min(box.w / w, box.h / h);
  const float left = std::floor(box.x + (box.w - w * k) / 2);
  const float top = std::floor(box.y + (box.h - h * k) / 2);
  if (shade > 0) list.rect({left, top, w * k, h * k}, ui::hex(0x000000, shade));

  const auto draw = [&](const ui::Image* image, const ui::Rect& uv, ui::Rect at, ui::Color c,
                        float alpha) {
    ui::Box b;
    b.rect = {left + at.x * k, top + at.y * k, at.w * k, at.h * k};
    b.image = image;
    b.uv = uv;
    b.fill = ui::solid(c);
    b.nearest = image != nullptr && image->width <= 256;
    b.feather = 0;
    b.opacity = alpha;
    list.box(b);
  };
  for (const BoardItem& i : sheet.items) {
    if (!(i.w > 0 && i.h > 0) || !std::isfinite(i.x + i.y + i.w + i.h + i.alpha)) continue;
    if (i.kind == BoardItem::Kind::fill) {
      list.rect({left + i.x * k, top + i.y * k, i.w * k, i.h * k},
                ui::hex(i.rgb & 0xffffffu, std::clamp(i.alpha, 0.0f, 1.0f)));
      continue;
    }
    if (i.kind == BoardItem::Kind::picture) {
      const auto it = pack.pictures.find(i.text);
      if (it != pack.pictures.end())
        draw(&it->second,
             {0, 0, static_cast<float>(it->second.width), static_cast<float>(it->second.height)},
             {i.x, i.y, i.w, i.h}, ui::hex(0xffffff), i.alpha);
      continue;
    }
    const auto own = pack.pictures.find(i.sheet);
    const ui::Image& letters = own != pack.pictures.end() ? own->second : pack.letters;
    if (letters.empty()) continue;
    const float cw = static_cast<float>(letters.width) / 16;
    const float ch = static_cast<float>(letters.height) / 16;
    const float drop = i.h / 8;
    float x = i.x;
    ui::Color ink = i.coloured ? colour(i.rgb) : ui::hex(0xffffff);
    for (size_t at = 0; at < i.text.size(); at++) {
      const char c = i.text[at];
      if (i.coloured && c == '^' && at + 1 < i.text.size() && i.text[at + 1] != '^') {
        ink = ui::hex(kMarked[static_cast<uint8_t>(i.text[++at]) & 7]);
        continue;
      }
      const auto code = static_cast<uint8_t>(static_cast<uint8_t>(c) | (i.alt ? 0x80 : 0));
      if ((code & 0x7f) != ' ' && code != 0) {
        const ui::Rect uv{static_cast<float>(code & 15) * cw, static_cast<float>(code >> 4) * ch,
                          cw, ch};
        if (i.shadow)
          draw(&letters, uv, {x + drop, i.y + drop, i.w, i.h}, ui::hex(0x000000), i.alpha);
        draw(&letters, uv, {x, i.y, i.w, i.h}, ink, i.alpha);
      }
      x += i.w;
    }
  }
  return true;
}

}  // namespace shooters_edge::client
