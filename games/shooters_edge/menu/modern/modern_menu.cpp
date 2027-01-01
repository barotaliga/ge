// THE MODERN MENU put together (modern_menu.hpp).
//
// ge:summary Builds the modern menu's table for a game and runs its search and reset pages
// ge:keywords modern-menu menu_modern build-tree keep-pages rename foot-rows search reset
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/modern/modern_menu.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "console/console.hpp"
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/films_page.hpp"
#include "shooters_edge/menu/main_menu_internal.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"
#include "ui/menu_search.hpp"

namespace shooters_edge::menu::modern {

namespace {

constexpr PageTitle kPages[] = {
    {"main", ""},
    {"game", ""},
    {"single", "Single Player"},
    {"multi", "Multiplayer"},
    {"ranked", "Ranked"},
    {"options", "Settings"},
    {"setup", "Player"},
    {"video", "Video"},
    {"graphics", "Graphics"},
    {"effects", "Effects"},
    {"audio", "Audio"},
    {"mouse", "Controls"},
    {"controls", "Keys"},
    {"play", "Game"},
    {"hud", "HUD"},
    {"crosshair", "Crosshair"},
    {"online", "Online"},
    {"remix", "Remix"},
    {"configs", "Configs"},
    {kLoadConfigPage, "Load Config"},
    {kSaveConfigPage, "Save Config"},
    {kSearchPage, "Search"},
    {kResetPage, "Reset"},
    {"quit", ""},
    {"server", "Server"},
    {"stream", "Streaming"},
    {"films", "Films"},
    {"film", "Film"},
};

// The pages with the foot under them.
constexpr std::string_view kSettingsPages[] = {
    "options",  "setup", "video", "graphics",  "effects", "audio", "mouse",
    "controls", "play",  "hud",   "crosshair", "online",  "remix"};

constexpr Choice kShown[] = {{"Simple", "0"}, {"Advanced", "1"}};

// A row of the game's own pages by its new name, where the shared names have one.
struct Renamed {
  std::string_view page, id, text;
};
constexpr Renamed kRenamed[] = {
    {"host", "maxclients", "Players"}, {"host", "deathmatch", "Mode"},
    {"host", "g_gametype", "Mode"},    {"host", "teamplay", "Teams"},
    {"host", "skill", "Difficulty"},   {"host", "cl_bots", "Bots"},
    {"host", "sv_hostname", "Name"},   {"host", "sv_pure", "Pure"},
    {"host", "sv_public", "Visible"},  {"host", "server", "Run As"},
    {"host", "stop", "Stop"},          {"host", "map", "Map"},
};
constexpr std::string_view kHostAdvanced[] = {"sv_lobby", "sv_pure", "server"};

std::span<const Choice> none() { return {}; }

}  // namespace

std::string title_words(std::string_view text) {
  const auto upper = [](char c) { return c >= 'A' && c <= 'Z'; };
  const auto lower = [](char c) { return c >= 'a' && c <= 'z'; };
  if (std::ranges::any_of(text, upper) && std::ranges::any_of(text, lower))
    return std::string(text);
  constexpr std::string_view kKept[] = {"LAN", "FPS", "HUD", "HDR", "BFG", "BFG10K", "CTF",
                                        "II",  "III", "TV",  "FFA", "CD",  "FOV"};
  constexpr std::string_view kSmall[] = {"a",  "an", "and", "by",  "for", "in",
                                         "of", "on", "or",  "the", "to",  "with"};
  std::string out;
  size_t at = 0;
  while (at < text.size()) {
    if (!upper(text[at]) && !lower(text[at]) &&
        !std::isdigit(static_cast<unsigned char>(text[at]))) {
      out += text[at++];
      continue;
    }
    size_t end = at;
    while (end < text.size() && (upper(text[end]) || lower(text[end]) || text[end] == '\'' ||
                                 std::isdigit(static_cast<unsigned char>(text[end]))))
      end++;
    std::string big, small;
    for (const char c : text.substr(at, end - at)) {
      big += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
      small += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (std::ranges::find(kKept, big) != std::end(kKept)) {
      out += big;
    } else {
      if (at == 0 || std::ranges::find(kSmall, small) == std::end(kSmall)) small[0] = big[0];
      out += small;
    }
    at = end;
  }
  return out;
}

std::string_view ModernMenu::keep(std::string text) { return words_.emplace_back(std::move(text)); }

std::span<const Choice> ModernMenu::titled(std::span<const Choice> choices) {
  if (choices.empty()) return none();
  std::vector<Choice>& out = choices_.emplace_back(choices.begin(), choices.end());
  for (Choice& c : out) c.text = keep(title_words(c.text));
  return out;
}

Entry ModernMenu::restyled(Entry e) {
  const auto named = std::ranges::find_if(
      kRenamed, [&e](const Renamed& r) { return r.page == e.page && r.id == e.id; });
  e.text = named != std::end(kRenamed) ? named->text : keep(title_words(e.text));
  e.choices = titled(e.choices);
  if (!e.starts.empty() && e.kind == ItemKind::choice) e.starts = keep(title_words(e.starts));
  if (e.page == "host" && std::ranges::find(kHostAdvanced, e.id) != std::end(kHostAdvanced))
    e.advanced = true;
  return e;
}

void ModernMenu::clear() {
  built_ = false;
  pages_.clear();
  entries_.clear();
  keys_.clear();
  words_.clear();
  choices_.clear();
  asked_.clear();
  searched_ = "\n";
  hits_.clear();
}

bool ModernMenu::stale(const Known& known) const {
  return built_ && known != nullptr && std::ranges::any_of(asked_, [&known](const auto& a) {
           return known(a.first) != a.second;
         });
}

const MenuTable* ModernMenu::build(const MenuTable& game, const Known& known) {
  clear();
  if (game_table(game).modern == nullptr) return nullptr;
  const ModernParts& parts = *game_table(game).modern;
  const auto knows = [&](std::string_view name) {
    if (name.empty() || known == nullptr) return true;
    const auto was = std::ranges::find(asked_, name, &std::pair<std::string_view, bool>::first);
    return was != asked_.end() ? was->second : asked_.emplace_back(name, known(name)).second;
  };
  const auto kept = [&parts](std::string_view page) {
    return std::ranges::find(parts.keep, page, &PageTitle::id) != parts.keep.end();
  };

  // The pages: the shared ones in their order, a kept one's title where both have it, then the
  // game's own.
  for (const PageTitle& p : kPages) {
    const auto own = std::ranges::find(parts.keep, p.id, &PageTitle::id);
    pages_.push_back(own != parts.keep.end() ? *own : p);
  }
  for (const PageTitle& p : parts.keep)
    if (std::ranges::find(pages_, p.id, &PageTitle::id) == pages_.end()) pages_.push_back(p);

  const auto without = [&parts](const Entry& e) {
    return std::ranges::any_of(parts.without, [&e](std::string_view w) {
      return w.size() == e.page.size() + 1 + e.id.size() && w.starts_with(e.page) &&
             w[e.page.size()] == '/' && w.ends_with(e.id);
    });
  };

  // The shared rows but the ones the game does without, its own in their places.
  std::vector<Entry> rows;
  for (const std::span<const Entry> table : {root_rows(), player_rows(), video_rows(), audio_rows(),
                                             game_rows(), hud_rows(), remix_rows()})
    for (const Entry& e : table) {
      if (kept(e.page)) continue;
      if (!without(e)) rows.push_back(e);
    }
  for (const ModernRow& own : parts.rows) {
    const auto same = [&own](std::string_view id) {
      return [&own, id](const Entry& e) { return e.page == own.entry.page && e.id == id; };
    };
    if (const auto at = std::ranges::find_if(rows, same(own.entry.id)); at != rows.end()) {
      *at = own.entry;
      continue;
    }
    auto at = std::ranges::find_if(rows, same(own.after));
    if (at == rows.end()) {  // at the page's end, before the way back
      at = std::ranges::find_if(rows, [&own](const Entry& e) {
        return e.page == own.entry.page && e.kind == ItemKind::back;
      });
      if (at == rows.end() || own.entry.page == "game") {
        rows.push_back(own.entry);
        continue;
      }
      rows.insert(at, own.entry);
      continue;
    }
    rows.insert(at + 1, own.entry);
  }
  for (const Entry& e : game_table(game).entries)
    if (kept(e.page)) rows.push_back(restyled(e));

  // Configs, and the foot of the settings pages.
  rows.push_back(
      door("configs", "load", "Load", kLoadConfigPage, "Run a file of settings and keys."));
  rows.push_back(door("configs", "save", "Save As", kSaveConfigPage,
                      "Write your settings and keys to a file."));
  rows.push_back(leave("configs"));
  if (!kept(kLoadConfigPage))
    for (const Entry& e : config_entries()) rows.push_back(restyled(e));
  for (const Entry& e : films_entries()) rows.push_back(restyled(e));
  for (const std::string_view page : kSettingsPages) {
    if (kept(page)) continue;
    rows.push_back(
        door(page, "search", "Search", kSearchPage, "Find any setting by a few letters."));
    rows.push_back(pick(page, "menu_advanced", "Settings Shown", kShown,
                        "Simple: the ones most players change. Advanced: all of them."));
    if (page == "options")
      rows.push_back(door(page, "configs", "Configs", "configs", "Keep your settings in a file."));
    rows.push_back(
        door(page, kResetPage, "Reset", kResetPage, "Back to the settings the game came with."));
    rows.push_back(leave(page));
  }

  // Search: the words, and the results under them (`refresh`).
  rows.push_back({.page = kSearchPage,
                  .id = "find",
                  .text = "Find",
                  .kind = ItemKind::text,
                  .hint = "Type a few letters of what you look for."});
  rows.push_back(leave(kSearchPage));
  rows.push_back(heading(kResetPage, "ask", "Which settings go back?"));
  rows.push_back({.page = kResetPage,
                  .id = "page",
                  .text = "This Page",
                  .hint = "The page you came from, and nothing else."});
  rows.push_back(
      {.page = kResetPage, .id = "all", .text = "Everything", .hint = "Every page and every key."});
  rows.push_back(leave(kResetPage, "No"));

  for (const Entry& e : rows)
    if (!without(e) && (e.target == Target::server || knows(e.needs)) &&
        (e.opens.empty() || std::ranges::find(pages_, e.opens, &PageTitle::id) != pages_.end() ||
         e.opens == "load" || e.opens == "save" || e.opens == "controls"))
      entries_.push_back(e);
  // A heading with nothing left under it goes.
  for (size_t i = 0; i < entries_.size();) {
    const bool bare = entries_[i].kind == ItemKind::label && entries_[i].id.starts_with("head_") &&
                      (i + 1 == entries_.size() || entries_[i + 1].page != entries_[i].page ||
                       entries_[i + 1].id.starts_with("head_") || entries_[i + 1].id == "search");
    if (bare)
      entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
    else
      i++;
  }

  // The keys: under each heading the shared ones the game does not do without, then the game's. A
  // heading only the game has comes last.
  const std::span<const std::string_view> ours = key_headings();
  std::vector<std::string_view> tabs(ours.begin(), ours.end());
  for (const Control& c : parts.keys)
    if (std::ranges::find(tabs, c.tab) == tabs.end()) tabs.push_back(c.tab);
  const auto keyless = [&parts](std::string_view command) {
    return std::ranges::any_of(parts.without, [command](std::string_view w) {
      return w.starts_with("keys/") && w.substr(5) == command;
    });
  };
  for (const std::string_view tab : tabs) {
    for (const Control& c : shared_keys())
      if (c.tab == tab && knows(c.command.substr(0, c.command.find(' '))) && !keyless(c.command) &&
          std::ranges::find(parts.keys, c.command, &Control::command) == parts.keys.end())
        keys_.push_back(c);  // else the game names this key itself
    for (const Control& c : parts.keys)
      if (c.tab == tab && knows(c.command.substr(0, c.command.find(' ')))) keys_.push_back(c);
  }

  table_ = game;
  table_.pages = pages_;
  table_.entries = entries_;
  table_.in_level = "game";
  table_.script = {};
  table_.over = &game_table(game);
  table_.controls = keys_;
  table_.modern_tree = true;
  built_ = true;
  return &table_;
}

std::vector<ge::ui::MenuHit> find_rows(const ge::ui::Menu& menu, std::string_view text) {
  std::string typed;
  for (const char c : text) typed += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  while (typed.ends_with(' ')) typed.pop_back();
  const auto whole = [&](const ge::ui::MenuHit& hit) {
    const ge::ui::Item& row = *menu.page(hit.page)->find(hit.item);
    std::string words = " " + row.text + " | " + row.words + " ";
    for (char& c : words) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return words.starts_with(" " + typed + " |") ||
           words.find(" " + typed + " ", words.find(" | ")) != std::string::npos;
  };
  std::vector<ge::ui::MenuHit> hits = ge::ui::search_menu(menu, text, 200);
  // The foot is on every page: its rows count once, as the Settings page's.
  std::erase_if(hits, [](const ge::ui::MenuHit& hit) {
    return hit.item == kSearchPage ||
           (hit.page != "options" && (hit.item == kResetPage || hit.item == "menu_advanced"));
  });
  std::ranges::stable_partition(hits, whole);
  if (hits.size() > kMostHits) hits.resize(kMostHits);
  return hits;
}

void ModernMenu::name_rows(ge::ui::Menu& menu, const ge::console::Cvars& cvars) {
  const std::vector<ge::console::Synonym>& synonyms = cvars.synonyms();
  for (const Entry& e : entries_) {
    ge::ui::Page* page = menu.page(e.page);
    ge::ui::Item* row = page != nullptr ? page->find(e.id) : nullptr;
    if (row == nullptr) continue;
    for (const std::string_view setting : detail::main_menu::settings_of(e)) {
      const ge::console::Cvar* ours = cvars.find(setting);
      if (ours == nullptr) continue;
      for (const ge::console::Synonym& s : synonyms)
        if (s.target == ours ||
            std::ranges::any_of(s.parts, [ours](const auto& part) { return part.target == ours; }))
          detail::main_menu::add_word(row->words, s.name);
    }
  }
}

void ModernMenu::refresh(ge::ui::Menu& menu, const ge::console::Console* console) {
  if (!built_ || menu.top().id != kSearchPage) return;
  ge::ui::Page& page = menu.top();
  page.searched = false;
  if (ge::ui::Page* reset = menu.page(kResetPage)) reset->searched = false;
  const ge::ui::Item* find = page.find("find");
  if (find == nullptr || find->entry == searched_) return;
  if (console != nullptr) name_rows(menu, console->cvars());
  searched_ = find->entry;
  std::erase_if(page.items, [](const ge::ui::Item& it) { return it.id.starts_with("hit"); });
  hits_.clear();
  auto at = std::ranges::find(page.items, std::string("find"), &ge::ui::Item::id) + 1;
  for (const ge::ui::MenuHit& hit : find_rows(menu, searched_)) {
    const ge::ui::Page* where = menu.page(hit.page);
    const ge::ui::Item* row = where != nullptr ? where->find(hit.item) : nullptr;
    if (row == nullptr) continue;
    ge::ui::Item it{.id = "hit" + std::to_string(hits_.size()), .text = row->text};
    if (!where->title.empty()) {  // the page it is on in the values' column; pressed, it opens
      it.kind = ItemKind::choice;
      it.choices = {where->title};
    }
    it.hint = hit.path;
    hits_.emplace_back(hit.page, hit.item);
    at = page.items.insert(at, std::move(it)) + 1;
  }
  if (hits_.empty() && !searched_.empty())
    page.items.insert(at, {.id = "hits", .text = "Nothing found", .kind = ItemKind::label});
}

bool ModernMenu::event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, Host& host) {
  using ge::ui::EventKind;
  if (!built_ || (e.kind != EventKind::activated && e.kind != EventKind::changed)) return false;
  if (e.page == kSearchPage && e.item.starts_with("hit")) {
    const auto n = static_cast<size_t>(std::atoi(e.item.c_str() + 3));
    if (n < hits_.size()) {
      const auto [page, item] = hits_[n];
      menu.show_row(page, item);
    }
    return true;
  }
  if (e.kind != EventKind::activated) return false;
  if (e.page != kResetPage || (e.item != "page" && e.item != "all")) return false;
  const std::vector<std::string>& up = menu.stack();
  const std::string under = up.size() > 1 ? up[up.size() - 2] : std::string();
  if (e.item == "all" || under == "options")
    reset_defaults(host);
  else
    reset_page(host, under);
  menu.close();
  return true;
}

}  // namespace shooters_edge::menu::modern
