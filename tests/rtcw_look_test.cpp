// Return to Castle Wolfenstein's menu look and table (games/rtcw/menu/rtcw_look.hpp,
// rtcw_menu.hpp): the root's words either side of the emblem, the strip in a level, a window's rows
// round the one in focus with its tabs and its way back, values and sliders, and the look read from
// files.
//
// ge:summary Tests Return to Castle Wolfenstein's menu look: root, strip, window, tabs, loading
// ge:keywords test rtcw menu own-look rtcw_look_page rtcw_menu root strip tabs rows boxes streaming
// ge:skill ui testing
#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/tga.hpp"
#include "broadcast/broadcast_cfg.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_host_page.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/stream_page.hpp"

namespace {

namespace gn = ge::gen3;
namespace menu = shooters_edge::menu;
namespace ui = ge::ui;
using Kind = gn::MenuPieceKind;

// Every letter ten wide at the font's own size.
gn::MenuFonts letters() {
  gn::MenuFonts f;
  for (gn::MenuFontSheet* sheet : {&f.normal, &f.small, &f.big}) {
    sheet->scale = 3;
    for (gn::MenuGlyph& g : sheet->glyphs) g.height = g.top = g.advance = g.w = g.h = 10;
  }
  return f;
}

const gn::MenuPiece* saying(const menu::RtcwLookPage& p, std::string_view text) {
  const auto at = std::find_if(p.pieces.begin(), p.pieces.end(),
                               [&](const gn::MenuPiece& m) { return m.text.text == text; });
  return at == p.pieces.end() ? nullptr : &*at;
}

bool shows(const menu::RtcwLookPage& p, std::string_view picture) {
  return std::any_of(p.pieces.begin(), p.pieces.end(),
                     [&](const gn::MenuPiece& m) { return m.picture == picture; });
}

void focus(ui::Menu& m, std::string_view id) {
  ui::Page& page = *m.page(m.top().id);
  for (size_t i = 0; i < page.items.size(); ++i)
    if (page.items[i].id == id) page.focus = static_cast<int>(i);
}

// The page `id` opened and filled as the window does it.
void opened(ui::Menu& m, std::string_view id, const std::vector<std::string>& maps = {}) {
  menu::Host host;
  host.table = &menu::rtcw_menu();
  host.maps = maps;
  host.reading = true;
  m.open(id);
  host.table->fill(host, *m.page(id));
}

}  // namespace

TEST(the_root_s_words_stand_either_side_of_the_emblem) {
  ui::Menu m = menu::build_menu(menu::rtcw_menu());
  focus(m, "options");
  const menu::RtcwLookPage p = menu::rtcw_look_page(m, letters(), {});
  CHECK(shows(p, "WOLFICON") && shows(p, "backimage2"));
  const ui::Page& page = m.top();
  CHECK(page.items.front().text == "PLAY" && page.items.back().text == "QUIT");
  float last = 0;
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Rect& r = p.items[i];
    CHECK(r.w > 0 && r.x >= last);
    CHECK(r.x + r.w < 230 || r.x > 410);  // clear of the emblem
    last = r.x + r.w;
  }
  CHECK(last <= 640);
  const gn::MenuPiece* lit = saying(p, "OPTIONS");
  const gn::MenuPiece* plain = saying(p, "PLAY");
  CHECK(lit != nullptr && plain != nullptr && lit->text.colour != plain->text.colour);
}

TEST(options_has_the_streaming_page_with_the_key_as_stars) {
  ge::console::Console con;
  ge::broadcast::StreamSettings settings;
  ge::broadcast::add_stream_cvars(con, &settings);
  ui::Menu m = menu::build_menu(menu::rtcw_menu());
  const ui::Item* row = m.page("options")->find("stream");
  CHECK(row != nullptr && row->text == "STREAMING" && row->opens == menu::kStreamPage);
  m.open("options");
  m.open(menu::kStreamPage);
  CHECK(m.top().title == "STREAMING");
  menu::StreamPage page;
  page.set_desk({.view = [] { return menu::StreamView{.key_kept = true, .says = "Kept."}; }});
  page.fill(m, con, false, false);
  m.focus("go");
  const menu::RtcwLookPage p = menu::rtcw_look_page(m, letters(), {});
  for (const char* text : {"SERVICE:", "STREAM KEY:", "START STREAMING", "FORGET THE KEY", "Kept."})
    CHECK(saying(p, text) != nullptr);
  CHECK(std::ranges::any_of(p.pieces, [](const gn::MenuPiece& piece) {
    return piece.text.text.find("****") != std::string::npos;
  }));
}

TEST(escape_in_a_level_opens_a_strip_over_the_game) {
  ui::Menu m = menu::build_menu(menu::rtcw_menu());
  opened(m, menu::rtcw_menu().in_level);
  menu::OwnLookFrame frame;
  frame.in_level = frame.level_page = true;
  const menu::RtcwLookPage p = menu::rtcw_look_page(m, letters(), frame);
  CHECK(!shows(p, "backimage2") && !shows(p, "menu_select"));
  CHECK(p.items.size() == 6);
  for (const ui::Rect& r : p.items) CHECK(r.y + r.h < 120);
  CHECK(p.items.front().x == 36 && p.items.back().x + p.items.back().w == 606);
  // Nothing under the strip.
  for (const gn::MenuPiece& piece : p.pieces) CHECK(piece.rect.y + piece.rect.h <= 128);
}

TEST(the_strip_offers_saves_in_the_campaign_and_sides_and_votes_in_a_match) {
  ui::Menu m = menu::build_menu(menu::rtcw_menu());
  menu::rtcw_menu_now() = {
      .match = true, .players = {{5, "Hans"}, {7, "Joe Doe"}}, .match_maps = {}};
  opened(m, "game");
  const ui::Page& strip = m.top();
  CHECK(strip.items.size() == 6 && strip.items[0].id == "sides" && strip.items[1].id == "vote");
  opened(m, "vote", {"escape1", "mp_beach", "mp_depot"});
  ui::Page& vote = *m.page("vote");
  const ui::Item* map = vote.find("map");
  CHECK(map != nullptr && map->choices == (std::vector<std::string>{"mp_beach", "mp_depot"}));
  ge::console::Console console;
  std::string asked;
  console.add_command("cmd", "cmd: test", [&](ge::console::Console&, const ge::console::Args& a) {
    asked.clear();
    for (size_t i = 1; i < a.size(); ++i) asked += std::string(a[i]) + " ";
  });
  menu::Host host;
  host.console = &console;
  host.table = &menu::rtcw_menu();
  vote.find("who")->choice = 1;
  CHECK(host.table->act(host, m, {ui::EventKind::activated, "vote", "ask_kick"}));
  CHECK_MSG(asked == "callvote clientkick 7 ", asked);
  vote.find("type")->choice = 1;
  CHECK(host.table->act(host, m, {ui::EventKind::activated, "vote", "ask_type"}));
  CHECK_MSG(asked == "callvote g_gametype 6 ", asked);
  // Only what the server lets be voted on can be picked.
  using namespace shooters_edge::hud;
  menu::rtcw_menu_now().votable = kRtcwVoteKick | kRtcwVoteNext;
  opened(m, "vote", {"mp_beach"});
  for (const char* row : {"map", "ask_map", "type", "ask_type", "restart", "start", "swap"})
    CHECK_MSG(vote.find(row)->disabled, row);
  for (const char* row : {"who", "ask_kick", "next"}) CHECK_MSG(!vote.find(row)->disabled, row);
  menu::rtcw_menu_now().votable = 0;
  opened(m, "game");
  CHECK(m.top().items[1].disabled);
  menu::rtcw_menu_now() = {};
  opened(m, "game");
  CHECK(m.top().items.size() == 6 && m.top().items[0].id == "save" &&
        m.top().items[1].id == "load");
}

TEST(a_page_of_keys_has_its_tabs_on_the_strip_and_back_in_the_corner) {
  ui::Menu m = menu::build_menu(menu::rtcw_menu());
  m.open("controls_shoot");
  const ui::Page& page = m.top();
  const menu::RtcwLookPage p = menu::rtcw_look_page(m, letters(), {});
  size_t tabs = 0, rows = 0;
  for (size_t i = 0; i < page.items.size(); ++i) {
    const ui::Rect& r = p.items[i];
    if (page.items[i].id.starts_with(menu::kTabPrefix)) {
      ++tabs;
      CHECK(r.y > 127 && r.y + r.h < 155);
    } else if (page.items[i].kind == ui::ItemKind::back) {
      CHECK(r.x == 30 && r.y == 450);
    } else if (r.w > 0) {
      ++rows;
      CHECK(r.y >= 155 && r.y + r.h <= 427);
    }
  }
  CHECK(tabs == 5 && rows == 17);
}

TEST(a_long_page_shows_the_rows_round_the_one_in_focus) {
  ui::Menu m;
  m.add_page("main");
  ui::Page& page = m.add_page("long", "LONG");
  for (int i = 0; i < 40; ++i) {
    ui::Item it;
    it.id = it.text = "row" + std::to_string(i);
    page.items.push_back(it);
  }
  m.open("long");
  for (const int at : {0, 20, 39}) {
    m.page("long")->focus = at;
    const menu::RtcwLookPage p = menu::rtcw_look_page(m, letters(), {});
    const auto shown =
        std::count_if(p.items.begin(), p.items.end(), [](const ui::Rect& r) { return r.w > 0; });
    CHECK(shown == 17 && p.items[static_cast<size_t>(at)].w > 0);
  }
}

TEST(a_row_s_words_end_where_its_value_starts) {
  ui::Menu m;
  m.add_page("main");
  ui::Page& page = m.add_page("set", "SET");
  ui::Item run;
  run.id = "run", run.text = "RUN", run.kind = ui::ItemKind::toggle, run.on = true;
  ui::Item loud;
  loud.id = "loud", loud.text = "LOUD", loud.kind = ui::ItemKind::slider, loud.value = 0.5;
  ui::Item name;
  name.id = "name", name.text = "NAME", name.kind = ui::ItemKind::text, name.entry = "BJ";
  page.items = {run, loud, name};
  m.open("set");
  m.page("set")->focus = 2;
  const gn::MenuFonts f = letters();
  const menu::RtcwLookPage p = menu::rtcw_look_page(m, f, {});
  const gn::MenuPiece* words = saying(p, "RUN:");
  const gn::MenuPiece* value = saying(p, "Yes");
  CHECK(words != nullptr && value != nullptr);
  if (words == nullptr || value == nullptr) return;
  CHECK(words->text.x + static_cast<float>(f.width("RUN:", words->text.scale)) + 16 ==
        value->text.x);
  CHECK(saying(p, "BJ_") != nullptr);  // the cursor of the one being typed
  const auto knob = std::find_if(p.pieces.begin(), p.pieces.end(), [](const gn::MenuPiece& q) {
    return q.picture == "ui/assets/sliderbutt_1";
  });
  CHECK(knob != p.pieces.end());
  if (knob != p.pieces.end()) CHECK(knob->rect.x + 6 == value->text.x + 48);
}

// SAVE ON EXIT's hint is longer than the foot is wide: broken between two words, all of it said.
TEST(a_long_hint_stands_on_two_lines) {
  ui::Menu m = menu::build_menu(menu::rtcw_menu());
  m.open("options");
  focus(m, "cfg_save_auto");
  const std::string hint = m.page("options")->find("cfg_save_auto")->hint;
  const menu::RtcwLookPage p = menu::rtcw_look_page(m, letters(), {});
  const gn::MenuPiece* first = nullptr;
  const gn::MenuPiece* second = nullptr;
  for (const gn::MenuPiece& q : p.pieces) {
    if (q.text.text.empty() || q.text.y < 440 || q.text.x < 100) continue;
    (first == nullptr ? first : second) = &q;
  }
  CHECK(first != nullptr && second != nullptr);
  if (first == nullptr || second == nullptr) return;
  CHECK_MSG(std::string(first->text.text) + " " + std::string(second->text.text) == hint,
            std::string(first->text.text) + "|" + std::string(second->text.text));
  CHECK(first->text.y < second->text.y && second->text.y < 480);
}

TEST(every_page_a_row_opens_is_there_and_every_key_has_its_tab) {
  const menu::MenuTable& t = menu::rtcw_menu();
  std::set<std::string_view> pages;
  for (const menu::PageTitle& p : t.pages) pages.insert(p.id);
  for (const menu::Entry& e : t.entries) CHECK(pages.contains(e.page));
  for (const menu::Entry& e : t.entries)
    CHECK(e.opens.empty() || pages.contains(e.opens) || menu::is_controls_page(e.opens) ||
          e.opens == "load" || e.opens == "save");
  CHECK(pages.contains(t.in_level) && pages.contains("leave"));
  CHECK(menu::controls_tabs(menu::controls_of(t)).size() == 5);
}

TEST(the_sounds_row_offers_all_three_older_games) {
  const menu::MenuTable& t = menu::rtcw_menu();
  const auto row = std::ranges::find(t.entries, "cr_sounds", &menu::Entry::id);
  CHECK(row != t.entries.end());
  if (row == t.entries.end()) return;
  for (const std::string_view game : {"q1", "q2", "q3"})
    CHECK_MSG(std::ranges::find(row->choices, game, &menu::Choice::value) != row->choices.end(),
              std::string(game));
}

// The shared row is QuakeWorld's leagues; this game has the common ruleset alone.
TEST(the_ruleset_row_offers_none_and_competition) {
  const menu::MenuTable& t = menu::rtcw_menu();
  const auto row = std::ranges::find(t.entries, "ruleset", &menu::Entry::id);
  CHECK(row != t.entries.end());
  if (row == t.entries.end()) return;
  CHECK(row->choices.size() == 2);
  CHECK(row->choices[0].value == "default" && row->choices[1].value == "competition");
}

TEST(a_save_is_shown_with_its_mission_s_picture) {
  const menu::MenuTable& t = menu::rtcw_menu();
  const auto named = t.save_pictures("s0", "Mission 3: baseout, 4:05");
  CHECK(named.size() == 2 && named[0] == "levelshots/episodeshots/e3");
  CHECK(named[1] == "levelshots/episodeshots/e_unknown");
  CHECK(t.save_pictures("s0", "baseout, 4:05").size() == 1);
  ui::Menu m = menu::build_menu(t);
  m.open("load");
  focus(m, "s1");
  ui::Page& page = *m.page("load");
  const menu::RtcwLookPage none = menu::rtcw_look_page(m, letters(), {});
  CHECK(none.shot == nullptr);
  ui::Image shot;
  page.find("s1")->picture = &shot;
  const menu::RtcwLookPage p = menu::rtcw_look_page(m, letters(), {});
  CHECK(p.shot == &shot && p.shot_at.w > 100);
  const auto row = static_cast<size_t>(page.focus);
  CHECK(p.items[row].x + p.items[row].w < p.shot_at.x);  // the rows leave it room
  focus(m, "s2");
  CHECK(menu::rtcw_look_page(m, letters(), {}).shot == nullptr);
}

TEST(the_look_is_read_from_the_packs_and_refused_without_their_letters) {
  CHECK(menu::load_rtcw_look([](std::string_view, std::vector<uint8_t>&) {
          return std::span<const uint8_t>{};
        }) == nullptr);
}

TEST(the_look_wears_the_enhanced_copies_where_there_are_any) {
  constexpr int kSide = 128, kTimes = 2;
  const std::vector<uint8_t> font(20548);
  const std::vector<uint8_t> sheet = ge::assets::encode_tga(
      {kSide, kSide, std::vector<uint8_t>(size_t{kSide} * kSide * 4, uint8_t{200})});
  const auto packs = [&](std::string_view path, std::vector<uint8_t>&) -> std::span<const uint8_t> {
    if (path.starts_with("fonts/")) return font;
    if (path == "gfx/2d/bigchars.tga" || path == "ui/Smoke.tga") return sheet;
    return {};
  };
  std::vector<std::string> asked;
  const auto copies = [&](std::string_view name, int w, int h, ge::ui::Image* out) -> uint32_t {
    asked.emplace_back(name);
    *out = ge::ui::make_image(w * kTimes, h * kTimes, {1, 1, 1, 1});
    return kTimes;
  };
  const auto plain = menu::load_rtcw_look(packs);
  const auto worn = menu::load_rtcw_look(packs, copies);
  CHECK(plain != nullptr && worn != nullptr);
  if (!plain || !worn) return;
  CHECK(plain->lists.density == 1 && worn->lists.density == kTimes);
  CHECK(plain->lists.glyph_width == worn->lists.glyph_width);
  const auto smoke = worn->book.open("ui/Smoke.tga");
  CHECK(smoke && smoke->width == kSide * kTimes);
  CHECK(asked == std::vector<std::string>({"gfx/2d/bigchars", "ui/smoke"}));
}

TEST(the_menus_may_be_pointed_at_with_three_of_the_weapons) {
  // Each names a picture the packs have, and points up and to the left.
  std::vector<std::string> asked;
  const std::vector<menu::OfferedPointer> all =
      menu::load_pointers(menu::rtcw_pointers(), [&](std::string_view name) {
        asked.emplace_back(name);
        return std::optional(ui::make_image(64, 16, {1, 1, 1, 1}));
      });
  CHECK(all.size() == size_t{menu::kPointerChoices});
  CHECK(asked ==
        std::vector<std::string>({"icons/iconw_knife_1_select", "icons/iconw_luger_1_select",
                                  "icons/iconw_panzerfaust_1_select"}));
  for (const menu::OfferedPointer& p : all) CHECK(!ui::make_pointer(p.art).empty());
  CHECK(menu::rtcw_look().pointer != nullptr && menu::rtcw_look().pointers.size() == all.size());
  // OPTIONS has their row, which starts on the pointer the menus draw themselves.
  const auto rows = menu::rtcw_menu().entries;
  const auto row = std::ranges::find(rows, "m_pointer", &menu::Entry::id);
  CHECK(row != rows.end() && row->page == "options");
  if (row != rows.end())
    CHECK(row->choices.size() == all.size() + 1 && row->choices.front().text == "ORIGINAL");
}

TEST(a_match_is_started_with_what_its_page_says) {
  ui::Menu m = menu::build_menu(menu::rtcw_menu());
  ge::console::Console console;
  std::string line;
  console.add_command("hostdedicated", "hostdedicated: test",
                      [&](ge::console::Console&, const ge::console::Args& a) {
                        line.clear();
                        for (size_t i = 1; i < a.size(); ++i) line += std::string(a[i]) + "|";
                      });
  const std::vector<std::string> maps = {"escape1", "mp_beach", "mp_depot"};
  menu::Host host;
  host.console = &console;
  host.table = &menu::rtcw_menu();
  host.maps = maps;
  host.reading = true;
  CHECK(m.page("multi")->find("host")->opens == menu::kRtcwHostPage);
  m.open(menu::kRtcwHostPage);
  ui::Page& page = *m.page(menu::kRtcwHostPage);
  host.table->fill(host, page);
  CHECK(page.find("map")->choices == (std::vector<std::string>{"mp_beach", "mp_depot"}));
  page.find("map")->choice = 1;
  page.find("g_gametype")->choice = 1;
  page.find("bot_minplayers")->choice = 2;
  page.find("g_userTimeLimit")->choice = 2;
  page.find("sv_password")->entry = "a \"b\" c";
  const ui::MenuEvent start{ui::EventKind::activated, std::string(menu::kRtcwHostPage), "start"};
  CHECK(host.table->act(host, m, start));
  CHECK_MSG(line.starts_with("mp_depot|g_gametype|6|g_userTimeLimit|10|g_maxlives|0|"), line);
  CHECK_MSG(line.find("|bot_minplayers|6|g_spSkill|2|sv_password|") != std::string::npos, line);
  CHECK_MSG(line.find("sv_hostname") == std::string::npos, line);
  // With the campaign's packs alone there is nothing to start.
  host.maps = {"escape1"};
  host.table->fill(host, page);
  CHECK(page.find("start")->disabled && menu::rtcw_host_line(page).empty());
  // The window tells the maps of a match's own packs while the campaign's are mounted.
  menu::rtcw_menu_now().match_maps = {"mp_assault"};
  host.table->fill(host, page);
  CHECK(!page.find("start")->disabled);
  CHECK(menu::rtcw_host_line(page).starts_with("hostdedicated mp_assault "));
  menu::rtcw_menu_now() = {};
}

// `cr_menu se`: every page of this game's lays out clean in Shooter's Edge's own look, in a window
// and on a phone held upright.
TEST(every_page_reads_in_shooters_edge_s_own_menus) {
  ge::console::Console con;
  std::string look;
  con.cvars().bind({.name = "cr_menu", .kind = ge::console::CvarKind::text}, &look);
  con.cvars().set("cr_menu", "se", ge::console::Source::local);
  menu::GameMenu g;
  g.add_cvars(con);
  menu::Host host{.console = &con, .maps = {"mp_beach"}, .table = &g.set_table(menu::rtcw_menu())};
  CHECK(g.ours() && !g.own());
  std::set<std::string> pages;
  for (const menu::PageTitle& p : menu::rtcw_menu().pages) pages.insert(std::string(p.id));
  CHECK(pages.contains("main") && pages.contains("options"));
  for (const std::string& page : pages) {
    g.show(host, page);
    for (const auto& [width, height] : {std::pair{1280, 720}, std::pair{390, 844}}) {
      ui::DrawList dl;
      dl.begin(width, height);
      g.draw(dl, width, height, 0.25);
      CHECK_MSG(dl.size() > 0, page);
      for (const std::string& p : g.problems()) {
        std::string where = page;
        CHECK_MSG(false, where.append(": ").append(p));
      }
    }
  }
}

// SETUP asks for what a match of this game is told: no shirt, skin or axe of the older games.
TEST(setup_holds_only_what_this_game_has) {
  const ui::Menu m = menu::build_menu(menu::rtcw_menu());
  std::vector<std::string> ids;
  for (const ui::Item& i : m.page("setup")->items) ids.push_back(i.id);
  CHECK(ids == (std::vector<std::string>{"name", "cg_autoactivate", "cg_autoReload",
                                         "cg_teamChatsOnly", "back"}));
}
