// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later): the menus' words and the setting
// each row writes.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake III Arena's main menu (`q3_menu`, q3_pages.hpp): its own pages and rows in the game's
// words, laid over the pages Shooter's Edge shares with Quake (the match a player hosts, the
// picture, classic remix, the questions). A page defined here replaces Quake's page of the same id.
//
// - The root holds the game's rows after SELECT GAME: single player, multiplayer, setup, demos,
//   cinematics, mods and exit.
// - SINGLE PLAYER opens CHOOSE LEVEL: the arenas the packs' lists made for one player, in their
//   tiers of four (training first, the final last), the tier's pictures beside the rows, the
//   score the arena is played to and who waits there; FIGHT starts the arena to that score, and
//   SKIRMISH opens the hosting page for a match by the player's own rules. A tier past the first
//   arena not yet won is shut (ACCESS DENIED); RESET asks, then starts the ladder over.
// - SETUP opens the player's page (name, handicap, the figure and its skin picked from the files),
// the controls (the keys, then the
//   mouse's rows), SYSTEM, and the game options: one row a setting, some inverted ("high quality
//   sky" is the fast sky switched off).
// - SYSTEM SETUP is four pages, GRAPHICS (the shared picture page with the video mode by the
//   game's own numbers, the walls' detail and their filter before it), DISPLAY (brightness and
//   the view's size), SOUND and NETWORK (the data rate), each reached from the others by its tab
//   row (`tab:<page>`, opened in place of the page up; the look puts them at the left).
// - ESCAPE in an arena opens the in-game page `game` (`MenuTable::in_level`): start (the side
//   joined), bots added and removed, setup, the server's settings, the arena restarted or left.
// - ADD BOTS picks a bot by name from the packs' bot lists, its skill in the game's five words and
//   its side in a team game; ACCEPT adds it and the page stays for the next. The bot joins the
//   server this machine started (`hostline`): a window plays its own matches on that server.
// - REMOVE BOTS picks a bot of the match joined by name; DELETE sends it away (`kickbot`). TEAM
//   ORDERS picks Everyone or a bot of the player's side, then an order of the game type, said in
//   team chat (`teamorder`). Both read the match as the game's screen keeps it (q3_roster.hpp).
// - GAME SERVER (the hosting page) asks the game type in the game's four (free for all,
//   tournament, team deathmatch, capture the flag) in place of Quake's rows for deathmatch or
//   cooperative, teamplay and the monsters' skill.
//   The MAP row offers the maps the packs' arena lists say were made for the game type picked
//   (q3_arenas.hpp), and the look shows their pictures beside the rows. BOTS opens the match's
//   bots: their skill in the game's five words and the eleven places beside the player's, each
//   open, shut or a bot by name (the arena's own at first; a team game's sides by halves). START
//   hands the server `sv_mapstart`, the lines that seat them once the map is up.
// - MULTIPLAYER has SPECIFY beside the browser: the page a server's address and port are typed
//   on, and FIGHT, which joins it.
// - Every row whose setting or command the game does not have yet is dimmed by its `needs`, so
//   it lights up the day that name is registered.
//
// ge:summary Quake III Arena's main menu table: root, setup, game options, in-game and team pages
// ge:keywords q3-menu quake-iii-arena menu pages setup game-options in-game-page team-page
// ge:keywords hosting-page game-type g_gametype handicap crosshair simple-items marks brass
// ge:keywords dynamic-lights fast-sky bots restart specify-server address port connect
// ge:keywords choose-level single-player tiers training final fight skirmish add-bots bot-skill
// ge:keywords remove-bots team-orders kickbot teamorder host-bots player-slots sv_mapstart
// ge:keywords system-setup tabs graphics display network r_mode r_picmip r_texturemode r_gamma
// ge:keywords cg_viewsize rate data-rate brightness screen-size
// ge:skill ui console
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include "shooters_edge/games/q3/menu/q3_pages.hpp"

#include "shooters_edge/games/q3/menu/q3_pages_internal.hpp"

namespace shooters_edge::menu {

using namespace detail::q3_pages;

namespace detail::q3_pages {

// SKIRMISH opens GAME SERVER for a match against bots in this window, as the single-player menu's
// own does: the rows only a server for others needs (its size, lobby, name, password, program)
// are set aside, and put back in their places when MULTIPLAYER opens the page to host for others.
// A menu built afresh holds them all again, so a stash is kept only while its rows are away.
void host_for_others(ge::ui::Menu& menu, bool others) {
  static constexpr std::string_view kServerOnly[] = {"maxclients",  "sv_lobby", "sv_hostname",
                                                     "sv_password", "server",   "stop"};
  static std::vector<std::pair<size_t, ge::ui::Item>> aside;
  ge::ui::Page* page = menu.page("host");
  if (page == nullptr) return;
  const auto server_only = [](const ge::ui::Item& it) {
    return std::find(std::begin(kServerOnly), std::end(kServerOnly), it.id) !=
           std::end(kServerOnly);
  };
  auto& items = page->items;
  if (others) {
    for (auto& [at, it] : aside)
      if (page->find(it.id) == nullptr)
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(std::min(at, items.size())),
                     std::move(it));
    aside.clear();
  } else if (std::any_of(items.begin(), items.end(), server_only)) {
    aside.clear();
    for (size_t i = 0; i < items.size();) {
      if (!server_only(items[i])) {
        ++i;
        continue;
      }
      aside.emplace_back(i + aside.size(), std::move(items[i]));
      items.erase(items.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
  page->focus = -1;
}

// GAME SERVER's first step opened: the four maps that hold the one the hosting page picked.
void show_host_maps(const Host& host, ge::ui::Menu& menu) {
  if (ge::ui::Page* page = menu.page("host")) fill_host(host, *page);
  Q3HostMapsShown& shown = q3_host_maps_shown();
  shown.first = std::max(0, shown.picked) / 4 * 4;
  if (ge::ui::Page* page = menu.page("hostmap")) {
    fill_host_maps(*page);
    page->focus = -1;
  }
}

// GAME SERVER's first step: its rows set the hosting page's (`changed` there, so the maps are
// offered again for a new game type), and the arrows turn the maps four at a time.
bool act_host_maps(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e) {
  ge::ui::Page* page = menu.page("hostmap");
  ge::ui::Page* rows = menu.page("host");
  if (page == nullptr || rows == nullptr) return false;
  Q3HostMapsShown& shown = q3_host_maps_shown();
  Host h = host;
  const auto set_row = [&](std::string_view id, int choice) {
    ge::ui::Item* it = rows->find(id);
    if (it == nullptr || it->choices.empty()) return;
    it->choice = std::clamp(choice, 0, static_cast<int>(it->choices.size()) - 1);
    apply_event({.kind = ge::ui::EventKind::changed, .page = "host", .item = std::string(id)}, menu,
                h);
    fill_host(host, *rows);
  };
  if (e.kind == ge::ui::EventKind::changed && e.item == "gametype") {
    if (const ge::ui::Item* type = page->find("gametype")) set_row("g_gametype", type->choice);
    shown.first = std::max(0, shown.picked) / 4 * 4;
  } else if (e.kind == ge::ui::EventKind::activated && e.item.starts_with("pic")) {
    set_row("map", shown.first + ge::gen3::read_int(e.item.substr(3)) - 1);
  } else if (e.kind == ge::ui::EventKind::activated && (e.item == "prev" || e.item == "next")) {
    shown.first += e.item == "next" ? 4 : -4;
  } else {
    return false;
  }
  fill_host_maps(*page);
  return true;
}

// SELECT BOT's rows, kept by this game: opened from a place of GAME SERVER (its bot picked, the
// others' bots marked seated, the page of heads that holds it shown); a head picked; the arrows;
// ACCEPT puts the bot in the place and goes back.
bool act_q3(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e) {
  if (q3_act_model_page(host, menu, e)) return true;
  if (e.page == "hostmap") return act_host_maps(host, menu, e);
  if (e.kind != ge::ui::EventKind::activated) return false;
  if ((e.page == "single" && e.item == "skirmish") || (e.page == "multi" && e.item == "host")) {
    host_for_others(menu, e.page == "multi");
    show_host_maps(host, menu);
  }
  if (e.page == "single" && (e.item == "prev" || e.item == "next" || e.item.starts_with("arena"))) {
    ge::ui::Page* page = menu.page("single");
    ge::ui::Item* tier = page != nullptr ? page->find("tier") : nullptr;
    ge::ui::Item* map = page != nullptr ? page->find("map") : nullptr;
    if (tier == nullptr || map == nullptr) return true;
    if (e.item == "prev" || e.item == "next") {  // the tier beside, the arrows stop at the ends
      const int last = std::max(0, static_cast<int>(tier->choices.size()) - 1);
      tier->choice = std::clamp(tier->choice + (e.item == "next" ? 1 : -1), 0, last);
      map->choice = 0;
    } else {
      map->choice = std::max(0, ge::gen3::read_int(e.item.substr(5)) - 1);
    }
    fill_levels(host, *page);
    return true;
  }
  SelectBot& at = select_bot();
  Q3BotsShown& shown = q3_bots_shown();
  const auto bot_in = [](const ge::ui::Item& it) {
    return it.choice >= 2 && static_cast<size_t>(it.choice) < it.choices.size()
               ? it.choices[static_cast<size_t>(it.choice)]
               : std::string();
  };
  if (e.page == "host" && e.item.starts_with("slot")) {
    const ge::ui::Page* bots = menu.page("host");
    if (bots == nullptr) return false;
    at.slot = e.item;
    shown.picked.clear();
    shown.seated.clear();
    for (const ge::ui::Item& it : bots->items) {
      if (!it.id.starts_with("slot")) continue;
      if (it.id == e.item)
        shown.picked = bot_in(it);
      else if (std::string who = bot_in(it); !who.empty())
        shown.seated.push_back(std::move(who));
    }
    const std::vector<std::string> names = bot_names(host);
    const auto found = std::find(names.begin(), names.end(), shown.picked);
    at.first = found == names.end()
                   ? 0
                   : static_cast<size_t>(found - names.begin()) / kHeadsShown * kHeadsShown;
    return true;
  }
  if (e.page != "selectbot") return false;
  ge::ui::Page* page = menu.page("selectbot");
  if (page == nullptr) return false;
  if (e.item.starts_with("pick")) {
    if (const ge::ui::Item* it = page->find(e.item)) shown.picked = it->text;
  } else if (e.item == "prev") {
    at.first -= std::min(at.first, kHeadsShown);
  } else if (e.item == "next") {
    at.first += kHeadsShown;
  } else if (e.item == "accept") {
    if (ge::ui::Page* bots = menu.page("host"))
      if (ge::ui::Item* slot = bots->find(at.slot))
        for (size_t i = 2; i < slot->choices.size(); i++)
          if (same_letters(slot->choices[i], shown.picked)) slot->choice = static_cast<int>(i);
    menu.close();
    return true;
  } else {
    return false;
  }
  fill_select_bot(host, *page);
  return true;
}

void fill_pages(const Host& host, ge::ui::Page& page) {
  fill_main(host, page);
  fill_cinematics(host, page);
  fill_levels(host, page);
  fill_skill(host, page);
  fill_add_bots(host, page);
  fill_remove_bots(page);
  fill_orders(page);
  fill_in_game(page);
  fill_team(host, page);
  fill_host(host, page);
  fill_host_maps(page);
  fill_host_bots(host, page, host_picked());
  fill_select_bot(host, page);
  q3_fill_model_page(host, page);
}

// GAME SERVER offers a map for the game type its row shows when the packs' arena lists say the
// map was made for it; a map no list names is a free for all's. With no list at all (no files,
// or packs that carry none) every map is offered.
bool host_offers(const Host& host, std::string_view map, const ge::ui::Page& page) {
  const std::vector<Q3Arena>& arenas = arenas_of(host);
  if (arenas.empty()) return true;
  const int game = host_game(page);
  for (const Q3Arena& arena : arenas)
    if (arena.map == map) return q3_arena_plays(arena, game);
  return game == 0;
}

}  // namespace detail::q3_pages

// CUSTOMIZE CONTROLS: the game's moves in its own order, each bound by our name for it (the game's
// `+scores`, `+button2` and `+button3` are its spellings of these, and count as their keys).
// In the game's four tabs, LOOK first (the page opens on it).
constexpr Control kQ3Controls[] = {
    {"+lookup", "LOOK UP", "LOOK"},
    {"+lookdown", "LOOK DOWN", "LOOK"},
    {"+mlook", "MOUSE LOOK", "LOOK"},
    {"centerview", "CENTER VIEW", "LOOK"},
    {"+zoom", "ZOOM VIEW", "LOOK"},
    {"+speed", "RUN / WALK", "MOVE"},
    {"+forward", "WALK FORWARD", "MOVE"},
    {"+back", "BACKPEDAL", "MOVE"},
    {"+moveleft", "STEP LEFT", "MOVE"},
    {"+moveright", "STEP RIGHT", "MOVE"},
    {"+moveup", "UP / JUMP", "MOVE"},
    {"+movedown", "DOWN / CROUCH", "MOVE"},
    {"+left", "TURN LEFT", "MOVE"},
    {"+right", "TURN RIGHT", "MOVE"},
    {"+strafe", "SIDESTEP / TURN", "MOVE"},
    {"+attack", "ATTACK", "SHOOT"},
    {"weapprev", "PREV WEAPON", "SHOOT"},
    {"weapnext", "NEXT WEAPON", "SHOOT"},
    {"weapon 1", "GAUNTLET", "SHOOT"},
    {"weapon 2", "MACHINEGUN", "SHOOT"},
    {"weapon 3", "SHOTGUN", "SHOOT"},
    {"weapon 4", "GRENADE LAUNCHER", "SHOOT"},
    {"weapon 5", "ROCKET LAUNCHER", "SHOOT"},
    {"weapon 6", "LIGHTNING", "SHOOT"},
    {"weapon 7", "RAILGUN", "SHOOT"},
    {"weapon 8", "PLASMA GUN", "SHOOT"},
    {"weapon 9", "BFG", "SHOOT"},
    {"+showscores", "SHOW SCORES", "MISC"},
    {"+use", "USE ITEM", "MISC"},
    {"+gesture", "GESTURE", "MISC"},
    {"messagemode", "CHAT", "MISC"},
    {"messagemode2", "CHAT - TEAM", "MISC"},
    {"messagemode3", "CHAT - TARGET", "MISC"},
    {"messagemode4", "CHAT - ATTACKER", "MISC"},
};

void q3_fill_cinematics(std::string_view videos, ge::ui::Page& page) {
  const std::string seen(videos);
  for (int tier = 1; tier <= 8; tier++) {
    ge::ui::Item* it = page.find(tier == 8 ? std::string("end") : "tier" + std::to_string(tier));
    if (it == nullptr) continue;
    const std::string key = "tier" + std::to_string(tier);
    it->disabled = ge::gen3::read_int(ge::gen3::info_get(seen, key)) == 0;
  }
}

// VIDEO MODE: the game's own sizes by number (`r_mode`), a choice each.
std::span<const Choice> video_modes() {
  static const std::vector<std::string> words = [] {
    std::vector<std::string> out;
    out.reserve(ge::classic::kGen3VideoModes.size());
    for (const ge::classic::ClassicMode& m : ge::classic::kGen3VideoModes)
      out.push_back(std::to_string(m.width) + "x" + std::to_string(m.height) +
                    (m.note.empty() ? "" : " " + std::string(m.note) + " screen"));
    return out;
  }();
  static const std::vector<std::string> numbers = [] {
    std::vector<std::string> out;
    out.reserve(ge::classic::kGen3VideoModes.size());
    for (size_t i = 0; i < ge::classic::kGen3VideoModes.size(); ++i)
      out.push_back(std::to_string(i));
    return out;
  }();
  static const std::vector<Choice> choices = [] {
    std::vector<Choice> out;
    for (size_t i = 0; i < words.size(); ++i) out.push_back({words[i], numbers[i]});
    return out;
  }();
  return choices;
}
const Entry kVideoMode = row(Pick{"video", "r_mode", "VIDEO MODE",
                                  "The window's size, by the game's own list.", video_modes()});
// TEXTURE DETAIL: the walls' detail, full at the right (each step left halves it).
constexpr Entry kTextureDetail = {.page = "video",
                                  .id = "r_picmip",
                                  .text = "TEXTURE DETAIL",
                                  .kind = ItemKind::slider,
                                  .hint = "How much detail the walls' textures keep.",
                                  .needs = "r_picmip",
                                  .reversed = true,
                                  .target = Target::client,
                                  .min = 0,
                                  .max = 3,
                                  .step = 1};

const MenuTable& q3_menu() {
  static const std::vector<Entry> rows = [] {
    std::vector<Entry> out(q3_rows().begin(), q3_rows().end());
    bool graphics = false;
    for (const Entry& e : entries()) {
      // GRAPHICS: the tabs, then the game's own rows, ahead of the shared picture page's.
      if (e.page == "video" && !graphics) {
        graphics = true;
        for (int i = 0; i < 4; ++i) out.push_back(tab("video", i));
        out.push_back(kVideoMode);
        out.push_back(kTextureDetail);
        out.push_back(row(Pick{"video", "r_texturemode", "TEXTURE FILTER",
                               "How the walls' textures are smoothed.", kFilters}));
      }
      // One renderer drew this game: the row that picks which of two to match has no place.
      if (e.page == "video" && e.id == "vid_ref") continue;
      // The hosting page: the game's own four types where Quake asks deathmatch or cooperative;
      // teams are a game type here, and no monsters fight at a skill.
      if (e.page == "host" && e.id == "deathmatch") {
        out.push_back(kHostGameType);
        continue;
      }
      if (e.page == "host" && (e.id == "teamplay" || e.id == "skill")) continue;
      if (e.page == "host" && e.id == "cl_bots") {  // the bots by name, a place a row
        out.insert(out.end(), std::begin(kHostBots), std::end(kHostBots));
        continue;
      }
      if (e.page == "host" && e.id == "timelimit") {
        out.push_back(e);
        out.push_back(kHostCaptures);
        out.push_back(kHostFriendly);
        continue;
      }
      // The game has no episodes: the map is picked by its picture.
      if (e.page == "host" && (e.id == "episode" || e.id == "level")) continue;
      // MULTIPLAYER: the server named by its address, after the browser's row.
      if (e.page == "multi" && e.id == "host") {  // CREATE opens the maps first, as the game's
        out.push_back(kSpecify);
        Entry create = e;
        create.opens = "hostmap";
        out.push_back(create);
        continue;
      }
      if (!own_page(e.page) && has_page(e.page) && (e.opens.empty() || has_page(e.opens)))
        out.push_back(e);
    }
    // LOAD CONFIG and SAVE CONFIG, the pages every game may open (config_pages.hpp).
    for (const Entry& e : config_entries()) out.push_back(e);
    return out;
  }();
  // A page opened chimes, the focus moved or a row changed ticks, a page closed clicks, a dimmed
  // row buzzes.
  static constexpr MenuSoundNames kQ3Sounds{.move = "misc/menu2.wav",
                                            .change = "misc/menu2.wav",
                                            .enter = "misc/menu1.wav",
                                            .back = "misc/menu3.wav",
                                            .blocked = "misc/menu4.wav"};
  static const MenuTable table{.pages = q3_page_titles(),
                               .entries = rows,
                               .empty_slot = kEmptySlot,
                               .in_level = "game",
                               .game = "q3",
                               .figures = &q3_figure_book(),
                               .look = &q3_look(),
                               .own_screen = &q3_own_screens(),
                               .host_map = host_offers,
                               .fill = fill_pages,
                               .act = act_q3,
                               .host_rules = host_rules,
                               .controls = kQ3Controls,
                               .modern = &q3_modern_parts(),
                               .sounds = &kQ3Sounds};
  return table;
}

}  // namespace shooters_edge::menu
