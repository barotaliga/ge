// A game's own server filters (serverlist/game_filter.hpp): the choice in force (the game's own
// setting, or the page's memory when no console has it), the servers it hides by what their
// answers say, and the step from one choice to the next.
//
// ge:summary A game's own server filters: the choice in force, what it hides, its step, its words
// ge:keywords server-browser game-filter filter-set server-marks filter-choice filter-setting
// ge:skill net ui
// ge:test tests/serverlist_game_filter_test.cpp
#include "serverlist/game_filter.hpp"

#include <algorithm>
#include <cstddef>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

const std::string& kept_name(const GameFilter& f) { return f.setting.empty() ? f.name : f.setting; }

const console::Cvar* setting_of(const GameFilter& f, const console::Console* con) {
  return con == nullptr || f.setting.empty() ? nullptr : con->cvars().find(f.setting);
}

bool hides(const GameFilter& f, const FilterChoice& c, const net::ServerInfo& info) {
  const std::string* said = &f.unsaid;
  for (const auto& [key, value] : info.keys)
    if (key == f.key) said = &value;
  return folded_equal(*said, c.value) != c.all_but;
}

}  // namespace

const FilterChoice* FilterSet::choice(int index, const console::Console* con) const {
  if (index < 0 || static_cast<size_t>(index) >= filters.size()) return nullptr;
  const GameFilter& f = filters[static_cast<size_t>(index)];
  int32_t value = f.all;
  if (const console::Cvar* c = setting_of(f, con))
    value = static_cast<int32_t>(c->number);
  else if (const auto it = kept.find(kept_name(f)); it != kept.end())
    value = it->second;
  const auto at = std::find_if(f.choices.begin(), f.choices.end(),
                               [&](const FilterChoice& c) { return c.at == value; });
  return at == f.choices.end() ? nullptr : &*at;
}

std::string FilterSet::words(int index, const console::Console* con) const {
  const FilterChoice* c = choice(index, con);
  return c == nullptr ? std::string() : c->words;
}

void FilterSet::step(int index, console::Console* con, int way) {
  if (index < 0 || static_cast<size_t>(index) >= filters.size()) return;
  const GameFilter& f = filters[static_cast<size_t>(index)];
  const FilterChoice* was = choice(index, con);
  // The choices in a ring with "all" at the end of it.
  const size_t ring = f.choices.size() + 1;
  const size_t at = was == nullptr ? ring - 1 : static_cast<size_t>(was - f.choices.data());
  const size_t next = (at + (way < 0 ? ring - 1 : 1)) % ring;
  keep(f, con, next < f.choices.size() ? f.choices[next].at : f.all);
}

bool FilterSet::set(int index, console::Console* con, std::string_view words) {
  if (index < 0 || static_cast<size_t>(index) >= filters.size()) return false;
  const GameFilter& f = filters[static_cast<size_t>(index)];
  if (words.empty() || folded_equal(words, "all")) {
    keep(f, con, f.all);
    return true;
  }
  const auto at = std::find_if(f.choices.begin(), f.choices.end(),
                               [&](const FilterChoice& c) { return folded_equal(c.words, words); });
  if (at == f.choices.end()) return false;
  keep(f, con, at->at);
  return true;
}

void FilterSet::keep(const GameFilter& f, console::Console* con, int32_t value) {
  if (setting_of(f, con) != nullptr)
    con->cvars().set(f.setting, std::to_string(value), console::Source::code);
  else
    kept[kept_name(f)] = value;
}

void FilterSet::drop_hidden(const net::ServerList& list, const console::Console* con,
                            std::vector<int>& rows) const {
  for (size_t i = 0; i < filters.size(); i++) {
    const FilterChoice* c = choice(static_cast<int>(i), con);
    if (c == nullptr) continue;
    std::erase_if(rows, [&](int row) {
      const net::ServerEntry& e = list.entries[static_cast<size_t>(row)];
      return (e.answered || e.kept) && hides(filters[i], *c, e.info);
    });
  }
}

}  // namespace ge::serverlist
