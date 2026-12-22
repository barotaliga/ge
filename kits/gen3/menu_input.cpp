// The pointer and the keys on a stage's menus: what is under the pointer and in focus, clicks,
// typing into a text and waiting for a key to bind.
//
// ge:summary Menu input: hover, focus, clicks, keys, a text typed into, a key bound
// ge:keywords menu-input pointer mouse-over mouseenter mouseexit setfocus next-item
// ge:keywords outofboundsclick
// ge:keywords edit-field overtype bind-key execkey yesno multi-choice middle-button
// ge:skill gen3 ui input
// ge:test tests/gen3_menu_stage_test.cpp
#include <algorithm>
#include <cstdio>

#include "gen3/keys.hpp"
#include "gen3/menu_stage.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {

namespace {

constexpr int32_t kLongestText = 255;
constexpr int32_t kTypedErase = 8;  // the letter a terminal's erase sends

bool inside(const MenuRect& r, float x, float y) {
  return x > r.x && x < r.x + r.w && y > r.y && y < r.y + r.h;
}
bool is_button(int32_t key) { return key >= kKeyyMouse1 && key <= kKeyyMouse3; }
bool typed_into(const MenuItem& i) { return i.type == kMenuEdit || i.type == kMenuNumberEdit; }

std::string written(float v) {
  char text[64];
  if (v == static_cast<float>(static_cast<int32_t>(v)))
    std::snprintf(text, sizeof text, "%d", static_cast<int32_t>(v));
  else
    std::snprintf(text, sizeof text, "%f", static_cast<double>(v));
  return text;
}

}  // namespace

bool MenuStage::usable(MenuSpot s) {
  return item_shows(item_of(s), frame_) && item_enabled(item_of(s), frame_);
}
bool MenuStage::under(MenuSpot s) { return inside(rect_of(s), x_, y_); }
bool MenuStage::on_words(MenuSpot s) {
  return inside(item_text_box(menu_of(s), item_of(s), frame_), x_, y_);
}

void MenuStage::pointer(float x, float y) {
  x_ = x;
  y_ = y;
  if (hold_.on || editing_ || binding_) return;
  if (const int32_t m = focused_index(); m >= 0 && set_.menus[size_t(m)].popup) {
    hover(size_t(m));
    return;
  }
  for (size_t m = 0; m < menus_.size(); ++m) hover(m);
}

// The menu's items told where the pointer is; with `only`, as if it were on that one alone.
void MenuStage::hover(size_t menu, int32_t only) {
  if (!set_.menus[menu].visible) return;
  const auto count = static_cast<int32_t>(menus_[menu].items.size());
  const auto on = [&](MenuSpot s) { return only < 0 ? under(s) : s.item == only; };
  for (int32_t i = 0; i < count; ++i) {
    const MenuSpot s{menu, i};
    if (run_of(s).over && usable(s) && !on(s)) leave(s);
  }
  bool taken = only >= 0;
  for (int32_t i = 0; i < count; ++i) {
    const MenuSpot s{menu, i};
    if (!usable(s) || !on(s) || run_of(s).fade < 0) continue;
    const MenuItem& item = item_of(s);
    const bool words = only >= 0 || on_words(s);
    if (item.type == kMenuText && item.has_text && !words) continue;
    enter(s, words);
    if (taken || item.decoration || (item.type == kMenuText && !words)) continue;
    taken = true;
    focus(s);
  }
}

void MenuStage::enter(MenuSpot s, bool words) {
  ItemRun& r = run_of(s);
  const MenuItem& i = item_of(s);
  if (words != r.over_text) {
    r.over_text = words;
    run(words ? i.mouse_enter_text : i.mouse_exit_text, s);
  }
  if (!r.over) {
    r.over = true;
    run(i.mouse_enter, s);
  }
  if (i.type == kMenuList)
    if (const int32_t row = row_at(s); row >= 0) r.row = row;
}

void MenuStage::leave(MenuSpot s) {
  ItemRun& r = run_of(s);
  if (r.over_text) run(item_of(s).mouse_exit_text, s);
  r.over = r.over_text = false;
  run(item_of(s).mouse_exit, s);
}

void MenuStage::focus(MenuSpot s) {
  MenuRun& m = menus_[s.menu];
  const int32_t before = m.focus;
  m.cursor = s.item;
  if (before == s.item) return;
  m.focus = s.item;
  if (before >= 0) run(item_of({s.menu, before}).leave_focus, {s.menu, before});
  const MenuItem& i = item_of(s);
  run(i.on_focus, s);
  const std::string& sound = i.focus_sound.empty() ? set_.globals.focus_sound : i.focus_sound;
  if (host_.play && !sound.empty()) host_.play(sound);
}

// To the item `by` on (1 or -1) that can be used, round the end once.
void MenuStage::step_focus(size_t menu, int32_t by) {
  const auto count = static_cast<int32_t>(menus_[menu].items.size());
  const int32_t from = menus_[menu].cursor >= 0 ? menus_[menu].cursor : (by > 0 ? -1 : count);
  for (int32_t k = 1; k <= count; ++k) {
    const MenuSpot s{menu, ((from + by * k) % count + count) % count};
    if (item_of(s).decoration || !usable(s) || run_of(s).fade < 0) continue;
    focus(s);
    hover(menu, s.item);
    return;
  }
}

bool MenuStage::key(int32_t raw, bool down) {
  if (binding_ && down) {
    bound(held_, raw);
    return true;
  }
  if (editing_ && down) {
    if (!is_button(raw)) {
      const Typed t = typed(held_, raw);
      if (t == Typed::ended) editing_ = false;
      return true;
    }
    editing_ = false;
    pointer(x_, y_);
  }
  const int32_t at = focused_index();
  if (at < 0) return false;
  const auto menu = static_cast<size_t>(at);
  const Menu& m = set_.menus[menu];
  int32_t key = main_key(raw);
  if (down && is_button(key) && !m.popup && !outside_ && !inside(m.rect, x_, y_)) {
    outside_click(menu, key);
    return true;
  }
  const MenuSpot s{menu, menus_[menu].focus};
  if (hold_.on)
    let_go();
  else if (down && is_button(key) && s.item >= 0)
    grab(s);
  if (!down) return true;
  if (rules_.middle_enters && key == kKeyyMouse3) key = kKeyyEnter;
  if (s.item >= 0 && item_key(s, key)) {
    run(item_of(s).action, s);
    return true;
  }
  for (const MenuKey& k : m.keys) {
    if (k.key != raw) continue;
    run(k.script, {menu, -1});
    return true;
  }
  menu_key(menu, key);
  return true;
}

// A key for the item in focus: true when it took it.
bool MenuStage::item_key(MenuSpot s, int32_t key) {
  const MenuItem& i = item_of(s);
  const bool chosen = key == kKeyyEnter || (is_button(key) && under(s));
  switch (i.type) {
    case kMenuList:
      return under(s) && list_key(s, key);
    case kMenuYesNo:
      if (!chosen || i.setting.empty()) return false;
      if (!i.keeps_setting) set_value(i.setting, read_float(value_of(i.setting)) != 0 ? "0" : "1");
      return true;
    case kMenuChoice: {
      if (!chosen || i.setting.empty() || i.choices.empty()) return false;
      const std::string now = value_of(i.setting);
      const auto is_now = [&](const MenuChoice& c) {
        return i.choices_are_text ? same_text(c.text, now) : c.number == read_float(now);
      };
      auto it = std::find_if(i.choices.begin(), i.choices.end(), is_now);
      // A value that is none of them counts as the first.
      if (it == i.choices.end()) it = i.choices.begin();
      if (++it == i.choices.end()) it = i.choices.begin();
      set_value(i.setting, i.choices_are_text ? it->text : written(it->number));
      return true;
    }
    case kMenuSlider:
      return (key == kKeyyEnter || is_button(key)) && slider_click(s);
    case kMenuBind:
      if (!under(s) || (key != kKeyyMouse1 && key != kKeyyEnter)) return false;
      binding_ = true;
      held_ = s;
      return true;
    case kMenuOwner:
      return host_.owner_key && host_.owner_key(i, key);
    default:
      return false;
  }
}

// What a key does when nothing else took it.
void MenuStage::menu_key(size_t menu, int32_t key) {
  const bool side = rules_.side_steps;
  const MenuSpot s{menu, menus_[menu].focus};
  if (key == kKeyyUp || (side && (key == kKeyyLeft || key == kKeyyWheelUp))) {
    step_focus(menu, -1);
  } else if (key == kKeyyDown || key == kKeyyTab ||
             (side && (key == kKeyyRight || key == kKeyyWheelDown))) {
    step_focus(menu, 1);
  } else if (key == kKeyyEscape) {
    run(set_.menus[menu].on_escape, {menu, -1});
  } else if (s.item >= 0) {
    const MenuItem& i = item_of(s);
    const bool clicked = (key == kKeyyMouse1 || key == kKeyyMouse2) &&
                         (i.type == kMenuText ? on_words(s) : under(s));
    if (!clicked && key != kKeyyEnter) return;
    if (typed_into(i))
      start_typing(s);
    else
      run(i.action, s);
  }
}

// Whether something of a showing menu is under the pointer to take a click.
bool MenuStage::takes_click(size_t menu) {
  const Menu& m = set_.menus[menu];
  if (!m.visible || !inside(m.rect, x_, y_)) return false;
  for (size_t i = 0; i < m.items.size(); ++i) {
    const MenuSpot s{menu, static_cast<int32_t>(i)};
    if (m.items[i].decoration || !item_shows(m.items[i], frame_) || !under(s)) continue;
    if (m.items[i].type != kMenuText || !m.items[i].has_text || on_words(s)) return true;
  }
  return false;
}

void MenuStage::outside_click(size_t menu, int32_t key) {
  outside_ = true;
  if (set_.menus[menu].closes_outside) close_menu(menu, true);
  for (size_t m = 0; m < menus_.size(); ++m) {
    if (!takes_click(m)) continue;
    if (!rules_.outside_keeps && set_.menus[menu].visible) close_menu(menu, true);
    activate(m);
    hover(m);
    this->key(key, true);
    break;
  }
  outside_ = false;
  if (showing() == 0 && host_.none_left) host_.none_left();
}

void MenuStage::start_typing(MenuSpot s) {
  editing_ = overtype_ = true;
  held_ = s;
  place_of(s).cursor = place_of(s).first_letter = 0;
}

// The next text to type into when a key moves on from one.
void MenuStage::type_on(int32_t by) {
  const size_t menu = held_.menu;
  editing_ = false;
  step_focus(menu, by);
  const MenuSpot s{menu, menus_[menu].focus};
  if (s.item < 0 || !typed_into(item_of(s))) return;
  held_ = s;
  editing_ = true;
}

MenuStage::Typed MenuStage::typed(MenuSpot s, int32_t raw) {
  const MenuItem& i = item_of(s);
  if (i.setting.empty()) return Typed::ended;
  MenuPlace& at = place_of(s);
  std::string text = value_of(i.setting);
  const auto length = static_cast<int32_t>(text.size());
  at.cursor = std::clamp(at.cursor, 0, length);
  if ((raw & kCharFlag) != 0) {
    letter(s, std::move(text), static_cast<char>(raw & ~kCharFlag));
  } else {
    switch (main_key(raw)) {
      case kKeyyEnter:
        run(i.accept, s);
        if (rules_.enter_ends_edit) return Typed::ended;
        break;
      case kKeyyEscape:
        return Typed::ended;
      case kKeyyTab:
      case kKeyyDown:
        type_on(1);
        return Typed::moved;
      case kKeyyUp:
        type_on(-1);
        return Typed::moved;
      case kKeyyDelete:
        if (at.cursor < length) set_value(i.setting, text.erase(size_t(at.cursor), 1));
        break;
      case kKeyyLeft:
        at.cursor = std::max(at.cursor - 1, 0);
        break;
      case kKeyyRight:
        at.cursor = std::min(at.cursor + 1, length);
        break;
      case kKeyyHome:
        at.cursor = 0;
        break;
      case kKeyyEnd:
        at.cursor = length;
        break;
      case kKeyyInsert:
        overtype_ = !overtype_;
        break;
      default:
        break;
    }
  }
  // The cursor kept within the letters shown.
  at.first_letter = std::min(at.first_letter, at.cursor);
  if (i.most_shown > 0) at.first_letter = std::max(at.first_letter, at.cursor - i.most_shown);
  return Typed::more;
}

// One typed letter, or the one before the cursor erased.
void MenuStage::letter(MenuSpot s, std::string text, char c) {
  const MenuItem& i = item_of(s);
  MenuPlace& at = place_of(s);
  const auto cursor = static_cast<size_t>(at.cursor);
  if (c == kTypedErase) {
    if (cursor == 0) return;
    --at.cursor;
    set_value(i.setting, text.erase(cursor - 1, 1));
    return;
  }
  if (static_cast<unsigned char>(c) < ' ') return;
  if (i.type == kMenuNumberEdit && (c < '0' || c > '9')) return;
  if (host_.letter && !host_.letter(i, c)) return;
  const auto most = static_cast<size_t>(i.most_letters > 0 ? std::min(i.most_letters, kLongestText)
                                                           : kLongestText);
  const bool over = overtype_ && cursor < text.size();
  if (over ? cursor >= most : text.size() >= most) return;
  if (over)
    text[cursor] = c;
  else
    text.insert(cursor, 1, c);
  ++at.cursor;
  set_value(i.setting, text);
}

// The key pressed while an item waits for one.
void MenuStage::bound(MenuSpot s, int32_t key) {
  if ((key & kCharFlag) != 0 || key == '`') return;
  binding_ = false;
  if (key == kKeyyEscape || !host_.bind) return;
  host_.bind(item_of(s).setting, key == kKeyyBackspace ? -1 : key);
}

}  // namespace ge::gen3
