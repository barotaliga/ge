// The modern menu (`menu_modern`, docs/menu-modern.md): every game's tree has the same pages and
// main rows, short names and values, and no way to a page that is not there; a row whose setting
// the console lacks is left out; Quality's names and the rows it sets agree at every level; a row
// over two settings writes both; search opens a row; Reset takes one page back; `menu_modern 0`
// brings the game's own pages.
//
// ge:summary Tests the modern menu: one tree in every game, quality names, paired rows, search,
// ge:summary reset
// ge:keywords test menu modern-menu menu_modern shared-tree quality-names pairs search reset
// ge:skill ui testing
#include "shooters_edge/menu/modern/modern_menu.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"
#include "shooters_edge/view/hand.hpp"

namespace {

namespace gc = ge::console;
namespace sm = shooters_edge::menu;
namespace mm = shooters_edge::menu::modern;
using ge::ui::Item;
using ge::ui::ItemKind;

const sm::MenuTable* const kGames[] = {&sm::q1_menu(), &sm::q2_menu(), &sm::q3_menu()};

// A window's picture, weapon and crosshair settings with the menu's, on a game's pages.
struct Window {
  shooters_edge::look::Picture picture;
  shooters_edge::view::ViewSettings view;
  ge::hud::CrosshairSettings crosshair;
  gc::Console con;
  sm::GameMenu menu;
  sm::Host host;
  explicit Window(const sm::MenuTable& game) {
    shooters_edge::look::add_picture_cvars(con, picture);
    shooters_edge::view::add_view_cvars(con.cvars(), view);
    ge::hud::add_crosshair_cvars(con.cvars(), crosshair);
    for (const char* c : {"quit", "sv", "toggleconsole", "connect"})
      con.add_command(c, "", [](gc::Console&, const gc::Args&) {});
    menu.add_cvars(con);
    host = {.console = &con, .table = &menu.set_table(game)};
  }
  std::string value(std::string_view cvar) {
    const gc::Cvar* c = con.cvars().find(cvar);
    return c != nullptr ? c->value : "(none)";
  }
  const Item* row(std::string_view page, std::string_view id) {
    menu.show(host, "main");
    if (page != "main") menu.show(host, page);
    menu.update({}, false, host, 0.02);
    const ge::ui::Page* p = menu.main().page(page);
    return p != nullptr ? p->find(id) : nullptr;
  }
  std::string reads(std::string_view page, std::string_view id) {
    const Item* it = row(page, id);
    if (it == nullptr) return "(no row)";
    if (it->choice < 0 || static_cast<size_t>(it->choice) >= it->choices.size()) return "(none)";
    return it->choices[static_cast<size_t>(it->choice)];
  }
  void press(const ge::ui::MenuInput& in) {
    menu.update(in, false, host, 0.02);
    menu.update({}, false, host, 0.02);
  }
};

void check_same(const std::string& got, const std::string& want) {
  CHECK_MSG(got == want, "\"" + got + "\", not \"" + want + "\"");
}

}  // namespace

TEST(every_game_has_the_same_pages_with_short_names) {
  for (const sm::MenuTable* game : kGames) {
    mm::ModernMenu modern;
    const sm::MenuTable* t = modern.build(*game, nullptr);
    CHECK(t != nullptr);
    if (t == nullptr) continue;
    const std::string who(game->game);
    std::set<std::string> pages, rows;
    for (const sm::PageTitle& p : t->pages)
      CHECK_MSG(pages.emplace(p.id).second, who + ": page " + std::string(p.id) + " twice");
    for (const char* p : {"options", "setup", "video", "graphics", "effects", "audio", "mouse",
                          "controls", "play", "hud", "crosshair", "online", "remix", "host"})
      CHECK_MSG(pages.contains(p), who + ": no page " + p);
    for (const sm::Entry& e : t->entries) {
      const std::string at = who + ": " + std::string(e.page) + "/" + std::string(e.id);
      CHECK_MSG(pages.contains(std::string(e.page)), at + " is on no page");
      CHECK_MSG(rows.insert(at).second, at + " twice");
      if (!e.opens.empty() && e.opens != "load" && e.opens != "save")
        CHECK_MSG(pages.contains(std::string(e.opens)), at + " opens no page");
      CHECK_MSG(e.text.size() <= mm::kLongestName || e.kind == ItemKind::label,
                at + ": a long name: " + std::string(e.text));
      if (e.page == "host" || e.page == "hostmap" || e.page == "playermodel")
        continue;  // its lists
      for (const sm::Choice& c : e.choices)
        CHECK_MSG(c.text.size() <= mm::kLongestValue,
                  at + ": a long value: " + std::string(c.text));
    }
    const auto text = [&](std::string_view page, std::string_view id) {
      const auto e = std::ranges::find_if(
          t->entries, [&](const sm::Entry& r) { return r.page == page && r.id == id; });
      return e == t->entries.end() ? std::string() : std::string(e->text);
    };
    check_same(text("main", "options"), "Settings");
    check_same(text("main", "multi"), "Multiplayer");
    check_same(text("multi", "join"), "Join");
    check_same(text("multi", "host"), "Host");
    check_same(text("video", "r_quality"), "Quality");
    check_same(text("host", "maxclients"), "Players");
    check_same(text("mouse", "cl_crouch_toggle"), who == "q1" ? "" : "Crouch Key");  // nobody ducks
    check_same(text("mouse", "cl_walk_toggle"), "Walk Key");
    check_same(text("mouse", "cl_zoom_toggle"), "Zoom Key");
    std::set<std::string> keys;
    for (const sm::Control& c : t->controls)
      CHECK_MSG(keys.emplace(c.command).second,
                who + ": the key " + std::string(c.command) + " twice");
    CHECK(keys.contains("weapon 1"));
    CHECK(keys.contains("+forward"));
  }
}

TEST(a_smaller_menu_shows_more_rows_and_stays_in_the_window) {
  Window w(sm::q1_menu());
  w.con.execute("menu_advanced 1");
  w.row("graphics", "back");  // more rows than a page at full size holds
  const ge::ui::Menu& menu = w.menu.main();
  const auto rows = [&](float scale, bool fill) {
    sm::ClassicArt art;
    art.modern = true;
    art.size = {.scale = scale, .fill = fill, .whole_pixels = true};
    const sm::ClassicLayout l = sm::layout_classic(menu, art, 1280, 800);
    int shown = 0;
    for (const ge::ui::Rect& r : l.items) {
      if (r.w <= 0) continue;
      shown++;
      CHECK(r.x >= 0 && r.y >= 0 && r.right() <= 1280 && r.bottom() <= 800);
      CHECK(r.h == 8 * (scale == 1 ? 4.0f : 2.0f));
    }
    return shown;
  };
  const int whole = rows(1, true);
  CHECK(rows(1, false) == whole);
  CHECK(rows(0.5f, false) == whole);  // a smaller copy of the same page
  CHECK(rows(0.5f, true) > whole);    // the room it frees holds more of them
}

// A short page of a smaller menu is one block, in the middle or at the top; `padding` keeps a strip
// free over one at the top and round a page long enough to fill.
TEST(a_smaller_menu_stands_where_the_player_wants_it) {
  Window w(sm::q1_menu());
  const auto span = [&w](const ge::ui::MenuSize& size, int height = 800) {
    sm::ClassicArt art;
    art.modern = true;
    art.size = size;
    const sm::ClassicLayout l = sm::layout_classic(w.menu.main(), art, 1280, height);
    float bottom = 0;
    for (const ge::ui::Rect& r : l.items) bottom = std::max(bottom, r.bottom());
    return std::pair{l.y, bottom};
  };
  w.row("controls", "back");
  w.row("mouse", "back");
  const auto [middle, middle_end] = span({.scale = 0.5f, .whole_pixels = true, .padding = 0.1f});
  CHECK(middle == 200);  // the screen's 400 px in the window's 800
  const auto [top, top_end] =
      span({.scale = 0.5f, .whole_pixels = true, .padding = 0.1f, .top = true});
  CHECK(top == 80 && middle_end - middle == top_end - top);
  CHECK(
      span({.scale = 0.5f, .fill = false, .whole_pixels = true, .padding = 0, .top = true}).first ==
      0);
  // 720 px high the menu's whole steps leave 60 px over at both ends: a smaller one has those too.
  CHECK(span({.scale = 0.5f, .whole_pixels = true, .padding = 0, .top = true}, 720).first == 0);
  CHECK(span({.scale = 1, .whole_pixels = true, .padding = 0.25f, .top = true}).first == 0);
  // A page of more rows takes room both ways, never the strips.
  w.con.execute("menu_advanced 1");
  w.row("graphics", "back");
  const auto [full, full_end] = span({.scale = 0.5f, .whole_pixels = true, .padding = 0.1f});
  CHECK(full >= 80 && full < middle);
  CHECK(full_end <= 720);
}

// A game leaves a shared key out by "keys/<command>"; its save keys stand under Saves; one game's
// own build ends Settings with a row in this menu's letters.
TEST(a_game_leaves_a_shared_key_out_and_adds_keys_under_a_heading) {
  static constexpr std::string_view kWithout[] = {"keys/+use"};
  static constexpr sm::Control kSaveKeys[] = {{"savegame quick", "Quicksave", "Saves"}};
  static constexpr sm::ModernParts kParts = {.without = kWithout, .keys = kSaveKeys};
  sm::MenuTable game = sm::q3_menu();
  game.modern = &kParts;
  mm::ModernMenu menu;
  const sm::MenuTable* t = menu.build(game, nullptr);
  CHECK(t != nullptr);
  if (t == nullptr) return;
  std::vector<std::string> headings;
  for (const sm::Control& c : t->controls) {
    CHECK(c.command != "+use");
    if (headings.empty() || headings.back() != c.tab) headings.emplace_back(c.tab);
  }
  const std::vector<std::string> want = {"Movement", "Weapons", "View",  "Saves",
                                         "Chat",     "Match",   "Demos", "Old Keys"};
  CHECK(headings == want);
  const ge::ui::Menu one = sm::build_menu(*t, false);
  const Item* folder = one.page("options")->find("games");
  CHECK(folder != nullptr && folder->text == "Game Folder");
}

TEST(a_row_whose_setting_the_console_lacks_is_left_out) {
  Window w(sm::q1_menu());
  CHECK(w.row("video", "r_quality") != nullptr);
  CHECK(w.row("video", "vid_hdr") == nullptr);
  CHECK(w.row("video", "vid_ref") == nullptr);  // at the shipped quality: only Classic has two
  w.con.cvars().add({.name = "vid_hdr", .fallback = "0"});
  CHECK(w.row("video", "vid_hdr") != nullptr);  // there once the console has it
}

#if SE_CLASSIC_ENHANCE
TEST(quality_and_the_rows_it_sets_agree_at_every_level) {
  Window w(sm::q1_menu());
  const std::pair<const char*, const char*> levels[] = {{"0", "Classic"},   {"2", "Low"},
                                                        {"4", "Medium"},    {"6", "High"},
                                                        {"9", "Very High"}, {"10", "Ultra"}};
  for (const auto& [level, name] : levels) {
    w.con.execute(std::string("r_quality ") + level);
    check_same(w.reads("video", "r_quality"), name);
    for (const char* page : {"graphics", "effects"}) {
      w.row(page, "back");
      for (const Item& it : w.menu.main().page(page)->items)
        if (it.kind == ItemKind::choice && it.choice >= 0 &&
            static_cast<size_t>(it.choice) < it.choices.size())
          CHECK_MSG(it.choices[static_cast<size_t>(it.choice)] != "Custom",
                    std::string(name) + ": " + it.text + " reads Custom");
    }
  }
  w.con.execute("r_quality 9");
  w.con.execute("r_bloom 0");
  check_same(w.reads("video", "r_quality"), "Custom");
}

TEST(a_row_over_two_settings_writes_both_and_reads_them_back) {
  Window w(sm::q1_menu());
  w.con.execute("r_shadows_live 0");
  check_same(w.reads("graphics", "shadows"), "Off");
  CHECK(w.menu.main().focus("shadows"));
  w.press({.right = true});
  check_same(w.value("r_shadows_live"), "1");
  check_same(w.value("r_shadows_live_quality"), "low");
  check_same(w.reads("graphics", "shadows"), "Low");
}

TEST(reset_takes_the_page_under_it_back_and_no_other) {
  Window w(sm::q1_menu());
  w.con.execute("crosshair_size 2");
  w.con.execute("gamma 0.7");
  w.row("video", "gamma");
  CHECK(w.menu.main().focus("reset"));
  w.press({.accept = true});
  check_same(w.menu.main().top().id, "reset");
  CHECK(w.menu.main().focus("page"));
  w.press({.accept = true});
  check_same(w.menu.main().top().id, "video");
  CHECK(std::stod(w.value("gamma")) == 1.0);
  check_same(w.value("crosshair_size"), "2");  // the Crosshair page keeps what was set there
}
#endif

TEST(search_finds_a_row_and_opens_it) {
  Window w(sm::q1_menu());
  w.row("search", "find");
  ge::ui::Item* find = w.menu.main().page("search")->find("find");
  CHECK(find != nullptr);
  if (find == nullptr) return;
  find->entry = "gamma";
  w.menu.update({}, false, w.host, 0.02);
  const Item* hit = w.menu.main().page("search")->find("hit0");
  CHECK(hit != nullptr);
  if (hit == nullptr) return;
  check_same(hit->text, "Brightness");
  CHECK(hit->choices == std::vector<std::string>{"Video"});
  CHECK(w.menu.main().focus("hit0"));
  w.press({.accept = true});
  check_same(w.menu.main().top().id, "video");
  check_same(w.menu.main().focused()->id, "gamma");
}

TEST(menu_modern_0_brings_the_games_own_pages) {
  for (const sm::MenuTable* game : kGames) {
    Window w(*game);
    CHECK(w.row("main", "options") != nullptr);
    check_same(w.row("main", "options")->text, "Settings");
    w.con.execute("menu_modern 0");
    w.menu.update({}, false, w.host, 0.02);
    CHECK(w.host.table == game);
    CHECK(w.row("main", "options")->text != "Settings");
    w.con.execute("menu_modern 1");
    w.menu.update({}, false, w.host, 0.02);
    check_same(w.row("main", "options")->text, "Settings");
  }
}

TEST(words_in_one_case_are_written_as_names) {
  check_same(mm::title_words("MAX PLAYERS"), "Max Players");
  check_same(mm::title_words("capture the flag"), "Capture the Flag");
  check_same(mm::title_words("join a LAN game"), "join a LAN game");
  check_same(mm::title_words("BFG10K"), "BFG10K");
}
