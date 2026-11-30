// The keys page (keys_page.hpp).
//
// ge:summary The keys page defined: rows filled from the binds, waiting, binding, clearing
// ge:keywords keys-page rebind unbind waiting
// ge:skill ui input console
// ge:test tests/menupages_keys_page_test.cpp
#include "menupages/keys_page.hpp"

#include <cctype>
#include <utility>

namespace ge::menupages {

namespace gc = ge::console;
using ge::ui::ItemKind;

namespace {

constexpr std::string_view kRow = "key:";

std::string upper(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

// The action a row id names, or -1.
int row_of(std::string_view id, size_t count) {
  if (!id.starts_with(kRow)) return -1;
  int n = 0;
  for (const char c : id.substr(kRow.size())) {
    if (c < '0' || c > '9') return -1;
    n = n * 10 + (c - '0');
  }
  return n < static_cast<int>(count) ? n : -1;
}

}  // namespace

std::vector<std::string> keys_for(const gc::Binds& binds, gc::BindMode mode,
                                  std::string_view command) {
  std::vector<std::string> out;
  for (const auto& [key, bound] : binds.table(mode))
    if (bound == command) out.push_back(key);
  return out;
}

std::string key_list(const std::vector<std::string>& keys) {
  if (keys.empty()) return "---";
  return keys.size() == 1 ? upper(keys[0]) : upper(keys[0]) + " or " + upper(keys[1]);
}

void KeysPage::fill(ge::ui::Menu& menu, std::string_view id, std::string_view title,
                    std::span<const KeyAction> actions, const gc::Binds& binds, gc::BindMode mode) {
  page_ = std::string(id);
  actions_.assign(actions.begin(), actions.end());
  mode_ = mode;
  ge::ui::Page* p = menu.page(id);
  if (p == nullptr) p = &menu.add_page(std::string(id), std::string(title));
  const int focus = p->focus;
  p->items.clear();
  for (size_t i = 0; i < actions_.size(); i++) {
    ge::ui::Item it{.id = std::string(kRow) + std::to_string(i),
                    .text = actions_[i].words,
                    .kind = ItemKind::choice};
    it.choices = {waiting_ == actions_[i].command
                      ? std::string("Press a key")
                      : key_list(keys_for(binds, mode_, actions_[i].command))};
    it.hint = "ENTER, then the key for it. DEL clears it; a third key replaces both.";
    p->items.push_back(std::move(it));
  }
  p->items.push_back({.id = "back", .text = "BACK", .kind = ItemKind::back});
  p->focus = focus < static_cast<int>(p->items.size()) ? focus : -1;
}

bool KeysPage::event(const ge::ui::MenuEvent& e) {
  if (e.page != page_) return false;
  const int row = row_of(e.item, actions_.size());
  if (row < 0) return false;
  // A choice row's press arrives as a change (it steps its one choice): either starts waiting.
  if (e.kind == ge::ui::EventKind::changed || e.kind == ge::ui::EventKind::activated) {
    waiting_ = actions_[static_cast<size_t>(row)].command;
    return true;
  }
  return false;
}

bool KeysPage::clear(const ge::ui::Menu& menu, gc::Binds& binds) {
  if (menu.top().id != page_ || waiting()) return false;
  const ge::ui::Item* it = menu.focused();
  const int row = it != nullptr ? row_of(it->id, actions_.size()) : -1;
  if (row < 0) return false;
  for (const std::string& k : keys_for(binds, mode_, actions_[static_cast<size_t>(row)].command))
    binds.remove(mode_, k);
  return true;
}

bool KeysPage::key(std::string_view key, gc::Binds& binds) {
  if (!waiting()) return false;
  const std::string command = std::exchange(waiting_, {});
  std::string name;
  if (key == "escape" || !gc::normalize_key(key, name)) return true;  // given up
  const std::vector<std::string> had = keys_for(binds, mode_, command);
  if (had.size() >= 2 && binds.get(mode_, name) != command)
    for (const std::string& k : had) binds.remove(mode_, k);
  binds.set(mode_, name, command);  // a key bound elsewhere moves here
  return true;
}

}  // namespace ge::menupages
