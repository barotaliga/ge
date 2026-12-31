// games/shooters_edge/menu/server_page: OPTIONS > SERVER SETTINGS filled from a sheet: the first
// page's rows and a row a subpage, the votes marked with an asterisk and a legend, the settings the
// player cannot change dimmed; a row changed at once sends its words; a row a vote decides is
// asked about when the focus leaves it or the page is left (YES sends the vote, NO sends nothing);
// the page asks the window for the sheet as it opens and lets it go when the player leaves; an
// owner's row is dimmed unless the player holds the remote console's password, then sent by it;
// the map row offers the server's map repositories' maps after the player's own.
//
// ge:summary Test: the server settings pages, the vote question, the lines they send
// ge:keywords test server-settings server-page vote-question serversheet asterisk
// ge:skill ui net testing
#include <algorithm>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/server_page.hpp"

namespace sm = shooters_edge::menu;
namespace gs = ge::server;
using namespace ge::ui;

namespace {

struct World {
  ge::console::Console con;
  std::vector<std::string> ran;
  World() {
    for (const char* c : {"cmd", "rcon", "serversheet", "sb_favourite"})
      con.add_command(c, "", [this, c](ge::console::Console&, const ge::console::Args& a) {
        ran.push_back(std::string(c) + (a.size() > 1 ? " " + a.rest(0) : ""));
      });
  }
  bool sent(const std::string& line) const {
    return std::find(ran.begin(), ran.end(), line) != ran.end();
  }
};

gs::SettingsSheet sheet() {
  gs::SettingsSheet s;
  s.whole = true;
  s.revision = 1;
  gs::SheetRow map{.name = "map", .words = "Map", .value = "dm3", .values = "TEXT: a map"};
  map.how = gs::SheetHow::vote;
  gs::SheetRow frags{.name = "fraglimit",
                     .words = "Frag limit",
                     .value = "20",
                     .values = "0: no limit; 1..N: that many frags"};
  frags.how = gs::SheetHow::vote;
  gs::SheetRow dm{.name = "deathmatch",
                  .words = "Deathmatch mode",
                  .value = "3",
                  .values = "1: one; 2: two; 3: three; 4: four; 5: five",
                  .line = "dmm%v"};
  dm.how = gs::SheetHow::direct;
  gs::SheetRow fps{.name = "maxfps", .words = "Packets a second", .group = "Server", .value = "77"};
  gs::SheetRow jump{.name = "speedjump:3",
                    .words = "Easy jump for Ann",
                    .group = "Player help",
                    .value = "off",
                    .values = "off: not granted; on: granted",
                    .line = "vote speedjump 3 %v"};
  jump.how = gs::SheetHow::vote;
  for (gs::SheetRow r : {map, frags, dm, fps, jump}) gs::sheet_put(s, std::move(r));
  return s;
}

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const Page* p = m.page(page);
  return p ? p->find(id) : nullptr;
}

}  // namespace

// Quake II's is on MORE OPTIONS, its OPTIONS holding the game's own rows.
TEST(the_options_page_opens_server_settings_in_both_games) {
  for (const sm::MenuTable* t : {&sm::classic_menu(), &sm::q2_menu()}) {
    const Menu m = sm::build_menu(*t);
    const Item* row = item(m, t == &sm::q2_menu() ? "moreoptions" : "options", "server");
    CHECK(row != nullptr && row->opens == "server" && m.page("server") != nullptr);
  }
}

TEST(the_pages_show_the_sheet_votes_marked_and_fixed_rows_dimmed) {
  const gs::SettingsSheet s = sheet();
  Menu m = sm::build_menu();
  sm::ServerPage page;
  page.fill(m, &s, {"dm2", "dm3", "e1m2"}, false, false);
  const Page& first = *m.page("server");
  CHECK(first.items[0].id == "map" && first.items[0].text == "MAP*");
  CHECK_MSG(first.items[0].choices.size() == 3 &&
                first.items[0].choices[static_cast<size_t>(first.items[0].choice)] == "dm3",
            std::to_string(first.items[0].choices.size()));
  const Item* frags = item(m, "server", "fraglimit");
  CHECK(frags != nullptr && frags->text == "FRAG LIMIT*" && frags->choices[0] == "NO LIMIT");
  CHECK(frags->choices[static_cast<size_t>(frags->choice)] == "20");
  CHECK(item(m, "server", "deathmatch")->text == "DEATHMATCH MODE");  // changed at once: no mark
  CHECK(item(m, "server", "server/Server") != nullptr);
  CHECK(item(m, "server", "server/Player help") != nullptr);
  CHECK(item(m, "server", "legend") != nullptr);
  CHECK(item(m, "server/Server", "maxfps")->disabled);
  CHECK(item(m, "server/Player help", "speedjump:3") != nullptr);
  // Quake II's words in small letters.
  Menu q = sm::build_menu(sm::q2_menu());
  page.fill(q, &s, {}, true, false);
  CHECK(item(q, "server", "fraglimit")->text == "frag limit*");
  // No sheet: the page says so.
  Menu none = sm::build_menu();
  page.fill(none, nullptr, {}, false, true);
  CHECK(item(none, "server", "none") != nullptr && item(none, "server", "back")->disabled);
}

TEST(a_row_changed_at_once_sends_its_words) {
  World w;
  const gs::SettingsSheet s = sheet();
  Menu m = sm::build_menu();
  m.open("server");
  sm::ServerPage page;
  page.event({EventKind::opened, "server", ""}, m, w.con);
  CHECK(w.sent("serversheet open") && page.open());
  page.fill(m, &s, {}, false, false);
  CHECK(m.focus("deathmatch"));
  for (const MenuEvent& e : m.input(MenuInput{.right = true})) page.event(e, m, w.con);
  CHECK_MSG(w.sent("cmd dmm4"), w.ran.empty() ? "" : w.ran.back());
  CHECK(w.sent("serversheet changed"));
}

TEST(leaving_a_row_turned_for_a_vote_asks_first) {
  World w;
  const gs::SettingsSheet s = sheet();
  Menu m = sm::build_menu();
  m.open("options");
  m.open("server");
  sm::ServerPage page;
  page.event({EventKind::opened, "server", ""}, m, w.con);
  page.fill(m, &s, {}, false, false);
  CHECK(m.focus("fraglimit"));
  for (const MenuEvent& e : m.input(MenuInput{.right = true})) page.event(e, m, w.con);
  CHECK(page.pending_name() == "fraglimit" && page.pending_value() == "25");
  CHECK(!w.sent("cmd vote fraglimit 25"));  // nothing until the player leaves the row
  // The focus moves on: the question.
  const std::string before = m.top().id;
  for (const MenuEvent& e : m.input(MenuInput{.down = true})) page.event(e, m, w.con);
  page.after(m, before, "fraglimit", w.con);
  CHECK_MSG(m.top().id == sm::kVotePage, m.top().id);
  CHECK_MSG(item(m, sm::kVotePage, "what")->text == "FRAG LIMIT: 20 TO 25",
            item(m, sm::kVotePage, "what")->text);
  CHECK(m.focused() != nullptr && m.focused()->id == "yes");
  for (const MenuEvent& e : m.input(MenuInput{.accept = true})) page.event(e, m, w.con);
  CHECK(w.sent("cmd vote fraglimit 25"));
  CHECK(page.pending_name().empty() && m.top().id == "server");
  // Again, and back out of the page: asked, and NO sends nothing.
  w.ran.clear();
  page.fill(m, &s, {}, false, false);
  CHECK(m.focus("fraglimit"));
  for (const MenuEvent& e : m.input(MenuInput{.left = true})) page.event(e, m, w.con);
  CHECK(page.pending_value() == "15");
  for (const MenuEvent& e : m.input(MenuInput{.back = true})) page.event(e, m, w.con);
  CHECK(m.top().id == sm::kVotePage);
  CHECK(m.focus("no"));
  for (const MenuEvent& e : m.input(MenuInput{.accept = true})) page.event(e, m, w.con);
  CHECK(!w.sent("cmd vote fraglimit 15") && page.pending_name().empty());
  // Out of every page of it: the sheet let go.
  page.after(m, m.top().id, "", w.con);
  CHECK_MSG(w.sent("serversheet close"), m.top().id);
  CHECK(!page.open());
}

TEST(the_window_opens_a_page_of_it_directly) {
  World w;
  const gs::SettingsSheet s = sheet();
  sm::GameMenu menu;
  menu.add_cvars(w.con);  // as the window does: the menu knows its console
  sm::Host host{.console = &w.con, .sheet = &s};
  menu.show(host, "server/Player help");
  CHECK_MSG(menu.main().top().id == "server/Player help", menu.main().top().id);
  CHECK(w.sent("serversheet open"));
  CHECK(menu.main().top().find("speedjump:3") != nullptr);
  menu.hide();
  CHECK(w.sent("serversheet close"));
}

TEST(an_owners_row_is_changed_over_the_remote_console_by_its_password_holder) {
  World w;
  gs::SettingsSheet s;
  s.whole = true;
  s.revision = 1;
  gs::SheetRow tl{.name = "timelimit",
                  .words = "Time limit",
                  .value = "10",
                  .values = "0: no limit; 1..30: that many minutes"};
  tl.how = gs::SheetHow::admin;
  gs::sheet_put(s, tl);
  Menu m = sm::build_menu();
  m.open("server");
  sm::ServerPage page;
  page.event({EventKind::opened, "server", ""}, m, w.con);
  page.fill(m, &s, {}, false, false);
  CHECK(item(m, "server", "timelimit")->disabled);  // no password: the owner's alone
  page.owner(true);
  page.fill(m, &s, {}, false, false);
  const Item* row = item(m, "server", "timelimit");
  CHECK(row != nullptr && !row->disabled && row->text == "TIME LIMIT");  // at once: no mark
  CHECK(m.focus("timelimit"));
  for (const MenuEvent& e : m.input(MenuInput{.right = true})) page.event(e, m, w.con);
  CHECK_MSG(w.sent("rcon timelimit 11"), w.ran.empty() ? "" : w.ran.back());
  CHECK(!w.sent("cmd timelimit 11") && w.sent("serversheet changed"));
}

// "0: no limit; 1..N: that many captures" at 8 read THAT MANY CAPTURES, a host's name THE SERVER'S
// NAME: the meaning of a range or a kind of value is not the value's.
TEST(a_value_the_grammar_only_ranges_over_shows_itself) {
  World w;
  gs::SettingsSheet s;
  s.whole = true;
  s.revision = 1;
  gs::sheet_put(s, {.name = "capturelimit",
                    .words = "Capture limit",
                    .value = "8",
                    .values = "0: no limit; 1..N: that many captures"});
  gs::sheet_put(
      s, {.name = "sv_hostname", .words = "Name", .value = "den", .values = "TEXT: its name"});
  Menu m = sm::build_menu();
  sm::ServerPage page;
  page.fill(m, &s, {}, false, false);
  const auto now = [&m](std::string_view id) {
    const Item* it = item(m, "server", id);
    return it != nullptr ? it->choices[static_cast<size_t>(it->choice)] : std::string("none");
  };
  CHECK_MSG(now("capturelimit") == "8", now("capturelimit"));
  CHECK_MSG(now("sv_hostname") == "den", now("sv_hostname"));
  CHECK(item(m, "server", "capturelimit")->choices[0] == "NO LIMIT");
}

TEST(add_to_favorites_keeps_the_server_joined_and_shows_only_on_a_server) {
  World w;
  const gs::SettingsSheet s = sheet();
  Menu m = sm::build_menu();
  m.open("server");
  sm::ServerPage page;
  page.event({EventKind::opened, "server", ""}, m, w.con);
  page.fill(m, &s, {}, false, false);
  const Item* add = item(m, "server", "favourite");
  CHECK(add != nullptr && add->text == "ADD TO FAVORITES" && !add->disabled);
  page.event({EventKind::activated, "server", "favourite"}, m, w.con);
  CHECK(w.sent("sb_favourite"));
  Menu none = sm::build_menu();
  page.fill(none, nullptr, {}, false, true);
  CHECK(item(none, "server", "favourite") == nullptr);
}

TEST(the_map_row_offers_the_server_s_repository_maps_after_the_player_s) {
  const std::vector<std::string> repos{"aerowalk", "dm3", "ztndm3"};
  const std::vector<std::string> maps = sm::server_page_maps({"start", "DM3", "dm2"}, &repos);
  CHECK((maps == std::vector<std::string>{"start", "DM3", "dm2", "aerowalk", "ztndm3"}));
  CHECK((sm::server_page_maps({"dm2"}, nullptr) == std::vector<std::string>{"dm2"}));
  const gs::SettingsSheet s = sheet();
  Menu m = sm::build_menu();
  sm::ServerPage page;
  page.fill(m, &s, maps, false, false);
  const Item* map = item(m, "server", "map");
  CHECK_MSG(map != nullptr && map->choices.size() == 6, std::to_string(map->choices.size()));
}
