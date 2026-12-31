// Quake III Arena's menu pages that start a game: specify, choose level by tier, add and remove
// bots and team orders, the game server's limits per game type, and seating bots by their heads,
// names, skills and sides.
//
// ge:summary Tests: Quake III Arena's play pages: specify, levels, bots, game server limits
// ge:keywords test q3-menu specify choose-level add-bots remove-bots team-orders game-server
// ge:keywords select-bot
// ge:skill ui testing

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/hud/q3_roster.hpp"
#include "shooters_edge/games/q3/menu/q3_figures.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace {

namespace sm = shooters_edge::menu;

using namespace ge::ui;

struct World {
  ge::console::Console con;
  std::vector<std::string> ran;
  void command(const char* name) {
    con.add_command(name, "", [this, name](ge::console::Console&, const ge::console::Args& a) {
      ran.push_back(std::string(name) + (a.size() > 1 ? " " + a.rest(0) : ""));
    });
  }
};

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const Page* p = m.page(page);
  return p != nullptr ? p->find(id) : nullptr;
}

}  // namespace

// CHOOSE LEVEL: the single-player arenas by tier, a tier past the first level not yet won shut,
// FIGHT starts the one picked to its score.
TEST(choose_level_walks_the_tiers_and_fights_the_arena_picked) {
  std::string list = "{ map q3dm0 special training type single fraglimit 5 bots crash }\n";
  for (int i = 1; i <= 5; i++)
    list += "{ map q3dm" + std::to_string(i) + " type \"single ffa\" fraglimit " +
            std::to_string(10 + i) + " bots \"ranger phobos\" }\n";
  list += "{ map q3ctf1 type ctf }\n{ map q3tourney6 special final type single }\n";
  // One bot list naming Ranger's figure in a skin the files lack (its head falls back to the
  // figure's first skin), and the heads the files hold.
  const std::string bots = "{ name Ranger model ranger/red }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/arenas.txt", std::vector<uint8_t>(list.begin(), list.end())},
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"models/players/ranger/icon_default.tga", {0}},
      {"models/players/sarge/icon_krusade.tga", {0}}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);

  World w;
  w.con.cvars().add({.name = "name", .kind = ge::console::CvarKind::text});
  w.con.cvars().add({.name = "model", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("name", "^1Vis^7or", ge::console::Source::local);
  w.con.cvars().set("model", "sarge/krusade", ge::console::Source::local);
  w.command("map");
  w.command("sv");
  w.command("hostspmap");
  // The ladder's record: nothing won yet (the training is level 4, after the tier's four).
  w.con.cvars().add({.name = "g_spScores1", .kind = ge::console::CvarKind::text});
  w.con.cvars().add({.name = "ui_spSelection", .kind = ge::console::CvarKind::text});
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu(), .files = &sp};
  g.show(host, "single");
  Menu& m = g.main();
  Item* tier = m.page("single")->find("tier");
  Item* map = m.page("single")->find("map");
  CHECK(tier != nullptr && map != nullptr);
  if (tier == nullptr || map == nullptr) return;
  // Whole tiers only: the fifth arena of a tier not filled is left out.
  CHECK(tier->choices == std::vector<std::string>({"TRAINING", "TIER 1", "FINAL"}));
  CHECK(tier->choice == 0);  // it opens on the first level not won: the training
  CHECK(map->choices == std::vector<std::string>({"q3dm0"}));
  CHECK(item(m, "single", "score")->choices[0] == "5");
  CHECK(item(m, "single", "bots")->choices[0] == "CRASH" && !item(m, "single", "bots")->disabled);
  CHECK(w.con.cvars().find("ui_spSelection")->value == "-4");

  // The tier after it is shut until the training is won.
  tier->choice = 1;
  sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "tier"}, m, host);
  CHECK(map->choices == std::vector<std::string>({"ACCESS DENIED"}) && map->disabled);
  CHECK(item(m, "single", "fight")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "single", .item = "fight"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran.empty());

  // The training won: the tier opens, its four arenas, the first picked; then its third.
  w.con.cvars().set("g_spScores1", "\\l4\\1", ge::console::Source::local);
  CHECK(sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "tier"}, m, host) ==
        sm::Outcome::none);
  CHECK(!item(m, "single", "fight")->disabled);
  CHECK(map->choices == std::vector<std::string>({"q3dm1", "q3dm2", "q3dm3", "q3dm4"}));
  map->choice = 2;
  sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "map"}, m, host);
  CHECK(item(m, "single", "score")->choices[0] == "13");
  CHECK(item(m, "single", "bots")->choices[0] == "RANGER PHOBOS");
  CHECK(w.con.cvars().find("ui_spSelection")->value == "2");
  // The game's own layout: the tier's arenas as pictures by name, the arrows to the tiers beside.
  CHECK(item(m, "single", "arena1")->text == "q3dm1" &&
        item(m, "single", "arena4")->text == "q3dm4");
  CHECK(!item(m, "single", "prev")->disabled && !item(m, "single", "next")->disabled);
  const auto press = [&](const char* id) {
    return sm::apply_event({.kind = EventKind::activated, .page = "single", .item = id}, m, host);
  };
  CHECK(press("arena2") == sm::Outcome::none);
  CHECK(map->choice == 1 && w.con.cvars().find("ui_spSelection")->value == "1");
  press("prev");  // the training: one picture, no arrow further left
  CHECK(w.con.cvars().find("ui_spSelection")->value == "-4");
  CHECK(item(m, "single", "arena1")->text == "q3dm0" && item(m, "single", "arena2")->text.empty());
  CHECK(item(m, "single", "arena2")->disabled && item(m, "single", "prev")->disabled);
  CHECK(sm::q3_levels_shown().set == -1 && !sm::q3_levels_shown().shut);
  press("next");
  press("arena3");
  CHECK(w.con.cvars().find("ui_spSelection")->value == "2");
  CHECK(sm::q3_levels_shown().title.starts_with("Q3DM3: "));
  // The arena's bots by head (Phobos is in no list: no head), the player by name and head.
  using Heads = std::vector<std::pair<std::string, std::string>>;
  const Heads heads = {{"models/players/ranger/icon_default", "RANGER"}, {"", "PHOBOS"}};
  CHECK(sm::q3_levels_shown().opponents == heads);
  CHECK(sm::q3_levels_shown().player_head == "models/players/sarge/icon_krusade");
  CHECK(item(m, "single", "player")->text == "Visor");
  CHECK(item(m, "single", "player")->opens == "setup");
  // The look's marks: the third arena won at skill 1, then at 4 too; the medals counted.
  w.con.cvars().add({.name = "g_spScores4", .kind = ge::console::CvarKind::text});
  w.con.cvars().add({.name = "g_spAwards", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("g_spScores1", "\\l4\\1\\l2\\1", ge::console::Source::local);
  w.con.cvars().set("g_spScores4", "\\l2\\1", ge::console::Source::local);
  w.con.cvars().set("g_spAwards", "\\a1\\3\\a4\\250", ge::console::Source::local);
  sm::apply_event({.kind = EventKind::changed, .page = "single", .item = "map"}, m, host);
  CHECK(sm::q3_levels_shown().won_at == std::vector<int>({0, 0, 4, 0}));
  CHECK(sm::q3_levels_shown().medals[1] == 3 && sm::q3_levels_shown().medals[4] == 200);
  CHECK(sm::q3_medal_count(1).empty() && sm::q3_medal_count(2500) == "2k");
  // FIGHT asks the bots' skill first: DIFFICULTY lights the skill kept, a pick lights another,
  // and its FIGHT starts the arena picked (`menu_own fight` reads `ui_spSelection`).
  CHECK(item(m, "single", "fight")->opens == "skill");
  CHECK(m.page("skill") != nullptr && m.page("skill")->title == "DIFFICULTY");
  w.con.cvars().add({.name = "g_spSkill", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("g_spSkill", "2", ge::console::Source::local);
  m.open("skill");
  sm::refresh(m, host);
  CHECK(item(m, "skill", "skill2")->on && !item(m, "skill", "skill4")->on);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "skill", .item = "skill4"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.con.cvars().find("g_spSkill")->value == "4");
  CHECK(item(m, "skill", "skill4")->on && !item(m, "skill", "skill2")->on);
  // NIGHTMARE! alone is picked with its own sound, as the game's.
  const sm::Entry* nightmare = sm::find_entry("skill", "skill5", sm::q3_menu());
  CHECK(nightmare != nullptr && nightmare->sound == "misc/nightmare.wav");
  CHECK(sm::find_entry("skill", "skill4", sm::q3_menu())->sound.empty());
  w.command("menu_own");
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "skill", .item = "fight"}, m,
                        host) == sm::Outcome::close);
  CHECK(w.ran == std::vector<std::string>({"menu_own fight"}));

  // RESET asks first; YES starts the ladder over and goes back to the levels.
  CHECK(item(m, "single", "reset") != nullptr && item(m, "single", "reset")->opens == "spreset");
  w.command("popmenu");
  w.ran.clear();
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "spreset", .item = "yes"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"menu_own newgame", "popmenu"}));
  w.ran.clear();

  // With no arena lists the page offers none and FIGHT waits.
  sm::Host bare{.console = &w.con, .table = &sm::q3_menu()};
  sm::refresh(m, bare);
  CHECK(tier->disabled && map->disabled && item(m, "single", "fight")->disabled);
  w.ran.clear();
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "single", .item = "fight"}, m,
                        bare) == sm::Outcome::none);
  CHECK(w.ran.empty());
}

// ADD BOTS: a bot by name from the packs' lists, its skill in the game's words and its side; ACCEPT
// adds it and the page stays.
TEST(add_bots_adds_the_bot_picked_at_its_skill_and_side) {
  const std::string bots = "{ name Sarge aifile bots/sarge_c.c }\n{ name \"anarki\" }\n";
  const std::string more = "{ name Klesk }\n{ name SARGE }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"scripts/extra.bot", std::vector<uint8_t>(more.begin(), more.end())}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);

  World w;
  w.command("hostline");  // the bots join the server this machine started
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu(), .files = &sp};
  host.in_level = true;
  g.update({}, true, host, 0.016);
  CHECK(!item(g.main(), "game", "addbot")->disabled);
  CHECK(item(g.main(), "game", "addbot")->opens == "addbots");
  g.show(host, "addbots");
  Menu& m = g.main();
  Item* bot = m.page("addbots")->find("bot");
  CHECK(bot != nullptr);
  if (bot == nullptr) return;
  CHECK(bot->choices == std::vector<std::string>({"anarki", "Klesk", "Sarge"}));
  CHECK(item(m, "addbots", "skill")
            ->choices[static_cast<size_t>(item(m, "addbots", "skill")->choice)] == "BRING IT ON");
  CHECK(item(m, "addbots", "side")->choices == std::vector<std::string>({"FREE"}));
  CHECK(!item(m, "addbots", "side")->disabled);
  // A game with no teams: the bot joins free; ACCEPT adds it and the page stays.
  bot->choice = 1;
  m.page("addbots")->find("skill")->choice = 4;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "addbots", .item = "accept"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"hostline addbot Klesk 5 FREE"}));
  w.ran.clear();
  // A team game offers the two sides.
  w.con.cvars().add({.name = "g_gametype", .fallback = "3"});
  sm::refresh(m, host);
  CHECK(item(m, "addbots", "side")->choices == std::vector<std::string>({"RED", "BLUE"}));
  m.page("addbots")->find("side")->choice = 1;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "addbots", .item = "accept"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"hostline addbot Klesk 5 BLUE"}));
  // With no lists the page has no bot to add.
  sm::Host bare{.console = &w.con, .table = &sm::q3_menu()};
  sm::refresh(m, bare);
  CHECK(bot->disabled && item(m, "addbots", "accept")->disabled);
}

// REMOVE BOTS lists the joined match's bots by label (two of one name told apart) and DELETE sends
// the one picked away; TEAM ORDERS offers Everyone and the bots on the player's side, the orders of
// the game type, and says the order in the bots' words.
TEST(remove_bots_and_team_orders_read_the_match_joined) {
  namespace hud = shooters_edge::hud;
  hud::Q3Roster& roster = hud::q3_roster();
  roster.own_slot = 0;
  roster.game_type = 4;
  roster.players = {{.name = "^1Me", .slot = 0, .team = 1},
                    {.name = "^4Sarge", .slot = 2, .team = 1, .bot_skill = 3},
                    {.name = "Sarge", .slot = 5, .team = 2, .bot_skill = 4},
                    {.name = "Major Lee", .slot = 6, .team = 1, .bot_skill = 2}};
  CHECK(hud::q3_roster_bots(roster) == std::vector<std::string>({"Sarge", "Sarge#2", "MajorLee"}));
  CHECK(hud::q3_roster_bots(roster, 1) == std::vector<std::string>({"Sarge", "MajorLee"}));
  CHECK(hud::q3_roster_slot(roster, "Sarge#2") == 5 && hud::q3_roster_slot(roster, "Doom") == -1);
  CHECK(hud::q3_order_line(roster, "MajorLee", "GETENEMYFLAG") == "Major Lee get enemy flag");
  CHECK(hud::q3_order_line(roster, "Everyone", "FollowMe") == "Everyone follow me");
  CHECK(hud::q3_order_line(roster, "Sarge", "IRelinquishCommand") == "i stop being the leader");
  CHECK(hud::q3_order_line(roster, "Sarge", "Dance").empty());

  World w;
  for (const char* c : {"kickbot", "teamorder"}) w.command(c);
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  host.in_level = true;
  g.update({}, true, host, 0.016);
  CHECK(!item(g.main(), "game", "removebots")->disabled);
  CHECK(!item(g.main(), "game", "orders")->disabled);
  g.show(host, "removebots");
  Menu& m = g.main();
  CHECK(item(m, "removebots", "bot")->choices ==
        std::vector<std::string>({"Sarge", "Sarge#2", "MajorLee"}));
  m.page("removebots")->find("bot")->choice = 1;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "removebots", .item = "delete"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"kickbot Sarge#2"}));
  w.ran.clear();

  g.show(host, "orders");
  CHECK(item(m, "orders", "who")->choices ==
        std::vector<std::string>({"Everyone", "Sarge", "MajorLee"}));
  CHECK(
      item(m, "orders", "order")->choices ==
      std::vector<std::string>({"I Am the Leader", "Defend the Base", "Follow Me", "Get Enemy Flag",
                                "Camp Here", "Report", "I Relinquish Command"}));
  m.page("orders")->find("who")->choice = 2;
  m.page("orders")->find("order")->choice = 3;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "orders", .item = "give"}, m,
                        host) == sm::Outcome::close);
  CHECK(w.ran == std::vector<std::string>({"teamorder MajorLee GetEnemyFlag"}));
  // A team game roams; a free for all, or a player watching, has no orders to give.
  roster.game_type = 3;
  CHECK(hud::q3_order_names(3) ==
        std::vector<std::string>({"I Am the Leader", "Follow Me", "Roam", "Camp Here", "Report",
                                  "I Relinquish Command"}));
  roster.players[0].team = 3;
  sm::refresh(m, host);
  CHECK(item(m, "game", "orders")->disabled);
  roster.game_type = 0;
  roster.players[0].team = 0;
  sm::refresh(m, host);
  CHECK(item(m, "game", "orders")->disabled);
  roster = {};
  sm::refresh(m, host);
  CHECK(item(m, "game", "removebots")->disabled);
}

// GAME SERVER's limits follow the game type: a flag game ends on captures, a team game has
// friendly fire, and START hands on only the rows the type plays by.
TEST(game_server_offers_the_limits_of_the_game_type_picked) {
  World w;
  w.command("sv");
  w.command("map");
  ge::console::Cvars server(true);
  for (const char* name :
       {"fraglimit", "timelimit", "capturelimit", "g_friendlyfire", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  server.find("capturelimit")->value = "8";
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .server = &server, .maps = {"q3ctf1"}, .table = &sm::q3_menu()};
  g.show(host, "host");
  Menu& m = g.main();
  // A free for all: frags end it; no captures, no teammates.
  CHECK(!item(m, "host", "fraglimit")->disabled);
  CHECK(item(m, "host", "capturelimit")->disabled && item(m, "host", "g_friendlyfire")->disabled);
  CHECK(item(m, "host", "capturelimit")->text == "CAPTURE LIMIT");
  CHECK(item(m, "host", "capturelimit")->choice == 5);  // the server's eight
  // A team deathmatch: friendly fire too.
  m.page("host")->find("g_gametype")->choice = 2;
  sm::apply_event({.kind = EventKind::changed, .page = "host", .item = "g_gametype"}, m, host);
  CHECK(!item(m, "host", "fraglimit")->disabled && !item(m, "host", "g_friendlyfire")->disabled);
  CHECK(item(m, "host", "capturelimit")->disabled);
  // Capture the flag: captures in place of frags.
  m.page("host")->find("g_gametype")->choice = 3;
  sm::apply_event({.kind = EventKind::changed, .page = "host", .item = "g_gametype"}, m, host);
  CHECK(item(m, "host", "fraglimit")->disabled);
  CHECK(!item(m, "host", "capturelimit")->disabled && !item(m, "host", "g_friendlyfire")->disabled);
  m.page("host")->find("g_friendlyfire")->on = true;
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "host", .item = "start"}, m, host) ==
        sm::Outcome::close);
  const auto ran = [&](std::string_view line) {
    return std::find(w.ran.begin(), w.ran.end(), line) != w.ran.end();
  };
  CHECK(ran("sv g_gametype 4") && ran("sv capturelimit 8") && ran("sv g_friendlyfire 1"));
  CHECK(!ran("sv fraglimit 0"));
  CHECK(!w.ran.empty() && w.ran.back() == "map q3ctf1");
}

// Each game type keeps its own limits: GAME SERVER shows what a type kept when it is picked or
// the page opens, and keeps what is picked for it.
TEST(game_server_keeps_each_game_types_own_limits) {
  World w;
  w.command("sv");
  w.command("map");
  for (const auto& [name, value] : {std::pair{"ui_ffa_fraglimit", "20"},
                                    {"ui_ffa_timelimit", "0"},
                                    {"ui_tourney_fraglimit", "0"},
                                    {"ui_tourney_timelimit", "15"},
                                    {"ui_team_fraglimit", "0"},
                                    {"ui_team_timelimit", "20"},
                                    {"ui_team_friendly", "1"},
                                    {"ui_ctf_capturelimit", "8"},
                                    {"ui_ctf_timelimit", "30"},
                                    {"ui_ctf_friendly", "0"}})
    w.con.cvars().add({.name = name, .fallback = value});
  ge::console::Cvars server(true);
  for (const char* name :
       {"fraglimit", "timelimit", "capturelimit", "g_friendlyfire", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .server = &server, .maps = {"q3dm1"}, .table = &sm::q3_menu()};
  g.show(host, "host");
  Menu& m = g.main();
  const auto shown = [&m](const char* row) {
    const ge::ui::Item* it = item(m, "host", row);
    return it->choices[static_cast<size_t>(it->choice)];
  };
  const auto pick = [&](const char* row, int choice) {
    m.page("host")->find(row)->choice = choice;
    sm::apply_event({.kind = EventKind::changed, .page = "host", .item = row}, m, host);
  };
  // A free for all opens on its own 20 frags, though the server has none.
  CHECK(shown("fraglimit") == "20" && shown("timelimit") == "NONE");
  // A tournament: no frags, 15 minutes; 20 picked is kept for it.
  pick("g_gametype", 1);
  CHECK(shown("fraglimit") == "NONE" && shown("timelimit") == "15 MIN");
  pick("timelimit", 4);
  CHECK(w.con.cvars().find("ui_tourney_timelimit")->value == "20");
  // A team game: its own 20 minutes, friendly fire on.
  pick("g_gametype", 2);
  CHECK(shown("timelimit") == "20 MIN" && item(m, "host", "g_friendlyfire")->on);
  pick("g_gametype", 3);  // capture the flag: eight captures, half an hour, no friendly fire
  CHECK(shown("capturelimit") == "8" && shown("timelimit") == "30 MIN");
  CHECK(!item(m, "host", "g_friendlyfire")->on);
  pick("g_gametype", 1);  // back to the tournament: what was picked for it
  CHECK(shown("timelimit") == "20 MIN");
  CHECK(w.con.cvars().find("ui_ffa_fraglimit")->value == "20");  // never touched
}

// GAME SERVER's BOTS: the skill and the eleven places beside the player's, the arena's own bots
// at first (open places to the eighth, the rest shut), a team game's sides by halves; START hands
// the game's own server the lines that seat them once the map is up.
// SELECT BOT: ENTER on a place opens the bots by head with the place's own picked and the
// others' marked seated; a head picked and ACCEPT seat it there and go back.
TEST(select_bot_seats_a_places_bot_picked_by_its_head) {
  const std::string bots =
      "{ name Sarge }\n{ name Grunt }\n{ name Major }\n{ name Visor }\n{ name Anarki }\n";
  const std::string arenas = "{ map \"q3dm1\" bots \"anarki sarge\" type \"ffa\" }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"scripts/arenas.txt", std::vector<uint8_t>(arenas.begin(), arenas.end())}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);
  World w;
  for (const char* name : {"sv", "map", "hostdedicated", "stopdedicated"}) w.command(name);
  ge::console::Cvars server(true);
  for (const char* name : {"fraglimit", "timelimit", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con,
                .server = &server,
                .maps = {"q3dm1"},
                .table = &sm::q3_menu(),
                .files = &sp};
  g.show(host, "host");
  Menu& m = g.main();
  Page& places = *m.page("host");
  for (size_t i = 0; i < places.items.size(); i++)
    if (places.items[i].id == "slot1") places.focus = static_cast<int>(i);
  CHECK(item(m, "host", "slot1")->opens == "selectbot");
  MenuInput in;
  in.accept = true;
  g.update(in, false, host, 0.016);
  CHECK(m.top().id == "selectbot");
  CHECK(m.top().title == "SELECT BOT");
  CHECK(item(m, "selectbot", "pick1")->text == "Anarki");
  CHECK(item(m, "selectbot", "pick5")->text == "Visor");
  CHECK(item(m, "selectbot", "pick6")->text.empty() && item(m, "selectbot", "pick6")->disabled);
  CHECK(item(m, "selectbot", "prev")->disabled && item(m, "selectbot", "next")->disabled);
  const sm::Q3BotsShown& shown = sm::q3_bots_shown();
  CHECK(shown.picked == "Anarki");
  CHECK(shown.seated == std::vector<std::string>{"Sarge"});
  CHECK(shown.heads.size() == 16 && shown.heads[2].second == "Major");
  sm::apply_event({.kind = EventKind::activated, .page = "selectbot", .item = "pick3"}, m, host);
  CHECK(shown.picked == "Major" && !item(m, "selectbot", "accept")->disabled);
  sm::apply_event({.kind = EventKind::activated, .page = "selectbot", .item = "accept"}, m, host);
  CHECK(m.top().id == "host");
  const Item* first = item(m, "host", "slot1");
  CHECK(first->choices[static_cast<size_t>(first->choice)] == "Major");
}

TEST(game_server_seats_bots_by_name_skill_and_side) {
  const std::string bots =
      "{ name Sarge }\n{ name Grunt }\n{ name Major }\n{ name Visor }\n{ name Anarki }\n";
  const std::string arenas =
      "{ map \"q3dm1\" bots \"anarki sarge\" type \"ffa\" }\n"
      "{ map \"q3ctf1\" type \"team ctf\" }\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
      {"scripts/bots.txt", std::vector<uint8_t>(bots.begin(), bots.end())},
      {"scripts/arenas.txt", std::vector<uint8_t>(arenas.begin(), arenas.end())}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pak, &error), error);
  ge::vfs::SearchPath sp;
  CHECK_MSG(ge::vfs::add_archive(&sp, "pak0.pak", pak, "baseq3", &error), error);

  World w;
  for (const char* name : {"sv", "map", "hostdedicated", "stopdedicated"}) w.command(name);
  ge::console::Cvars server(true);
  for (const char* name : {"fraglimit", "timelimit", "g_gametype", "maxclients"})
    server.add({.name = name, .fallback = "0"});
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con,
                .server = &server,
                .maps = {"q3dm1", "q3ctf1"},
                .table = &sm::q3_menu(),
                .files = &sp};
  g.show(host, "host");
  Menu& m = g.main();
  CHECK(item(m, "host", "cl_bots") == nullptr);  // Quake's count of bots gives way
  // The bots stand on the page itself, a place a row, each opening SELECT BOT.
  CHECK(item(m, "host", "slot1") != nullptr && item(m, "host", "slot1")->opens == "selectbot");
  const auto pick = [&](std::string_view id) {
    const Item* it = item(m, "host", id);
    return it == nullptr || it->choice < 0 ? std::string()
                                           : it->choices[static_cast<size_t>(it->choice)];
  };
  // A free for all on q3dm1: its own two bots, open places to the eighth, the rest shut.
  sm::apply_event({.kind = EventKind::opened, .page = "host", .item = ""}, m, host);
  CHECK(pick("botskill") == "BRING IT ON");
  CHECK(pick("slot1") == "Anarki" && pick("slot2") == "Sarge");
  CHECK(pick("slot3") == "OPEN" && pick("slot7") == "OPEN" && pick("slot8") == "----");
  CHECK(item(m, "host", "slot1")->text == "PLAYER 2");
  CHECK(item(m, "host", "slot11")->text == "PLAYER 12");
  // A place picked stays while the match stands; START hands the server the lines.
  Item* third = m.page("host")->find("slot3");
  third->choice = static_cast<int>(
      std::find(third->choices.begin(), third->choices.end(), "Major") - third->choices.begin());
  m.page("host")->find("botskill")->choice = 3;
  sm::refresh(m, host);
  CHECK(pick("slot3") == "Major");
  m.page("host")->find("server")->choice = 1;  // the game's own server program
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "host", .item = "start"}, m, host) ==
        sm::Outcome::close);
  CHECK(!w.ran.empty());
  if (w.ran.empty()) return;
  CHECK_MSG(w.ran.back().starts_with("hostdedicated q3dm1 "), w.ran.back());
  CHECK_MSG(w.ran.back().ends_with(
                " sv_mapstart \"kick allbots;addbot Anarki 4;addbot Sarge 4;addbot Major 4\""),
            w.ran.back());
  // Capture the flag: the game's own bots a side, the last place of each shut; sides by halves.
  m.page("host")->find("g_gametype")->choice = 3;
  sm::apply_event({.kind = EventKind::changed, .page = "host", .item = "g_gametype"}, m, host);
  CHECK(pick("slot1") == "Grunt" && pick("slot2") == "Major" && pick("slot3") == "----");
  CHECK(pick("slot6") == "Sarge" && pick("slot8") == "Major" && pick("slot9") == "----");
  CHECK(item(m, "host", "slot5")->text == "BLUE PLAYER 6");
  CHECK(item(m, "host", "slot6")->text == "RED PLAYER 7");
  w.ran.clear();
  sm::apply_event({.kind = EventKind::activated, .page = "host", .item = "start"}, m, host);
  CHECK(!w.ran.empty());
  if (w.ran.empty()) return;
  CHECK_MSG(w.ran.back().find("addbot Grunt 4 blue;addbot Major 4 blue;addbot Sarge 4 red") !=
                std::string::npos,
            w.ran.back());
}

// CINEMATICS: the logo and the opening film always, a tier's film once its tier is won, the
// closing film once the final is; a film plays over the page, which stays open beneath it.
TEST(cinematics_lights_the_films_seen_and_plays_one_over_the_page) {
  World w;
  w.command("cinematic");
  w.con.cvars().add({.name = "g_spVideos", .kind = ge::console::CvarKind::text});
  w.con.cvars().set("g_spVideos", "\\tier1\\1\\tier3\\1", ge::console::Source::local);
  sm::GameMenu g;
  g.add_cvars(w.con);
  w.con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &w.con, .table = &sm::q3_menu()};
  g.show(host, "cinematics");
  Menu& m = g.main();
  CHECK(item(m, "main", "cinematics") != nullptr &&
        item(m, "main", "cinematics")->opens == "cinematics");
  CHECK(m.page("cinematics") != nullptr && m.page("cinematics")->title == "CINEMATICS");
  sm::refresh(m, host);
  CHECK(!item(m, "cinematics", "idlogo")->disabled && !item(m, "cinematics", "intro")->disabled);
  CHECK(!item(m, "cinematics", "tier1")->disabled && item(m, "cinematics", "tier2")->disabled);
  CHECK(!item(m, "cinematics", "tier3")->disabled && item(m, "cinematics", "end")->disabled);
  CHECK(sm::apply_event({.kind = EventKind::activated, .page = "cinematics", .item = "tier3"}, m,
                        host) == sm::Outcome::none);
  CHECK(w.ran == std::vector<std::string>({"cinematic tier3.roq"}));
  // Opened by name from the console, as `ui_cinematics` does.
  g.show(host, "main");
  w.con.execute("pushmenu cinematics");
  g.update(MenuInput{}, false, host, 0.016);
  CHECK_MSG(g.main().top().id == "cinematics", g.main().top().id);
  // The closing film is the final arena's, kept as the eighth tier.
  Page shown = *m.page("cinematics");
  sm::q3_fill_cinematics("\\tier8\\1", shown);
  CHECK(!shown.find("end")->disabled && shown.find("tier1")->disabled);
}
