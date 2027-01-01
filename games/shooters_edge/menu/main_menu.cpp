// Shooter's Edge's main menu: the pages built from its table (main_menu_table.cpp) and their rows
// refreshed from the console's values; its events run in main_menu_events.cpp (main_menu.hpp).
//
// ge:summary Builds the main menu's pages from its table and refreshes their rows from the cvars
// ge:keywords menu main-menu build_menu refresh rows slots dimmed figure skin quality typed-setting
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/main_menu.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>

#include "console/cvar.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/episodes.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/main_menu_internal.hpp"
#include "shooters_edge/menu/modern/old_names.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#include "ui/menu_controls.hpp"

namespace shooters_edge::menu {

using namespace detail::main_menu;

namespace {

using ge::ui::ItemKind;

// A text setting's row shows its value beside its words, cut to this many glyphs in all (the
// classic look's label column).
constexpr size_t kFieldLabel = 18;

std::string control_id(size_t i) { return "c" + std::to_string(i); }

// The slot pages, built here rather than from the table: one row a slot, its words the save's
// line (`Host::saves`), and the slot's console line `load s<i>` or `save s<i>`.
constexpr const char* kSlotPages[][3] = {{"load", "LOAD", "Load"}, {"save", "SAVE", "Save"}};

// A save's line cut to `chars`, the title shortened before the kills are: "the long
// corridor of doors, kills 4/31" reads "the long c, kills 4/31" in 22.
std::string slot_text(const std::string& line, size_t chars) {
  if (line.size() <= chars) return line;
  const size_t kills = line.rfind(" kills");
  if (kills == std::string::npos || line.size() - kills >= chars) return line.substr(0, chars);
  std::string head = line.substr(0, kills);
  const bool comma = !head.empty() && head.back() == ',';
  if (comma) head.pop_back();
  const std::string tail = (comma ? "," : "") + line.substr(kills);
  head.resize(chars - tail.size());
  while (!head.empty() && head.back() == ' ') head.pop_back();
  return head + tail;
}

// The word a held row shows where its value stood: who holds it.
std::string_view held_word(const ge::console::CvarLock& lock) {
  return lock.owner == ge::classic::kClassicModeOwner ? "Classic"
         : lock.owner == "ruleset"                    ? "Ruleset"
                                                      : "Locked";
}

bool same_value(std::string_view a, std::string_view b) {
  double x = 0, y = 0;
  if (ge::console::parse_number(a, x) && ge::console::parse_number(b, y)) return x == y;
  return ge::console::lower(a) == ge::console::lower(b);
}

// A key row's value the way Quake II's pages show it: the first key, "a or b" with two or more,
// "???" with none.
std::string keys_or(const std::vector<std::string>& keys) {
  if (keys.empty()) return "???";
  return keys.size() == 1 ? keys[0] : keys[0] + " or " + keys[1];
}

// The player page's model or skin row (`figskin`) from the game's figures and the `skin` setting:
// a model or skin not found shows the first; no figures, "NONE" dimmed.
void figure_row(const Entry& e, ge::ui::Item& it, const Host& host) {
  it.choices.clear();
  it.choice = 0;
  const FigureBook& book = book_of(host);
  const std::vector<Figure> figures =
      host.files != nullptr ? book.read(*host.files) : std::vector<Figure>{};
  if (figures.empty()) {
    it.choices.emplace_back("NONE");
    it.disabled = true;
    return;
  }
  const auto [model, skin] = split_look(host_value(host, book.setting), book);
  size_t m = 0;
  for (size_t i = 0; i < figures.size(); i++)
    if (figures[i].model == model) m = i;
  if (e.id == "model") {
    for (const Figure& f : figures) it.choices.push_back(f.model);
    it.choice = static_cast<int>(m);
    return;
  }
  it.choices = figures[m].skins;
  for (size_t i = 0; i < it.choices.size(); i++)
    if (it.choices[i] == skin) it.choice = static_cast<int>(i);
}

// Quake's SKIN row: the skins the files hold, the one `skin` names chosen (`base` for none).
void skin_row(ge::ui::Item& it, const Host& host) {
  it.choices = host.files != nullptr ? quake_skins(*host.files) : std::vector<std::string>{};
  it.choice = 0;
  if (it.choices.empty()) {
    it.choices.emplace_back("NONE");
    it.disabled = true;
    return;
  }
  std::string skin = host_value(host, "skin");
  if (skin.empty()) skin = "base";
  for (char& c : skin) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  for (size_t i = 0; i < it.choices.size(); i++)
    if (it.choices[i] == skin) it.choice = static_cast<int>(i);
}

}  // namespace

namespace detail::main_menu {

// The cvar a setting reads and writes: its id, or for a bit of a number the number's (`needs`).
std::string_view cvar_of(const Entry& e) { return e.bit >= 0 || e.pairs ? e.needs : e.id; }

std::vector<SettingPair> pairs_of(std::string_view value) {
  std::vector<SettingPair> out;
  while (!value.empty()) {
    const size_t end = std::min(value.find(';'), value.size());
    const std::string_view one = value.substr(0, end);
    if (const size_t gap = one.find(' '); gap != one.npos)
      out.push_back({one.substr(0, gap), one.substr(gap + 1)});
    value.remove_prefix(std::min(end + 1, value.size()));
  }
  return out;
}

std::vector<std::string_view> settings_of(const Entry& e) {
  std::vector<std::string_view> out;
  if (e.target == Target::none || cvar_of(e).empty()) return out;
  out.push_back(cvar_of(e));
  for (const Choice& c : e.pairs ? e.choices : std::span<const Choice>())
    for (const SettingPair& p : pairs_of(c.value))
      if (std::ranges::find(out, p.name) == out.end()) out.push_back(p.name);
  return out;
}

void add_word(std::string& words, std::string_view name) {
  if (name.empty()) return;
  for (size_t at = words.find(name); at != std::string::npos; at = words.find(name, at + 1)) {
    const size_t end = at + name.size();
    if ((at == 0 || words[at - 1] == ' ') && (end == words.size() || words[end] == ' ')) return;
  }
  words.append(words.empty() ? "" : " ").append(name);
}

// The bits from `Entry::bit` a row of a number holds: one for a toggle, as many as a choice's
// highest value takes (three choices: two bits).
long bits_of(const Entry& e) {
  if (e.kind != ItemKind::choice) return 1;
  long most = 0, mask = 1;
  for (const Choice& c : e.choices) most = std::max(most, std::atol(std::string(c.value).c_str()));
  while (mask < most) mask = mask << 1 | 1;
  return mask;
}

bool shown(const Entry& e, const Host& host) {
  if (!host.sebot && e.needs == "cl_bots") return false;  // the shared bots are sebot's
  return e.built && (!e.needs_game || host.game_open) &&
         (e.needs.empty() || host_knows(host, e.needs));
}

// The book the game's table reads its figures by.
const FigureBook& book_of(const Host& host) {
  const FigureBook* own = game_table(table_of(host)).figures;
  return own != nullptr ? *own : players_folder_book();
}

}  // namespace detail::main_menu

const Entry* find_entry(std::string_view page, std::string_view id, const MenuTable& table) {
  for (const Entry& e : table.entries)
    if (e.page == page && e.id == id) return &e;
  return nullptr;
}

std::string_view bind_command(const MenuTable& table, std::string_view page,
                              std::string_view item) {
  if (is_controls_page(page)) {
    const Control* c = control_of(item, controls_of(table));
    return c != nullptr ? c->command : std::string_view();
  }
  const Entry* e = find_entry(page, item, table);
  return e != nullptr ? e->bind : std::string_view();
}

const MenuTable& table_of(const Host& host) {
  return host.table != nullptr ? *host.table : classic_menu();
}

// A row's name may be the loaded game's spelling of one of ours with its own values (Quake III's
// r_gamma, one over our gamma): `find` does not answer such a synonym, so the row asks for it by
// name and reads it in the game's values.
bool host_knows(const Host& host, std::string_view name) {
  if (host.console != nullptr &&
      (host.console->cvars().find(name) != nullptr ||
       host.console->cvars().synonym(name) != nullptr || host.console->has_command(name)))
    return true;
  return host.server != nullptr && host.server->find(name) != nullptr;
}

std::string host_value(const Host& host, std::string_view name) {
  if (host.console != nullptr) {
    const ge::console::Cvars& cv = host.console->cvars();
    if (const ge::console::Cvar* c = cv.find(name)) return c->value;
    if (const ge::console::Synonym* s = cv.synonym(name)) return cv.synonym_value(*s);
  }
  if (host.server != nullptr)
    if (const ge::console::Cvar* c = host.server->find(name)) return c->value;
  return {};
}

namespace {

// The VIDEO page's QUALITY sets classic enhance's switches: left out of a build without it.
bool enhance_entry(const Entry& e) { return e.needs == "r_quality"; }

}  // namespace

std::string_view pack_row_folder(std::string_view page, std::string_view item) {
  constexpr std::string_view kPack = "pack_";
  return page == "main" && item.starts_with(kPack) ? item.substr(kPack.size()) : std::string_view();
}

ge::ui::Menu build_menu(const MenuTable& table, bool select_game,
                        std::span<const std::string> packs) {
  ge::ui::Menu m;
  // A table's row as the page's item.
  const auto item_of = [&table](const Entry& e) {
    ge::ui::Item it{.id = std::string(e.id), .text = std::string(e.text), .kind = e.kind};
    it.hint = std::string(e.hint);
    it.opens = std::string(e.opens);
    it.entry = std::string(e.starts);
    it.advanced = e.advanced;
    it.words = std::string(e.words);
    // Found by its settings' names too, every one a row over several writes, and in the modern
    // menu by what the older games call them.
    for (const std::string_view name : settings_of(e)) {
      add_word(it.words, name);
      if (table.modern_tree) add_word(it.words, modern::old_names(name));
    }
    if (table.modern_tree && e.target == Target::none) add_word(it.words, modern::old_names(e.id));
    it.prominent = e.page == "host" && e.id == "start";
    for (const Choice& c : e.choices) it.choices.emplace_back(c.text);
    for (size_t i = 0; e.kind == ItemKind::choice && !e.starts.empty() && i < e.choices.size(); i++)
      if (e.choices[i].text == e.starts) it.choice = static_cast<int>(i);
    if (!e.bind.empty()) {  // a key row: its keys are its one choice
      it.kind = ItemKind::choice;
      it.choices = {"???"};
      if (it.hint.empty()) it.hint = "Press Enter to change, Backspace to clear";
    }
    it.min = e.min * e.shows, it.max = e.max * e.shows, it.step = e.step * e.shows;
    it.unit = std::string(e.unit);
    if (e.reversed) {  // shown 0 to 100 %, the cvar's max at 0 and its min at 100
      it.min = 0, it.max = 100, it.unit = "%";
      it.step = 100 * e.step / (e.max - e.min);
    }
    return it;
  };
  // The controls' pages are built below; a game's title for them names them all.
  std::string controls_title = "CUSTOMIZE CONTROLS";
  for (const PageTitle& p : table.pages) {
    const std::string_view id = p.id;
    if (id == "controls") {
      controls_title = p.title;
      continue;
    }
    ge::ui::Page& page = m.add_page(std::string(id), std::string(p.title));
    for (const Entry& e : table.entries) {
      if (e.page != id) continue;
      if (!SE_CLASSIC_ENHANCE && enhance_entry(e)) continue;
      if (!select_game && e.page == "main" && e.id == "games") continue;  // one game's build
      if (const std::string_view folder = pack_row_folder(e.page, e.id);
          !folder.empty() && std::find(packs.begin(), packs.end(), folder) == packs.end())
        continue;  // the pack is not installed
      page.items.push_back(item_of(e));
    }
    // One game's own build: its root stays the game's own, and the folder is found or moved from
    // the end of OPTIONS (above its BACK) on the same page SELECT GAME opens (it lists that game
    // alone).
    if (!select_game && id == "options")
      for (const Entry& e : table.entries)
        if (e.page == "main" && e.id == "games") {
          Entry folder = e;
          folder.page = id;
          folder.text = table.modern_tree ? "Game Folder" : "GAME FOLDER";
          folder.hint = "Find the game's folder on this computer, or pick another.";
          const bool back = !page.items.empty() && page.items.back().kind == ItemKind::back;
          page.items.insert(page.items.end() - (back ? 1 : 0), item_of(folder));
        }
  }
  {
    // One page, or one a tab in the order the tabs first come, each led by every tab's row.
    // The modern menu's is one page, each set under its heading.
    const std::span<const Control> moves = controls_of(table);
    const std::vector<std::string_view> tabs = controls_tabs(moves);
    const auto move_row = [](const Control& c, size_t i) {
      ge::ui::Item it{.id = control_id(i), .text = std::string(c.text), .kind = ItemKind::choice};
      it.hint = "ENTER, then the key for it. BACKSPACE clears it; a third key replaces both.";
      it.choices = {"---"};
      it.advanced = c.advanced;
      it.words = c.command;  // a search finds the key by its command and its heading too
      add_word(it.words, c.tab);
      add_word(it.words, modern::old_names(c.command));
      return it;
    };
    if (table.modern_tree) {
      ge::ui::Page& page = m.add_page("controls", controls_title);
      for (size_t t = 0; t < tabs.size(); t++) {
        ge::ui::Item head{.id = "head" + std::to_string(t),
                          .text = std::string(tabs[t]),
                          .kind = ItemKind::label};
        head.advanced = true;  // unless one of its rows is simple
        for (const Control& c : moves)
          if (c.tab == tabs[t] && !c.advanced) head.advanced = false;
        page.items.push_back(std::move(head));
        for (size_t i = 0; i < moves.size(); i++)
          if (moves[i].tab == tabs[t]) page.items.push_back(move_row(moves[i], i));
      }
      for (const Entry& e : table.entries)
        if (e.page == "controls") page.items.push_back(item_of(e));
    }
    for (size_t t = 0; t < tabs.size() && !table.modern_tree; t++) {
      ge::ui::Page& page = m.add_page(controls_tab_page(tabs[t], t == 0), controls_title);
      if (tabs.size() > 1)
        for (size_t k = 0; k < tabs.size(); k++)
          page.items.push_back({.id = std::string(kTabPrefix) + controls_tab_page(tabs[k], k == 0),
                                .text = std::string(tabs[k]),
                                .hint = "Another set of the controls."});
      for (size_t i = 0; i < moves.size(); i++) {
        if (moves[i].tab == tabs[t]) page.items.push_back(move_row(moves[i], i));
      }
      for (const Entry& e : table.entries)  // the game's own rows under the moves, on every tab
        if (e.page == "controls") page.items.push_back(item_of(e));
      page.items.push_back({.id = "back", .text = "BACK", .kind = ItemKind::back});
    }
  }
  for (const auto& [id, title, modern] : kSlotPages) {
    ge::ui::Page& page = m.add_page(id, table.modern_tree ? modern : title);
    const bool load = std::string_view(id) == "load";
    int gaps = 0;
    for (const std::string_view name : slots_of(table, load)) {
      if (name.empty()) {
        page.items.push_back(
            {.id = "gap" + std::to_string(gaps++), .text = {}, .kind = ItemKind::label});
        continue;
      }
      ge::ui::Item it{.id = std::string(name), .text = std::string(table.empty_slot)};
      it.hint = load ? "Load this game." : "Save the game here.";
      page.items.push_back(std::move(it));
    }
    page.items.push_back(
        {.id = "back", .text = table.modern_tree ? "Back" : "BACK", .kind = ItemKind::back});
  }
  return m;
}

std::span<const std::string_view> slots_of(const MenuTable& table, bool load) {
  const std::span<const std::string_view> own = load ? table.load_slots : table.save_slots;
  return own;
}

std::vector<std::string> slot_names(const MenuTable& table) {
  std::vector<std::string> out;
  for (const bool load : {true, false}) {
    for (const std::string_view name : slots_of(table, load))
      if (!name.empty() && std::ranges::find(out, name) == out.end()) out.emplace_back(name);
  }
  return out;
}

namespace {}  // namespace

namespace detail::main_menu {

// The host page's EPISODE and LEVEL kept with its MAP row (episodes.hpp): `from` "map" sets the two
// from the map picked; "episode" starts the episode at its first level; both then set the map.
void tie_levels(ge::ui::Page& page, const Host& host, std::string_view from) {
  ge::ui::Item* ep = page.find("episode");
  ge::ui::Item* lv = page.find("level");
  ge::ui::Item* map = page.find("map");
  if (ep == nullptr || lv == nullptr || map == nullptr) return;
  const MenuTable& table = game_table(table_of(host));
  const std::vector<Episode> list =
      table.episodes != nullptr ? table.episodes(host.maps) : std::vector<Episode>{};
  if (list.empty() || map->disabled || map->choices.empty()) {
    ep->choices = lv->choices = {"NONE"};
    ep->choice = lv->choice = 0;
    ep->disabled = lv->disabled = true;
    return;
  }
  ep->disabled = lv->disabled = false;
  ep->choices.clear();
  for (const Episode& e : list) ep->choices.emplace_back(e.name);
  ep->choice = std::clamp(ep->choice, 0, static_cast<int>(list.size()) - 1);
  int e = ep->choice, l = lv->choice;
  if (from == "map") {
    if (level_of(list, map->choices[static_cast<size_t>(map->choice)], &e, &l)) ep->choice = e;
  } else if (from == "episode") {
    l = 0;
  }
  const Episode& shown = list[static_cast<size_t>(ep->choice)];
  lv->choices.clear();
  for (const Level& level : shown.levels) lv->choices.emplace_back(level.name);
  lv->choice = std::clamp(l, 0, static_cast<int>(lv->choices.size()) - 1);
  if (from == "map") return;
  const std::string_view want = shown.levels[static_cast<size_t>(lv->choice)].map;
  for (size_t i = 0; i < map->choices.size(); i++)
    if (map->choices[i] == want) map->choice = static_cast<int>(i);
}

// The host page's MAP row: the maps the game offers with the page's rows as they stand, the one
// picked kept when it is still among them.
void fill_maps(const ge::ui::Page& page, ge::ui::Item& it, const Host& host) {
  const auto offers = table_of(host).host_map;
  const std::string was =
      it.choices.empty() ? std::string() : it.choices[static_cast<size_t>(it.choice)];
  it.choices.clear();
  for (const std::string& map : host.maps)
    if (offers == nullptr || offers(host, map, page)) it.choices.push_back(map);
  if (it.choices.empty()) {
    it.choices.push_back("NONE");
    it.disabled = true;
  }
  it.choice = 0;
  for (size_t i = 0; i < it.choices.size(); i++)
    if (it.choices[i] == was) it.choice = static_cast<int>(i);
}

// The QUALITY row: the level the picture's settings make now (quality.hpp's `preset_level`), or
// CUSTOM after the levels when they make none.
void quality_row(const Entry& e, ge::ui::Item& it, const Host& host) {
  it.choices.clear();
  for (const Choice& c : e.choices) it.choices.emplace_back(c.text);
  if (host.console == nullptr || it.disabled) return;
  const std::string level =
      host.quality_auto
          ? "auto"
          : std::to_string(ge::console::preset_level(host.console->cvars(), quality_table()));
  const auto at = std::ranges::find(e.choices, std::string_view(level), &Choice::value);
  if (at != e.choices.end()) {
    it.choice = static_cast<int>(at - e.choices.begin());
    return;
  }
  // The shell's own row has no AUTO: the level it picked, as before.
  const int made = ge::console::preset_level(host.console->cvars(), quality_table());
  if (host.quality_auto && made >= 0 && static_cast<size_t>(made) < e.choices.size()) {
    it.choice = made;
    return;
  }
  it.choices.emplace_back(table_of(host).modern_tree ? "Custom" : "CUSTOM");
  it.choice = static_cast<int>(it.choices.size()) - 1;
}

// A setting typed in place on its page (a text row naming the setting it writes).
bool typed_setting(const Entry& e) {
  return e.kind == ItemKind::text && !e.needs.empty() &&
         (e.target == Target::client || e.target == Target::host);
}

// A typed setting's words written to it, when they differ from its value (the quotes the console
// would read as the line's own are left out).
void write_typed(const Entry& e, const ge::ui::Item& it, const Host& host,
                 ge::console::Console& con) {
  std::string v;
  for (char c : it.entry)
    if (c != '"') v += c;
  if (v != host_value(host, e.needs)) con.execute(std::string(e.needs) + " \"" + v + "\"");
}

// Every typed setting of `page` read again from its setting (the page just opened), or written
// (the page left).
void typed_rows(ge::ui::Menu& menu, std::string_view page, const Host& host, bool write) {
  ge::ui::Page* p = menu.page(page);
  if (p == nullptr) return;
  for (ge::ui::Item& it : p->items)
    if (const Entry* e = find_entry(page, it.id, table_of(host));
        e != nullptr && typed_setting(*e)) {
      if (!write)
        it.entry = host_value(host, e->needs);
      else if (host.console != nullptr && !it.disabled)
        write_typed(*e, it, host, *host.console);
    }
}

// A setting something else holds at one value (classic mode, a league's rules): its row is dimmed,
// since a press would change nothing.
bool held(const Entry& e, const Host& host) {
  if (e.target != Target::client || host.console == nullptr) return false;
  const ge::console::Cvar* c = host.console->cvars().find(cvar_of(e));
  return c != nullptr && c->lock != nullptr && c->lock->fixed;
}

// The row's marks: why it is held, and whether its settings are at other than their defaults.
void mark_row(const Entry& e, ge::ui::Item& it, const Host& host) {
  it.why.clear();
  it.changed = false;
  if (e.target != Target::client || host.console == nullptr) return;
  const ge::console::Cvars& cv = host.console->cvars();
  const auto of = [&cv](std::string_view name) -> const ge::console::Cvar* {
    if (const ge::console::Cvar* c = cv.find(name)) return c;
    const ge::console::Synonym* s = cv.synonym(name);
    return s != nullptr ? s->target : nullptr;
  };
  if (const ge::console::Cvar* c = of(cvar_of(e)); c != nullptr) {
    if (it.disabled && c->lock != nullptr && c->lock->fixed) it.why = held_word(*c->lock);
    it.changed = !c->is_default();
  }
  if (e.pairs)
    for (const Choice& choice : e.choices)
      for (const SettingPair& p : pairs_of(choice.value))
        if (const ge::console::Cvar* c = of(p.name); c != nullptr && !c->is_default())
          it.changed = true;
}

// The mouse pointer's row: the one the game was made with, then the game's pointers by their names,
// in the order of the row's values 0, 1, 2 ...; dimmed when the game offers none.
void pointer_row(ge::ui::Item& it, const Host& host) {
  const size_t offered = host.pointers != nullptr ? host.pointers->offered.size() : 0;
  if (offered == 0) it.disabled = true;
  if (it.choices.empty()) return;
  it.choices.resize(1);
  if (host.pointers != nullptr && host.pointers->drawn)
    it.choices[0] = table_of(host).modern_tree ? "Original" : "ORIGINAL";
  for (size_t i = 0; i < offered; i++) it.choices.push_back(host.pointers->offered[i].name);
  double x = 0;
  const int value =
      ge::console::parse_number(host_value(host, "m_pointer"), x) ? static_cast<int>(x) : 0;
  it.choice = std::clamp(value, 0, static_cast<int>(it.choices.size()) - 1);
}

// A plain setting's row: its value read into the switch, the choice or the slider.
void read_setting(const Entry& e, ge::ui::Item& it, const Host& host) {
  std::string v = host_value(host, cvar_of(e));
  if (const ge::console::Cvar* c =
          host.console != nullptr ? host.console->cvars().find(cvar_of(e)) : nullptr;
      c != nullptr && c->has_latched)
    v = c->latched;  // chosen already, and used from the next start on
  if (e.kind == ItemKind::toggle) {
    double x = 0;
    const bool number = ge::console::parse_number(v, x);
    const bool set =
        e.bit >= 0 ? number && (static_cast<long>(x) >> e.bit & 1) != 0 : number && x != 0;
    it.on = set != e.inverted;
  } else if (e.pairs) {
    const auto holds = [&host](const Choice& c) {
      return std::ranges::all_of(pairs_of(c.value), [&host](const SettingPair& p) {
        return !host_knows(host, p.name) ||
               same_value(host_value(host, p.name), p.value == "\"\"" ? "" : p.value);
      });
    };
    it.choices.resize(e.choices.size());
    for (size_t i = 0; i < e.choices.size(); i++) it.choices[i] = std::string(e.choices[i].text);
    const auto at = std::ranges::find_if(e.choices, holds);
    it.choice = static_cast<int>(at - e.choices.begin());
    if (at == e.choices.end()) it.choices.emplace_back("Custom");
  } else if (e.open) {
    it.choices.resize(e.choices.size());
    for (size_t i = 0; i < e.choices.size(); i++) it.choices[i] = std::string(e.choices[i].text);
    const auto at =
        std::ranges::find_if(e.choices, [&v](const Choice& c) { return same_value(v, c.value); });
    it.choice = static_cast<int>(at - e.choices.begin());
    if (at == e.choices.end()) it.choices.push_back(v.empty() ? std::string("Game") : v);
  } else if (e.kind == ItemKind::choice) {
    double x = 0;
    const std::string field =  // a choice of some bits of a number: those bits' value
        e.bit >= 0 && ge::console::parse_number(v, x)
            ? std::to_string(static_cast<long>(x) >> e.bit & bits_of(e))
            : v;
    for (size_t i = 0; i < e.choices.size(); i++)
      if (same_value(field, e.choices[i].value)) it.choice = static_cast<int>(i);
  } else if (e.kind == ItemKind::slider) {
    double x = 0;
    if (ge::console::parse_number(v, x)) {
      x = std::fmin(e.max, std::fmax(e.min, x));
      it.value = e.reversed ? std::round((e.max - x) / (e.max - e.min) * 100) : x * e.shows;
    }
  }
}

}  // namespace detail::main_menu

void read_settings(ge::ui::Menu& menu, const Host& host) {
  ge::ui::Page* page = menu.page(menu.top().id);
  if (page == nullptr) return;
  for (ge::ui::Item& it : page->items) {
    const Entry* e = find_entry(page->id, it.id, table_of(host));
    if (e == nullptr || e->target != Target::client || !e->bind.empty() || !e->modes_from.empty() ||
        (e->kind != ItemKind::toggle && e->kind != ItemKind::choice && e->kind != ItemKind::slider))
      continue;
    if (held(*e, host)) it.disabled = true;  // let go by a refresh, as the game's own dimming is
    mark_row(*e, it, host);
    if (e->id == quality_table().name)
      quality_row(*e, it, host);
    else if (shown(*e, host) &&  // choices the game's table filled in are the table's to set
             (e->kind != ItemKind::choice || e->pairs || e->open ||
              it.choices.size() == e->choices.size()))
      read_setting(*e, it, host);
  }
  if (page->focus >= 0 && !page->items[static_cast<size_t>(page->focus)].stop()) menu.move_focus(0);
}

void read_typed(ge::ui::Menu& menu, std::string_view page, const Host& host) {
  typed_rows(menu, page, host, false);
}

void refresh(ge::ui::Menu& menu, const Host& host, bool hide_back) {
  for (const PageTitle& p : table_of(host).pages) {
    const std::string_view id = p.id;
    ge::ui::Page* page = menu.page(id);
    if (page == nullptr) continue;
    for (ge::ui::Item& it : page->items) {
      const Entry* e = find_entry(id, it.id, table_of(host));
      if (e == nullptr) continue;
      if (e->kind == ItemKind::back) {
        // A question's NO and the in-game page's RESUME are rows of every look.
        it.disabled = hide_back && e->page != "quit" && e->page != "newgame" &&
                      !(table_of(host).modern_tree &&
                        (e->page == table_of(host).in_level || e->page == "reset"));
        continue;
      }
      if (e->kind == ItemKind::label) continue;
      it.disabled = !shown(*e, host) || held(*e, host);
      mark_row(*e, it, host);
      // A config run mid-match would change the match's own settings: not offered in a level.
      if (config_page(e->opens) && host.in_level) it.disabled = true;
      if (!e->bind.empty()) {
        it.disabled = it.disabled || host.console == nullptr ||
                      !host_knows(host, e->bind.substr(0, e->bind.find(' ')));
        it.choices = {host.console != nullptr ? keys_or(bound_keys(*host.console, e->bind))
                                              : std::string("???")};
        it.choice = 0;
        continue;
      }
      if (e->page == "setup" && (e->id == "model" || e->id == "figskin")) {
        figure_row(*e, it, host);
        continue;
      }
      if (e->page == "setup" && e->id == "qwskin") {
        skin_row(it, host);
        continue;
      }
      if (e->page == "setup" && e->id == "figweapon") {  // the choice kept across refreshes
        const int was = it.choice;
        it.choices.clear();
        for (const std::string_view w : figure_weapons(game_table(table_of(host)).own_figures))
          it.choices.emplace_back(w);
        it.choice = std::clamp(was, 0, static_cast<int>(it.choices.size()) - 1);
        continue;
      }
      if (e->needs == "m_pointer") {
        pointer_row(it, host);
        continue;
      }
      if (e->page == "host" && e->id == "teamplay") {  // Dissolution's games with its maps
        const size_t n = teamplay_choices(host.maps);
        it.choices.resize(n);
        for (size_t i = 0; i < n; i++) it.choices[i] = std::string(e->choices[i].text);
        if (it.choice >= static_cast<int>(n)) it.choice = 0;
        if (it.disabled) continue;
        const std::string v = host_value(host, cvar_of(*e));
        for (size_t i = 0; i < n; i++)
          if (same_value(v, e->choices[i].value)) it.choice = static_cast<int>(i);
        continue;
      }
      if (e->page == "host" && (e->id == "episode" || e->id == "level")) {
        it.choices.clear();  // filled from the map row's choice once it is known (below)
        continue;
      }
      if (e->page == "host" && e->id == "map") {
        fill_maps(*page, it, host);
        continue;
      }
      if (!e->modes_from.empty()) {  // windowed, then the full-screen modes the list offers
        it.choices.clear();
        for (const Choice& c : e->choices) it.choices.emplace_back(c.text);
        const std::string list = host_value(host, e->modes_from);
        for (size_t at = 0; at < list.size();) {
          const size_t end = std::min(list.find(' ', at), list.size());
          if (end > at) it.choices.push_back(list.substr(at, end - at));
          at = end + 1;
        }
        double x = 0;
        const int n =
            ge::console::parse_number(host_value(host, cvar_of(*e)), x) ? static_cast<int>(x) : 0;
        it.choice = n >= 0 && static_cast<size_t>(n) < it.choices.size() ? n : 0;
        continue;
      }
      if (typed_setting(*e)) {  // left as typed while its page is up: written on leaving
        if (menu.stack().empty() || menu.stack().back() != id)
          it.entry = host_value(host, e->needs);
        continue;
      }
      if (e->field || e->id == "name" || e->id == "hostname" ||
          e->page == "addresses") {  // a text cvar
        std::string name = host_value(host, e->needs);
        if (e->id == "sv_password" && !name.empty()) name = "SET";  // never shown on the screen
        // A server's name, which a player may type as long as he likes, is cut to the classic
        // look's label column (18 glyphs); the rest is in the console.
        const bool named = e->target == Target::host || e->id == "hostname";
        if (const size_t room = kFieldLabel - std::min(kFieldLabel, e->text.size() + 2);
            named && name.size() > room)
          name = room > 2 ? name.substr(0, room - 2) + ".." : std::string();
        it.text = name.empty() ? std::string(e->text) : std::string(e->text) + "  " + name;
        continue;
      }
      if (e->id == quality_table().name) {
        quality_row(*e, it, host);
        continue;
      }
      if (e->target == Target::none || !shown(*e, host)) continue;
      read_setting(*e, it, host);
    }
    if (id == "host") tie_levels(*page, host, "map");
    if (const auto fill = table_of(host).fill) {
      host.reading = true;
      fill(host, *page);
      host.reading = false;
    }
    if (page->focus >= 0 && !page->items[static_cast<size_t>(page->focus)].stop())
      page->focus = -1;  // the menu moves it to the first stop
  }
  const std::vector<std::string_view> tabs = controls_tabs(controls_of(table_of(host)));
  const size_t sets = table_of(host).modern_tree ? 1 : tabs.size();
  for (size_t t = 0; t < sets; t++) {
    ge::ui::Page* page = menu.page(controls_tab_page(tabs[t], t == 0));
    if (page == nullptr) continue;
    for (ge::ui::Item& it : page->items) {
      if (it.kind == ItemKind::back) {
        it.disabled = hide_back;
        continue;
      }
      const Control* c = control_of(it.id, controls_of(table_of(host)));
      if (c == nullptr) continue;
      // The command's first word (`impulse` of `impulse 10`) is what the console must know.
      it.disabled =
          host.console == nullptr || !host_knows(host, c->command.substr(0, c->command.find(' ')));
      it.choices = {host.console != nullptr
                        ? ge::ui::keys_label(bound_keys(*host.console, c->command))
                        : std::string("---")};
      it.choice = 0;
    }
    if (page->focus >= 0 && !page->items[static_cast<size_t>(page->focus)].stop()) page->focus = -1;
  }
  const std::vector<std::string> names = slot_names(table_of(host));
  const size_t chars = table_of(host).slot_chars != 0 ? table_of(host).slot_chars : kSlotChars;
  for (const auto& [id, title, modern] : kSlotPages) {
    ge::ui::Page* page = menu.page(id);
    if (page == nullptr) continue;
    const bool load = std::string_view(id) == "load";
    const bool known = host_knows(host, id);
    for (ge::ui::Item& it : page->items) {
      if (it.kind == ItemKind::back) {
        it.disabled = hide_back;
        continue;
      }
      if (it.kind == ItemKind::label) continue;
      const auto at = std::ranges::find(names, it.id);
      const size_t i = static_cast<size_t>(at - names.begin());
      const std::string line = i < host.saves.size() ? host.saves[i] : std::string();
      it.text = line.empty() ? std::string(table_of(host).empty_slot)
                             : slot_text(line, !hide_back ? kSlotCharsModern : chars);
      it.disabled = !known || (load && line.empty());
    }
    if (page->focus >= 0 && !page->items[static_cast<size_t>(page->focus)].stop()) page->focus = -1;
  }
}

}  // namespace shooters_edge::menu
