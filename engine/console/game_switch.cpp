// Switching games in one program (game_switch.hpp).
//
// ge:summary Switching games in one program: layers, scope, shared settings, kept state, reading
// ge:keywords console game-layer switch scope kept-state series
// ge:skill console
// ge:test tests/console_game_switch_test.cpp
#include "console/game_switch.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <ranges>
#include <utility>
#include <vector>

namespace ge::console {

namespace {

std::string lowered(std::string_view text) {
  std::string out(text);
  std::ranges::transform(out, out.begin(),
                         [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return out;
}

// A setting of the game layer `layer` whose value is the game's, not the series': it met nothing
// below, or its latest meeting set the lower one aside.
bool holds_own_value(const Cvar& c, std::string_view layer) {
  if (c.retired || c.layer != layer) return false;
  return c.earlier.empty() || c.earlier.back().how != Overlap::same;
}

std::vector<std::pair<std::string, std::string>> own_values(const Cvars& cvars,
                                                            std::string_view layer) {
  std::vector<std::pair<std::string, std::string>> noted;
  auto games = cvars.sorted() |
               std::views::filter([layer](const Cvar* c) { return holds_own_value(*c, layer); });
  std::ranges::transform(games, std::back_inserter(noted), [](const Cvar* c) {
    return std::pair<std::string, std::string>{c->name, c->value};
  });
  return noted;
}

}  // namespace

std::string layer_for_game(std::string_view id) {
  std::string out(kGameLayerWord);
  out += id;
  return out;
}

bool names_a_game(std::string_view layer) { return layer.starts_with(kGameLayerWord); }

std::string scope_for_game(std::string_view base_folder, std::string_view id) {
  return lowered(base_folder.empty() ? id : base_folder);
}

GameSwitch::GameSwitch(Cvars& cvars, GameSwitchCalls calls)
    : cvars_(cvars), calls_(std::move(calls)) {}

int GameSwitch::live_count() const {
  return static_cast<int>(cvars_.size() + cvars_.synonyms().size());
}

void GameSwitch::rest_others() {
  for (auto& [id, state] : shelf_) {
    if (id != id_ && state) state->rest();
  }
}

void GameSwitch::add_game(std::string_view id, std::string_view scope) {
  id_ = std::string(id);
  layer_ = lowered(layer_for_game(id));
  scope_ = std::string(scope);
  cvars_.set_scope_names({id_});
  cvars_.know_scope(id_, scope_);
  cvars_.set_scope(scope_);
  if (calls_.add_shared && cvars_.find(calls_.shared_probe) == nullptr) {
    cvars_.set_layer(calls_.shared_layer);
    calls_.add_shared(cvars_);
  }
  cvars_.set_layer(layer_);
  if (calls_.reset_program) calls_.reset_program();
  rest_others();
  if (calls_.register_game) calls_.register_game(cvars_, id_);
  if (calls_.after) calls_.after(id_);
}

int GameSwitch::switch_to(std::string_view id, std::string_view scope) {
  const int dropped = layer_.empty() ? 0 : cvars_.drop_layer(layer_);
  const int before = live_count();
  add_game(id, scope);
  return dropped + (live_count() - before);
}

void GameSwitch::read_in_series(const std::function<void()>& reading) {
  if (layer_.empty()) return reading();
  // Taken before the layer goes: once it is dropped the game's values are gone with it.
  const std::vector<std::pair<std::string, std::string>> saved = own_values(cvars_, layer_);
  const std::pair<std::string, std::string> game{id_, scope_};
  cvars_.drop_layer(layer_);
  reading();
  add_game(game.first, game.second);
  for (const auto& [name, value] : saved) cvars_.set(name, value, Source::local);
}

KeptGameState* GameSwitch::kept(std::string_view id) {
  const auto at = shelf_.find(id);
  return at == shelf_.end() ? nullptr : at->second.get();
}

void GameSwitch::keep(std::string_view id, std::unique_ptr<KeptGameState> state) {
  shelf_.insert_or_assign(std::string(id), std::move(state));
}

}  // namespace ge::console
