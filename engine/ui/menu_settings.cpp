// Settings pages from a table: each row classified by its shape, synced from the console, and
// encoded back to console text when the menu reports a change.
//
// ge:summary Menu rows bound to the console: lighting, syncing, encoding, actions, tabs and reset
// ge:keywords ui menu settings rows cvar console refresh write bit tab reset expand_line
// ge:skill ui console
// ge:test tests/ui_menu_settings_test.cpp
#include "ui/menu_settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>

#include "console/cvar.hpp"

namespace ge::ui {

namespace {

std::optional<double> numeric(std::string_view s) {
  double v = 0;
  if (console::parse_number(s, v)) return v;
  return std::nullopt;
}

int64_t whole(std::optional<double> v) { return v ? static_cast<int64_t>(*v) : 0; }

// Equal as numbers when both are numbers, else as words with case folded.
bool matches(std::string_view a, std::string_view b) {
  const std::optional<double> x = numeric(a), y = numeric(b);
  return x && y ? *x == *y : console::lower(a) == console::lower(b);
}

// The bits a row covers, shifted into place.
int64_t span_of(const SettingRow& row) {
  int64_t top = 0;
  if (row.kind == ItemKind::choice)
    for (const SettingChoice& c : row.choices) top = std::max(top, whole(numeric(c.value)));
  int64_t width = 1;
  while ((int64_t{1} << width) <= top) ++width;
  return ((int64_t{1} << width) - 1) << row.bit;
}

std::string strip(std::string_view s, std::string_view banned) {
  std::string kept;
  kept.reserve(s.size());
  std::copy_if(s.begin(), s.end(), std::back_inserter(kept),
               [banned](char c) { return banned.find(c) == std::string_view::npos; });
  return kept;
}

void append_words(std::string_view text, std::vector<std::string>& into) {
  std::string word;
  for (const char c : text) {
    if (c != ' ') {
      word += c;
    } else if (!word.empty()) {
      into.push_back(std::move(word));
      word.clear();
    }
  }
  if (!word.empty()) into.push_back(std::move(word));
}

bool listed(const std::vector<std::string>& names, std::string_view name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}

}  // namespace

namespace {

// What a toggle or a choice writes when it owns its whole setting.
std::string plain_value(const SettingRow& row, const Item& item, bool high) {
  if (row.kind == ItemKind::toggle) return high ? "1" : "0";
  const auto at = static_cast<size_t>(item.choice);
  return item.choice >= 0 && at < item.choices.size() && at < row.choices.size()
             ? row.choices[at].value
             : std::string();
}

// The unshifted bits a toggle or a choice puts into its share of a number.
int64_t share_value(const SettingRow& row, const Item& item, bool high) {
  if (row.kind == ItemKind::toggle) return high ? span_of(row) >> row.bit : 0;
  return whole(numeric(plain_value(row, item, high)));
}

// A slider's number: as shown, or read back off a 0..100 scale that runs from high to low.
std::string slider_text(const SliderSpan& span, double shown) {
  if (!span.reversed) return console::number_text(shown);
  const double range = span.high - span.low;
  return console::number_text(span.high - shown / 100 * range);
}

// A mode list writes its position, 0 when nothing in the list is picked.
std::string mode_text(const Item& item) {
  const int count = static_cast<int>(item.choices.size());
  const bool outside = item.choice < 0 || item.choice >= count;
  return console::number_text(outside ? 0 : item.choice);
}

// `held` with only the row's bits replaced by `share`; every other bit stays as read.
std::string bit_share_text(const SettingRow& row, int64_t share, std::string_view held) {
  const int64_t mask = span_of(row);
  const int64_t rest = whole(numeric(held)) & ~mask;
  return console::number_text(static_cast<double>(rest | ((share << row.bit) & mask)));
}

// The console line for one setting: `sv` in front when it goes to the local server.
std::string route_line(SettingRoute route, std::string_view name, std::string_view text) {
  std::string out = route == SettingRoute::server ? "sv " : "";
  out += name;
  out += ' ';
  out += text.empty() ? std::string_view("\"\"") : text;
  return out;
}

}  // namespace

bool swap_to_tab(Menu& menu, std::string_view row_id) {
  if (!row_id.starts_with("tab:")) return false;
  const std::string_view target = row_id.substr(4);
  if (menu.top().id == target || !menu.page(target)) return false;
  menu.close();
  menu.open(target);
  menu.focus(row_id);
  return true;
}

std::string_view setting_of(const SettingRow& row) {
  const bool through_needs = row.bit >= 0 || row.kind == ItemKind::text;
  return through_needs ? row.needs : row.id;
}

std::string bound_pair_words(const std::vector<std::string>& keys) {
  switch (keys.size()) {
    case 0:
      return "???";
    case 1:
      return keys.front();
    default:
      return keys[0] + " or " + keys[1];
  }
}

std::string field_text(std::string_view words, std::string_view value, bool secret, int column) {
  std::string tail = secret && !value.empty() ? std::string("SET") : std::string(value);
  const int room = column - static_cast<int>(words.size()) - 2;
  if (column > 0 && room < 3) tail.clear();
  if (column > 0 && room >= 3 && static_cast<int>(tail.size()) > room)
    tail.replace(static_cast<size_t>(room - 2), std::string::npos, "..");
  std::string out(words);
  out.append(2, ' ').append(tail);
  return out;
}

SettingsMenu::SettingsMenu(Menu& menu, SettingsConsole& console, std::vector<SettingRow> rows)
    : menu_(menu), con_(console), rows_(std::move(rows)) {
  for (const SettingRow& r : rows_) {
    Page* home = menu_.page(r.page);
    if (!home) home = &menu_.add_page(r.page);
    Item fresh;
    fresh.id = r.id;
    fresh.kind = r.kind;
    fresh.text = r.field == FieldLook::none
                     ? r.text
                     : field_text(r.text, "", r.field == FieldLook::secret, r.column);
    fresh.hint = r.hint;
    fresh.opens = r.opens;
    fresh.disabled = !r.built;
    fresh.advanced = r.advanced;
    fresh.words = r.words;
    for (const std::string_view name : {setting_of(r), std::string_view(r.keys_of)})
      if (r.route != SettingRoute::none || !r.keys_of.empty())
        fresh.words.append(fresh.words.empty() || name.empty() ? "" : " ").append(name);
    fresh.entry = r.start_text;
    if (r.keys_of.empty()) {
      for (const SettingChoice& c : r.choices) fresh.choices.push_back(c.shown);
    } else {
      fresh.choices.push_back(bound_pair_words({}));
    }
    fresh.min = r.slider.reversed ? 0 : r.slider.low;
    fresh.max = r.slider.reversed ? 100 : r.slider.high;
    fresh.value = fresh.min;
    fresh.step = r.slider.step;
    fresh.unit = r.slider.unit;
    home->items.push_back(std::move(fresh));
  }
}

// The rows' work, kept out of the header: one of these is made for each public call.
struct SettingsMenu::Ops {
  enum class Shape : uint8_t { keys, field, modes, toggle, choice, slider, typed, other };

  const SettingsMenu& self;
  Menu& menu_;
  SettingsConsole& con_;
  const std::vector<SettingRow>& rows_;

  explicit Ops(const SettingsMenu& s) : self(s), menu_(s.menu_), con_(s.con_), rows_(s.rows_) {}

  const SettingRow* row(std::string_view page, std::string_view id) const {
    const auto at = std::find_if(rows_.begin(), rows_.end(),
                                 [&](const SettingRow& r) { return r.id == id && r.page == page; });
    return at == rows_.end() ? nullptr : &*at;
  }

  Item* item_of(const SettingRow& row) const {
    Page* home = menu_.page(row.page);
    return home ? home->find(row.id) : nullptr;
  }

  std::string current(std::string_view name) const {
    return con_.client_value(name).value_or(con_.server_value(name).value_or(std::string()));
  }

  static Shape shape_of(const SettingRow& row) {
    if (!row.keys_of.empty()) return Shape::keys;
    if (row.field != FieldLook::none) return Shape::field;
    switch (row.kind) {
      case ItemKind::toggle:
        return Shape::toggle;
      case ItemKind::choice:
        return row.modes_from.empty() ? Shape::choice : Shape::modes;
      case ItemKind::slider:
        return Shape::slider;
      case ItemKind::text:
        return Shape::typed;
      default:
        return Shape::other;
    }
  }

  // The word for why a row's setting cannot be changed now; "" when it can, or it has none.
  std::string held(const SettingRow& row) const {
    if (row.kind == ItemKind::label) return {};
    if (row.route != SettingRoute::none || shape_of(row) == Shape::typed)
      return con_.why_held(setting_of(row));
    return row.needs.empty() ? std::string() : con_.why_held(row.needs);
  }

  bool changed(const SettingRow& row) const {
    const bool typed = shape_of(row) == Shape::typed && !row.needs.empty();
    return (row.route != SettingRoute::none || typed) && con_.changed(setting_of(row));
  }

  bool lit(const SettingRow& row) const {
    if (row.kind == ItemKind::label) return true;
    const auto has = [this](std::string_view name) {
      return con_.client_knows(name) || con_.server_value(name).has_value();
    };
    const std::string_view command = std::string_view(row.keys_of).substr(0, row.keys_of.find(' '));
    const bool usable = row.built && (con_.game_open() || !row.needs_game) &&
                        (row.needs.empty() || has(row.needs)) &&
                        (row.keys_of.empty() || has(command));
    if (!usable || !held(row).empty()) return false;
    return row.kind != ItemKind::back || self.back_rows || listed(self.keep_back_on, row.page);
  }

  void sync(const SettingRow& row, Item& item) const {
    const Shape shape = shape_of(row);
    if (shape == Shape::keys) {
      item.choices.assign(1, bound_pair_words(con_.keys_bound(row.keys_of)));
      item.choice = 0;
      return;
    }
    const std::string text = current(setting_of(row));
    if (shape == Shape::field) {
      item.text = field_text(row.text, text, row.field == FieldLook::secret, row.column);
      return;
    }
    if (row.route == SettingRoute::none) return;
    const std::optional<double> n = numeric(text);
    switch (shape) {
      case Shape::toggle: {
        const bool set = row.bit >= 0 ? ((whole(n) >> row.bit) & 1) != 0 : n.value_or(0) != 0;
        item.on = set != row.inverted;
        return;
      }
      case Shape::modes: {
        item.choices.clear();
        for (const SettingChoice& c : row.choices) item.choices.push_back(c.shown);
        append_words(current(row.modes_from), item.choices);
        const double at = n.value_or(0);
        const bool inside = at >= 0 && at < static_cast<double>(item.choices.size());
        item.choice = inside ? static_cast<int>(at) : 0;
        return;
      }
      case Shape::choice: {
        const std::string sought =
            row.bit < 0
                ? text
                : console::number_text(static_cast<double>((whole(n) & span_of(row)) >> row.bit));
        const auto hit =
            std::find_if(row.choices.begin(), row.choices.end(),
                         [&](const SettingChoice& c) { return matches(c.value, sought); });
        if (hit != row.choices.end()) item.choice = static_cast<int>(hit - row.choices.begin());
        return;
      }
      case Shape::slider: {
        if (!n) return;
        const SliderSpan& sp = row.slider;
        const double held = std::clamp(*n, sp.low, sp.high);
        if (!sp.reversed)
          item.value = held;
        else
          item.value =
              sp.high > sp.low ? std::round((sp.high - held) * 100 / (sp.high - sp.low)) : 0;
        return;
      }
      case Shape::typed:
        if (menu_.top().id != row.page) item.entry = text;
        return;
      default:
        return;
    }
  }

  std::optional<std::string> encode(const SettingRow& row, const Item& item) const {
    switch (shape_of(row)) {
      case Shape::slider:
        return slider_text(row.slider, item.value);
      case Shape::modes:
        return mode_text(item);
      case Shape::toggle:
      case Shape::choice:
        break;
      default:
        return std::nullopt;
    }
    const bool high = item.on != row.inverted;
    if (row.bit >= 0)
      return bit_share_text(row, share_value(row, item, high), current(setting_of(row)));
    return plain_value(row, item, high);
  }

  // Sends one row's value when its moment has come (`starting`: the hosting page's START);
  // true when a server bit row was sent, so the page reads its number again.
  bool commit(const SettingRow& row, const Item& item, bool starting) {
    if (row.route == SettingRoute::none) return false;
    const bool held_for_start =
        row.route == SettingRoute::hosting ||
        (row.route == SettingRoute::server && row.page == self.hosting_page);
    if (held_for_start != starting) return false;
    const std::optional<std::string> text = encode(row, item);
    if (text) con_.run(route_line(row.route, setting_of(row), *text));
    return text && row.route == SettingRoute::server && row.bit >= 0;
  }

  void commit_typed(const SettingRow& row, const Item& item) {
    if (shape_of(row) != Shape::typed || !lit(row) || item.entry == current(row.needs)) return;
    con_.run(row.needs + " \"" + strip(item.entry, "\"") + "\"");
  }

  void flush_page(std::string_view page) {
    for (const SettingRow& r : rows_) {
      if (r.page != page) continue;
      if (const Item* it = item_of(r)) commit_typed(r, *it);
    }
  }

  void page_opened(std::string_view page) {
    for (const SettingRow& r : rows_) {
      if (r.page != page || shape_of(r) != Shape::typed || !lit(r)) continue;
      if (Item* it = item_of(r)) it->entry = current(r.needs);
    }
  }

  void refresh() {
    for (const SettingRow& r : rows_) {
      Item* it = item_of(r);
      if (!it) continue;
      it->disabled = !lit(r);
      it->why = it->disabled ? held(r) : std::string();
      it->changed = changed(r);
      if (!it->disabled) sync(r, *it);
    }
    for (const SettingRow& r : rows_) {
      Page* home = menu_.page(r.page);
      const int f = home ? home->focus : -1;
      if (f < 0) continue;
      const bool stale = static_cast<size_t>(f) >= home->items.size() ||
                         !home->items[static_cast<size_t>(f)].stop();
      if (stale) home->focus = -1;
    }
  }

  std::optional<std::string> expand_line(std::string_view page, std::string_view line) const {
    const Page* home = menu_.page(page);
    std::string built;
    std::string_view rest = line;
    for (;;) {
      const size_t lb = rest.find('{');
      const size_t rb = lb == std::string_view::npos ? lb : rest.find('}', lb);
      if (rb == std::string_view::npos) break;
      built.append(rest.substr(0, lb));
      const std::string_view key = rest.substr(lb + 1, rb - lb - 1);
      rest.remove_prefix(rb + 1);
      const Item* src = home ? home->find(key) : nullptr;
      if (!src) return std::nullopt;
      std::string words;
      switch (src->kind) {
        case ItemKind::text:
          words = src->entry;
          break;
        case ItemKind::choice: {
          const bool valid =
              src->choice >= 0 && static_cast<size_t>(src->choice) < src->choices.size();
          if (src->disabled || !valid) return std::nullopt;
          const auto at = static_cast<size_t>(src->choice);
          const SettingRow* r = row(page, key);
          const bool fixed = r && r->modes_from.empty() && !r->choices.empty();
          if (!fixed)
            words = src->choices[at];
          else if (at < r->choices.size())
            words = r->choices[at].value;
          break;
        }
        default:
          return std::nullopt;
      }
      words = strip(words, "; \"\n");
      if (words.empty()) return std::nullopt;
      built += words;
    }
    built.append(rest);
    return built;
  }

  void on_press(const SettingRow& row, Item& item, std::string_view page, SettingsOutcome& out) {
    if (shape_of(row) == Shape::typed) {
      commit_typed(row, item);
      return;
    }
    if (row.id.starts_with("tab:")) {
      const std::string_view target = std::string_view(row.id).substr(4);
      if (menu_.top().id == target || !menu_.page(target)) return;
      flush_page(menu_.top().id);
      swap_to_tab(menu_, row.id);
      page_opened(target);
      return;
    }
    if (row.line.empty()) return;
    const std::optional<std::string> text = expand_line(page, row.line);
    if (!text) return;
    con_.run(*text);
    switch (row.after) {
      case AfterLine::close_page:
        flush_page(menu_.top().id);
        menu_.close();
        break;
      case AfterLine::close_menu:
        out.close_menu = true;
        break;
      case AfterLine::stay:
        out.refill_page = std::string(page);
        break;
    }
  }

  SettingsOutcome handle(const std::vector<MenuEvent>& events) {
    SettingsOutcome out;
    bool again = false;
    for (const MenuEvent& e : events) {
      switch (e.kind) {
        case EventKind::closed:
          flush_page(e.page);
          break;
        case EventKind::opened:
          page_opened(e.page);
          break;
        case EventKind::changed:
        case EventKind::activated: {
          const SettingRow* r = row(e.page, e.item);
          Item* it = r ? item_of(*r) : nullptr;
          if (!it) break;
          out.sound = r->sound;
          if (shape_of(*r) == Shape::keys)
            out.rebind = r->keys_of;
          else if (e.kind == EventKind::activated)
            on_press(*r, *it, e.page, out);
          else if (shape_of(*r) != Shape::typed)
            again = commit(*r, *it, false) || again;
          break;
        }
        default:
          break;
      }
    }
    if (again) refresh();
    return out;
  }

  void start() {
    bool again = false;
    for (const SettingRow& r : rows_) {
      if (r.page != self.hosting_page || !lit(r)) continue;
      if (const Item* it = item_of(r)) again = commit(r, *it, true) || again;
    }
    if (again) refresh();
  }

  void reset() {
    con_.restore_default_keys();
    for (const SettingRow& r : rows_)
      if (r.route == SettingRoute::client) con_.restore_default(setting_of(r));
    refresh();
  }

  void reset_page(std::string_view page) {
    for (const SettingRow& r : rows_)
      if (r.page == page && r.route == SettingRoute::client) con_.restore_default(setting_of(r));
    refresh();
  }
};

const SettingRow* SettingsMenu::row(std::string_view page, std::string_view id) const {
  return Ops(*this).row(page, id);
}
bool SettingsMenu::lit(const SettingRow& row) const { return Ops(*this).lit(row); }
void SettingsMenu::refresh() { Ops(*this).refresh(); }
void SettingsMenu::page_opened(std::string_view page) { Ops(*this).page_opened(page); }
SettingsOutcome SettingsMenu::handle(const std::vector<MenuEvent>& events) {
  return Ops(*this).handle(events);
}
void SettingsMenu::start() { Ops(*this).start(); }
void SettingsMenu::reset() { Ops(*this).reset(); }
void SettingsMenu::reset_page(std::string_view page) { Ops(*this).reset_page(page); }
std::optional<std::string> SettingsMenu::expand_line(std::string_view page,
                                                     std::string_view line) const {
  return Ops(*this).expand_line(page, line);
}

}  // namespace ge::ui
