// Tests the recordings page: the letters as keys and as a search, the row kept while the library
// reads on, a refused recording, the board's order, the columns, the places, the folders and the
// engine's look at five sizes.
//
// ge:summary Tests the recordings page: typing, the kept row, scores, folders, play, the look
// ge:keywords test recordings-page demos-page search typing scoreboard folders columns
// ge:skill ui replay testing
#include "replay/recordings_page.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "temp_dir.hpp"

using namespace ge::replay;

namespace {

RecordingFacts match(std::string name, std::string map, int64_t start_s) {
  RecordingFacts f;
  f.path = "/pack/" + name;
  f.name = std::move(name);
  f.map = std::move(map);
  f.start_s = start_s;
  f.read = ReadState::ok;
  return f;
}

struct Desk {
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings{.library = &library, .own = {"/own"}, .folders = ""};
  RecordingsPage page;
  std::string refuse;
  Desk() {
    add_library_settings(con, settings);
    page.add_settings(con.cvars());
  }
  void open(std::vector<RecordingFacts> packed) {
    page.open({&library, &settings, &con.cvars(), std::move(packed),
               [this](const RecordingFacts&, std::string& why) {
                 why = refuse;
                 return refuse.empty();
               }});
  }
  RecordingsResult press(bool RecordingsInput::*key) {
    RecordingsInput in;
    in.*key = true;
    return page.input(in);
  }
  void type(std::string text) {
    RecordingsInput in;
    in.typed = std::move(text);
    page.input(in);
  }
};

std::vector<RecordingFacts> three() {
  return {match("a.rec", "keep", 1000000), match("b.rec", "keep yard", 3000000),
          match("c.rec", "well", 2000000)};
}

}  // namespace

TEST(every_setting_the_page_adds_has_words_the_console_reads) {
  Desk d;
  for (const ge::console::Cvar* v : d.con.cvars().sorted())
    CHECK_MSG(ge::console::words_fault(*v).empty(), v->name + ": " + ge::console::words_fault(*v));
}

TEST(words_are_searched_as_they_are_typed) {
  Desk d;
  d.open(three());
  CHECK(d.page.count() == 3 && !d.page.typing());
  CHECK(d.page.selection()->name == "b.rec");  // the newest
  d.type("f");
  CHECK(d.page.typing() && d.page.words().empty());
  d.type("keep");
  CHECK(d.page.count() == 2);
  d.type(" ");  // a letter: he is typing
  d.type("yard");
  CHECK(d.page.words() == "keep yard" && d.page.count() == 1);
  d.type("ö");
  d.press(&RecordingsInput::erase);
  CHECK(d.page.words() == "keep yard");
  d.press(&RecordingsInput::accept);  // to the list, the words stay
  CHECK(!d.page.typing() && d.page.count() == 1);
  CHECK(d.press(&RecordingsInput::back) == RecordingsResult::none);  // the words go first
  CHECK(d.page.words().empty() && d.page.count() == 3);
  CHECK(d.press(&RecordingsInput::back) == RecordingsResult::leave);
}

TEST(space_opens_the_scores_and_closes_them) {
  Desk d;
  d.open(three());
  d.type(" ");
  CHECK(d.page.view() == RecordingsView::board);
  d.type(" ");
  CHECK(d.page.view() == RecordingsView::list);
  d.type(" ");
  CHECK(d.press(&RecordingsInput::back) == RecordingsResult::none);
  CHECK(d.page.view() == RecordingsView::list);
  d.type(" ");
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
}

TEST(up_from_the_first_row_walks_to_the_buttons_and_the_search) {
  Desk d;
  d.open(three());
  d.press(&RecordingsInput::up);
  CHECK(d.page.on_folders());
  d.press(&RecordingsInput::up);
  CHECK(d.page.typing());
  d.press(&RecordingsInput::down);
  CHECK(!d.page.typing() && !d.page.on_folders() && d.page.selected() == 0);
}

TEST(the_columns_are_the_player_s_to_order_and_to_hide) {
  Desk d;
  d.open(three());
  d.type("c");
  CHECK(d.page.view() == RecordingsView::columns && d.page.column_rows().size() == 5);
  d.press(&RecordingsInput::accept);  // the date goes
  d.press(&RecordingsInput::down);
  d.press(&RecordingsInput::right);  // who, after the score
  CHECK_MSG(d.con.cvars().find("menu_demo_columns")->value == "score who mode map",
            d.con.cvars().find("menu_demo_columns")->value);
  d.press(&RecordingsInput::back);
  CHECK(d.page.columns() == (std::vector{RecordingColumn::score, RecordingColumn::who,
                                         RecordingColumn::mode, RecordingColumn::map}));
  CHECK(write_columns(read_columns("map nonsense map date")) == "map date");
  CHECK(write_columns(read_columns("")) == "date who score mode map");
}

TEST(what_cannot_be_played_says_why_and_the_page_stays) {
  Desk d;
  std::vector<RecordingFacts> all = three();
  all[1].read = ReadState::refused;
  all[1].why = "This demo is cut short.";
  d.open(all);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::none);
  CHECK(d.page.note() == "This demo is cut short.");
  d.press(&RecordingsInput::down);
  CHECK(d.page.note().empty());
  d.refuse = "You do not have the map well.";
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::none);
  CHECK(d.page.note() == d.refuse);
  d.refuse.clear();
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "c.rec");
}

TEST(the_picked_row_stays_picked_while_more_are_read) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_recordings_page";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  Desk d;
  d.library.set_extensions({".rec"});
  d.library.set_settling(0);
  d.library.set_folders({dir.string()});
  d.library.set_reader(
      [](const std::string& path, RecordingFacts& out, std::string&) {
        out.map = "well";
        out.start_s = path.find("new") != std::string::npos ? 5000000 : 1000;
        return true;
      },
      "1");
  std::ofstream(dir / "old.rec") << "x";
  std::ofstream(dir / "older.rec") << "x";
  d.library.run_now();
  d.open({});
  CHECK(d.page.count() == 2);
  // Till he picks one it is the first, whatever is read in over it.
  std::ofstream(dir / "new0.rec") << "x";
  d.library.run_now();
  d.page.refresh();
  CHECK(d.page.selected() == 0 && d.page.selection()->name == "new0.rec");
  fs::remove(dir / "new0.rec");
  d.library.run_now();
  d.page.refresh();
  CHECK(d.page.count() == 2);
  d.press(&RecordingsInput::end);
  const std::string picked = d.page.selection()->path;
  std::ofstream(dir / "new.rec") << "x";
  d.library.run_now();
  d.page.refresh();
  CHECK(d.page.count() == 3);
  CHECK(d.page.row(0).name == "new.rec");
  CHECK(d.page.selection()->path == picked);
}

TEST(a_board_lists_the_better_team_first_and_watchers_last) {
  RecordingFacts f;
  f.teamplay = true;
  f.teams = {{"blue", 12}, {"red", 30}};
  const auto who = [&](const char* name, const char* team, int32_t score, bool watched) {
    RecordedPlayer p;
    p.name = name, p.team = team, p.score = score, p.spectator = watched;
    f.players.push_back(p);
  };
  who("watcher", "", 99, true);
  who("b1", "blue", 12, false);
  who("r1", "red", 10, false);
  who("r2", "red", 20, false);
  CHECK(board_order(f) == (std::vector<size_t>{3, 2, 1, 0}));
  CHECK(who_text(f, {}) == "red vs blue" && score_text(f) == "30-12");
  f.teams.clear();
  f.teamplay = false;
  CHECK(who_text(f, {}) == "r2 and 2 more" && score_text(f) == "20");
}

TEST(folders_are_added_changed_and_removed) {
  Desk d;
  d.open({});
  d.press(&RecordingsInput::folders);
  CHECK(d.page.view() == RecordingsView::folders && d.page.folders().size() == 1);
  CHECK(d.page.folder_selected() == 1);  // on the row that adds one
  d.press(&RecordingsInput::up);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::none);  // the game's own stays
  CHECK(!d.page.note().empty());
  d.press(&RecordingsInput::down);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::pick_folder);
  CHECK(d.page.pick_from().empty());
  d.page.folder_picked("");  // the chooser closed
  CHECK(d.page.folders().size() == 1);
  d.page.folder_picked("/my demos");
  CHECK(d.settings.folders == "'/my demos'" && d.page.folders().size() == 2);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::pick_folder);
  CHECK(d.page.pick_from() == "/my demos");
  d.page.folder_picked("/other");
  CHECK(d.settings.folders == "/other");
  d.press(&RecordingsInput::remove);
  CHECK(d.settings.folders.empty() && d.page.folders().size() == 1);
  d.press(&RecordingsInput::back);
  CHECK(d.page.view() == RecordingsView::list);
}

// A demo that names nobody stands in its columns under its file's name; one not read yet is its
// name alone. One player's score is no result.
TEST(a_row_tells_what_its_file_tells) {
  RecordingFacts nobody = match("tour.rec", "keep", 3000000), alone = match("run.rec", "well", 2),
                 unread = match("later.rec", "", 1);
  RecordedPlayer p;
  p.name = "ada", p.score = -1;
  alone.players = {p};
  unread.read = ReadState::waiting;
  Desk d;
  d.open({nobody, alone, unread});
  CHECK(d.page.label(0).empty() && d.page.cell(0, RecordingColumn::who) == "tour.rec");
  CHECK(d.page.cell(0, RecordingColumn::map) == "keep");
  CHECK(d.page.cell(1, RecordingColumn::who) == "ada");
  CHECK(d.page.cell(1, RecordingColumn::score).empty());
  CHECK(d.page.label(2) == "later.rec");
}

// In a narrow window the mode leaves first and the map stays; in a wide one the board stands beside
// the list from 80 letters across.
TEST(a_window_with_little_room_keeps_the_map_and_the_rows) {
  Desk d;
  RecordingFacts f = match("a.rec", "keep yard", 1000000);
  f.mode = "4on4";
  RecordedPlayer p;
  p.team = "red", p.name = "ada";
  f.players = {p};
  f.teams = {{"red", 120}, {"blue", 90}};
  d.open({f});
  std::vector<std::string> said;
  ge::ui::PageLetters blocks;
  blocks.high = blocks.title = 16;
  blocks.line = 18;
  blocks.width =
      blocks.title_width = [](std::string_view t) { return 16 * static_cast<float>(t.size()); };
  float map_x = -1, board_x = -1;
  blocks.words = [&](ge::ui::DrawList&, ge::ui::Vec2 at, std::string_view t, ge::ui::LetterRole) {
    said.emplace_back(t);
    if (t == "MAP") map_x = at.x;
    if (t == "PLAYER") board_x = at.x;
  };
  blocks.name = [](ge::ui::DrawList&, ge::ui::Vec2, std::string_view) {};
  blocks.mark = [](ge::ui::DrawList&, const ge::ui::Rect&) {};
  const auto says = [&](std::string_view t) {
    return std::find(said.begin(), said.end(), t) != said.end();
  };
  ge::ui::DrawList out;
  out.begin(560, 844);
  d.page.draw(out, blocks);
  CHECK(says("MAP") && !says("MODE"));
  said.clear();
  out.begin(1280, 720);
  d.page.draw(out, blocks);
  CHECK(says("WHO") && says("MAP") && map_x > 0 && board_x > map_x);
  CHECK(d.page.problems().empty());
}

TEST(every_view_fits_every_screen_and_its_rows_answer_the_pointer) {
  Desk d;
  d.open(three());
  // Letters all of one width, as wide as they are high.
  ge::ui::PageLetters blocks;
  blocks.high = blocks.title = 16;
  blocks.line = 18;
  blocks.width =
      blocks.title_width = [](std::string_view t) { return 16 * static_cast<float>(t.size()); };
  blocks.words = [](ge::ui::DrawList&, ge::ui::Vec2, std::string_view, ge::ui::LetterRole) {};
  blocks.name = [](ge::ui::DrawList&, ge::ui::Vec2, std::string_view) {};
  blocks.mark = [](ge::ui::DrawList&, const ge::ui::Rect&) {};
  const ge::ui::MenuStyle style;
  for (const auto& [w, h] :
       {std::pair{1280, 720}, {1280, 800}, {640, 480}, {2560, 1440}, {390, 844}}) {
    const std::string at = std::to_string(w) + "x" + std::to_string(h) + " ";
    ge::ui::DrawList out;
    out.begin(w, h);
    const auto fits = [&](const std::string& what) {
      const auto none = [&](const char* letters) {
        const std::vector<std::string> found = d.page.problems();
        CHECK_MSG(found.empty(), std::format("{}{}, {}: {}", at, letters, what,
                                             found.empty() ? std::string() : found[0]));
      };
      d.page.draw(out, style);
      none("the engine's letters");
      d.page.draw(out, blocks);
      none("blocks");
    };
    fits("list");
    for (const char* key : {" ", "c", "f", "t", "x", "g"}) {
      d.type(key);
      fits(key);
      d.press(&RecordingsInput::back);
    }
    d.press(&RecordingsInput::folders);
    fits("folders");
    d.press(&RecordingsInput::back);
  }
  RecordingsPage::Boxes boxes;
  boxes.rows = {{0, 0, 100, 10}, {0, 10, 100, 10}, {0, 20, 100, 10}};
  d.page.take_boxes(std::move(boxes));
  RecordingsInput in;
  in.pointer = {50, 15};
  in.click = true;
  CHECK(d.page.input(in) == RecordingsResult::none);  // the first click picks it
  CHECK(d.page.selection()->name == "c.rec");
  CHECK(d.page.input(in) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "c.rec");
}

TEST(a_press_on_the_heads_the_scores_or_half_a_button_does_what_it_shows) {
  Desk d;
  d.open(three());
  RecordingsPage::Boxes boxes;
  boxes.rows = {{0, 20, 100, 10}, {0, 30, 100, 10}, {0, 40, 100, 10}};
  boxes.heads = {{RecordingColumn::date, {0, 10, 40, 10}},
                 {RecordingColumn::map, {50, 10, 40, 10}}};
  boxes.scores = {120, 20, 80, 80};
  boxes.place = {120, 0, 40, 10};
  const auto click = [&](float x, float y) {
    d.page.take_boxes(boxes);
    RecordingsInput in;
    in.click = true;
    in.pointer = {x, y};
    d.page.input(in);
  };
  click(60, 15);
  CHECK(d.page.view() == RecordingsView::columns);
  CHECK(d.page.column_rows()[d.page.column_selected()].column == RecordingColumn::map);
  d.press(&RecordingsInput::back);
  click(150, 50);
  CHECK(d.page.view() == RecordingsView::board);
  d.press(&RecordingsInput::back);
  const std::string first = d.page.place();
  click(155, 5);
  const std::string next = d.page.place();
  CHECK(next != first);
  click(125, 5);
  CHECK(d.page.place() == first);
}

TEST(the_whole_window_holds_the_games_board_or_the_pages_own) {
  Desk d;
  RecordingFacts f = match("a.rec", "keep", 1000000);
  f.teamplay = true;
  f.teams = {{"red", 10}, {"blue", 20}};
  for (int i = 0; i < 4; i++) {
    RecordedPlayer p;
    p.name = "p" + std::to_string(i);
    p.team = i % 2 == 0 ? "red" : "blue";
    p.score = i;
    p.minutes = 20;
    f.players.push_back(p);
  }
  bool holds = false;
  int asked = 0;
  RecordingsSetup setup{.library = &d.library, .settings = &d.settings, .cvars = &d.con.cvars()};
  setup.packed = {f};
  setup.board = [&](ge::ui::DrawList&, const ge::ui::Rect&, const RecordingFacts& of) {
    asked += of.name == "a.rec" ? 1 : 0;
    return holds;
  };
  d.page.open(std::move(setup));
  d.type(" ");
  std::vector<std::string> said;
  const ge::ui::MenuStyle style;
  ge::ui::PageLetters l = ge::ui::style_letters(style, 1);
  l.words = [&](ge::ui::DrawList&, ge::ui::Vec2, std::string_view t, ge::ui::LetterRole) {
    said.emplace_back(t);
  };
  ge::ui::DrawList out;
  out.begin(1280, 720);
  d.page.draw(out, l);
  std::vector<std::string> names;
  for (const std::string& s : said) {
    const std::string name = s.substr(std::min(s.find_first_not_of(' '), s.size()));
    if (name == "red" || name == "blue" || name.starts_with("p")) names.push_back(name);
  }
  CHECK(asked == 1);
  CHECK((names == std::vector<std::string>{"blue", "p3", "p1", "red", "p2", "p0"}));
  CHECK(std::count(said.begin(), said.end(), "TIME") == 1);
  holds = true;
  said.clear();
  d.page.draw(out, l);
  CHECK(asked == 2 && std::count(said.begin(), said.end(), "TIME") == 0);
}
