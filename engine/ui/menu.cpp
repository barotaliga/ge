// Menus as a model, defined: the page stack, the focus walk over the stops, a press and an
// adjustment for each item kind, the pointer's hover and click, and the events out.
//
// ge:summary Menus defined: the page stack, focus walking, presses, adjustments, the pointer
// ge:keywords ui menu page stack focus wrap press adjust toggle choice slider pointer hover click
// ge:skill ui
// ge:test tests/ui_menu_test.cpp
#include "ui/menu.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ge::ui {

Item* Page::find(std::string_view item_id) {
  for (Item& it : items)
    if (it.id == item_id) return &it;
  return nullptr;
}

const Item* Page::find(std::string_view item_id) const {
  return const_cast<Page*>(this)->find(item_id);
}

Page& Menu::add_page(std::string id, std::string title) {
  pages_.push_back({std::move(id), std::move(title), {}, -1});
  if (stack_.empty()) stack_.push_back(pages_.front().id);
  return pages_.back();
}

Page* Menu::page(std::string_view id) {
  for (Page& p : pages_)
    if (p.id == id) return &p;
  return nullptr;
}

const Page* Menu::page(std::string_view id) const { return const_cast<Menu*>(this)->page(id); }

Page& Menu::top() { return *page(stack_.back()); }
const Page& Menu::top() const { return *page(stack_.back()); }

bool Menu::shown(const Page& p, size_t index) const {
  const auto hidden = [&](const Item& it) {
    return it.advanced && !show_advanced && it.id != p.revealed;
  };
  if (index >= p.items.size() || hidden(p.items[index])) return false;
  if (show_advanced || p.items[index].kind != ItemKind::label) return true;
  // A heading goes with its rows: the ones under it, up to the next heading.
  size_t i = index + 1;
  while (i < p.items.size() && p.items[i].kind == ItemKind::label) i++;
  if (i == p.items.size()) return true;
  for (; i < p.items.size() && p.items[i].kind != ItemKind::label; i++)
    if (!hidden(p.items[i])) return true;
  return false;
}

int Menu::hidden_changed(const Page& p) const {
  int n = 0;
  for (size_t i = 0; i < p.items.size(); i++) n += p.items[i].changed && !shown(p, i) ? 1 : 0;
  return n;
}

bool Menu::stops(const Page& p, int index) const {
  const auto i = static_cast<size_t>(index);
  return index >= 0 && i < p.items.size() && p.items[i].stop() && shown(p, i);
}

// The first stop at or after `from` going `dir`, wrapping; -1 when the page has none.
int Menu::next_stop(const Page& p, int from, int dir) const {
  const int n = static_cast<int>(p.items.size());
  for (int k = 0; k < n; k++) {
    const int i = ((from + dir * k) % n + n) % n;
    if (stops(p, i)) return i;
  }
  return -1;
}

void Menu::settle_focus(Page& p) const {
  if (!stops(p, p.focus)) p.focus = next_stop(p, std::max(p.focus, 0), 1);
}

bool Menu::open(std::string_view id, std::vector<MenuEvent>* events) {
  Page* p = page(id);
  if (p == nullptr) return false;
  stack_.emplace_back(id);
  settle_focus(*p);
  if (events) events->push_back({EventKind::opened, std::string(id), {}});
  return true;
}

bool Menu::close(std::vector<MenuEvent>* events) {
  if (at_root()) return false;
  if (events) events->push_back({EventKind::closed, stack_.back(), {}});
  top().revealed.clear();
  stack_.pop_back();
  return true;
}

void Menu::reset() {
  while (close()) {
  }
}

bool Menu::show_row(std::string_view id, std::string_view item_id, std::vector<MenuEvent>* events) {
  Page* p = page(id);
  if (p == nullptr || p->find(item_id) == nullptr) return false;
  // `item_id` may be the words of a results page this closes or a game refills.
  const std::string wanted(item_id);
  if (std::find(stack_.begin(), stack_.end(), id) == stack_.end()) {
    open(id, events);
  } else {
    while (top().id != p->id) close(events);
  }
  p->revealed = wanted;
  p->focus = static_cast<int>(p->find(wanted) - p->items.data());
  settle_focus(*p);
  return true;
}

void Menu::move_focus(int step) {
  Page& p = top();
  settle_focus(p);
  if (p.focus < 0 || step == 0) return;
  const int dir = step > 0 ? 1 : -1;
  for (int k = 0; k < std::abs(step); k++) p.focus = next_stop(p, p.focus + dir, dir);
}

bool Menu::focus(std::string_view item_id) {
  Page& p = top();
  for (size_t i = 0; i < p.items.size(); i++) {
    if (p.items[i].id == item_id && stops(p, static_cast<int>(i))) {
      p.focus = static_cast<int>(i);
      return true;
    }
  }
  return false;
}

const Item* Menu::focused() const {
  const Page& p = top();
  if (p.focus < 0 || p.focus >= static_cast<int>(p.items.size())) return nullptr;
  return &p.items[static_cast<size_t>(p.focus)];
}

void Menu::press(Item& item, std::vector<MenuEvent>& out) {
  const std::string page_id = top().id;
  switch (item.kind) {
    case ItemKind::action:
      out.push_back({EventKind::activated, page_id, item.id});
      if (!item.opens.empty()) open(item.opens, &out);
      break;
    case ItemKind::toggle:
    case ItemKind::choice:
      adjust(item, 1, out);
      break;
    case ItemKind::back:
      close(&out);
      break;
    case ItemKind::text:
      out.push_back({EventKind::activated, page_id, item.id});
      break;
    case ItemKind::slider:
    case ItemKind::label:
      break;
  }
}

bool Menu::wants_text() const {
  const Item* it = focused();
  return it != nullptr && it->kind == ItemKind::text && !it->disabled;
}

void Menu::adjust(Item& item, int dir, std::vector<MenuEvent>& out) {
  switch (item.kind) {
    case ItemKind::toggle:
      item.on = !item.on;
      break;
    case ItemKind::choice: {
      const int n = static_cast<int>(item.choices.size());
      if (n == 0) return;
      item.choice = ((item.choice + dir) % n + n) % n;
      break;
    }
    case ItemKind::slider: {
      // Counted in steps from min, so a value never drifts off the grid.
      const double steps = item.step > 0 ? std::round((item.value - item.min) / item.step) : 0;
      const double next = std::clamp(item.min + (steps + dir) * item.step, item.min, item.max);
      if (next == item.value) return;
      item.value = next;
      break;
    }
    default:
      return;
  }
  out.push_back({EventKind::changed, top().id, item.id});
}

// The stretch of a long page the last layout showed, and a click on one of its two marks: the
// focus goes to the stop as many rows on (or back) as were in sight, or the furthest there is.
void Menu::scroll(Page& p, const MenuInput& in, const std::vector<Rect>& hit) {
  const int n = static_cast<int>(p.items.size());
  if (static_cast<int>(hit.size()) != n) return;
  const auto seen = [&hit](int i) { return hit[static_cast<size_t>(i)].h > 0; };
  int first = 0, last = n - 1;
  while (first < n && !seen(first)) first++;
  while (last > first && !seen(last)) last--;
  if (first == n) return;
  p.shown_from = first;
  if (!in.click) return;
  const Rect top = hit[static_cast<size_t>(first)], low = hit[static_cast<size_t>(last)];
  const Rect before{top.x, top.y - top.h, top.w, top.h}, past{low.x, low.bottom(), low.w, low.h};
  const auto more = [&](int from, int dir) {  // a row shown but out of sight that way
    for (int i = from + dir; i >= 0 && i < n; i += dir)
      if (shown(p, static_cast<size_t>(i))) return true;
    return false;
  };
  const bool on = more(last, 1) && past.contains(in.pointer_x, in.pointer_y);
  const bool back = more(first, -1) && before.contains(in.pointer_x, in.pointer_y);
  if (!on && !back) return;
  const int dir = on ? 1 : -1, from = on ? last : first, rows = last - first + 1;
  int to = -1;
  for (int i = from + dir; i >= 0 && i < n && (to < 0 || (i - from) * dir <= rows); i += dir)
    if (stops(p, i)) to = i;
  if (to >= 0) p.focus = to;
}

std::vector<MenuEvent> Menu::input(const MenuInput& in, const std::vector<Rect>& hit) {
  std::vector<MenuEvent> out;
  if (stack_.empty()) return out;
  Page& p = top();
  settle_focus(p);
  scroll(p, in, hit);
  // The pointer first: hovering moves the focus, so a click presses what is under it.
  int under = -1;
  if (!hit.empty() && (in.pointer_moved || in.click)) {
    for (size_t i = 0; i < hit.size() && i < p.items.size(); i++) {
      if (hit[i].contains(in.pointer_x, in.pointer_y) && stops(p, static_cast<int>(i))) {
        under = static_cast<int>(i);
        p.focus = under;
      }
    }
  }
  if (in.up) move_focus(-1);
  if (in.down) move_focus(1);
  if (p.focus >= 0) {
    Item& item = p.items[static_cast<size_t>(p.focus)];
    if (in.left) adjust(item, -1, out);
    if (in.right) adjust(item, 1, out);
    if (item.kind == ItemKind::text && !item.disabled && (in.erase > 0 || !in.typed.empty())) {
      const std::string before = item.entry;
      // One character off the end a BACKSPACE, all its UTF-8 bytes.
      for (int n = in.erase; n > 0 && !item.entry.empty(); n--) {
        size_t at = item.entry.size() - 1;
        while (at > 0 && (static_cast<unsigned char>(item.entry[at]) & 0xC0) == 0x80) at--;
        item.entry.erase(at);
      }
      for (size_t i = 0; i < in.typed.size();) {  // whole characters, control codes left out
        const auto lead = static_cast<unsigned char>(in.typed[i]);
        const size_t n = lead < 0x80    ? 1
                         : lead >= 0xF0 ? 4
                         : lead >= 0xE0 ? 3
                         : lead >= 0xC0 ? 2
                                        : 1;
        if (lead >= 0x20 && lead != 0x7F && item.entry.size() + n <= item.most)
          item.entry.append(in.typed, i, n);
        i += n;
      }
      if (item.entry != before) out.push_back({EventKind::changed, top().id, item.id});
    }
    if (in.accept || (in.click && under == p.focus)) press(item, out);
  }
  if (in.back) {
    if (!close(&out)) out.push_back({EventKind::back_at_root, top().id, {}});
  }
  return out;
}

MenuCue menu_cue(const std::vector<MenuEvent>& events, bool moved) {
  MenuCue cue = moved ? MenuCue::move : MenuCue::none;
  for (const MenuEvent& e : events) {
    switch (e.kind) {
      case EventKind::opened:
      case EventKind::activated:
        cue = louder(cue, MenuCue::enter);
        break;
      case EventKind::changed:
        cue = louder(cue, MenuCue::change);
        break;
      case EventKind::closed:
      case EventKind::back_at_root:
        cue = louder(cue, MenuCue::back);
        break;
    }
  }
  return cue;
}

std::string item_value(const Item& item, std::string_view on, std::string_view off) {
  if (item.disabled && !item.why.empty()) return item.why;
  switch (item.kind) {
    case ItemKind::toggle:
      return std::string(item.on ? on : off);
    case ItemKind::choice:
      return item.choices.empty()
                 ? std::string()
                 : item.choices[static_cast<size_t>(item.choice) % item.choices.size()];
    case ItemKind::slider: {
      // Half a step: a value stepped to there by adding carries the sums' last bits.
      if (!item.word.empty() && std::fabs(item.value - item.word_at) < item.step * 0.5)
        return item.word;
      char buf[32];
      const bool whole = item.step >= 1 && std::floor(item.step) == item.step;
      std::snprintf(buf, sizeof buf, whole ? "%.0f" : "%.1f", item.value);
      return buf + item.unit;
    }
    case ItemKind::text:
      return item.entry;
    default:
      return {};
  }
}

bool menu_key(std::string_view name, MenuInput& in) {
  if (name == "up") {
    in.up = true;
  } else if (name == "down") {
    in.down = true;
  } else if (name == "left") {
    in.left = true;
  } else if (name == "right") {
    in.right = true;
  } else if (name == "enter" || name == "accept") {
    in.accept = true;
  } else if (name == "escape" || name == "back") {
    in.back = true;
  } else if (name == "del") {
    in.del = true;
  } else if (name == "refresh") {
    in.refresh = true;
  } else if (name == "backspace" || name == "erase") {
    in.erase++;
  } else if (name.size() == 1 &&
             ((name[0] >= 'a' && name[0] <= 'z') || (name[0] >= '1' && name[0] <= '9'))) {
    in.letter = name[0];
  } else {
    return false;
  }
  return true;
}

std::string describe_page(const Menu& menu) {
  const Page& p = menu.top();
  std::string out = "page " + p.id + (p.title.empty() ? std::string() : " \"" + p.title + "\"");
  for (size_t i = 0; i < p.items.size(); i++) {
    if (!menu.shown(p, i)) continue;
    const Item& it = p.items[i];
    out += "\n";
    out += static_cast<int>(i) == p.focus ? '>' : it.disabled ? '-' : ' ';
    out += ' ' + it.id + " \"" + it.text + "\"";
    if (const std::string v = item_value(it); !v.empty()) out += " = " + v;
    if (!it.opens.empty()) out += " -> " + it.opens;
  }
  if (const int n = menu.hidden_changed(p); n > 0)
    out += "\n(" + std::to_string(n) + " changed and hidden: advanced)";
  return out;
}

}  // namespace ge::ui
