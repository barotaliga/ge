// engine/ui/list_page.hpp: a page of rows in letters of one width and of many, in a wide, an
// ordinary and a phone's window: nothing outside, no words over others, the columns that leave, the
// panel's place and what it counts, the keys, the look at one row, the columns a player chose.
//
// ge:summary Tests the list page: letters of two kinds in three windows, columns, panel, keys, look
// ge:keywords test ui list-page columns keys-wrap and-n-more look-page column-setting monospace
// ge:skill ui testing
#include "ui/list_page.hpp"

#include <algorithm>

#include "check.hpp"
#include "ui/draw.hpp"

using namespace ge;
using ui::PageColumn;
using ui::PageLetters;
using ui::Rect;

namespace {

struct Said {
  ui::Vec2 at;
  std::string text;
  ui::LetterRole role;
};

// Letters that write down what they were asked for. `even`: all of one width.
PageLetters letters_of(bool even, std::vector<Said>& said) {
  PageLetters l;
  l.high = 16;
  l.line = 22;
  l.title = 32;
  const auto width = [even](float each) {
    return [=](std::string_view t) {
      float w = 0;
      for (const char c : t) w += even ? each : c == 'i' || c == ' ' || c == '.' ? each / 2 : each;
      return w;
    };
  };
  l.width = width(9);
  l.title_width = width(18);
  l.words = [&said](ui::DrawList&, ui::Vec2 at, std::string_view t, ui::LetterRole role) {
    said.push_back({at, std::string(t), role});
  };
  l.name = [](ui::DrawList&, ui::Vec2, std::string_view) {};
  l.mark = [](ui::DrawList&, const Rect&) {};
  return l;
}

const std::vector<PageColumn> kColumns = {{.id = "name", .head = "NAME", .rests = true},
                                          {.id = "map", .head = "MAP", .goes = 2},
                                          {.id = "mode", .head = "MODE", .goes = 3},
                                          {.id = "ping", .head = "PING", .goes = 1, .right = true}};

ui::ListPage servers(float w, float h) {
  ui::ListPage p;
  p.frame = {0, 0, w, h};
  p.title = "SERVERS";
  p.standing = {"40 servers, 12 hidden by your filters, sorted by ping"};
  p.hint = "a player, a map or a mode";
  p.columns = kColumns;
  p.rows = 40;
  p.row = [](size_t i) {
    return ui::PageRow{.cells = {"the finest server in all of the city " + std::to_string(i),
                                 "aerowalk", "clan arena", std::to_string(20 + 13 * i)}};
  };
  p.side = [](ui::PagePen& pen, const Rect& box) {
    std::vector<ui::PagePen::Line> all;
    all.reserve(40);
    for (int i = 0; i < 40; i++) all.push_back({"player " + std::to_string(i), "30"});
    pen.lines(box, all);
  };
  p.buttons = {{"NEAR", true}, {"PLAYERS"}, {"INSTAGIB OFF"}, {"MODE: EVERY ONE OF THEM"}};
  p.news = "Looking for the best server.";
  p.keys = {"ENTER JOIN", "SPACE LOOK", "F FIND", "TAB FILTERS", "LEFT/RIGHT SORT", "ESC BACK"};
  p.check = true;
  return p;
}

struct Window {
  float w, h;
};
constexpr Window kWindows[] = {{2560, 1080}, {1280, 720}, {390, 844}, {320, 240}};

bool said_that(const std::vector<Said>& said, std::string_view text) {
  return std::any_of(said.begin(), said.end(), [&](const Said& s) { return s.text == text; });
}

}  // namespace

TEST(nothing_stands_outside_or_over_another_in_any_window) {
  for (const bool even : {true, false})
    for (const Window& win : kWindows) {
      std::vector<Said> said;
      ui::DrawList out;
      out.begin(static_cast<int>(win.w), static_cast<int>(win.h));
      const PageLetters l = letters_of(even, said);
      for (const bool typing : {false, true}) {
        ui::ListPage p = servers(win.w, win.h);
        p.typing = p.caret = p.side_needed = typing;
        if (typing) p.typed = std::string(200, 'w');
        const ui::PageBoxes boxes = ui::draw_list_page(out, l, p);
        for (const std::string& f : boxes.faults)
          std::printf("%gx%g: %s\n", win.w, win.h, f.c_str());
        CHECK(boxes.faults.empty());
        CHECK(!boxes.rows.empty());
      }
      ui::LookPage look;
      look.frame = {0, 0, win.w, win.h};
      look.title = "the finest server in all the city";
      look.left = "aerowalk  clan arena  in play";
      look.right = "12 playing, 3 bots, 25 ms";
      look.standing = "AS IT WAS LAST SEEN";
      look.heads = kColumns;
      for (int i = 0; i < 40; i++) look.people.push_back({.cells = {"player", "a", "b", "30"}});
      look.picked = 39;
      look.foot = "10.0.0.1:27500";
      look.keys = servers(1, 1).keys;
      look.check = true;
      const ui::PageBoxes seen = ui::draw_look_page(out, l, look);
      for (const std::string& f : seen.faults) std::printf("%gx%g: %s\n", win.w, win.h, f.c_str());
      CHECK(seen.faults.empty());
    }
}

TEST(a_fault_is_named) {
  std::vector<Said> said;
  ui::DrawList out;
  out.begin(300, 100);
  const PageLetters l = letters_of(true, said);
  ui::PagePen pen(out, l, {0, 0, 300, 100});
  pen.words({10, 10}, 200, "one", ui::LetterRole::plain);
  pen.words({20, 12}, 200, "two", ui::LetterRole::plain);
  pen.words({290, 60}, 200, "three", ui::LetterRole::plain);
  const std::vector<std::string> faults = pen.faults();
  CHECK(faults.size() == 2);
  CHECK(faults[0] == "\"two\" is over \"one\"");
  CHECK(faults[1] == "\"three\" is outside the window");
}

TEST(columns_leave_in_the_order_given_and_line_up) {
  std::vector<Said> said;
  ui::DrawList out;
  out.begin(390, 844);
  const PageLetters l = letters_of(false, said);
  const ui::PageBoxes narrow = ui::draw_list_page(out, l, servers(330, 844));
  CHECK(narrow.no_room == std::vector<std::string>({"mode"}));
  const ui::PageBoxes least = ui::draw_list_page(out, l, servers(150, 844));
  CHECK(least.no_room == std::vector<std::string>({"mode", "map", "ping"}));
  CHECK(least.heads.size() == 1 && least.heads[0].id == "name");

  // A map's name starts at one place on every row, and pings end at one.
  said.clear();
  const ui::PageBoxes wide = ui::draw_list_page(out, l, servers(1600, 844));
  CHECK(wide.no_room.empty());
  float map_at = -1, ping_end = -1;
  for (const Said& s : said) {
    if (s.text == "aerowalk") {
      if (map_at < 0) map_at = s.at.x;
      CHECK(s.at.x == map_at);
    }
    if (s.text == "20" || s.text == "137") {
      const float end = s.at.x + l.width(s.text);
      if (ping_end < 0) ping_end = end;
      CHECK(std::abs(end - ping_end) < 0.01f);
    }
  }
  CHECK(map_at > 0 && ping_end > map_at);
}

TEST(two_names_are_both_told_and_a_row_may_be_one_text) {
  std::vector<Said> said;
  ui::DrawList out;
  out.begin(400, 844);
  const PageLetters l = letters_of(true, said);
  ui::ListPage p;
  p.frame = {0, 0, 400, 844};
  p.title = "DEMOS";
  p.columns = {{.id = "who", .head = "WHO", .rests = true, .pair = " vs "}};
  p.rows = 2;
  p.row = [](size_t i) {
    if (i == 1) return ui::PageRow{.whole = "old match.rec"};
    return ui::PageRow{.cells = {"a team with a name that never seems to end vs blue"}};
  };
  ui::draw_list_page(out, l, p);
  CHECK(said_that(said, "old match.rec"));
  CHECK(std::any_of(said.begin(), said.end(),
                    [](const Said& s) { return s.text.ends_with(".. vs blue"); }));
}

TEST(names_are_cut_last_and_the_shorter_of_two_stays_whole) {
  // Letters all as wide as a figure: 48 across the frame is about 44 for the columns.
  std::vector<Said> said;
  ui::DrawList out;
  const PageLetters l = letters_of(true, said);
  const float w = 48 * l.width("0");
  out.begin(static_cast<int>(w), static_cast<int>(1.5f * w));
  ui::ListPage p;
  p.frame = {0, 0, w, 1.5f * w};
  p.columns = {{.id = "date", .head = "DATE"},
               {.id = "who", .head = "WHO", .rests = true, .pair = " vs "},
               {.id = "score", .head = "SCORE", .right = true},
               {.id = "map", .head = "MAP"}};
  p.rows = 1;
  std::string who;
  p.row = [&](size_t) { return ui::PageRow{.cells = {"2026-12-27", who, "12-34", "dm6"}}; };
  const auto told = [&](const std::string& names) {
    who = names;
    said.clear();
    ui::draw_list_page(out, l, p);
    for (const Said& s : said)
      if (s.text.find(" vs ") != std::string::npos) return s.text;
    return std::string();
  };
  const std::string easy = "Fitthtpc vs Jesper";
  CHECK(told(easy) == easy);  // the columns moved closer
  const std::string one = told("Fitthtpc the great of the north vs Jesper");
  CHECK(one.ends_with(".. vs Jesper") && one.size() > easy.size());
  const std::string two = told("Fitthtpc the great vs Jesper the greatest");
  const size_t mid = two.find(".. vs ");
  CHECK(mid != std::string::npos && mid >= 4 && two.ends_with(".."));
}

TEST(the_buttons_stand_beside_the_search_or_under_it) {
  std::vector<Said> said;
  ui::DrawList out;
  out.begin(1280, 844);
  const PageLetters l = letters_of(true, said);
  const ui::PageBoxes wide = ui::draw_list_page(out, l, servers(1280, 844));
  CHECK(wide.buttons.size() == 4 && wide.buttons[0].y == wide.search.y);
  CHECK(wide.buttons[0].x > wide.search.right() && wide.buttons[3].right() <= 1280);
  const ui::PageBoxes narrow = ui::draw_list_page(out, l, servers(390, 844));
  CHECK(narrow.buttons.size() == 4 && narrow.buttons[0].y > narrow.search.bottom());
  for (const Rect& b : narrow.buttons) CHECK(b.right() <= 390);
  CHECK(narrow.rows[0].y > narrow.buttons[3].bottom());
}

TEST(the_panel_stands_beside_under_or_not_and_counts_what_it_leaves_out) {
  std::vector<Said> said;
  ui::DrawList out;
  out.begin(1280, 720);
  const PageLetters l = letters_of(true, said);
  const ui::PageBoxes beside = ui::draw_list_page(out, l, servers(1280, 720));
  CHECK(beside.side.x > beside.rows[0].right());
  const size_t before = said.size();
  const ui::PageBoxes under = ui::draw_list_page(out, l, servers(390, 844));
  CHECK(under.side.y >= under.rows.back().bottom());
  int counted = 0, players = 0;
  for (size_t i = before; i < said.size(); i++) {
    if (said[i].text.starts_with("player ")) players++;
    if (said[i].text.starts_with("and ")) counted = std::stoi(said[i].text.substr(4));
  }
  CHECK(players > 0 && players + counted == 40);
  // The smallest window keeps the list, till the panel is asked for.
  ui::ListPage small = servers(390, 300);
  CHECK(ui::draw_list_page(out, l, small).side.h == 0);
  small.side_needed = true;
  CHECK(ui::draw_list_page(out, l, small).side.h > 0);
}

TEST(the_search_box_shows_the_end_of_what_is_typed_and_the_keys_wrap) {
  std::vector<Said> said;
  ui::DrawList out;
  out.begin(390, 844);
  const PageLetters l = letters_of(true, said);
  ui::ListPage p = servers(390, 844);
  ui::draw_list_page(out, l, p);
  CHECK(said_that(said, "a player, a map or a mode"));
  p.typing = true;
  p.typed = "somebody whose name goes on and on and on till the end";
  said.clear();
  ui::draw_list_page(out, l, p);
  CHECK(std::any_of(said.begin(), said.end(), [](const Said& s) {
    return s.text.starts_with("..") && s.text.ends_with("till the end");
  }));
  std::vector<float> lines;  // each key by its line, and what it does after it
  for (size_t i = 0; i < said.size(); i++) {
    if (said[i].role != ui::LetterRole::key) continue;
    CHECK(i + 1 < said.size() && said[i + 1].role == ui::LetterRole::faded);
    CHECK(said[i + 1].at.y == said[i].at.y && said[i + 1].at.x > said[i].at.x);
    lines.push_back(said[i].at.y);
  }
  CHECK(lines.size() == p.keys.size() && lines.front() == lines[1] && lines.front() < lines.back());
}

TEST(a_look_draws_the_games_board_or_says_nobody_is_there) {
  std::vector<Said> said;
  ui::DrawList out;
  out.begin(1280, 720);
  const PageLetters l = letters_of(true, said);
  ui::LookPage look;
  look.frame = {0, 0, 1280, 720};
  look.title = "one";
  look.nobody = "Nobody is there.";
  look.standing = "AS IT WAS LAST SEEN";
  ui::draw_look_page(out, l, look);
  CHECK(said_that(said, "Nobody is there.") && said_that(said, "AS IT WAS LAST SEEN"));
  said.clear();
  Rect box;
  look.board = [&](ui::DrawList&, const Rect& r) {
    box = r;
    return true;
  };
  ui::draw_look_page(out, l, look);
  CHECK(!said_that(said, "Nobody is there."));
  CHECK(box.y > 0 && box.bottom() < 720 && box.h > 300);
}

TEST(the_columns_a_player_chose_are_read_and_written) {
  const std::vector<ui::ColumnChoice> two = ui::read_column_choice("ping name nonsense", kColumns);
  CHECK(two.size() == 4);
  CHECK(two[0].id == "ping" && two[0].shown && two[1].id == "name" && !two[2].shown);
  CHECK(ui::write_column_choice(two) == "ping name");
  const std::vector<PageColumn> shown = ui::chosen_columns(two, kColumns);
  CHECK(shown.size() == 2 && shown[0].head == "PING" && shown[1].rests);
  const auto all = ui::read_column_choice("", kColumns);
  CHECK(all.size() == 4 && all[3].shown && all[0].id == "name");
  const auto lines = ui::column_choice_lines(two, kColumns, {"name"}, 1);
  CHECK(lines[1].right == "NO ROOM" && lines[1].role == ui::LetterRole::lit);
  CHECK(lines[2].right == "HIDDEN");
}

TEST(the_foot_keeps_clear_of_its_corners_and_says_which_rows_are_in_view) {
  std::vector<Said> said;
  PageLetters l = letters_of(true, said);
  l.corner_left = 120;
  l.corner_right = 130;
  l.corner_high = 60;
  for (const float w : {1280.0f, 390.0f}) {
    said.clear();
    ui::ListPage p = servers(w, 844);
    p.keys = {"ENTER JOIN", "SPACE LOOK", "ESC BACK"};
    ui::DrawList out;
    out.begin(static_cast<int>(w), 844);
    const ui::PageBoxes boxes = ui::draw_list_page(out, l, p);
    CHECK_MSG(boxes.faults.empty(), boxes.faults.empty() ? "" : boxes.faults[0]);
    size_t keys = 0;
    bool range = false;
    for (const Said& s : said) {
      if (s.role == ui::LetterRole::key) keys++;
      range = range || s.text.ends_with(" of 40");
      const float end = s.at.x + l.width(s.text);
      if (s.at.y + l.high < 844 - 60) continue;
      CHECK_MSG(s.at.x >= 120 && end <= w - 130, s.text);  // in reach of the corners
    }
    CHECK(keys == 3 && range);
  }
}

TEST(the_title_and_the_heads_stand_in_the_games_own_language) {
  std::vector<Said> said;
  std::string title;
  PageLetters l = letters_of(true, said);
  l.name = [&](ui::DrawList&, ui::Vec2, std::string_view t) { title = t; };
  l.told = [](std::string_view word) {
    return std::string(word == "MAP" ? "SPIELKARTE" : word == "SERVERS" ? "SPIELE" : "");
  };
  ui::ListPage p = servers(1280, 720);
  p.hint = "MAP";  // no title and no head: as it is
  ui::DrawList out;
  out.begin(1280, 720);
  const ui::PageBoxes boxes = ui::draw_list_page(out, l, p);
  CHECK_MSG(boxes.faults.empty(), boxes.faults.empty() ? "" : boxes.faults[0]);
  const auto times = [&](std::string_view t) {
    return std::count_if(said.begin(), said.end(), [&](const Said& s) { return s.text == t; });
  };
  CHECK(title == "SPIELE");
  // Whole, though longer than any map's name, and what is not translated in our words.
  CHECK(times("SPIELKARTE") == 1 && times("MAP") == 1 && times("NAME") == 1);

  ui::LookPage look;
  look.frame = {0, 0, 1280, 720};
  look.title = "MAP";  // a server or a map's name: nobody's to translate
  look.heads = kColumns;
  look.people = {{.cells = {"ann", "yard", "duel", "20"}}};
  said.clear();
  ui::draw_look_page(out, l, look);
  CHECK(title == "MAP" && times("SPIELKARTE") == 1);
}
