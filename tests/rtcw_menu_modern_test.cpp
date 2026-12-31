// Return to Castle Wolfenstein's part of the modern menu (games/rtcw/menu/rtcw_modern.cpp): the
// shared pages with its own rows, what ESCAPE offers in the campaign and in a match, the page a
// match is started from, and how its look draws headings, hidden rows and held rows.
//
// ge:summary Test: Wolfenstein in the modern menu: pages, names, ESCAPE, host page, look
// ge:keywords test modern-menu menu_modern rtcw rtcw_modern host-page headings held-row
// ge:skill testing ui
#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "gen3/menu_font.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_host_page.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/modern/modern_menu.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace {

namespace gc = ge::console;
namespace gn = ge::gen3;
namespace sm = shooters_edge::menu;
namespace mm = shooters_edge::menu::modern;
namespace ui = ge::ui;

struct Window {
  gc::Console con;
  sm::GameMenu menu;
  sm::Host host;
  std::string ran;  // the line of the last command that starts a match
  Window() {
    for (const char* c : {"quit", "sv", "newgame", "load", "save", "disconnect", "connect",
                          "openlimbomenu", "+forward", "+moveup"})
      con.add_command(c, "", [](gc::Console&, const gc::Args&) {});
    con.add_command("hostdedicated", "", [this](gc::Console&, const gc::Args& a) {
      ran.clear();
      for (size_t i = 1; i < a.size(); ++i) ran += std::string(a[i]) + "|";
    });
    con.cvars().add({.name = "cg_drawCrosshair", .fallback = "4"});
    con.cvars().add({.name = "r_crosshair", .fallback = "0"});
    con.cvars().add({.name = "cg_noVoiceChats", .fallback = "0"});
    con.cvars().add({.name = "cg_noVoiceText", .fallback = "0"});
    con.cvars().add({.name = "cg_teamChatsOnly", .fallback = "0"});
    con.cvars().add({.name = "cg_noTaunt", .fallback = "0"});
    menu.add_cvars(con);
    host = {.console = &con,
            .maps = {"escape1", "mp_beach", "mp_depot"},
            .table = &menu.set_table(sm::rtcw_menu())};
  }
  ui::Page& page(std::string_view id) {
    menu.show(host, "main");
    if (id != "main") menu.show(host, id);
    menu.update({}, false, host, 0.02);
    return *menu.main().page(id);
  }
  void press(std::string_view row, const ui::MenuInput& in) {
    CHECK_MSG(menu.main().focus(row), std::string(row));
    menu.update(in, false, host, 0.02);
    menu.update({}, false, host, 0.02);
  }
};

std::vector<std::string> ids(const ui::Page& page) {
  std::vector<std::string> out;
  out.reserve(page.items.size());
  for (const ui::Item& it : page.items) out.push_back(it.id);
  return out;
}

bool has(const ui::Page& page, std::string_view id) {
  return std::ranges::find(page.items, id, &ui::Item::id) != page.items.end();
}

gn::MenuFonts letters() {
  gn::MenuFonts f;
  for (gn::MenuFontSheet* sheet : {&f.normal, &f.small, &f.big}) {
    sheet->scale = 3;
    for (gn::MenuGlyph& g : sheet->glyphs) g.height = g.top = g.advance = g.w = g.h = 10;
  }
  return f;
}

bool says(const sm::RtcwLookPage& p, std::string_view text) {
  return std::ranges::any_of(p.pieces, [&](const gn::MenuPiece& m) { return m.text.text == text; });
}

}  // namespace

// Its own rows are found where they were put, on pages that open, and none of the rows and keys it
// said it has no use for is left.
TEST(its_own_rows_and_keys_are_in_the_shared_pages_and_the_useless_ones_are_not) {
  mm::ModernMenu modern;
  const sm::MenuTable* const t = modern.build(sm::rtcw_menu(), nullptr);
  CHECK(t != nullptr);
  if (t == nullptr) return;
  const sm::ModernParts& own = sm::rtcw_modern_parts();
  std::map<std::string, int> seen;
  for (const sm::Entry& e : t->entries) ++seen[std::string(e.page).append("/").append(e.id)];
  for (const sm::Control& c : t->controls) ++seen[std::string("keys/").append(c.command)];
  for (const auto& [row, times] : seen) CHECK_MSG(times == 1, row);
  for (const std::string_view gone : own.without)
    CHECK_MSG(!seen.contains(std::string(gone)), std::string(gone));
  for (const sm::Control& c : own.keys)
    CHECK_MSG(seen.contains(std::string("keys/").append(c.command)), std::string(c.command));
  for (const sm::ModernRow& r : own.rows) {
    const std::string page = std::string(r.entry.page) + "/";
    CHECK_MSG(seen.contains(page + std::string(r.entry.id)), page + std::string(r.entry.id));
    CHECK_MSG(r.after.empty() || seen.contains(page + std::string(r.after)), std::string(r.after));
    const auto opens = [&](const sm::PageTitle& p) { return p.id == r.entry.opens; };
    CHECK_MSG(r.entry.opens.empty() || std::ranges::any_of(t->pages, opens),
              std::string(r.entry.opens));
    // The campaign's difficulties keep the game's words, however long.
    if (r.entry.page != "campaign")
      CHECK_MSG(r.entry.text.size() <= mm::kLongestName, std::string(r.entry.text));
    for (const sm::Choice& c : r.entry.choices)
      CHECK_MSG(c.text.size() <= mm::kLongestValue, std::string(c.text));
  }
}

TEST(escape_offers_saves_in_the_campaign_and_the_team_and_votes_in_a_match) {
  Window w;
  w.host.in_level = true;
  sm::rtcw_menu_now() = {};
  std::vector<std::string> rows = ids(w.page("game"));
  CHECK(rows.size() > 4 && rows[0] == "back" && rows[1] == "save" && rows[2] == "load");
  CHECK(std::ranges::find(rows, "sides") == rows.end());
  sm::rtcw_menu_now().match = true;
  rows = ids(w.page("game"));
  CHECK(rows.size() > 4 && rows[0] == "back" && rows[1] == "sides" && rows[2] == "vote");
  CHECK(std::ranges::find(rows, "save") == rows.end());
  sm::rtcw_menu_now() = {};
}

TEST(a_match_is_started_from_the_host_page) {
  Window w;
  ui::Page& page = w.page("hostmatch");
  CHECK(page.title == "Host" && page.items.front().id == "g_gametype");
  CHECK(page.find("map")->choices == (std::vector<std::string>{"mp_beach", "mp_depot"}));
  CHECK(page.find("g_friendlyFire")->choices.front() == "On");
  CHECK(page.find("bot_minplayers")->choices[1] == "Up to 4");
  w.press("bot_minplayers", {.right = true});
  w.press("start", {.accept = true});
  CHECK_MSG(w.ran.starts_with("mp_beach|g_gametype|5|"), w.ran);
  CHECK_MSG(w.ran.find("|bot_minplayers|4|g_spSkill|2|") != std::string::npos, w.ran);
}

TEST(rows_over_settings_that_take_away_read_the_other_way_round) {
  Window w;
  const auto reads = [&w](std::string_view id) {
    const ui::Item* it = w.page("online").find(id);
    return it != nullptr ? ui::item_value(*it, "On", "Off") : std::string("(no row)");
  };
  CHECK_MSG(reads("cg_noTaunt") == "On", reads("cg_noTaunt"));
  CHECK_MSG(reads("calls") == "Sound and Text", reads("calls"));
  w.con.execute("cg_noTaunt 1; cg_noVoiceText 1");
  CHECK_MSG(reads("cg_noTaunt") == "Off", reads("cg_noTaunt"));
  CHECK_MSG(reads("calls") == "Sound", reads("calls"));
  CHECK(!has(w.page("online"), "msg_filter"));
}

TEST(its_look_draws_headings_and_held_rows_and_no_hidden_one) {
  ui::Menu m;
  m.add_page("main");
  m.add_page(std::string(mm::kSearchPage), "Search");  // the modern menu's pages are up
  ui::Page& page = m.add_page("set", "Set");
  page.items = {{.id = "head_a", .text = "Weapon", .kind = ui::ItemKind::label},
                {.id = "run", .text = "Run", .kind = ui::ItemKind::toggle, .on = true},
                {.id = "loud", .text = "Loud", .kind = ui::ItemKind::slider, .value = 0.5},
                {.id = "deep", .text = "Deep"}};
  page.items[2].disabled = true, page.items[2].why = "Classic";
  page.items[3].advanced = true;
  m.open("set");
  m.page("set")->focus = 1;
  m.show_advanced = false;
  const gn::MenuFonts f = letters();
  const sm::RtcwLookPage simple = sm::rtcw_look_page(m, f, {});
  CHECK(says(simple, "Weapon") && says(simple, "Run:") && says(simple, "On"));
  CHECK(says(simple, "Classic") && !says(simple, "Deep"));
  CHECK(simple.items[3].w == 0 && simple.items[1].w > 0);
  CHECK(std::ranges::none_of(simple.pieces, [](const gn::MenuPiece& q) {
    return q.picture == "ui/assets/sliderbutt_1";  // no track on a row held at one value
  }));
  m.show_advanced = true;
  CHECK(says(sm::rtcw_look_page(m, f, {}), "Deep"));
}

TEST(a_smaller_menu_takes_the_room_its_rows_need_and_stands_as_asked) {
  ui::Menu m;
  m.add_page("main");
  ui::Page& page = m.add_page("set", "Set");
  for (int i = 0; i < 40; ++i)
    page.items.push_back({.id = "r" + std::to_string(i), .text = "Row " + std::to_string(i)});
  page.items.push_back({.id = "back", .text = "Back", .kind = ui::ItemKind::back});
  m.open("set");
  const gn::MenuFonts f = letters();
  const auto shown = [](const sm::RtcwLookPage& l) {
    return std::ranges::count_if(l.items, [](const ui::Rect& r) { return r.w > 0; });
  };
  sm::OwnLookFrame frame{.width = 1280, .height = 960};
  const sm::RtcwLookPage whole = sm::rtcw_look_page(m, f, frame);
  frame.size.scale = 0.5f;
  const sm::RtcwLookPage spread = sm::rtcw_look_page(m, f, frame);
  frame.size.padding = 0.25f;
  const sm::RtcwLookPage padded = sm::rtcw_look_page(m, f, frame);
  frame.size.padding = 0, frame.size.fill = false;
  const sm::RtcwLookPage alone = sm::rtcw_look_page(m, f, frame);
  frame.size.top = true;
  const sm::RtcwLookPage top = sm::rtcw_look_page(m, f, frame);
  CHECK(shown(whole) == 18 && shown(spread) == 35 && shown(alone) == 18 && shown(padded) == 18);
  CHECK(spread.items[0].w == alone.items[0].w && alone.items[0].w == whole.items[0].w / 2);
  CHECK(spread.items[0].h == whole.items[0].h / 2 && alone.items[0].h == spread.items[0].h);
  // At the top the block's own top stands where the whole menu's does.
  CHECK(top.items[0].y < alone.items[0].y && top.items[0].y > 112);
  // The way back stays under the rows, and all of it under the banner.
  for (const sm::RtcwLookPage* l : {&spread, &padded, &alone, &top}) {
    for (const ui::Rect& r : l->items) CHECK(r.w == 0 || (r.y >= 112 && r.bottom() <= 470));
    const float foot = l->items.back().y;
    CHECK(foot - l->items[0].y > 0 && foot > l->items[16].bottom());
  }
  // A page whose rows fit takes no more, whatever is free.
  frame.size = {.scale = 0.5f};
  while (page.items.size() > 5) page.items.erase(page.items.begin());
  page.focus = 0;
  const sm::RtcwLookPage few = sm::rtcw_look_page(m, f, frame);
  CHECK(few.items[0].w == alone.items[0].w && few.items[0].y == alone.items[0].y);
}

TEST(menu_modern_0_brings_its_own_menu) {
  Window w;
  CHECK(w.page("main").find("options")->text == "Settings");
  w.con.execute("menu_modern 0");
  w.menu.update({}, false, w.host, 0.02);
  CHECK(w.host.table == &sm::rtcw_menu());
  CHECK(w.page("main").find("options")->text == "OPTIONS");
}
