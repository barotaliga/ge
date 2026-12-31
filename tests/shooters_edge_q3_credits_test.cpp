// Tests: Quake III Arena's credits on the way out
// (games/shooters_edge/games/q3/menu/q3_credits.cpp): the lines laid down the screen, EXIT GAME?'s
// YES opening them, any key quitting, and the game's other own screens still opened by their words
// through the same hook.
//
// ge:summary Tests: Quake III Arena's credits screen: the layout, YES opens it, a key quits
// ge:keywords test q3 credits exit-game quit menu_own own-screen
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_credits_test.cpp
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/menu/q3_credits.hpp"
#include "shooters_edge/games/q3/menu/q3_error_box.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"

namespace {

namespace sm = shooters_edge::menu;

std::span<const uint8_t> fixture(std::string_view path, std::vector<uint8_t>&) {
  static const auto files = sm::q3_look_fixture();
  const auto at = files.find(path);
  return at != files.end() ? std::span<const uint8_t>(at->second) : std::span<const uint8_t>();
}

bool near(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

}  // namespace

TEST(the_names_run_down_the_screen_with_the_red_lines_under_them) {
  const std::vector<sm::Q3CreditsLine> lines = sm::q3_credits_lines();
  CHECK(lines.size() == 20);
  CHECK(lines[0].text == "id Software is:" && near(lines[0].top, 12) && !lines[0].small);
  // A row is 20.25 px; each step is cut to whole px: 28 for a heading, 20 for a name.
  CHECK(lines[1].text == "Programming" && near(lines[1].top, 40));
  CHECK(near(lines[2].top, 60));  // a name one row under its heading
  CHECK(lines[3].text == "Art" && near(lines[3].top, 88));
  CHECK(near(lines[5].top, lines[4].top + 20));  // the art's second line of names
  const sm::Q3CreditsLine& order = lines[18];
  const sm::Q3CreditsLine& rights = lines[19];
  CHECK(order.small && rights.small && lines[17].text == "Eric Webb");
  CHECK(near(order.top, lines[17].top + 27) && near(rights.top, order.top + 16));
  CHECK(near(rights.top, 459));  // all of it on the screen
}

TEST(exit_games_yes_opens_the_credits_and_a_key_quits) {
  const sm::Entry* yes = sm::find_entry("quit", "yes", sm::q3_menu());
  CHECK(yes != nullptr && yes->line == "menu_own credits" && yes->closes);
  CHECK(sm::q3_menu().own_screen == &sm::q3_own_screens());

  ge::console::Console con;
  std::vector<std::string> ran;
  con.add_command("quit", "", [&ran](ge::console::Console&, const ge::console::Args&) {
    ran.emplace_back("quit");
  });
  const sm::OwnScreen& hooks = sm::q3_own_screens();
  std::shared_ptr<void> screen = hooks.open({.console = &con, .words = "credits"});
  CHECK(screen != nullptr);
  CHECK(hooks.update(screen.get(), ge::ui::MenuInput{}, 0.016));  // no key: it stays
  con.execute("");
  CHECK(ran.empty());
  ge::ui::DrawList list;
  hooks.draw(screen.get(), list, 1280, 800, 0);  // no packs: a black screen alone
  CHECK(!hooks.update(screen.get(), ge::ui::MenuInput{.click = true}, 0.016));
  con.execute("");
  CHECK(ran == std::vector<std::string>({"quit"}));
}

TEST(the_other_words_still_reach_the_single_player_screen) {
  ge::console::Console con;
  const sm::OwnScreen& hooks = sm::q3_own_screens();
  CHECK(hooks.open({.console = &con, .words = "say hello"}) == nullptr);  // no report, no screen
  CHECK(hooks.open({.console = &con, .words = "credit"}) == nullptr);
}

TEST(a_key_on_the_credits_in_the_window_quits) {
  ge::console::Console con;
  std::vector<std::string> ran;
  con.add_command("quit", "", [&ran](ge::console::Console&, const ge::console::Args&) {
    ran.emplace_back("quit");
  });
  sm::GameMenu g;
  g.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  sm::Host host{.console = &con, .table = &sm::q3_menu()};
  g.show(host, "quit");
  CHECK(sm::apply_event({.kind = ge::ui::EventKind::activated, .page = "quit", .item = "yes"},
                        g.main(), host) == sm::Outcome::close);
  g.hide();
  for (int k = 0; k < 4; k++) {
    g.update(ge::ui::MenuInput{}, false, host, 0.016);
    con.execute("");
  }
  CHECK(g.open());
  CHECK(g.own_screen_up());
  CHECK(ran.empty());
  g.update(ge::ui::MenuInput{.accept = true}, false, host, 0.016);
  CHECK(!g.open() && !g.own_screen_up());
  con.execute("");
  CHECK(ran == std::vector<std::string>({"quit"}));
}

TEST(the_reason_breaks_between_words_no_wider_than_six_hundred) {
  const std::shared_ptr<const sm::Q3MenuArt> art = sm::load_q3_menu_art(&fixture);
  CHECK(art != nullptr);
  const float size = 27.0f * 0.75f / art->words.height;
  const std::string text =
      "Server disconnected for unknown reason after the map changed and the server stopped "
      "answering the client for a long while";
  const std::vector<std::string> lines = sm::q3_error_lines(art->words, size, text);
  CHECK(lines.size() >= 2);
  std::string joined;
  for (const std::string& line : lines) {
    CHECK(art->words.width(line) * size <= 600);
    CHECK(!line.starts_with(' '));
    joined += (joined.empty() ? "" : " ") + line;
  }
  CHECK(joined == text);
  // A word wider than the box stands on a line of its own.
  const std::string wide(80, 'W');
  CHECK(sm::q3_error_lines(art->words, size, "a " + wide + " b") ==
        std::vector<std::string>({"a", wide, "b"}));
  CHECK(sm::q3_error_lines(art->words, size, "").empty());
}

TEST(a_game_left_for_a_reason_shows_it_on_the_main_page_until_a_key) {
  ge::console::Console con;
  sm::GameMenu g;
  g.add_cvars(con);
  con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
  g.set_table(sm::q3_menu());
  con.cvars().add({.name = "com_errorMessage", .kind = ge::console::CvarKind::text});
  sm::Host host{.console = &con, .table = &sm::q3_menu()};
  // With nothing kept the main page is the root's rows.
  g.show(host, "main");
  con.execute("");
  g.update(ge::ui::MenuInput{}, false, host, 0.016);
  CHECK(!g.own_screen_up());
  CHECK(sm::q3_own_screens().open({.console = &con, .words = "error"}) == nullptr);
  // A kick's reason kept: the main page gives way to it.
  con.cvars().set("com_errorMessage", "Kicked by the server.", ge::console::Source::local);
  g.show(host, "main");
  con.execute("");
  g.update(ge::ui::MenuInput{}, false, host, 0.016);
  CHECK(g.own_screen_up());
  g.update(ge::ui::MenuInput{}, false, host, 0.016);
  CHECK(g.own_screen_up());  // no key: it stays
  g.update(ge::ui::MenuInput{.letter = 'x'}, false, host, 0.016);
  con.execute("");
  g.update(ge::ui::MenuInput{}, false, host, 0.016);
  CHECK(con.cvars().find("com_errorMessage")->value.empty());
  CHECK(!g.own_screen_up() && g.open() && g.main().top().id == "main");
}
