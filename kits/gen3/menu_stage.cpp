// The stage's menus opened and closed, what moves by itself each frame, and what is drawn.
//
// ge:summary Menus opened and closed, their fades and moves stepped, the open ones laid out
// ge:keywords menu-stage menustage activate modal fade-step glide orbit advance close_all films
// ge:skill gen3 ui
// ge:test tests/gen3_menu_stage_test.cpp
#include "gen3/menu_stage.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/libm/libm.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {

namespace {

constexpr double kOrbitTurn = 3 * 3.14159265358979323846 / 180;

// `v` one step nearer `to`: true when it is there.
bool nearer(float& v, float to, float step) {
  v = v < to ? std::min(v + step, to) : std::max(v - step, to);
  return v == to;
}

}  // namespace

MenuStage::MenuStage(MenuSet& set, const MenuFrame& frame, MenuHost host, MenuRules rules)
    : set_(set), frame_(frame), host_(std::move(host)), rules_(rules) {
  reset();
}

void MenuStage::reset() {
  menus_.assign(set_.menus.size(), {});
  for (size_t m = 0; m < menus_.size(); ++m) {
    menus_[m].items.resize(set_.menus[m].items.size());
    menus_[m].places.resize(set_.menus[m].items.size());
  }
  under_.clear();
  hold_ = {};
  editing_ = binding_ = false;
}

int32_t MenuStage::named(std::string_view name) const {
  for (size_t m = 0; m < set_.menus.size(); ++m)
    if (same_text(set_.menus[m].name, name)) return static_cast<int32_t>(m);
  return -1;
}

int32_t MenuStage::focused_index() const {
  for (size_t m = 0; m < menus_.size(); ++m)
    if (menus_[m].focused && set_.menus[m].visible) return static_cast<int32_t>(m);
  return -1;
}

const Menu* MenuStage::focused() const {
  const int32_t m = focused_index();
  return m < 0 ? nullptr : &set_.menus[size_t(m)];
}

bool MenuStage::any_full_screen() const {
  return std::any_of(set_.menus.begin(), set_.menus.end(),
                     [](const Menu& m) { return m.visible && m.full_screen; });
}

int32_t MenuStage::showing() const {
  return static_cast<int32_t>(
      std::count_if(set_.menus.begin(), set_.menus.end(), [](const Menu& m) { return m.visible; }));
}

void MenuStage::activate(size_t menu) {
  for (MenuRun& m : menus_) m.focused = false;
  menus_[menu].focused = true;
  set_.menus[menu].visible = true;
  run(set_.menus[menu].on_open, {menu, -1});
  if (host_.loop && !set_.menus[menu].sound_loop.empty()) host_.loop(set_.menus[menu].sound_loop);
  ++films_;
}

bool MenuStage::open(std::string_view name) {
  const int32_t m = named(name);
  if (m < 0) return false;
  const Menu& menu = set_.menus[size_t(m)];
  if (menu.modal && !menu.visible) under_.push_back(focused_index());
  activate(size_t(m));
  return true;
}

void MenuStage::close_menu(size_t menu, bool reopen) {
  Menu& m = set_.menus[menu];
  const bool showed = m.visible;
  if (showed) run(m.on_close, {menu, -1});
  m.visible = false;
  menus_[menu].focused = false;
  if (held_.menu == menu) editing_ = binding_ = false;
  if (hold_.at.menu == menu) let_go();
  if (!showed || !m.modal || under_.empty()) return;
  const int32_t back = under_.back();
  under_.pop_back();
  if (reopen && back >= 0) activate(size_t(back));
}

void MenuStage::close(std::string_view name) {
  if (const int32_t m = named(name); m >= 0) close_menu(size_t(m), true);
}

void MenuStage::close_all() {
  for (size_t m = 0; m < menus_.size(); ++m) close_menu(m, false);
  under_.clear();
}

void MenuStage::step_fade(MenuSpot s) {
  ItemRun& r = run_of(s);
  MenuItem& i = item_of(s);
  if (r.fade == 0 || frame_.time_ms <= r.next_ms || !item_shows(i, frame_)) return;
  const Menu& m = menu_of(s);
  float* opacity = nullptr;
  if (i.fill == kMenuFillColour && !i.background.empty())
    opacity = &i.back[3];
  else if (i.type == kMenuOwner || i.has_text || !value_of(i.setting).empty())
    opacity = &i.fore[3];
  if (!opacity) return;
  r.next_ms = frame_.time_ms + m.fade_cycle;
  *opacity += static_cast<float>(r.fade) * m.fade_amount;
  if (r.fade < 0 && *opacity <= 0) {
    r.fade = 0;
    i.visible = false;
  } else if (r.fade > 0 && *opacity >= m.fade_clamp) {
    *opacity = m.fade_clamp;
    r.fade = 0;
  }
}

void MenuStage::step_move(MenuSpot s) {
  ItemRun& r = run_of(s);
  Move& move = r.move;
  if ((!move.gliding && !move.orbiting) || frame_.time_ms <= r.next_ms) return;
  r.next_ms = frame_.time_ms + move.every_ms;
  MenuRect& at = item_of(s).rect;
  if (move.orbiting) {
    const auto c = static_cast<float>(core::libm::cos(kOrbitTurn));
    const auto n = static_cast<float>(core::libm::sin(kOrbitTurn));
    const float x = at.x + at.w / 2 - move.to.x, y = at.y + at.h / 2 - move.to.y;
    at.x = x * c - y * n + move.to.x - at.w / 2;
    at.y = x * n + y * c + move.to.y - at.h / 2;
    return;
  }
  bool there = nearer(at.x, move.to.x, move.step.x);
  there = nearer(at.y, move.to.y, move.step.y) && there;
  there = nearer(at.w, move.to.w, move.step.w) && there;
  there = nearer(at.h, move.to.h, move.step.h) && there;
  move.gliding = !there;
}

void MenuStage::advance() {
  if (hold_.on) hold_on();
  for (size_t m = 0; m < menus_.size(); ++m) {
    if (!set_.menus[m].visible) continue;
    for (size_t i = 0; i < menus_[m].items.size(); ++i) {
      const MenuSpot s{m, static_cast<int32_t>(i)};
      step_move(s);
      step_fade(s);
    }
  }
}

void MenuStage::draw(std::vector<MenuPiece>& out) const {
  for (size_t m = 0; m < menus_.size(); ++m) {
    const bool holds = held_.menu == m;
    MenuView view;
    view.focus = menus_[m].focus;
    view.editing = editing_ && holds;
    view.overtype = overtype_;
    view.binding = binding_ && holds;
    view.places = menus_[m].places;
    draw_menu(set_.menus[m], frame_, view, out);
  }
}

}  // namespace ge::gen3
