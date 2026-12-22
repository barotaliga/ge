// A menu laid out: its box, then each item that shows, by the item's type.
//
// ge:summary A menu's and its items' boxes, texts, lists, sliders and owner pieces laid out
// ge:keywords menu-draw draw_menu item-paint box-border autowrapped colour-range listbox slider
// ge:keywords focus-colour item_shows item_value menu-layout
// ge:skill gen3 ui
// ge:test tests/gen3_menu_draw_test.cpp
#include "gen3/menu_draw.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/libm/libm.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {

namespace {

constexpr int32_t kBlinkMs = 200, kSwingMs = 75;
constexpr float kLineGap = 5, kValueGap = 8;
constexpr float kSliderHeight = 16, kSliderThumbW = 12, kSliderThumbH = 20;
constexpr float kFieldW = 640, kFieldH = 480;

std::string setting_of(const MenuFrame& f, const std::string& name) {
  return f.setting && !name.empty() ? f.setting(name) : std::string();
}
float number_of(const MenuFrame& f, const std::string& name) {
  return read_float(setting_of(f, name));
}

// Whether one of the item's values is its tested setting's.
bool value_listed(const MenuItem& item, const MenuFrame& frame) {
  const std::string now = setting_of(frame, item.test_setting);
  return std::any_of(item.test_values.begin(), item.test_values.end(),
                     [&](const std::string& v) { return same_text(v, now); });
}

struct TextPlace {
  float x = 0, y = 0;  // on the field
  float w = 0, h = 0;
};

// One menu being laid out.
class Layout {
 public:
  Layout(const Menu& menu, const MenuFrame& frame, const MenuView& view,
         std::vector<MenuPiece>& out)
      : menu_(menu), frame_(frame), view_(view), out_(out) {}

  void draw() {
    if (menu_.full_screen) picture({0, 0, kFieldW, kFieldH}, menu_.background, kWhite);
    box(menu_, menu_.rect);
    for (size_t i = 0; i < menu_.items.size(); ++i) {
      if (!item_shows(menu_.items[i], frame_)) continue;
      focused_ = view_.focus == static_cast<int32_t>(i);
      place_ = i < view_.places.size() ? view_.places[i] : MenuPlace{};
      item(menu_.items[i]);
    }
  }

  // The box the item's text fills, from its baseline up.
  MenuRect text_box(const MenuItem& i) const {
    const std::string t = shown_text(i);
    if (t.empty()) return {};
    const TextPlace at = placed(i, t);
    return {at.x, at.y - at.h, at.w, at.h};
  }
  float slider_from(const MenuItem& i) const {
    if (!i.has_text) return item_rect(menu_, i).x;
    const TextPlace at = placed(i, i.text);
    return at.x + at.w + kValueGap;
  }

 private:
  static constexpr MenuColour kWhite{1, 1, 1, 1};

  void fill(MenuRect r, const MenuColour& c) {
    MenuPiece p;
    p.rect = r;
    p.colour = c;
    out_.push_back(std::move(p));
  }
  void picture(MenuRect r, const std::string& name, const MenuColour& c) {
    if (name.empty()) return;
    MenuPiece p;
    p.kind = MenuPieceKind::picture;
    p.rect = r;
    p.picture = name;
    p.colour = c;
    out_.push_back(std::move(p));
  }
  void gradient(MenuRect r, const MenuColour& c) {
    if (frame_.globals) picture(r, frame_.globals->gradient, c);
  }
  void words(std::string text, float x, float y, const MenuItem& i, const MenuColour& c,
             int32_t most = 0) {
    if (text.empty()) return;
    MenuPiece p;
    p.kind = MenuPieceKind::text;
    p.colour = c;
    p.text = {std::move(text), x, y, i.text_scale, i.font, i.text_style, std::max(most, 0), c};
    out_.push_back(std::move(p));
  }

  void rails(MenuRect r, float size, const MenuColour& c, bool level, bool upright) {
    if (level) {
      fill({r.x, r.y, r.w, size}, c);
      fill({r.x, r.y + r.h - size, r.w, size}, c);
    }
    if (upright) {
      fill({r.x, r.y, size, r.h}, c);
      fill({r.x + r.w - size, r.y, size, r.h}, c);
    }
  }

  void box(const MenuBox& b, MenuRect r) {
    MenuRect in = r;
    if (b.border != kMenuBorderNone) {
      in = {r.x + b.border_size, r.y + b.border_size, r.w - b.border_size - 1,
            r.h - b.border_size - 1};
    }
    MenuColour edge = b.border_colour;
    switch (b.fill) {
      case kMenuFillColour:
        if (b.background.empty())
          fill(in, b.back);
        else
          picture(in, b.background, b.back);
        break;
      case kMenuFillGradient:
        gradient(in, b.back);
        break;
      case kMenuFillPicture:
        picture(in, b.background, b.fore_set ? b.fore : kWhite);
        break;
      case kMenuFillTeam:
        if (frame_.team_colour) {
          const MenuColour team = frame_.team_colour();
          fill(in, team);
          edge = team[0] > 0 ? MenuColour{1, 0.5F, 0.5F, 1} : MenuColour{0.5F, 0.5F, 1, 1};
        }
        break;
      case kMenuFillFilm:
        if (!b.film.empty()) {
          MenuPiece p;
          p.kind = MenuPieceKind::film;
          p.rect = in;
          p.picture = b.film;
          out_.push_back(std::move(p));
        }
        break;
      default:
        break;
    }
    if (b.border == kMenuBorderGradient) {
      gradient({r.x, r.y, r.w, b.border_size}, b.border_colour);
      gradient({r.x, r.y + r.h - 1, r.w, b.border_size}, b.border_colour);
      return;
    }
    const bool full = b.border == kMenuBorderFull;
    rails(r, b.border_size, full ? edge : b.border_colour, full || b.border == kMenuBorderTopBottom,
          full || b.border == kMenuBorderSides);
  }

  // `c` swinging down to 0.8 of itself and back.
  MenuColour swung(const MenuColour& c, const MenuColour& low) const {
    const int32_t step = frame_.time_ms / kSwingMs;  // whole steps: the swing moves in them
    const auto part = static_cast<float>(0.5 + 0.5 * core::libm::sin(double(step)));
    MenuColour now{};
    for (size_t k = 0; k < now.size(); ++k) now[k] = c[k] + (0.8F * low[k] - c[k]) * part;
    return now;
  }
  MenuColour lit(const MenuItem& i, const MenuColour& own) const {
    if (focused_) return swung(menu_.focus_colour, menu_.focus_colour);
    if (i.text_style == kMenuBlink && (frame_.time_ms / kBlinkMs) % 2 == 0)
      return swung(i.fore, i.fore);
    return own;
  }
  MenuColour text_colour(const MenuItem& i) const {
    return item_enabled(i, frame_) ? lit(i, i.fore) : menu_.disabled_colour;
  }
  // The colour of what a setting's item shows beside its text.
  MenuColour value_colour(const MenuItem& i) const {
    return focused_ ? swung(menu_.focus_colour, menu_.focus_colour) : i.fore;
  }

  int32_t width(std::string_view text, const MenuItem& i) const {
    return frame_.fonts ? frame_.fonts->width(text, i.text_scale, i.font) : 0;
  }
  int32_t height(std::string_view text, const MenuItem& i) const {
    return frame_.fonts ? frame_.fonts->height(text, i.text_scale, i.font) : 0;
  }
  float left(const MenuItem& i) const {
    return item_rect(menu_, i).x + (i.border != 0 ? i.border_size : 0);
  }
  float top(const MenuItem& i) const {
    return item_rect(menu_, i).y + (i.border != 0 ? i.border_size : 0);
  }

  // Where `text` stands as the item's own: the alignment measures the file's text, and with it
  // what stands beside it.
  TextPlace placed(const MenuItem& i, std::string_view text) const {
    int32_t whole = width(i.text, i);
    if (i.type == kMenuOwner && (i.text_align == kMenuCentre || i.text_align == kMenuRight)) {
      if (frame_.owner_width) whole += frame_.owner_width(i.owner, i.text_scale);
    } else if ((i.type == kMenuEdit && i.text_align == kMenuCentre) ||
               i.text_align == kMenuCentreWithValue) {
      whole += width(item_value(i, frame_), i);
    }
    float x = i.text_x;
    if (i.text_align == kMenuRight) {
      x -= static_cast<float>(whole);
    } else if (i.text_align == kMenuCentre || i.text_align == kMenuCentreWithValue) {
      const int32_t half = whole / 2;
      x -= static_cast<float>(half);
    }
    return {left(i) + x, top(i) + i.text_y, static_cast<float>(width(text, i)),
            static_cast<float>(height(text, i))};
  }

  // The item's text, or its setting's when the file gave none.
  std::string shown_text(const MenuItem& i) const {
    return i.has_text ? i.text : setting_of(frame_, i.setting);
  }

  void text(const MenuItem& i) {
    std::string t = shown_text(i);
    if (t.empty()) return;
    const MenuColour c = text_colour(i);
    if (i.wrapped) {
      by_returns(i, t, c);
    } else if (i.auto_wrapped) {
      by_width(i, std::move(t), c);
    } else {
      const TextPlace at = placed(i, t);
      words(std::move(t), at.x, at.y, i, c);
    }
  }

  void by_returns(const MenuItem& i, const std::string& t, const MenuColour& c) {
    TextPlace at = placed(i, t);
    for (size_t from = 0; from <= t.size();) {
      const size_t end = std::min(t.find('\r', from), t.size());
      words(t.substr(from, end - from), at.x, at.y, i, c);
      at.y += at.h + kLineGap;
      from = end + 1;
    }
  }

  void by_width(const MenuItem& i, std::string t, const MenuColour& c) {
    if (frame_.returns_are_spaces) std::replace(t.begin(), t.end(), '\r', ' ');
    const float line_height = static_cast<float>(height(t, i)) + kLineGap;
    const float most = i.rect.w;
    float y = top(i) + i.text_y;
    size_t from = 0;
    while (true) {
      // The line from `from`: its last break so far, and the width a break is aligned by, which
      // leaves out the letter just before it.
      size_t cut = from;
      float cut_width = 0, before = 0;
      size_t at = from;
      for (;; ++at) {
        const char ch = at < t.size() ? t[at] : '\0';
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\0') {
          cut = at;
          cut_width = before;
        }
        before = static_cast<float>(width(std::string_view(t).substr(from, at - from), i));
        if (ch == '\n' || ch == '\0' || (cut > from && before > most)) break;
      }
      float x = i.text_x;
      if (i.text_align == kMenuRight) {
        x -= cut_width;
      } else if (i.text_align == kMenuCentre) {
        x -= std::floor(cut_width / 2);
      }
      words(t.substr(from, cut - from), left(i) + x, y, i, c);
      if (at >= t.size()) return;
      y += line_height;
      from = cut + 1;
    }
  }

  // The item's text, then `value` 8 units past it, or in its place when it has none.
  void text_and_value(const MenuItem& i, std::string value, const MenuColour& c, int32_t most = 0) {
    const TextPlace at = placed(i, i.text);
    if (!i.has_text) {
      words(std::move(value), at.x, at.y, i, c, most);
      return;
    }
    text(i);
    words(std::move(value), at.x + at.w + kValueGap, at.y, i, c, most);
  }

  void edit(const MenuItem& i) {
    if (i.has_text) text(i);
    std::string value = setting_of(frame_, i.setting);
    value.erase(0, std::min(value.size(), size_t(std::max(place_.first_letter, 0))));
    const TextPlace at = placed(i, i.text);
    const float x = at.x + at.w + (i.text.empty() ? 0 : kValueGap);
    const MenuColour c = value_colour(i);
    const bool cursor = focused_ && view_.editing && (frame_.time_ms / kBlinkMs) % 2 == 0;
    const auto until = size_t(std::max(place_.cursor - place_.first_letter, 0));
    const auto past = static_cast<float>(width(std::string_view(value).substr(0, until), i));
    words(std::move(value), x, at.y, i, c, i.most_shown);
    if (cursor) words(view_.overtype ? "_" : "|", x + past, at.y, i, c);
  }

  void slider(const MenuItem& i) {
    const MenuRect r = item_rect(menu_, i);
    if (i.has_text) text(i);
    const float x = slider_from(i);
    const MenuColour c = value_colour(i);
    picture({x, r.y, kMenuSliderWidth, kSliderHeight}, frame_.art.slider, c);
    const float now = std::max(std::min(number_of(frame_, i.setting), i.most), i.least);
    const float share = i.most > i.least ? (now - i.least) / (i.most - i.least) : 0;
    picture(
        {x + share * kMenuSliderWidth - kSliderThumbW / 2, r.y - 2, kSliderThumbW, kSliderThumbH},
        frame_.art.slider_thumb, c);
  }

  void owner(const MenuItem& i) {
    const MenuRect r = item_rect(menu_, i);
    MenuPiece p;
    p.kind = MenuPieceKind::owner;
    p.item = &i;
    p.rect = r;
    p.picture = i.background;
    p.text_x = i.text_x;
    p.text_y = i.text_y;
    MenuColour c = i.fore;
    if (!i.ranges.empty() && frame_.value) {
      for (const MenuColourRange& range : i.ranges) {
        const float v = frame_.value(i.owner, range.share);
        if (v < range.low || v > range.high) continue;
        c = range.colour;
        break;
      }
    }
    c = item_enabled(i, frame_) ? lit(i, c) : menu_.disabled_colour;
    if (i.has_text) {
      text(i);
      const TextPlace at = placed(i, i.text);
      p.rect.x = at.x + at.w + (i.text.empty() ? 0 : kValueGap);
      p.text_x = 0;
    }
    c[3] *= frame_.owner_alpha;
    p.colour = c;
    out_.push_back(std::move(p));
  }

  void model(const MenuItem& i) {
    const MenuRect r = item_rect(menu_, i);
    MenuPiece p;
    p.kind = MenuPieceKind::model;
    p.item = &i;
    p.rect = {r.x + 1, r.y + 1, r.w - 2, r.h - 2};
    p.picture = i.model;
    out_.push_back(std::move(p));
  }

  // The bar along a list's edge with an arrow at each end and the thumb by the first row shown.
  void scroll_bar(const MenuItem& i, const MenuRect& r, int32_t count) {
    constexpr float kS = kMenuScrollSize;
    const bool across = i.sideways;
    const float run = across ? r.w : r.h;
    const float from = (across ? r.x : r.y) + 1;
    const float beside = across ? r.y + r.h - kS - 1 : r.x + r.w - kS - 1;
    const auto piece = [&](float at, float length, const std::string& name) {
      picture(across ? MenuRect{at, beside, length, kS} : MenuRect{beside, at, kS, length}, name,
              kWhite);
    };
    const float bar = run - kS * 2, end = from + kS - 1 + bar - 1;
    piece(from, kS, across ? frame_.art.left : frame_.art.up);
    piece(from + kS - 1, bar + 1, frame_.art.bar);
    piece(end, kS, across ? frame_.art.right : frame_.art.down);
    const float step = across ? i.element_w : i.element_h;
    const float seen = step > 0 ? run / step : 0;
    const auto most = static_cast<int32_t>(static_cast<float>(count) - seen + 1);
    float thumb = from + kS;
    if (most > 0)
      thumb += (bar - 2 - kS) / static_cast<float>(most) * static_cast<float>(place_.first_row);
    if (place_.thumb >= 0) thumb = std::max(place_.thumb, from + kS);
    piece(std::min(std::floor(thumb), end - kS - 1), kS, frame_.art.thumb);
  }

  void row(const MenuItem& i, const MenuRect& r, int32_t n, float x, float y) {
    const bool chosen = n == place_.chosen_row;
    if (i.pictures) {
      const MenuCell cell = frame_.cell ? frame_.cell(i.special, n, 0) : MenuCell{};
      picture({x + 1, y + 1, i.element_w - 2, i.element_h - 2}, cell.picture, kWhite);
      if (chosen)
        rails({x, y, i.element_w - 1, i.element_h - 1}, i.border_size, i.border_colour, true, true);
      return;
    }
    const float by_x = frame_.rows_by_offset ? i.text_x : 0;
    const float by_y = frame_.rows_by_offset ? i.text_y : 0;
    static const std::vector<MenuColumn> kOne(1);
    const auto& columns = i.columns.empty() ? kOne : i.columns;
    for (size_t k = 0; k < columns.size(); ++k) {
      const MenuColumn& column = columns[k];
      const MenuCell cell =
          frame_.cell ? frame_.cell(i.special, n, static_cast<int32_t>(k)) : MenuCell{};
      const float at = x + 4 + static_cast<float>(column.at);
      const auto size = static_cast<float>(column.width);
      if (cell.picture.empty())
        words(cell.text, at + by_x, y + i.element_h + by_y, i, i.fore, column.most_letters);
      else if (!i.columns.empty())
        picture({at, y - 1 + i.element_h / 2, size, size}, cell.picture, kWhite);
    }
    if (!chosen) return;
    if (frame_.rows_by_offset)
      fill({x, y, r.w - kMenuScrollSize - 4, i.element_h + 1}, i.outline);
    else
      fill({x + 2, y + 2, r.w - kMenuScrollSize - 4, i.element_h}, i.outline);
  }

  // As many whole rows as fit, one at least.
  void list(const MenuItem& i) {
    const MenuRect r = item_rect(menu_, i);
    const int32_t count = frame_.rows ? frame_.rows(i.special) : 0;
    scroll_bar(i, r, count);
    if (i.sideways && !i.pictures) return;
    const float step = i.sideways ? i.element_w : i.element_h;
    float room = (i.sideways ? r.w : r.h) - 2;
    float x = r.x + 1, y = r.y + 1;
    for (int32_t n = std::max(place_.first_row, 0); n < count; ++n) {
      row(i, r, n, x, y);
      room -= step;
      if (room < step || step <= 0) return;
      (i.sideways ? x : y) += step;
    }
  }

  void item(const MenuItem& i) {
    box(i, item_rect(menu_, i));
    switch (i.type) {
      case kMenuText:
      case kMenuButton:
        text(i);
        break;
      case kMenuEdit:
      case kMenuNumberEdit:
        edit(i);
        break;
      case kMenuYesNo:
      case kMenuChoice:
        text_and_value(i, item_value(i, frame_), value_colour(i));
        break;
      case kMenuBind: {
        const bool waits = focused_ && view_.binding;
        const MenuColour c =
            waits ? swung(menu_.focus_colour, MenuColour{1, 0, 0, 1}) : value_colour(i);
        text_and_value(i, item_value(i, frame_), c, i.most_shown);
        break;
      }
      case kMenuSlider:
        slider(i);
        break;
      case kMenuList:
        list(i);
        break;
      case kMenuModel:
        model(i);
        break;
      default:  // an owner's (kMenuOwner), and a game's own type: the game's piece
        owner(i);
        break;
    }
  }

  const Menu& menu_;
  const MenuFrame& frame_;
  const MenuView& view_;
  std::vector<MenuPiece>& out_;
  bool focused_ = false;
  MenuPlace place_;
};

}  // namespace

bool item_enabled(const MenuItem& item, const MenuFrame& frame) {
  if (item.test_setting.empty() || item.test_values.empty()) return true;
  if (item.test == MenuTest::enable) return value_listed(item, frame);
  if (item.test == MenuTest::disable) return !value_listed(item, frame);
  return true;
}

bool item_shows(const MenuItem& item, const MenuFrame& frame) {
  const bool seen =
      item.owner_flags != 0 && frame.holds ? frame.holds(item.owner_flags) : item.visible;
  if (!seen) return false;
  if (item.test_setting.empty() || item.test_values.empty()) return true;
  if (item.test == MenuTest::show) return value_listed(item, frame);
  if (item.test == MenuTest::hide) return !value_listed(item, frame);
  return true;
}

MenuRect item_rect(const Menu& menu, const MenuItem& item) {
  const float in = menu.border != kMenuBorderNone ? menu.border_size : 0;
  return {menu.rect.x + in + item.rect.x, menu.rect.y + in + item.rect.y, item.rect.w, item.rect.h};
}

MenuRect item_text_box(const Menu& menu, const MenuItem& item, const MenuFrame& frame) {
  std::vector<MenuPiece> none;
  return Layout(menu, frame, {}, none).text_box(item);
}

float slider_left(const Menu& menu, const MenuItem& item, const MenuFrame& frame) {
  std::vector<MenuPiece> none;
  return Layout(menu, frame, {}, none).slider_from(item);
}

std::string item_value(const MenuItem& item, const MenuFrame& frame) {
  switch (item.type) {
    case kMenuYesNo:
      return number_of(frame, item.setting) != 0 ? frame.yes : frame.no;
    case kMenuBind:
      return frame.bound_keys ? frame.bound_keys(item.setting) : std::string();
    case kMenuChoice: {
      const std::string now = setting_of(frame, item.setting);
      const float number = read_float(now);
      for (const MenuChoice& c : item.choices)
        if (item.choices_are_text ? same_text(c.text, now) : c.number == number) return c.shown;
      return {};
    }
    default:
      return setting_of(frame, item.setting);
  }
}

void draw_menu(const Menu& menu, const MenuFrame& frame, const MenuView& view,
               std::vector<MenuPiece>& out, bool forced) {
  if (!menu.visible && !forced) return;
  if (menu.owner_flags != 0 && frame.holds && !frame.holds(menu.owner_flags)) return;
  Layout(menu, frame, view, out).draw();
}

void draw_menus(const MenuSet& set, const MenuFrame& frame, std::vector<MenuPiece>& out) {
  for (const Menu& m : set.menus) draw_menu(m, frame, {}, out);
}

}  // namespace ge::gen3
