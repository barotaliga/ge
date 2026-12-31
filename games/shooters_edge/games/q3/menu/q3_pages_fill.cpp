// Quake III Arena's main menu, its rows filled as a page opens (q3_pages.hpp): CHOOSE LEVEL's
// tiers, ADD and REMOVE BOTS, TEAM ORDERS, the sides, GAME SERVER's limits, maps and places,
// DIFFICULTY, CINEMATICS and SELECT BOT.
//
// ge:summary Quake III Arena's main menu: the rows filled as a page opens (levels, bots, host,
// ge:summary skill)
// ge:keywords q3-menu fill-page choose-level add-bots remove-bots team-orders host-bots select-bot
// ge:skill ui console
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include "shooters_edge/games/q3/menu/q3_pages_internal.hpp"

namespace shooters_edge::menu {

using namespace detail::q3_pages;

namespace detail::q3_pages {

std::string setting(const Host& host, std::string_view name) {
  if (host.server != nullptr)
    if (const ge::console::Cvar* c = host.server->find(name)) return c->value;
  if (host.console != nullptr)
    if (const ge::console::Cvar* c = host.console->cvars().find(name)) return c->value;
  return {};
}

// The packs' arena lists as last read (none with no files), read again when the files, the
// count of maps or the server's main list (`g_arenasFile`) change.
const std::vector<Q3Arena>& arenas_of(const Host& host) {
  static std::vector<Q3Arena> arenas;
  static const ge::vfs::SearchPath* read_for = nullptr;
  static size_t maps_then = 0;
  static std::string list_then;
  const std::string list = setting(host, "g_arenasFile");
  if (host.files != read_for || host.maps.size() != maps_then || list != list_then) {
    list_then = list;
    arenas = host.files != nullptr ? read_q3_arenas(*host.files, list) : std::vector<Q3Arena>();
    read_for = host.files;
    maps_then = host.maps.size();
  }
  return arenas;
}

// One row of CHOOSE LEVEL set to `words`, the one picked kept when it is still among them; with
// none it reads NONE and is dimmed.
void offer(ge::ui::Item* row, std::vector<std::string> words) {
  if (row == nullptr) return;
  const std::string was = row->choices.empty() || row->choice < 0
                              ? std::string()
                              : row->choices[static_cast<size_t>(row->choice)];
  row->disabled = row->disabled || words.empty();
  if (words.empty()) words.emplace_back("NONE");
  row->choices = std::move(words);
  row->choice = 0;
  for (size_t i = 0; i < row->choices.size(); i++)
    if (row->choices[i] == was) row->choice = static_cast<int>(i);
}

// A setting's words, "" when the console lacks it.
std::string words_of(const Host& host, const std::string& name) {
  if (host.console == nullptr) return {};
  const ge::console::Cvar* v = host.console->cvars().find(name);
  return v != nullptr ? v->value : std::string();
}

// CHOOSE LEVEL's rows from the ladder (q3_postgame.hpp): the training, the tiers of four and the
// final, the picked tier's arenas the packs hold, and the picked arena's score and opponents.
// It first opens on `ui_spSelection` when set, else on the first level not yet won; a tier past
// that level's is shut (ACCESS DENIED: no arena to pick, no FIGHT). The tier and the arena
// picked are kept in `ui_spSelection` (the tier times four and the arena's place in it).
void fill_levels(const Host& host, ge::ui::Page& page) {
  if (page.id != "single") return;
  const Q3Ladder ladder = q3_ladder(arenas_of(host));
  struct Tier {
    std::string name;
    int set = 0;  // -1 the training, the tiers' count the final
    std::vector<const Q3Arena*> arenas;
  };
  std::vector<Tier> tiers;
  const auto level = [&ladder](int n) { return ladder.levels[static_cast<size_t>(n)]; };
  if (ladder.training >= 0) tiers.push_back({"TRAINING", -1, {level(ladder.training)}});
  for (int t = 0; t < ladder.tiers; t++) {
    tiers.push_back({"TIER " + std::to_string(t + 1), t, {}});
    for (int n = t * kQ3TierSize; n < (t + 1) * kQ3TierSize; n++)
      tiers.back().arenas.push_back(level(n));
  }
  if (ladder.final >= 0) tiers.push_back({"FINAL", ladder.tiers, {level(ladder.final)}});
  for (Tier& t : tiers)  // an arena whose map the packs lack is left out
    std::erase_if(t.arenas, [&host](const Q3Arena* a) {
      return !host.maps.empty() &&
             std::find(host.maps.begin(), host.maps.end(), a->map) == host.maps.end();
    });

  std::vector<std::string> scores;
  for (int k = 1; k <= kQ3Skills; k++)
    scores.push_back(words_of(host, "g_spScores" + std::to_string(k)));
  const int current = q3_current_level(ladder, scores);
  const int open = current < 0 ? ladder.tiers : q3_tier_of(ladder, current);

  ge::ui::Item* tier = page.find("tier");
  ge::ui::Item* map = page.find("map");
  if (tier == nullptr || map == nullptr) return;
  // Picked afresh when no ladder was shown yet, or `ui_spSelection` changed since this page kept
  // it (a tier's film opens the levels on the tier after; a reset empties it).
  static std::string kept_last;
  const std::string asked = words_of(host, "ui_spSelection");
  const bool first =
      tier->choices.empty() || tier->disabled || (asked != kept_last && !kept_last.empty());
  int want_set = open,
      want_arena = current >= 0 && current != ladder.training ? current % kQ3TierSize : 0;
  if (first && !asked.empty()) {
    const int n = ge::gen3::read_int(asked);
    want_set = n < 0 ? -1 : n / kQ3TierSize;
    want_arena = n < 0 ? 0 : n % kQ3TierSize;
  }
  tier->disabled = map->disabled = false;
  std::vector<std::string> names;
  names.reserve(tiers.size());
  for (const Tier& t : tiers) names.push_back(t.name);
  offer(tier, std::move(names));
  if (first)
    for (size_t i = 0; i < tiers.size(); i++)
      if (tiers[i].set == want_set) tier->choice = static_cast<int>(i);
  const Tier* picked = tiers.empty() ? nullptr : &tiers[static_cast<size_t>(tier->choice)];
  const bool shut = picked != nullptr && picked->set > open;
  names.clear();
  if (picked != nullptr && !shut)
    for (const Q3Arena* a : picked->arenas) names.push_back(a->map);
  offer(map, std::move(names));
  if (shut) map->choices = {"ACCESS DENIED"};
  if (first && !shut && want_arena < static_cast<int>(map->choices.size()))
    map->choice = want_arena;
  const Q3Arena* arena = picked != nullptr && !shut && !picked->arenas.empty()
                             ? picked->arenas[static_cast<size_t>(map->choice)]
                             : nullptr;
  if (picked != nullptr && host.console != nullptr &&
      host.console->cvars().find("ui_spSelection") != nullptr) {
    const std::string kept = std::to_string(picked->set * kQ3TierSize + (shut ? 0 : map->choice));
    if (asked != kept)
      host.console->cvars().set("ui_spSelection", kept, ge::console::Source::local);
    kept_last = kept;
  }

  // What the look draws beside the rows: each arena's mark and the medals.
  Q3LevelsShown& shown = q3_levels_shown();
  shown.won_at.clear();
  if (picked != nullptr && !shut)
    for (const Q3Arena* a : picked->arenas)
      shown.won_at.push_back(q3_won_at(scores, ladder.level_of(a->map)));
  const std::string awards = words_of(host, "g_spAwards");
  for (size_t m = 0; m < shown.medals.size(); ++m)
    shown.medals[m] =
        std::max(0, ge::gen3::read_int(ge::gen3::info_get(awards, "a" + std::to_string(m))));
  shown.medals[static_cast<size_t>(Q3Medal::frags)] -=
      shown.medals[static_cast<size_t>(Q3Medal::frags)] % 100;

  // The arena's bots by head, and the player by name and head.
  shown.opponents.clear();
  if (arena != nullptr)
    for (size_t at = 0; at < arena->bots.size();) {
      const size_t from = arena->bots.find_first_not_of(" \t", at);
      if (from == std::string::npos) break;
      at = std::min(arena->bots.find_first_of(" \t", from), arena->bots.size());
      std::string who = arena->bots.substr(from, at - from);
      std::string head;
      if (host.files != nullptr)
        head = q3_head_picture(*host.files,
                               q3_bot_model(*host.files, who, setting(host, "g_botsfile")));
      for (char& c : who) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
      shown.opponents.emplace_back(std::move(head), std::move(who));
    }
  shown.player_head =
      host.files != nullptr ? q3_head_picture(*host.files, words_of(host, "model")) : std::string();
  if (ge::ui::Item* player = page.find("player")) {
    const std::string name = ge::gen3::clean_text(words_of(host, "name"));
    player->text = name.empty() ? std::string("PLAYER") : name;
  }

  if (ge::ui::Item* score = page.find("score")) {
    score->disabled = arena == nullptr;
    offer(score, {arena == nullptr       ? std::string("NONE")
                  : arena->fraglimit > 0 ? std::to_string(arena->fraglimit)
                                         : std::string("20")});
  }
  if (ge::ui::Item* bots = page.find("bots")) {
    std::string who = arena != nullptr ? arena->bots : std::string();
    for (char& c : who) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    bots->choices = {who.empty() ? std::string("NONE") : who};
    bots->choice = 0;
    bots->disabled = arena == nullptr;
  }
  // The arrows stand only where there is a tier beside.
  if (ge::ui::Item* prev = page.find("prev")) prev->disabled = tier->choice <= 0;
  if (ge::ui::Item* next = page.find("next"))
    next->disabled = tier->choice + 1 >= static_cast<int>(tier->choices.size());
  // The arena pictures: the tier's maps by name, the one picked focused when the page opens.
  for (int k = 0; k < kQ3TierSize; ++k) {
    ge::ui::Item* it = page.find("arena" + std::to_string(k + 1));
    if (it == nullptr) continue;
    const bool here = picked != nullptr && !shut && static_cast<size_t>(k) < picked->arenas.size();
    it->text = here ? picked->arenas[static_cast<size_t>(k)]->map : std::string();
    it->disabled = !here;
    if (here && k == map->choice && page.focus < 0)
      page.focus = static_cast<int>(it - page.items.data());
  }
  shown.title.clear();
  if (arena != nullptr) {
    for (const char c : arena->map) shown.title += (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
    shown.title += ": ";
    for (const char c : arena->longname)
      shown.title += (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
  }
  shown.set = picked != nullptr ? picked->set : 0;
  shown.shut = shut;
  if (ge::ui::Item* fight = page.find("fight"))  // its line starts the arena on this machine
    fight->disabled =
        arena == nullptr || host.console == nullptr || !host.console->has_command("hostspmap");
}

// ADD BOTS's rows: the bots the packs' lists name (`g_botsFile`'s list first), and the sides: RED
// and BLUE in a team game, else FREE alone.
void fill_add_bots(const Host& host, ge::ui::Page& page) {
  if (page.id != "addbots") return;
  if (ge::ui::Item* bot = page.find("bot"))
    offer(bot, host.files != nullptr ? q3_bot_names(*host.files, setting(host, "g_botsfile"))
                                     : std::vector<std::string>());
  if (ge::ui::Item* side = page.find("side")) {
    const bool teams = std::atoi(setting(host, "g_gametype").c_str()) >= 3;
    offer(side, teams ? std::vector<std::string>{"RED", "BLUE"} : std::vector<std::string>{"FREE"});
  }
  if (ge::ui::Item* accept = page.find("accept"))
    if (const ge::ui::Item* bot = page.find("bot"))
      accept->disabled = accept->disabled || bot->disabled;
}

// REMOVE BOTS's rows: the bots of the match joined, by label (games/q3/hud/q3_roster.hpp).
void fill_remove_bots(ge::ui::Page& page) {
  if (page.id != "removebots") return;
  ge::ui::Item* bot = page.find("bot");
  offer(bot, hud::q3_roster_bots(hud::q3_roster()));
  if (ge::ui::Item* del = page.find("delete"); del != nullptr && bot != nullptr)
    del->disabled = del->disabled || bot->disabled;
}

// TEAM ORDERS's rows: Everyone and the bots on the player's side, and the orders of the game type.
void fill_orders(ge::ui::Page& page) {
  if (page.id != "orders") return;
  const hud::Q3Roster& roster = hud::q3_roster();
  std::vector<std::string> who{"Everyone"};
  for (std::string& bot : hud::q3_roster_bots(roster, hud::q3_roster_own_team(roster)))
    who.push_back(std::move(bot));
  offer(page.find("who"), std::move(who));
  offer(page.find("order"), hud::q3_order_names(roster.game_type));
}

// The in-game page: TEAM ORDERS only in a team game the player plays in, REMOVE BOTS only with a
// bot in the match.
void fill_in_game(ge::ui::Page& page) {
  if (page.id != "game") return;
  const hud::Q3Roster& roster = hud::q3_roster();
  constexpr int kTeamGame = 3, kWatching = 3;
  if (ge::ui::Item* orders = page.find("orders"))
    orders->disabled = orders->disabled || roster.game_type < kTeamGame ||
                       hud::q3_roster_own_team(roster) == kWatching;
  if (ge::ui::Item* remove = page.find("removebots"))
    remove->disabled = remove->disabled || hud::q3_roster_bots(roster).empty();
}

// START's sides: JOIN RED and JOIN BLUE only in a team game, JOIN GAME only outside one.
// Worked out afresh at each opening: the next match may be of another type.
void fill_team(const Host& host, ge::ui::Page& page) {
  if (page.id != "team") return;
  constexpr int kTeamGame = 3;
  const bool teams = hud::q3_roster().game_type >= kTeamGame;
  const bool joins = host_knows(host, "team");
  for (const std::string_view side : {"red", "blue"})
    if (ge::ui::Item* it = page.find(side)) it->disabled = !joins || !teams;
  if (ge::ui::Item* free = page.find("free")) free->disabled = !joins || teams;
}

// The game type GAME SERVER's row shows, by the number the rules read (0 while it has none).
int host_game(const ge::ui::Page& page) {
  const ge::ui::Item* type = page.find("g_gametype");
  if (type == nullptr || type->choice < 0 ||
      static_cast<size_t>(type->choice) >= std::size(kGameTypes))
    return 0;
  return kGameTypes[static_cast<size_t>(type->choice)].value[0] - '0';
}

// The match GAME SERVER's rows stand on: the map picked and the game type.
HostPick pick_of(const ge::ui::Page& page) {
  HostPick p;
  p.game = host_game(page);
  if (const ge::ui::Item* map = page.find("map");
      map != nullptr && map->choice >= 0 && static_cast<size_t>(map->choice) < map->choices.size())
    p.map = map->choices[static_cast<size_t>(map->choice)];
  return p;
}
// The one GAME SERVER showed last (`fill_host`), for the bots' page.
HostPick& host_picked() {
  static HostPick picked;
  return picked;
}

constexpr int kSlots = 11;     // the places beside the player's
constexpr int kOpenUpTo = 7;   // a match of no team: places past the arena's bots open to here
constexpr int kTeamSlots = 5;  // a team game: the player's side's places, then the other's
constexpr std::string_view kOpen = "OPEN", kShut = "----";

// Each place's first words for `pick`: in a team game a few of the game's own bots a side (one
// fewer in a flag game) and the rest shut; else the arena's own bots, then open places, then shut.
std::vector<std::string> slot_defaults(const Host& host, const HostPick& pick) {
  std::vector<std::string> out(kSlots, std::string(kShut));
  if (pick.game >= 3) {
    constexpr std::string_view kOwnSide[] = {"grunt", "major", "visor"};
    constexpr std::string_view kOtherSide[] = {"sarge", "grunt", "major", "visor"};
    const size_t cut = pick.game == 4 ? 1 : 0;  // the flag game leaves the last one out
    for (size_t i = 0; i + cut < std::size(kOwnSide); i++) out[i] = kOwnSide[i];
    for (size_t i = 0; i + cut < std::size(kOtherSide); i++) out[kTeamSlots + i] = kOtherSide[i];
    return out;
  }
  size_t n = 0;
  for (const Q3Arena& arena : arenas_of(host)) {
    if (arena.map != pick.map) continue;
    for (std::string_view rest = arena.bots; !rest.empty() && n < out.size();) {
      const size_t gap = rest.find(' ');
      if (const std::string_view bot = rest.substr(0, gap); !bot.empty()) out[n++] = bot;
      rest = gap == rest.npos ? std::string_view() : rest.substr(gap + 1);
    }
    break;
  }
  for (; n < kOpenUpTo; n++) out[n] = kOpen;
  return out;
}

bool same_letters(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return (x | 0x20) == (y | 0x20);
         });
}

// A player's name as the menus write it: the colour marks (^ and the character after it) and
// what cannot be printed dropped.
std::string plain_name(std::string_view name) {
  std::string out;
  for (size_t i = 0; i < name.size(); ++i) {
    if (name[i] == '^' && i + 1 < name.size()) {
      ++i;
      continue;
    }
    if (name[i] >= ' ' && name[i] < 127) out += name[i];
  }
  return out;
}

// The bots' page for `pick`: each place's name (its side in a team game) and its picks (OPEN,
// ----, every bot of the packs' lists); set to `slot_defaults` when the match it stands on moved
// since it was last set, else each place kept.
void fill_host_bots(const Host& host, ge::ui::Page& page, const HostPick& pick) {
  if (page.id != "host") return;
  q3_host_maps_shown().player = plain_name(setting(host, "name"));
  static std::string set_for;
  const std::string key = pick.map + "/" + std::to_string(pick.game);
  const ge::ui::Item* first = page.find("slot1");
  const bool fresh = key != set_for || first == nullptr || first->choices.empty();
  set_for = key;
  std::vector<std::string> picks{std::string(kOpen), std::string(kShut)};
  if (host.files != nullptr)
    for (std::string& bot : q3_bot_names(*host.files, setting(host, "g_botsfile")))
      picks.push_back(std::move(bot));
  const std::vector<std::string> start = slot_defaults(host, pick);
  for (int n = 1; n <= kSlots; n++) {
    ge::ui::Item* it = page.find("slot" + std::to_string(n));
    if (it == nullptr) continue;
    const std::string side = pick.game < 3 ? "" : n <= kTeamSlots ? "BLUE " : "RED ";
    it->text = side + "PLAYER " + std::to_string(n + 1);
    const std::string was = fresh || it->choices.empty() || it->choice < 0
                                ? start[static_cast<size_t>(n - 1)]
                                : it->choices[static_cast<size_t>(it->choice)];
    it->choices = picks;
    it->choice = 1;  // a bot the lists lack shuts its place
    for (size_t i = 0; i < picks.size(); i++)
      if (same_letters(picks[i], was)) it->choice = static_cast<int>(i);
  }
}

// START's lines for the server once the map is up: the bots of the last match let go, then each
// place's bot added at the page's skill, on its side in a team game.
std::vector<std::pair<std::string, std::string>> host_rules(const Host& host,
                                                            const ge::ui::Menu& menu) {
  const ge::ui::Page* host_page = menu.page("host");
  if (host_page == nullptr) return {};
  ge::ui::Page bots = *host_page;  // filled again for the match GAME SERVER shows now
  const HostPick pick = pick_of(*host_page);
  fill_host_bots(host, bots, pick);
  int skill = 2;
  if (const ge::ui::Item* it = bots.find("botskill");
      it != nullptr && it->choice >= 0 && static_cast<size_t>(it->choice) < std::size(kBotSkills))
    skill = kBotSkills[static_cast<size_t>(it->choice)].value[0] - '0';
  std::string lines = "kick allbots";
  for (int n = 1; n <= kSlots; n++) {
    const ge::ui::Item* it = bots.find("slot" + std::to_string(n));
    if (it == nullptr || it->choice < 2 || static_cast<size_t>(it->choice) >= it->choices.size())
      continue;  // open or shut
    lines +=
        ";addbot " + it->choices[static_cast<size_t>(it->choice)] + " " + std::to_string(skill);
    if (pick.game >= 3) lines += n <= kTeamSlots ? " blue" : " red";
  }
  return {{"sv_mapstart", lines}};
}

// Each game type's own limits, kept between matches: the row and the setting it is kept in.
struct KeptLimit {
  int game;
  std::string_view row, kept;
};
constexpr KeptLimit kKeptLimits[] = {
    {0, "fraglimit", "ui_ffa_fraglimit"},      {0, "timelimit", "ui_ffa_timelimit"},
    {1, "fraglimit", "ui_tourney_fraglimit"},  {1, "timelimit", "ui_tourney_timelimit"},
    {3, "fraglimit", "ui_team_fraglimit"},     {3, "timelimit", "ui_team_timelimit"},
    {3, "g_friendlyfire", "ui_team_friendly"}, {4, "capturelimit", "ui_ctf_capturelimit"},
    {4, "timelimit", "ui_ctf_timelimit"},      {4, "g_friendlyfire", "ui_ctf_friendly"}};

// The limits rows of game type `game` shown from what that type kept (`load`), or kept from
// what they show.
void keep_limits(const Host& host, ge::ui::Page& page, int game, bool load) {
  if (host.console == nullptr) return;
  const MenuTable& table = host.table != nullptr ? *host.table : q3_menu();
  for (const KeptLimit& k : kKeptLimits) {
    if (k.game != game) continue;
    ge::ui::Item* it = page.find(k.row);
    const Entry* e = find_entry("host", k.row, table);
    ge::console::Cvar* kept = host.console->cvars().find(k.kept);
    if (it == nullptr || e == nullptr || kept == nullptr) continue;
    if (e->kind == ItemKind::toggle) {
      if (load) {
        it->on = ge::gen3::read_int(kept->value) != 0;
      } else {
        host.console->cvars().set(std::string(k.kept), it->on ? "1" : "0",
                                  ge::console::Source::local);
      }
      continue;
    }
    if (load) {
      const int want = ge::gen3::read_int(kept->value);
      for (size_t i = 0; i < e->choices.size(); i++)
        if (ge::gen3::read_int(e->choices[i].value) == want) it->choice = static_cast<int>(i);
    } else if (it->choice >= 0 && static_cast<size_t>(it->choice) < e->choices.size()) {
      host.console->cvars().set(std::string(k.kept),
                                std::string(e->choices[static_cast<size_t>(it->choice)].value),
                                ge::console::Source::local);
    }
  }
}

// GAME SERVER's limits by the game type picked: a flag game ends on captures, not frags, and only
// a team game has friendly fire. Each type shows the limits it kept when it was last played
// (opening the page, or picking another type) and keeps what is picked for it.
void fill_host(const Host& host, ge::ui::Page& page) {
  if (page.id != "host") return;
  static int shown_game = -1;
  const int picked_game = host_game(page);
  keep_limits(host, page, picked_game, host.reading || picked_game != shown_game);
  shown_game = picked_game;
  host_picked() = pick_of(page);
  if (const ge::ui::Item* map = page.find("map")) {  // for the first step's pictures
    Q3HostMapsShown& maps = q3_host_maps_shown();
    maps.maps = map->disabled ? std::vector<std::string>() : map->choices;
    maps.picked = map->choice;
  }
  const int game = picked_game;
  const auto dim = [&](std::string_view id, bool plays) {
    if (ge::ui::Item* it = page.find(id)) it->disabled = !plays || !host_knows(host, id);
  };
  dim("fraglimit", game != 4);
  dim("capturelimit", game == 4);
  dim("g_friendlyfire", game >= 3);
}

// GAME SERVER's first step: the game type the hosting page shows, its maps four at a time from the
// first shown, the arrows dimmed at the ends.
void fill_host_maps(ge::ui::Page& page) {
  if (page.id != "hostmap") return;
  Q3HostMapsShown& shown = q3_host_maps_shown();
  const int count = static_cast<int>(shown.maps.size());
  shown.first = std::clamp(shown.first, 0, std::max(0, (count - 1) / 4 * 4));
  if (ge::ui::Item* type = page.find("gametype"))
    for (size_t i = 0; i < std::size(kGameTypes); i++)
      if (kGameTypes[i].value[0] - '0' == host_picked().game) type->choice = static_cast<int>(i);
  for (int k = 0; k < 4; k++)
    if (ge::ui::Item* pic = page.find("pic" + std::to_string(k + 1))) {
      const int n = shown.first + k;
      pic->text = n < count ? shown.maps[static_cast<size_t>(n)] : std::string();
      pic->disabled = n >= count;
    }
  if (ge::ui::Item* prev = page.find("prev")) prev->disabled = shown.first == 0;
  if (ge::ui::Item* next = page.find("next")) next->disabled = shown.first + 4 >= count;
  if (ge::ui::Item* go = page.find("go")) go->disabled = count == 0;
}

// DIFFICULTY's rows: the skill `g_spSkill` holds (1 to 5) kept lit, the others not.
void fill_skill(const Host& host, ge::ui::Page& page) {
  if (page.id != "skill") return;
  const int skill = std::clamp(ge::gen3::read_int(words_of(host, "g_spSkill")), 1, kQ3Skills);
  for (int k = 1; k <= kQ3Skills; k++)
    if (ge::ui::Item* it = page.find("skill" + std::to_string(k))) it->on = k == skill;
}

// CINEMATICS' films, lit by the ones `g_spVideos` says were seen.
void fill_cinematics(const Host& host, ge::ui::Page& page) {
  if (page.id == "cinematics") q3_fill_cinematics(words_of(host, "g_spVideos"), page);
}

// Every page the game fills from its own files.
// The main page with a reason kept for the last game left shows the reason in its place
// (q3_error_box.hpp) until a key is pressed.
void fill_main(const Host& host, const ge::ui::Page& page) {
  if (page.id != "main" || host.console == nullptr) return;
  if (!q3_error_kept(*host.console).empty()) host.console->insert("menu_own error\n");
}

SelectBot& select_bot() {
  static SelectBot s;
  return s;
}

std::vector<std::string> bot_names(const Host& host) {
  return host.files != nullptr ? q3_bot_names(*host.files, setting(host, "g_botsfile"))
                               : std::vector<std::string>();
}

// SELECT BOT's heads from the first shown on, the arrows dimmed at the ends, ACCEPT once a bot
// is picked.
void fill_select_bot(const Host& host, ge::ui::Page& page) {
  if (page.id != "selectbot") return;
  const std::vector<std::string> names = bot_names(host);
  Q3BotsShown& shown = q3_bots_shown();
  SelectBot& at = select_bot();
  shown.heads.clear();
  for (size_t k = 0; k < kHeadsShown; k++) {
    ge::ui::Item* it = page.find("pick" + std::to_string(k + 1));
    const size_t n = at.first + k;
    const std::string name = n < names.size() ? names[n] : std::string();
    std::string head;
    if (!name.empty() && host.files != nullptr)
      head = q3_head_picture(*host.files,
                             q3_bot_model(*host.files, name, setting(host, "g_botsfile")));
    shown.heads.emplace_back(std::move(head), name);
    if (it == nullptr) continue;
    it->text = name;
    it->disabled = name.empty();
  }
  if (ge::ui::Item* prev = page.find("prev")) prev->disabled = at.first == 0;
  if (ge::ui::Item* next = page.find("next"))
    next->disabled = at.first + kHeadsShown >= names.size();
  if (ge::ui::Item* accept = page.find("accept")) accept->disabled = shown.picked.empty();
}

}  // namespace detail::q3_pages

}  // namespace shooters_edge::menu
