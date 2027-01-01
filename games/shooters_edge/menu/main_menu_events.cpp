// The main menu's events: a row picked, changed or typed in, run as the console lines its table
// entry names (`apply_event`), and every client setting put back to its default (`reset_defaults`).
//
// ge:summary Runs the main menu's events as console lines and puts its settings back to their
// ge:summary defaults
// ge:keywords menu main-menu apply_event console-line start new-game host-page figure skin
// ge:keywords reset-defaults
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/main_menu.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>

#include "console/cvar.hpp"
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/episodes.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/films_page.hpp"
#include "shooters_edge/menu/main_menu_internal.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace shooters_edge::menu {

using namespace detail::main_menu;

namespace {

using ge::ui::ItemKind;

bool slot_page(std::string_view page) { return page == "load" || page == "save"; }

// The page under START SERVER that holds the rest of its rows, when a game draws that page with
// fewer (START writes both pages' rows).
constexpr std::string_view kHostMore = "hostmore";
bool host_page(std::string_view page) { return page == "host" || page == kHostMore; }

// The value a setting writes from its item now.
std::string item_text(const Entry& e, const ge::ui::Item& it) {
  switch (e.kind) {
    case ItemKind::toggle:
      return it.on != e.inverted ? "1" : "0";
    case ItemKind::choice:
      if (!e.modes_from.empty()) return std::to_string(std::max(it.choice, 0));  // mode N
      if (it.choice >= 0 && static_cast<size_t>(it.choice) < e.choices.size())
        return std::string(e.choices[static_cast<size_t>(it.choice)].value);
      return {};
    case ItemKind::slider:
      return ge::console::number_text(e.reversed ? e.max - it.value / 100 * (e.max - e.min)
                                                 : it.value / e.shows);
    default:
      return {};
  }
}

// A hosting setting's value START hands on: a text one's from the window's console, a choice's
// from its row.
std::string host_setting(const Host& host, const Entry& e, const ge::ui::Item& it) {
  return e.field ? host_value(host, e.needs) : item_text(e, it);
}

// `text` as one console word: in quotes, its own quotes dropped (a console word cannot hold one).
std::string console_word(std::string_view text) {
  std::string out = "\"";
  for (const char c : text)
    if (c != '"') out += c;
  return out + "\"";
}

// The player page's model or skin changed: `skin` written as `<model>/<skin>`, a new model at its
// first skin; the book's other settings the same.
void figure_changed(const ge::ui::Page& page, std::string_view changed, Host& host) {
  const ge::ui::Item* model = page.find("model");
  const ge::ui::Item* skin = page.find("figskin");
  if (model == nullptr || skin == nullptr || host.files == nullptr || host.console == nullptr ||
      model->choices.empty())
    return;
  const std::string m = model->choices[static_cast<size_t>(model->choice)];
  const FigureBook& book = book_of(host);
  const std::vector<Figure> figures = book.read(*host.files);
  std::string s, first;
  for (const Figure& f : figures)
    if (f.model == m) {
      const std::string was = changed == "model" || skin->choices.empty()
                                  ? std::string()
                                  : skin->choices[static_cast<size_t>(skin->choice)];
      s = std::find(f.skins.begin(), f.skins.end(), was) != f.skins.end() ? was : f.skins.front();
      first = f.skins.front();
    }
  if (s.empty()) return;
  const std::string value = look_value(book, m, s, first);
  host.console->execute(std::string(book.setting) + " " + value);
  for (const std::string_view other : book.also)
    host.console->execute(std::string(other) + " " + value);
}

}  // namespace

Outcome apply_event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, Host& host) {
  if (e.kind == ge::ui::EventKind::back_at_root) return Outcome::back_at_root;
  if (host.console == nullptr) return Outcome::none;
  ge::console::Console& con = *host.console;
  // A page's typed settings: read when it opens, written when it is left.
  // A page opened over it, or a row pressed on it (START), takes what was typed so far too.
  const std::vector<std::string>& up = menu.stack();
  if (e.kind == ge::ui::EventKind::opened && up.size() > 1)
    typed_rows(menu, up[up.size() - 2], host, true);
  if (e.kind == ge::ui::EventKind::activated) typed_rows(menu, e.page, host, true);
  if (e.kind == ge::ui::EventKind::opened) typed_rows(menu, e.page, host, false);
  if (e.kind == ge::ui::EventKind::closed) typed_rows(menu, e.page, host, true);
  // A game's own figures' page (Quake II's) needs a figure to show: with none in the packs it does
  // not open.
  if (e.kind == ge::ui::EventKind::opened && e.page == "setup" &&
      (game_table(table_of(host)).own_figures || game_table(table_of(host)).figures != nullptr) &&
      host.files != nullptr && book_of(host).read(*host.files).empty()) {
    con.print("No player models found.");
    menu.close();
    return Outcome::none;
  }
  // A tab row (`tab:<page>`, a game's set of pages reached from each other): its page opened in
  // place of the page up, so BACK leaves the whole set.
  if (e.kind == ge::ui::EventKind::activated && e.item.starts_with(kTabPrefix)) {
    const std::string to = e.item.substr(kTabPrefix.size());
    if (to != e.page && menu.page(to) != nullptr) {
      menu.close();
      menu.open(to);
      menu.focus(e.item);  // the new page's own tab, as it would be had it been opened first
    }
    return Outcome::none;
  }
  if (slot_page(e.page)) {
    if (e.kind != ge::ui::EventKind::activated || e.item.empty() || e.item[0] != 's')
      return Outcome::none;
    con.execute(e.page + " " + e.item);
    return Outcome::close;
  }
  if (config_page(e.page)) {
    if (e.kind == ge::ui::EventKind::opened && e.page == kLoadConfigPage)
      if (ge::ui::Page* files = menu.page(e.page))
        fill_load_config(*files, config_files(con, host.files));
    if (config_event(e, menu, con)) return Outcome::none;
  }
  if (const FilmsAnswer films = films_event(e, menu, con); films.ours)
    return films.close ? Outcome::close : Outcome::none;
  // The modern keys page has settings of its own under the keys.
  if (is_controls_page(e.page) &&
      (!table_of(host).modern_tree || find_entry(e.page, e.item, table_of(host)) == nullptr)) {
    return e.kind == ge::ui::EventKind::changed &&
                   control_of(e.item, controls_of(table_of(host))) != nullptr
               ? Outcome::bind_key
               : Outcome::none;
  }
  // A page the game fills from what other pages picked is filled again as it opens.
  if (e.kind == ge::ui::EventKind::opened && table_of(host).fill != nullptr)
    if (ge::ui::Page* opened = menu.page(e.page)) {
      host.reading = true;
      table_of(host).fill(host, *opened);
      host.reading = false;
    }
  if (const auto act = table_of(host).act;
      e.kind == ge::ui::EventKind::changed && act != nullptr && act(host, menu, e))
    return Outcome::none;
  // GAME FOLDER, last on OPTIONS in one game's build (build_menu): SELECT GAME's page.
  if (e.kind == ge::ui::EventKind::activated && e.page == "options" && e.item == "games")
    return Outcome::games;
  const Entry* entry = find_entry(e.page, e.item, table_of(host));
  ge::ui::Page* page = menu.page(e.page);
  if (entry == nullptr || page == nullptr) return Outcome::none;
  const ge::ui::Item* it = page->find(e.item);
  if (it == nullptr) return Outcome::none;
  if (typed_setting(*entry)) {  // each key only edits the words; ENTER writes them
    if (e.kind == ge::ui::EventKind::activated) write_typed(*entry, *it, host, con);
    return Outcome::none;
  }
  if (e.kind == ge::ui::EventKind::changed && !entry->bind.empty()) return Outcome::bind_key;
  if (e.kind == ge::ui::EventKind::changed && e.page == "host" &&
      (e.item == "episode" || e.item == "level" || e.item == "map")) {
    tie_levels(*page, host, e.item);
    if (const auto fill = table_of(host).fill) fill(host, *page);  // what the game shows beside
    return Outcome::none;
  }
  // A game whose maps are made for some of its game types: the MAP row offered again.
  if (e.kind == ge::ui::EventKind::changed && e.page == "host" &&
      table_of(host).host_map != nullptr) {
    if (ge::ui::Item* map = page->find("map")) {
      const Entry* row = find_entry("host", "map", table_of(host));
      map->disabled = row == nullptr || !shown(*row, host);
      fill_maps(*page, *map, host);
      tie_levels(*page, host, "map");
    }
    if (const auto fill = table_of(host).fill) fill(host, *page);  // the game's rows by its type
    return Outcome::none;
  }
  if (e.kind == ge::ui::EventKind::changed && e.page == "setup" &&
      (e.item == "model" || e.item == "figskin")) {
    figure_changed(*page, e.item, host);
    refresh(menu, host);  // a new model starts at its first skin
    return Outcome::none;
  }
  if (e.kind == ge::ui::EventKind::changed && e.page == "setup" && e.item == "qwskin") {
    if (it->choice >= 0 && static_cast<size_t>(it->choice) < it->choices.size() &&
        it->choices[static_cast<size_t>(it->choice)] != "NONE")
      con.execute("skin \"" + it->choices[static_cast<size_t>(it->choice)] + "\"");
    return Outcome::none;
  }
  if (e.kind == ge::ui::EventKind::changed && entry->bit >= 0) {  // some bits of the number
    double x = 0;
    long v =
        ge::console::parse_number(host_value(host, cvar_of(*entry)), x) ? static_cast<long>(x) : 0;
    const long mask = bits_of(*entry) << entry->bit;
    const long put = entry->kind == ItemKind::choice
                         ? std::atol(item_text(*entry, *it).c_str()) << entry->bit
                         : (it->on != entry->inverted ? mask : 0);
    v = (v & ~mask) | (put & mask);
    con.execute((entry->target == Target::server ? "sv " : "") + std::string(cvar_of(*entry)) +
                " " + std::to_string(v));
    if (entry->target == Target::server && host.server != nullptr) refresh(menu, host);
    return Outcome::none;
  }
  if (e.kind == ge::ui::EventKind::changed) {
    if (entry->target == Target::none) {  // a row of the game's own: its page filled again
      if (const auto fill = table_of(host).fill) fill(host, *page);
      return Outcome::none;
    }
    if (entry->target == Target::client) {
      // The value the setting held already, shown after the choices (`open`, "Custom"): kept.
      if (entry->kind == ItemKind::choice &&
          static_cast<size_t>(std::max(it->choice, 0)) >= entry->choices.size() &&
          entry->modes_from.empty() && (entry->open || entry->pairs))
        return Outcome::none;
      if (entry->pairs) {
        const std::string value = item_text(*entry, *it);  // the pairs are views into it
        for (const SettingPair& p : pairs_of(value))
          if (host_knows(host, p.name))
            con.execute(std::string(p.name) + " " + std::string(p.value));
        return Outcome::none;
      }
      const std::string v = item_text(*entry, *it);  // "" quoted: set to nothing, not shown
      if (entry->id == quality_table().name) {       // a level writes the settings: show them all
        if (!v.empty()) con.execute(std::string(entry->id) + " " + v);
        refresh(menu, host);
        return Outcome::none;
      }
      // A mode of the list is asked for by its number: no resolution set by itself stands over it.
      if (!entry->modes_from.empty() && host_knows(host, "vid_resolution"))
        con.execute("vid_resolution \"\"");
      con.execute(std::string(entry->id) + " " +
                  (v.empty() || v.find(' ') != v.npos ? "\"" + v + "\"" : v));
    } else if (entry->target == Target::server && !host_page(e.page))  // START sets the host's
      con.execute("sv " + std::string(entry->id) + " " + item_text(*entry, *it));
    return Outcome::none;
  }
  if (e.kind != ge::ui::EventKind::activated) return Outcome::none;
  if (const auto act = table_of(host).act; act != nullptr && act(host, menu, e))
    return Outcome::none;
  if (e.item == "screenshots" && entry->opens.empty() && entry->line.empty())
    return Outcome::screenshots;
  if (e.item == "join" && entry->opens.empty()) return Outcome::servers;
  if (e.item == "demos" && entry->opens.empty()) return Outcome::demos;
  // SELECT GAME, and a game's own MODS row: the games, each with its packs and mods.
  if (e.page == "main" && (e.item == "games" || e.item == "mods")) return Outcome::games;
  if (!pack_row_folder(e.page, e.item).empty()) return Outcome::pack;
  // NEW GAME with a game running: the question first (its YES runs `newgame`).
  if (e.page == "single" && e.item == "new" && host.server != nullptr && menu.open("newgame"))
    return Outcome::none;
  // DEFAULTS, at once or on a game's question page (its YES): the question closes after.
  if ((e.page == "options" || e.page == "defaults") && e.item == "reset") {
    reset_defaults(host);
    if (e.page == "defaults") menu.close();
    refresh(menu, host);
    return Outcome::none;
  }
  if (e.page == "host" && e.item == "start") {
    // The rows of START SERVER and of the page under it, each with its row of the table.
    std::vector<std::pair<const ge::ui::Item*, const Entry*>> rows;
    for (std::string_view id : {std::string_view("host"), kHostMore})
      if (const ge::ui::Page* p = menu.page(id))
        for (const ge::ui::Item& row : p->items)
          if (const Entry* r = find_entry(id, row.id, table_of(host));
              r != nullptr && !row.disabled)
            rows.emplace_back(&row, r);
    const auto row_of = [&rows](std::string_view id) -> const ge::ui::Item* {
      for (const auto& [row, r] : rows)
        if (row->id == id) return row;
      return nullptr;
    };
    // DEDICATED: the rules handed to the game's own server program, which the window then joins.
    if (const ge::ui::Item* where = row_of("server"); where != nullptr && where->choice == 1) {
      const ge::ui::Item* map = row_of("map");
      if (map == nullptr || map->choices.empty()) return Outcome::close;
      std::string line = "hostdedicated " + map->choices[static_cast<size_t>(map->choice)];
      for (const auto& [row, r] : rows) {
        if (r->target == Target::server)
          line += " " + std::string(r->id) + " " + item_text(*r, *row);
        else if (r->target == Target::host)  // the program's own name for it, quoted: a text's
          line += " " + std::string(r->id) + " " + console_word(host_setting(host, *r, *row));
      }
      if (const auto rules = table_of(host).host_rules)
        for (const auto& [name, value] : rules(host, menu))
          line += " " + name + " " + console_word(value);
      con.execute(line);
      return Outcome::close;
    }
    for (const auto& [row, r] : rows) {
      if (r->target == Target::server)
        con.execute("sv " + std::string(r->id) + " " + item_text(*r, *row));
      else if (r->target == Target::host && !r->field)  // a text one is the console's already
        con.execute(std::string(r->id) + " " + item_text(*r, *row));
    }
    const ge::ui::Item* map = row_of("map");
    if (map == nullptr || map->choices.empty()) return Outcome::close;
    const std::string name = map->choices[static_cast<size_t>(map->choice)];
    // COOPERATIVE with a campaign to play: a new coop game on that map (coop on, so `addbot`
    // seats companions), not the map alone, which would be the single-player game.
    const ge::ui::Item* type = row_of("deathmatch");
    const Entry* type_entry = find_entry("host", "deathmatch", table_of(host));
    const bool coop = type != nullptr && !type->disabled && type_entry != nullptr &&
                      item_text(*type_entry, *type) == "0" && con.has_command("coopgame");
    con.execute(coop ? "coopgame 0 " + name : "map " + name);
    return Outcome::close;
  }
  if (!entry->line.empty()) {
    // Each `{id}` is the words typed into that text item of the page, or the words picked on
    // that choice item; one left empty or dimmed holds the line back.
    std::string line;
    for (std::string_view rest = entry->line; !rest.empty();) {
      const size_t open = rest.find('{'), shut = rest.find('}', open == rest.npos ? 0 : open);
      if (open == rest.npos || shut == rest.npos) {
        line += rest;
        break;
      }
      const ge::ui::Item* typed = page->find(rest.substr(open + 1, shut - open - 1));
      if (typed == nullptr) return Outcome::none;
      const bool picks = typed->kind == ItemKind::choice;
      if (picks && (typed->disabled || typed->choice < 0 ||
                    static_cast<size_t>(typed->choice) >= typed->choices.size()))
        return Outcome::none;
      // A choice of the table's own (its words and values) writes the value picked.
      const Entry* fixed = picks ? find_entry(e.page, typed->id, table_of(host)) : nullptr;
      const std::string words = fixed != nullptr && !fixed->choices.empty()
                                    ? item_text(*fixed, *typed)
                                : picks ? typed->choices[static_cast<size_t>(typed->choice)]
                                        : typed->entry;
      if (words.empty()) return Outcome::none;
      line += rest.substr(0, open);
      for (const char c : words)  // one console word: nothing that ends or splits a line
        if (c != ';' && c != '"' && c != ' ' && c != '\n') line += c;
      rest.remove_prefix(shut + 1);
    }
    con.execute(line);
    if (entry->answers) {
      menu.close();
      return Outcome::none;
    }
    // A page that stays up shows what its line changed: the game's own rows filled again.
    if (!entry->closes)
      if (const auto fill = table_of(host).fill) fill(host, *page);
  }
  return entry->closes ? Outcome::close : Outcome::none;
}

namespace {

// The client settings of the rows `which` picks back to their defaults.
template <class Which>
void reset_rows(Host& host, Which which) {
  ge::console::Cvars& cv = host.console->cvars();
  const auto reset = [&cv](std::string_view name) {
    ge::console::Cvar* c = cv.find(name);
    if (const ge::console::Synonym* s = c == nullptr ? cv.synonym(name) : nullptr)
      c = s->target;  // the game's spelling with its own values: ours under it
    if (c != nullptr) cv.reset(*c, ge::console::Source::local);
  };
  for (const Entry& e : table_of(host).entries) {
    if (e.target != Target::client || !which(e)) continue;
    if (table_of(host).modern_tree && e.id == quality_table().name) {
      host.console->execute(std::string(e.id) + " " + std::to_string(kQualityShipped));
      host.console->run();
      continue;
    }
    reset(cvar_of(e));
    if (e.pairs)
      for (const Choice& c : e.choices)
        for (const SettingPair& p : pairs_of(c.value)) reset(p.name);
  }
}

}  // namespace

void reset_defaults(Host& host) {
  if (host.console == nullptr) return;
  // The keys too, where the game has its layout (client/window/controls.hpp's `bind_defaults`).
  if (host.console->has_command("bind_defaults")) {
    host.console->execute("bind_defaults");
    host.console->run();
  }
  reset_rows(host, [](const Entry&) { return true; });
}

void reset_page(Host& host, std::string_view page) {
  if (host.console == nullptr) return;
  if (is_controls_page(page) && host.console->has_command("bind_defaults")) {
    host.console->execute("bind_defaults");
    host.console->run();
  }
  // How much the menu shows is every page's row and no setting of this one.
  reset_rows(host, [page](const Entry& e) { return e.page == page && e.id != "menu_advanced"; });
}

}  // namespace shooters_edge::menu
