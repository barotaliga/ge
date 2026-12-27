// Tests the recordings page: the search as it is typed, SPACE as a letter and as a key, the row
// kept while the library reads on, a refused recording, the board's order, the folders and the
// engine's look at four sizes.
//
// ge:summary Tests the recordings page: typing, the kept row, scores, folders, play, the look
// ge:keywords test recordings-page demos-page search typing scoreboard folders
// ge:skill ui replay testing
#include "replay/recordings_page.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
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

TEST(words_are_searched_as_they_are_typed) {
  Desk d;
  d.open(three());
  CHECK(d.page.count() == 3);
  CHECK(d.page.selection()->name == "b.rec");  // the newest
  d.type("keep");
  CHECK(d.page.count() == 2 && d.page.typing());
  d.type(" ");  // a letter: he is typing
  d.type("yard");
  CHECK(d.page.words() == "keep yard" && d.page.count() == 1);
  d.type("ö");
  d.press(&RecordingsInput::erase);
  CHECK(d.page.words() == "keep yard");
  CHECK(d.press(&RecordingsInput::back) == RecordingsResult::none);  // the words go first
  CHECK(d.page.words().empty() && d.page.count() == 3);
  CHECK(d.press(&RecordingsInput::back) == RecordingsResult::leave);
}

TEST(space_opens_the_scores_once_a_row_is_picked) {
  Desk d;
  d.open(three());
  d.type("e");
  d.press(&RecordingsInput::down);
  d.type(" ");
  CHECK(d.page.view() == RecordingsView::board);
  CHECK(d.page.words() == "e");
  d.type(" ");
  CHECK(d.page.view() == RecordingsView::list);
  d.type(" ");
  d.press(&RecordingsInput::back);
  CHECK(d.page.view() == RecordingsView::list);
  d.type(" ");
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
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
  CHECK(sides_text(f, {}, 4) == "red 30   blue 12");
  f.teams.clear();
  f.teamplay = false;
  CHECK_MSG(sides_text(f, {}, 2) == "r2 20   b1 12   +1", sides_text(f, {}, 2));
}

TEST(folders_are_added_changed_and_removed) {
  Desk d;
  d.open({});
  d.press(&RecordingsInput::folders);
  CHECK(d.page.view() == RecordingsView::folders && d.page.folders().size() == 1);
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

TEST(every_view_fits_every_screen_and_its_rows_answer_the_pointer) {
  Desk d;
  d.open(three());
  for (const auto& [w, h] : {std::pair{1280, 720}, {640, 480}, {2560, 1440}, {390, 844}}) {
    ge::ui::DrawList out;
    out.begin(w, h);
    d.page.draw(out, {});
    CHECK_MSG(d.page.problems().empty(), d.page.problems().empty() ? "" : d.page.problems()[0]);
    d.type(" ");
    d.page.draw(out, {});
    CHECK(d.page.problems().empty());
    d.press(&RecordingsInput::back);
    d.press(&RecordingsInput::folders);
    d.page.draw(out, {});
    CHECK(d.page.problems().empty());
    d.press(&RecordingsInput::back);
  }
  d.page.take_rows({{0, 0, 100, 10}, {0, 10, 100, 10}, {0, 20, 100, 10}});
  RecordingsInput in;
  in.pointer = {50, 15};
  in.click = true;
  CHECK(d.page.input(in) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "c.rec");
}
