// FILMS and one film's page (films_page.hpp).
//
// ge:summary FILMS and one film's page: the movies folder as rows, a film played or saved
// ge:keywords films movies movie_play movie_save upload editor menu
// ge:skill ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/films_page.hpp"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <system_error>
#include <utility>

namespace shooters_edge::menu {

namespace {

using ge::ui::ItemKind;

constexpr std::string_view kRowPrefix = "film:";

std::string text_of(const std::filesystem::path& p) {
  const std::u8string s = p.u8string();
  return {s.begin(), s.end()};
}

constexpr std::string_view kNoFilms = "No films yet.";

constexpr Entry kEntries[] = {
    {.page = kFilmsPage, .id = "none", .text = kNoFilms, .kind = ItemKind::label},
    {.page = kFilmsPage, .id = "back", .text = "BACK", .kind = ItemKind::back},
    {.page = kFilmPage, .id = "name", .text = "", .kind = ItemKind::label},
    {.page = kFilmPage,
     .id = "play",
     .text = "PLAY",
     .hint = "Watch it from its start. ESCAPE ends it.",
     .needs = "movie_play"},
    {.page = kFilmPage,
     .id = "upload",
     .text = "SAVE TO UPLOAD",
     .hint = "One .mp4 a video site takes as it is, in the movies folder.",
     .needs = "movie_save"},
    {.page = kFilmPage,
     .id = "editor",
     .text = "SAVE FOR EDITING",
     .hint = "A large .mov with every pixel kept, for a video editor.",
     .needs = "movie_save"},
    {.page = kFilmPage, .id = "back", .text = "BACK", .kind = ItemKind::back},
};

}  // namespace

std::span<const Entry> films_entries() { return kEntries; }

std::vector<std::string> film_names(const ge::console::Console& con) {
  std::vector<std::string> out;
  for (const std::filesystem::path& dir : con.search_path()) {
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir / "movies", ec), end; !ec && it != end;
         it.increment(ec)) {
      const std::string ending = ge::console::lower(text_of(it->path().extension()));
      std::error_code gone;
      if ((ending != ".ges" && ending != ".gesz") || !it->is_regular_file(gone)) continue;
      const std::string name = text_of(it->path().stem());
      // A console line cannot carry a quote.
      if (name.find('"') == std::string::npos) out.push_back(name);
    }
  }
  std::ranges::sort(out);
  out.erase(std::ranges::unique(out).begin(), out.end());
  return out;
}

void fill_films(ge::ui::Page& page, std::span<const std::string> names) {
  std::erase_if(page.items, [](const ge::ui::Item& it) {
    return it.id == "none" || it.id.starts_with(kRowPrefix);
  });
  std::vector<ge::ui::Item> rows;
  for (const std::string& name : names)
    rows.push_back({.id = std::string(kRowPrefix) + name, .text = name});
  if (rows.empty())
    rows.push_back({.id = "none", .text = std::string(kNoFilms), .kind = ItemKind::label});
  const auto back = std::ranges::find(page.items, "back", &ge::ui::Item::id);
  page.items.insert(back, std::make_move_iterator(rows.begin()),
                    std::make_move_iterator(rows.end()));
  page.focus = -1;  // the menu moves it to the first stop
}

FilmsAnswer films_event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, ge::console::Console& con) {
  if (!films_page(e.page)) return {};
  if (e.kind == ge::ui::EventKind::opened && e.page == kFilmsPage) {
    if (ge::ui::Page* films = menu.page(kFilmsPage)) fill_films(*films, film_names(con));
    menu.move_focus(0);
    return {.ours = true};
  }
  if (e.kind != ge::ui::EventKind::activated) return {};
  if (e.page == kFilmsPage && e.item.starts_with(kRowPrefix)) {
    ge::ui::Page* film = menu.page(kFilmPage);
    ge::ui::Item* name = film != nullptr ? film->find("name") : nullptr;
    if (name == nullptr) return {};
    name->text = e.item.substr(kRowPrefix.size());
    menu.open(kFilmPage);
    return {.ours = true};
  }
  if (e.page != kFilmPage) return {};
  const ge::ui::Page* film = menu.page(kFilmPage);
  const ge::ui::Item* name = film != nullptr ? film->find("name") : nullptr;
  if (name == nullptr) return {};
  const std::string quoted = '"' + name->text + '"';
  if (e.item == "play")
    con.execute("movie_play " + quoted);
  else if (e.item == "upload" || e.item == "editor")
    con.execute("movie_save " + quoted + " " + e.item);
  else
    return {};
  return {.ours = true, .close = true};
}

}  // namespace shooters_edge::menu
