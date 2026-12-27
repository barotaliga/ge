// The controls page: tab pages built, keys found by spelling, shown, bound and cleared.
//
// ge:summary The controls page: tab pages, keys by spelling, labels, bind and clear
// ge:keywords ui menu controls keys binds bind unbind moves tabs keys_label
// ge:skill ui console
// ge:test tests/ui_menu_controls_test.cpp
#include "ui/menu_controls.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <set>
#include <system_error>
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

// The tabs in the order the moves first name them; none when no move has one.
std::vector<std::string> tab_names(const std::vector<Move>& moves) {
  std::vector<std::string> tabs;
  std::set<std::string_view> seen;
  for (const Move& m : moves)
    if (!m.tab.empty() && seen.insert(m.tab).second) tabs.push_back(m.tab);
  return tabs;
}

Item tab_row(const std::string& page, const std::string& tab) {
  Item row;
  row.id = "tab:" + page;
  row.text = tab;
  return row;
}

Item move_row(size_t index, const Move& m) {
  Item row;
  row.id = "c" + std::to_string(index);
  row.text = m.words;
  row.kind = ItemKind::choice;
  row.choices = {keys_label({})};
  return row;
}

// Every lower-case spelling a bind of the move may carry: its own, the game's earlier ones, then
// the console's synonyms that stand for it.
std::vector<std::string> spellings(const Move& m, const console::Console& con) {
  std::vector<std::string> out;
  const auto add = [&out](std::string_view word) { out.push_back(console::lower(word)); };
  add(m.command);
  std::for_each(m.older.begin(), m.older.end(), add);
  const std::string own = out.front();
  for (const auto& pair : con.command_synonyms())
    if (console::lower(pair.second) == own) add(pair.first);
  return out;
}

}  // namespace

std::string keys_label(const std::vector<std::string>& keys) {
  std::vector<std::string> names(keys.size());
  std::transform(keys.begin(), keys.end(), names.begin(), shown_key);
  if (names.empty()) return "---";
  std::string label = names.front();
  for (auto it = names.begin() + 1;
       it != names.end() && label.size() + 2 + it->size() <= kLabelRoom; ++it)
    label.append(", ").append(*it);
  return label;
}

ControlsPage::ControlsPage(Menu& menu, const std::string& page, std::vector<Move> moves)
    : menu_(menu), moves_(std::move(moves)) {
  const std::vector<std::string> tabs = tab_names(moves_);
  pages_.assign(std::max<size_t>(tabs.size(), 1), page);
  for (size_t t = 1; t < tabs.size(); ++t) pages_[t] += "_" + console::lower(tabs[t]);
  for (size_t t = 0; t < pages_.size(); ++t) {
    Page* p = menu_.page(pages_[t]);
    Page& into = p != nullptr ? *p : menu_.add_page(pages_[t]);
    for (size_t o = 0; o < tabs.size(); ++o) into.items.push_back(tab_row(pages_[o], tabs[o]));
    const std::string_view tab = tabs.empty() ? std::string_view() : tabs[t];
    for (size_t i = 0; i < moves_.size(); ++i)
      if (tab.empty() || moves_[i].tab == tab) into.items.push_back(move_row(i, moves_[i]));
  }
}

std::optional<size_t> ControlsPage::move_of(std::string_view row_id) const {
  if (!row_id.starts_with('c')) return std::nullopt;
  const char* from = row_id.data() + 1;
  const char* to = row_id.data() + row_id.size();
  size_t index = 0;
  const auto [stop, fault] = std::from_chars(from, to, index);
  const bool whole = from != to && fault == std::errc() && stop == to;
  if (!whole || index >= moves_.size()) return std::nullopt;
  return index;
}

std::vector<std::string> keys_of(const Move& move, const console::Console& con) {
  const std::vector<std::string> names = spellings(move, con);
  std::vector<std::string> keys;
  for (const auto& entry : con.binds().table(console::BindMode::game)) {
    const std::string said = console::lower(entry.second);
    if (std::count(names.begin(), names.end(), said) != 0) keys.push_back(entry.first);
  }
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
    if (std::count(pages_.begin(), pages_.end(), e.page) == 0) continue;
    switch (e.kind) {
      case EventKind::activated:
        if (e.item.starts_with("tab:")) swap_to_tab(menu_, e.item);
        break;
      case EventKind::changed:
        if (std::optional<size_t> m = move_of(e.item)) waiting = m;
        break;
      default:
        break;
    }
  }
  return waiting;
}

bool bind_key(const Move& move, std::string_view pressed, console::Console& con) {
  std::string key;
  if (!console::normalize_key(pressed, key)) return false;
  if (keys_of(move, con).size() > 1) clear_keys(move, con);  // a full row starts again
  con.binds().set(console::BindMode::game, key, move.command);
  return true;
}

void clear_keys(const Move& move, console::Console& con) {
  for (const std::string& k : keys_of(move, con)) con.binds().remove(console::BindMode::game, k);
}

std::vector<std::string> ControlsPage::keys_of(size_t move, const console::Console& con) const {
  return ui::keys_of(moves_[move], con);
}

bool ControlsPage::bind(size_t move, std::string_view pressed, console::Console& con) const {
  return bind_key(moves_[move], pressed, con);
}

void ControlsPage::clear(size_t move, console::Console& con) const {
  clear_keys(moves_[move], con);
}

}  // namespace ge::ui
