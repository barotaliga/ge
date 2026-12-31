// Tests one match recorded more than once on the recordings page: one row for it, who of its
// players can be watched and in which file, the name lit under the pointer, the list of players for
// one with no pointer, the files a game asks for, and the marks they share.
//
// ge:summary Tests the recordings page's joined matches: one row, whose eyes, the name clicked
// ge:keywords test recordings-page demos-page joined-demos perspective click-a-name views copies
// ge:skill ui replay testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "replay/library_marks.hpp"
#include "replay/recordings_page.hpp"
#include "temp_dir.hpp"

using namespace ge::replay;
namespace fs = std::filesystem;

namespace {

// Ten minutes between Ada and Bob, with Cy looking on. `late`: in minutes.
RecordingFacts match(const std::string& recorder, int64_t late = 0) {
  RecordingFacts f;
  f.map = "keep";
  f.mode = "duel";
  f.recorder = recorder;
  f.start_s = 1'000'000 + late * 60;
  f.duration_ms = (10 - late) * 60'000;
  f.players.resize(3);
  f.players[0].name = "Ada";
  f.players[1].name = "Bob";
  f.players[2].name = "Cy";
  f.players[0].score = static_cast<int32_t>(20 - late);
  f.players[1].score = 10;
  f.players[2].spectator = true;
  return f;
}

struct Desk {
  fs::path dir;
  std::map<std::string, RecordingFacts> files;
  ge::console::Console con;
  RecordingLibrary library;
  RecordingMarks marks;
  LibrarySettings settings{.library = &library, .own = {}, .folders = "", .marks = &marks};
  RecordingsPage page;
  RecordingStory story;
  explicit Desk(const std::string& name, const std::map<std::string, RecordingFacts>& has)
      : dir(fs::temp_directory_path() / ("ge_recordings_eyes_" + name)) {
    ge::test::clear_dir(dir);
    fs::create_directories(dir);
    add_library_settings(con, settings);
    page.add_settings(con.cvars());
    library.set_extensions({".rec"});
    library.set_settling(0);
    library.set_folders({dir.string()});
    library.set_reader(
        [this](const std::string& path, RecordingFacts& out, std::string&) {
          const RecordingFacts& f = files.at(fs::path(path).filename().string());
          out.map = f.map, out.mode = f.mode, out.recorder = f.recorder, out.start_s = f.start_s;
          out.duration_ms = f.duration_ms, out.players = f.players;
          return true;
        },
        "1");
    for (const auto& [file, facts] : has) add(file, facts);
    RecordingsSetup s{.library = &library, .settings = &settings, .cvars = &con.cvars()};
    s.story = [this](const RecordingFacts&) { return &story; };
    page.open(std::move(s));
    page.refresh();
  }
  void add(const std::string& file, const RecordingFacts& facts) {
    files[file] = facts;
    std::ofstream(dir / file) << file;
    library.run_now();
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
  // Each player's name in a line of its own, ten high, as a look would draw them.
  void look() {
    page.refresh();
    RecordingsPage::Boxes boxes;
    boxes.scores = {0, 0, 100, 100};
    for (size_t i = 0; i < 3; i++)
      boxes.names.push_back({i, {0, static_cast<float>(10 * i), 100, 10}});
    page.take_boxes(std::move(boxes));
  }
  RecordingsResult point(size_t player, bool click = false) {
    look();
    RecordingsInput in;
    in.pointer = {50, static_cast<float>(10 * player) + 5};
    in.pointer_moved = true;
    in.click = click;
    return page.input(in);
  }
};

}  // namespace

TEST(a_match_with_several_recordings_is_one_row) {
  Desk d("row", {{"ada.rec", match("Ada")}, {"bob.rec", match("Bob", 2)}});
  CHECK(d.page.count() == 1 && d.page.views(0) == 2);
  CHECK(d.page.foot().find("2 views") != std::string::npos);
  d.press(&RecordingsInput::end);  // picked
  // The whole match comes in: it is the row now, and still the one picked.
  RecordingFacts other = match("Dee");
  other.map = "yard";
  other.start_s += 90'000;
  d.add("dee.rec", other);
  d.add("all.rec", match(""));
  d.page.refresh();
  CHECK(d.page.count() == 2 && d.page.selected() == 1);
  CHECK(d.page.selection()->name == "all.rec" && d.page.views(1) == 3);
  // Any of them finds it.
  d.type("f");
  d.type("bob.rec");
  CHECK(d.page.count() == 1 && d.page.selection()->name == "all.rec");
}

TEST(one_recording_in_two_places_is_one_view) {
  Desk d("twice", {{"ada.rec", match("Ada")}, {"again.rec", match("Ada")}});
  CHECK(d.page.count() == 1 && d.page.views(0) == 1);
  CHECK(d.page.foot().find("recorded 2 times") != std::string::npos);
}

TEST(a_click_on_a_name_plays_through_his_eyes) {
  Desk d("click", {{"all.rec", match("")}, {"bob.rec", match("bob", 2)}});
  CHECK(d.page.lit_player() == -1);
  d.point(1);
  CHECK(d.page.lit_player() == 1);
  CHECK(d.page.foot() == "Click to view Bob's perspective");
  CHECK(d.point(1, true) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "bob.rec");  // his own before everybody's
  CHECK(d.page.start().who == "Bob" && d.page.start().eyes == -1);
  CHECK(d.page.chosen_copies().size() == 2);
  CHECK(d.page.chosen_copies()[0].name == "bob.rec" && d.page.chosen_copies()[1].name == "all.rec");
  CHECK(d.point(0, true) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "all.rec" && d.page.start().who == "Ada");
  // On the board too; who only watched is no way in.
  d.type(" ");
  d.point(2);
  CHECK(d.page.lit_player() == -1);
  CHECK(d.point(2, true) == RecordingsResult::none && d.page.view() == RecordingsView::board);
  CHECK(d.point(1, true) == RecordingsResult::play);
}

TEST(a_player_with_no_recording_of_his_is_no_way_in) {
  Desk d("none", {{"ada.rec", match("Ada")}});
  d.point(1);
  CHECK(d.page.lit_player() == -1);
  CHECK(d.page.foot().find("Click") == std::string::npos);
  CHECK(d.point(1, true) == RecordingsResult::none && d.page.view() == RecordingsView::list);
  d.point(0);
  CHECK(d.page.lit_player() == 0);
  // The names drawn were another row's: nobody is lit till this one's are.
  RecordingFacts other = match("Ada");
  other.map = "yard";
  other.start_s += 90'000;
  d.add("yard.rec", other);
  d.press(&RecordingsInput::home);
  CHECK(d.page.selection()->name == "yard.rec" && d.page.lit_player() == -1);
}

TEST(the_players_list_does_the_same_with_no_pointer) {
  Desk d("list", {{"ada.rec", match("Ada")}, {"bob.rec", match("Bob", 2)}});
  d.story.state = RecordingStory::State::ready;
  d.story.one_view = true;
  d.type("p");
  CHECK(d.page.side_rows().size() == 2 && d.page.side_note().empty());
  d.press(&RecordingsInput::down);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "bob.rec" && d.page.start().who == "Bob");
  // With everybody's view it is that recording's players, his own recording first.
  d.add("all.rec", match(""));
  d.story.one_view = false;
  d.story.players = {{4, "Ada", "", 20}, {5, "Eve", "", 9}};
  d.press(&RecordingsInput::up);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "ada.rec" && d.page.start().who == "Ada");
  d.press(&RecordingsInput::down);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "all.rec" && d.page.start().eyes == 5);
}

TEST(a_mark_on_one_recording_is_the_match_s) {
  Desk d("marks", {{"bob.rec", match("Bob", 2)}});
  d.marks.change(*d.page.selection(), [](RecordingMark& m) {
    m.favourite = true;
    m.tags = {"final"};
  });
  d.add("all.rec", match(""));
  d.page.refresh();
  CHECK(d.page.selection()->name == "all.rec" && d.page.favourite(0));
  d.type("f");
  d.type("is:favourite tag:final");
  CHECK(d.page.count() == 1);
  d.press(&RecordingsInput::accept);
  d.type("l");  // off them all
  d.page.refresh();
  CHECK(d.page.count() == 0);
  const RecordingMark* left = d.marks.find(d.files.at("bob.rec"));
  CHECK(left == nullptr || !left->favourite);
}

TEST(a_look_lights_the_row_and_gives_the_names_back) {
  Desk d("look", {{"all.rec", match("")}, {"bob.rec", match("Bob", 2)}});
  ge::ui::DrawList out;
  out.begin(1280, 720);
  const ge::ui::MenuStyle style;
  const auto answers = [&] {
    // Somewhere on the page is each player's name, and nowhere the watcher's.
    std::vector<int> met;
    for (int down = 0; down < 720; down += 6) {
      RecordingsInput in;
      in.pointer = {d.page.view() == RecordingsView::board ? 640.0f : 1100.0f, float(down)};
      in.pointer_moved = true;
      d.page.draw(out, style);
      d.page.input(in);
      if (const int lit = d.page.lit_player();
          lit >= 0 && std::find(met.begin(), met.end(), lit) == met.end())
        met.push_back(lit);
    }
    return met;
  };
  CHECK((answers() == std::vector<int>{0, 1}));
  d.type(" ");
  CHECK((answers() == std::vector<int>{0, 1}));
  CHECK(d.page.problems().empty());
}
