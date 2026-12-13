// The controls page: tab pages built, keys found by spelling, shown, bound and cleared.
//
// ge:summary The controls page: tab pages, keys by spelling, labels, bind and clear
// ge:keywords ui menu controls keys binds bind unbind moves tabs keys_label
// ge:skill ui console
// ge:test tests/ui_menu_controls_test.cpp
#include "ui/menu_controls.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include "console/binds.hpp"
#include "console/cvar.hpp"
#include "ui/menu_settings.hpp"

namespace ge::ui {

namespace {

constexpr size_t kLabelRoom = 12;

std::string shown_key(const std::string& key) {
  if (key == "mwheelup") return "WHEEL UP";
  if (key == "mwheeldown") return "WHEEL DN";
  std::string up = key;
  std::transform(up.begin(), up.end(), up.begin(),
                 [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return up;
}

bool console_knows(const console::Console& con, std::string_view word) {
  return con.has_command(word) || con.cvars().find(word) != nullptr;
}

}  // namespace

std::string keys_label(const std::vector<std::string>& keys) {
  if (keys.empty()) return "---";
  std::string label = shown_key(keys.front());
  for (size_t i = 1; i < keys.size(); ++i) {
    const std::string more = ", " + shown_key(keys[i]);
    if (label.size() + more.size() > kLabelRoom) break;
    label += more;
  }
  return label;
}

ControlsPage::ControlsPage(Menu& menu, std::string page, std::vector<Move> moves)
    : menu_(menu), moves_(std::move(moves)) {
  std::vector<std::string> tabs;
  for (const Move& m : moves_)
    if (!m.tab.empty() && std::find(tabs.begin(), tabs.end(), m.tab) == tabs.end())
      tabs.push_back(m.tab);
  const auto page_of_tab = [&](size_t t) {
    return t == 0 ? page : page + "_" + console::lower(tabs[t]);
  };
  const size_t count = std::max<size_t>(tabs.size(), 1);
  for (size_t t = 0; t < count; ++t) pages_.push_back(page_of_tab(t));
  for (size_t t = 0; t < count; ++t) {
    Page* p = menu_.page(pages_[t]);
    if (!p) p = &menu_.add_page(pages_[t]);
    for (size_t o = 0; o < tabs.size(); ++o) {
      Item& tab = p->items.emplace_back();
      tab.id = "tab:" + pages_[o];
      tab.text = tabs[o];
    }
    for (size_t i = 0; i < moves_.size(); ++i) {
      const bool here = tabs.empty() || moves_[i].tab == tabs[t];
      if (!here) continue;
      Item& row = p->items.emplace_back();
      row.id = "c" + std::to_string(i);
      row.text = moves_[i].words;
      row.kind = ItemKind::choice;
      row.choices = {keys_label({})};
    }
  }
}

std::optional<size_t> ControlsPage::move_of(std::string_view row_id) const {
  if (row_id.size() < 2 || row_id.front() != 'c') return std::nullopt;
  size_t n = 0;
  for (const char c : row_id.substr(1)) {
    if (c < '0' || c > '9') return std::nullopt;
    n = n * 10 + static_cast<size_t>(c - '0');
    if (n >= moves_.size()) return std::nullopt;
  }
  return n;
}

std::vector<std::string> ControlsPage::keys_of(size_t move, const console::Console& con) const {
  const Move& m = moves_[move];
  std::vector<std::string> spellings{console::lower(m.command)};
  for (const std::string& o : m.older) spellings.push_back(console::lower(o));
  for (const auto& [name, target] : con.command_synonyms())
    if (console::lower(target) == spellings.front()) spellings.push_back(console::lower(name));
  std::vector<std::string> keys;
  for (const auto& [key, command] : con.binds().table(console::BindMode::game))
    if (std::find(spellings.begin(), spellings.end(), console::lower(command)) != spellings.end())
      keys.push_back(key);
  return keys;
}

void ControlsPage::refresh(const console::Console* con) {
  for (const std::string& id : pages_) {
    Page* p = menu_.page(id);
    if (!p) continue;
    for (Item& row : p->items) {
      const std::optional<size_t> m = move_of(row.id);
      if (!m) continue;
      const std::string& command = moves_[*m].command;
      const std::string first = command.substr(0, command.find(' '));
      row.disabled = !con || !console_knows(*con, first);
      row.choices = {con ? keys_label(keys_of(*m, *con)) : keys_label({})};
      row.choice = 0;
    }
  }
}

std::optional<size_t> ControlsPage::handle(const std::vector<MenuEvent>& events) {
  std::optional<size_t> waiting;
  for (const MenuEvent& e : events) {
    if (std::find(pages_.begin(), pages_.end(), e.page) == pages_.end()) continue;
    if (e.kind == EventKind::activated && e.item.starts_with("tab:")) swap_to_tab(menu_, e.item);
    if (e.kind == EventKind::changed)
      if (const std::optional<size_t> m = move_of(e.item)) waiting = m;
  }
  return waiting;
}

bool ControlsPage::bind(size_t move, std::string_view pressed, console::Console& con) const {
  std::string key;
  if (console::normalize_key(pressed, key)) {
    if (keys_of(move, con).size() > 1) clear(move, con);  // a full row starts again
    con.binds().set(console::BindMode::game, key, moves_[move].command);
    return true;
  }
  return false;
}

void ControlsPage::clear(size_t move, console::Console& con) const {
  for (const std::string& k : keys_of(move, con)) con.binds().remove(console::BindMode::game, k);
}

}  // namespace ge::ui
