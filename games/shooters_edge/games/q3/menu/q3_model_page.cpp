// Quake III Arena's PLAYER MODEL page (q3_model_page.hpp): the figures read once a fill, flattened
// to one head a skin, and the shown page kept beside the heads the look draws (`q3_models_shown`).
//
// ge:summary Quake III Arena's PLAYER MODEL page filled and answered from the packs' head pictures
// ge:keywords q3-menu player-model playermodel head-grid q3_fill_model_page q3_act_model_page
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include "shooters_edge/games/q3/menu/q3_model_page.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "shooters_edge/games/q3/menu/q3_figures.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/menu/figures.hpp"

namespace shooters_edge::menu {

namespace {

constexpr size_t kShown = 16;  // heads a page

size_t& first_shown() {
  static size_t first = 0;
  return first;
}

std::string lower(std::string text) {
  for (char& c : text)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return text;
}

// Every figure in every skin, each as the words the `model` setting takes for it.
std::vector<std::string> looks(const Host& host) {
  std::vector<std::string> out;
  if (host.files == nullptr) return out;
  const FigureBook& book = q3_figure_book();
  for (const Figure& f : q3_player_figures(*host.files))
    for (const std::string& skin : f.skins)
      out.push_back(look_value(book, f.model, skin, f.skins.front()));
  return out;
}

// The look worn now, as the page lists it.
std::string worn(const Host& host) {
  const FigureBook& book = q3_figure_book();
  std::string value;
  if (host.console != nullptr)
    if (const ge::console::Cvar* c = host.console->cvars().find(book.setting)) value = c->value;
  const auto [model, skin] = split_look(lower(value), book);
  return look_value(book, model, skin, book.skin);
}

// The player's name as the page writes it: the colour marks (^ and the character after it) and
// what cannot be printed dropped, fifteen characters at most.
std::string player_name(const Host& host) {
  std::string value;
  if (host.console != nullptr)
    if (const ge::console::Cvar* c = host.console->cvars().find("name")) value = c->value;
  std::string out;
  for (size_t i = 0; i < value.size() && out.size() < 15; ++i) {
    if (value[i] == '^' && i + 1 < value.size()) {
      ++i;
      continue;
    }
    if (value[i] >= ' ' && value[i] < 127) out += value[i];
  }
  return out;
}

}  // namespace

void q3_fill_model_page(const Host& host, ge::ui::Page& page) {
  if (is_controls_page(page.id)) {  // the controls show the player's name under their rows
    q3_models_shown().player = player_name(host);
    return;
  }
  if (page.id != "playermodel") return;
  const std::vector<std::string> all = looks(host);
  Q3BotsShown& shown = q3_models_shown();
  size_t& first = first_shown();
  if (first >= all.size()) first = 0;
  shown.heads.clear();
  shown.seated.clear();
  shown.picked = worn(host);
  shown.names = false;
  shown.player = player_name(host);
  for (size_t k = 0; k < kShown; k++) {
    const size_t n = first + k;
    const std::string look = n < all.size() ? all[n] : std::string();
    shown.heads.emplace_back(
        host.files != nullptr && !look.empty() ? q3_head_picture(*host.files, look) : std::string(),
        look);
    if (ge::ui::Item* it = page.find("pick" + std::to_string(k + 1))) {
      it->text = look;
      it->disabled = look.empty();
    }
  }
  if (ge::ui::Item* prev = page.find("prev")) prev->disabled = first == 0;
  if (ge::ui::Item* next = page.find("next")) next->disabled = first + kShown >= all.size();
}

bool q3_act_model_page(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e) {
  size_t& first = first_shown();
  if (e.page == "setup" && e.item == "playermodel") {
    const std::vector<std::string> all = looks(host);
    const auto at = std::find(all.begin(), all.end(), worn(host));
    first = at == all.end() ? 0 : static_cast<size_t>(at - all.begin()) / kShown * kShown;
    return false;  // the row's door opens the page
  }
  if (e.page != "playermodel") return false;
  ge::ui::Page* page = menu.page("playermodel");
  if (page == nullptr) return false;
  if (e.item == "prev") {
    first -= std::min(first, kShown);
  } else if (e.item == "next") {
    first += kShown;
  } else if (e.item.starts_with("pick")) {
    const ge::ui::Item* it = page->find(e.item);
    if (it == nullptr || it->text.empty() || host.console == nullptr) return true;
    const FigureBook& book = q3_figure_book();
    host.console->execute(std::string(book.setting) + " \"" + it->text + "\"");
    for (const std::string_view other : book.also)
      host.console->execute(std::string(other) + " \"" + it->text + "\"");
  } else {
    return false;
  }
  q3_fill_model_page(host, *page);
  return true;
}

}  // namespace shooters_edge::menu
