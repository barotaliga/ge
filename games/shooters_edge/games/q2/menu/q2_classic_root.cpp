// Quake II's main menu in the classic look (q2_menu_look.hpp): the plaque and the logo down the
// left, a plate a row, the lit plate and the spinning cursor on the focused one.
//
// ge:summary Quake II's root in the classic look: a plate a row, the plaque, the logo, the cursor
// ge:keywords q2-menu quake-ii menu root plates plaque logo cursor classic-look main-menu
// ge:skill ui
// ge:test tests/shooters_edge_menu_q2_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include "shooters_edge/games/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/games/q2/menu/q2_plaque.hpp"
#include "shooters_edge/games/q2/menu/q2_plate_letters.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

// The modern menu's row in the tags' capitals, or empty: "SINGLE PLAYER", where every letter is
// cut; the rows the game's own plates say the same on keep them
// while the pictures are the pack's own size.
std::string modern_tag(const ClassicArt& art, const ui::Item& it) {
  if (!art.modern) return {};
  // The pack's own two say the same words; grown large, their letters are ragged beside ours.
  if (art.density <= 1 && (it.id == "multi" || it.id == "quit")) return {};
  std::string caps = it.text;
  for (char& c : caps)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return plate_layout(art, caps, nullptr) > 0 ? caps : std::string();
}

constexpr float kPlateX = 84, kPlateCursorX = 58, kPlaqueX = 16, kPlateTall = 32;

bool drawn(const ui::Item& it) { return !(it.kind == ui::ItemKind::back && it.disabled); }

// A root row's own plate, or empty: the rows Quake II's main menu has words for.
std::string_view plate_of(std::string_view id) {
  if (id == "single") return "m_main_game";
  if (id == "multi") return "m_main_multiplayer";
  if (id == "options") return "m_main_options";
  if (id == "video") return "m_main_video";
  if (id == "quit") return "m_main_quit";
  return {};
}

// The rows' pitch and the first one's classic y: a few px between the plates (closer when they
// would not fit), centred on the 240 px screen (classic y -20 to 220) and the `more` px a smaller
// menu gives it.
constexpr float kPitch = 36;
float plate_pitch(int rows, float more) {
  return rows <= 0 ? kPlateTall
                   : std::min(kPitch, std::floor((224 + more) / static_cast<float>(rows)));
}
float plate_top(int rows, float more) {
  const float tall = plate_pitch(rows, more) * static_cast<float>(rows - 1) + kPlateTall;
  return -20 + std::floor((240 + more - tall) / 2);
}

// The way back is no plate, but RESUME on the modern menu's page in a match.
bool plate(const ui::Page& page, const ui::Item& it) {
  return drawn(it) && (it.kind != ui::ItemKind::back || page.id == "game");
}

int plate_rows(const ui::Page& page) {
  int n = 0;
  for (const ui::Item& it : page.items)
    if (plate(page, it)) n++;
  return n;
}

}  // namespace

ClassicLayout q2_root_layout(const ui::Menu& menu, const ClassicArt& art, int width, int height) {
  const ui::Page& page = menu.top();
  const int rows = plate_rows(page);
  ClassicLayout l =
      classic_page_screen(art, width, height, kPitch * static_cast<float>(rows) - 224);
  l.items.assign(page.items.size(), {});
  l.bands.assign(page.items.size(), -1);
  const float pitch = plate_pitch(rows, l.more_down);
  float y = plate_top(rows, l.more_down);
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Item& it = page.items[i];
    if (!plate(page, it)) continue;
    const std::string tag = modern_tag(art, it);
    const ui::Image* own = tag.empty() ? art.find(plate_of(it.id)) : nullptr;
    float w = !tag.empty()     ? plate_layout(art, tag, nullptr)
              : own != nullptr ? art.width_of(*own)
                               : carved_width(art, it.id);
    if (w <= 0) w = 16 * static_cast<float>(it.text.size());
    l.items[i] =
        ui::Rect{l.x + kPlateX * l.scale, l.y + y * l.scale, w * l.scale, kPlateTall * l.scale};
    y += pitch;
  }
  return l;
}

void draw_q2_root(const ClassicPen& pen, const ui::Page& page, double t) {
  const ClassicArt& art = pen.art;
  const ClassicLayout& l = pen.l;
  const float top = plate_top(plate_rows(page), l.more_down);
  const float tall =
      pen.fine_picture(art.find("m_main_plaque"), kPlaqueX, top, kSteelPlaqueW, kSteelPlaqueH);
  if (tall > 0) pen.picture(art.find("m_main_logo"), kPlaqueX + 1, top + tall + 4);
  for (size_t i = 0; i < page.items.size(); i++) {
    const ui::Rect& r = l.items[i];
    if (r.w <= 0) continue;
    const ui::Item& it = page.items[i];
    const float y = (r.y - l.y) / l.scale;
    const bool focus = static_cast<int>(i) == page.focus;
    const std::string tag = modern_tag(art, it);
    const std::string_view own = tag.empty() ? plate_of(it.id) : std::string_view();
    const ui::Image* img = focus && !own.empty() ? art.find(std::string(own) + "_sel") : nullptr;
    if (img == nullptr) img = own.empty() ? nullptr : art.find(own);
    if (!tag.empty())
      draw_pieces(pen, tag_pieces(art, tag, focus, nullptr), kPlateX, y);
    else if (img != nullptr)
      pen.picture(img, kPlateX, y);
    else if (!carve_word(pen, it.id, kPlateX, y, focus))
      pen.big_text(it.text, kPlateX, y + 8);
    if (it.disabled) {
      ui::Box b;
      b.rect = r;
      b.fill = ui::solid(ui::hex(0x000000, 0.68f));
      b.feather = 0;
      pen.dl.box(b);
    }
    if (focus) {
      const int frame = static_cast<int>(std::floor(t * 10)) % 15;
      pen.picture(art.find("m_cursor" + std::to_string(frame)), kPlateCursorX, y + 1);
    }
  }
}

}  // namespace shooters_edge::menu
