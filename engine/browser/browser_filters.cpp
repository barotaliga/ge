// The filters a game adds to JOIN A GAME (`GameFilter`): which of a filter's choices is in force
// (the game's own setting, or the page's memory when no console has it), the servers it hides by
// what their answers say, the step from one choice to the next, and the words either look shows.
//
// ge:summary A game's own server filters: the choice in force, what it hides, its step, its words
// ge:keywords server-browser game-filter server-marks filter-choice filter-setting filter_words
// ge:skill net ui
// ge:test tests/browser_server_browser_test.cpp

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "browser/browser_state.hpp"

namespace ge::browser {
namespace {

const std::string& kept_name(const GameFilter& f) { return f.setting.empty() ? f.name : f.setting; }

// The choice in force, null while every server shows.
const FilterChoice* choice_of(const ServerBrowser::State& st, const GameFilter& f) {
  int32_t value = f.all;
  if (const console::Cvar* c = f.setting.empty() ? nullptr : st.other(f.setting))
    value = static_cast<int32_t>(c->number);
  else if (const auto kept = st.kept_choices.find(kept_name(f)); kept != st.kept_choices.end())
    value = kept->second;
  const auto at = std::find_if(f.choices.begin(), f.choices.end(),
                               [&](const FilterChoice& c) { return c.at == value; });
  return at == f.choices.end() ? nullptr : &*at;
}

bool hides(const GameFilter& f, const FilterChoice& c, const net::ServerInfo& info) {
  const std::string* said = &f.unsaid;
  for (const auto& [key, value] : info.keys)
    if (key == f.key) said = &value;
  return folded_equal(*said, c.value) != c.all_but;
}

}  // namespace

void ServerBrowser::State::drop_marked(std::vector<int>& shown) const {
  for (const GameFilter& f : game.filters) {
    const FilterChoice* c = choice_of(*this, f);
    if (c == nullptr) continue;
    std::erase_if(shown, [&](int i) {
      const net::ServerEntry& e = list.entries[static_cast<size_t>(i)];
      return e.answered && hides(f, *c, e.info);
    });
  }
}

void ServerBrowser::State::step_filter(int index) {
  if (index < 0 || index >= static_cast<int>(game.filters.size())) return;
  const GameFilter& f = game.filters[static_cast<size_t>(index)];
  const FilterChoice* was = choice_of(*this, f);
  const size_t next = was == nullptr ? 0 : static_cast<size_t>(was - f.choices.data()) + 1;
  const int32_t value = next < f.choices.size() ? f.choices[next].at : f.all;
  if (!f.setting.empty() && other(f.setting) != nullptr)
    put(f.setting, std::to_string(value));
  else
    kept_choices[kept_name(f)] = value;
}

std::string ServerBrowser::filter_words(int index) const {
  if (index < 0 || index >= static_cast<int>(st_->game.filters.size())) return {};
  const FilterChoice* c = choice_of(*st_, st_->game.filters[static_cast<size_t>(index)]);
  return c == nullptr ? std::string() : c->words;
}

const std::vector<GameFilter>& ServerBrowser::filters() const { return st_->game.filters; }

}  // namespace ge::browser
