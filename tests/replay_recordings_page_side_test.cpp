// Tests what the recordings page tells of the match picked: its moments and players, the player's
// own matches and the search each of their rows asks, the series and the copies, a copy handed on
// and a clip, going on where he stopped, and his favourites and tags.
//
// ge:summary Tests the recordings page's panel: moments, players, my matches, series, share, marks
// ge:keywords test recordings-page demos-page panel-lists highlights my-matches series share marks
// ge:skill ui replay testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "replay/library_marks.hpp"
#include "replay/recordings_page.hpp"
#include "temp_dir.hpp"

using namespace ge::replay;
namespace fs = std::filesystem;

namespace {

RecordedPlayer who(std::string name, int32_t score, std::string team = "") {
  RecordedPlayer p;
  p.name = std::move(name), p.team = std::move(team), p.score = score;
  return p;
}

RecordingFacts duel(std::string name, std::string map, int64_t start_s, int32_t ada, int32_t bob) {
  RecordingFacts f;
  f.path = "/pack/" + name;
  f.name = std::move(name);
  f.map = std::move(map);
  f.mode = "duel";
  f.start_s = start_s;
  f.duration_ms = 600'000;
  f.read = ReadState::ok;
  f.players = {who("ada", ada), who("bob", bob)};
  return f;
}

struct Desk {
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings{.library = &library, .own = {"/own/demos"}, .folders = ""};
  RecordingsPage page;
  RecordingStory story;
  struct Film {
    int64_t from_ms = 0, to_ms = 0;
    std::string name;
  };
  std::vector<Film> films;
  std::string shown;  // in its folder
  Desk() {
    add_library_settings(con, settings);
    page.add_settings(con.cvars());
  }
  void open(std::vector<RecordingFacts> packed) {
    RecordingsSetup s{.library = &library, .settings = &settings, .cvars = &con.cvars()};
    s.packed = std::move(packed);
    s.story = [this](const RecordingFacts&) { return &story; };
    s.films.make = [this](const RecordingFacts&, int64_t from, int64_t to, const std::string& n) {
      films.push_back({from, to, n});
    };
    s.reveal = [this](const std::string& path) { shown = path; };
    page.open(std::move(s));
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

}  // namespace

TEST(moments_are_watched_from_where_they_begin) {
  Desk d;
  d.open({duel("a.rec", "keep", 1'000'000, 20, 10)});
  d.type("h");
  CHECK(d.page.side() == RecordingsSide::moments && d.page.side_rows().empty());
  CHECK(d.page.side_note() == "Reading the demo ...");
  d.story.state = RecordingStory::State::ready;
  d.story.moments = {{61'000, 55'000, "ada", "three in a row", 2}, {90'000, 84'000, "bob", "x", 5}};
  d.page.refresh();
  CHECK(d.page.side_rows().size() == 2 && d.page.side_rows()[0].lead == "1:01");
  d.press(&RecordingsInput::right);  // whose
  CHECK(d.page.side_rows().size() == 1 && d.page.side_title() == "MOMENTS OF ada");
  d.press(&RecordingsInput::left);
  d.press(&RecordingsInput::down);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.start().from_ms == 84'000 && d.page.start().eyes == -1);
  CHECK(d.press(&RecordingsInput::back) == RecordingsResult::none);  // to the scores
  CHECK(d.page.side() == RecordingsSide::scores);
}

TEST(a_match_is_watched_through_a_player) {
  Desk d;
  d.story.state = RecordingStory::State::ready;
  d.story.players = {{3, "ada", "", 20}, {7, "bob", "", 10}};
  d.open({duel("a.rec", "keep", 1'000'000, 20, 10)});
  d.type("p");
  d.press(&RecordingsInput::down);
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.start().eyes == 7 && d.page.start().from_ms == 0);
  d.story.one_view = true;
  d.page.refresh();
  CHECK(d.page.side_rows().empty() && d.page.side_note() == "One player's view.");
}

TEST(my_matches_are_summed_up_and_each_line_is_a_search) {
  Desk d;
  MyMatches mine;
  const std::vector<std::string> names{"ada"};
  mine.set_names(names);
  d.settings.mine = &mine;
  d.open({duel("a.rec", "keep", 1'000'000, 20, 10), duel("b.rec", "keep", 2'000'000, 5, 10),
          duel("c.rec", "well", 3'000'000, 9, 3)});
  d.type("m");
  CHECK(d.page.side() == RecordingsSide::record);
  CHECK(d.page.side_rows().size() == 3);
  CHECK(d.page.side_rows()[0].lead == "3" && d.page.side_rows()[0].name == "2-1");
  d.press(&RecordingsInput::down);
  d.press(&RecordingsInput::accept);
  CHECK_MSG(d.page.words() == "is:mine map:keep" && d.page.count() == 2, d.page.words());
  d.press(&RecordingsInput::back);
  d.type("m");
  d.press(&RecordingsInput::right);
  CHECK(d.page.side_rows().size() == 2 && d.page.side_rows()[1].words == "bob");
  d.press(&RecordingsInput::down);
  d.press(&RecordingsInput::accept);
  CHECK_MSG(d.page.count() == 3 && d.page.words().find("bob") != std::string::npos, d.page.words());
}

TEST(a_demo_alone_says_so_and_a_series_lists_its_maps) {
  Desk d;
  d.open({duel("a.rec", "keep", 1'000'000, 20, 10)});
  d.type("g");
  CHECK(d.page.side_rows().empty() && !d.page.side_note().empty());
  d.open({duel("a.rec", "keep", 1'000'000, 20, 10), duel("b.rec", "well", 1'000'900, 5, 10),
          duel("c.rec", "yard", 1'001'800, 9, 3)});
  d.type("g");
  CHECK(d.page.side_rows().size() == 3);
  if (d.page.side_rows().size() != 3) return;
  CHECK(d.page.side_rows()[0].words == "keep 20-10" && d.page.side_rows()[0].name == "ada");
  CHECK(d.page.side_selected() == 2);  // the newest is the one picked
  CHECK(d.page.tied_to_next(0) && d.page.tied_to_next(1) && !d.page.tied_to_next(2));
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.chosen().name == "c.rec");
}

TEST(a_copy_is_named_for_its_match_and_a_clip_is_its_best_moment) {
  const fs::path dir = fs::temp_directory_path() / "ge_recordings_share";
  ge::test::clear_dir(dir);
  fs::create_directories(dir / "demos");
  std::ofstream(dir / "demos" / "a.rec.gz") << "bytes";
  Desk d;
  d.settings.own = {(dir / "demos").string()};
  d.story.state = RecordingStory::State::ready;
  d.story.moments = {{61'000, 55'000, "ada", "one", 2}, {90'000, 89'000, "bob", "a run: 3", 5}};
  RecordingFacts f = duel("a.rec.gz", "keep", 1'000'000, 20, 10);
  f.path = (dir / "demos" / "a.rec.gz").string();
  d.open({f});
  d.type("x");
  CHECK(d.page.side_rows().size() == 2 && d.page.side_rows()[1].words == "a run: 3");
  d.press(&RecordingsInput::accept);
  for (int i = 0; i < 500 && d.shown.empty(); i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    d.page.refresh();
  }
  CHECK_MSG(fs::path(d.shown).parent_path() == dir / "shared", d.shown);
  CHECK(d.shown.ends_with(".rec.gz") && fs::file_size(d.shown) == 5);
  d.press(&RecordingsInput::down);
  d.press(&RecordingsInput::accept);
  CHECK(d.films.size() == 1);
  if (d.films.empty()) return;
  CHECK(d.films[0].from_ms == 89'000 && d.films[0].to_ms == 97'000);  // eight seconds at least
  CHECK(d.films[0].name.find(':') == std::string::npos && d.films[0].name.ends_with("a run 3"));
  ge::test::clear_dir(dir);
}

TEST(favourites_tags_and_where_he_stopped_are_kept) {
  Desk d;
  RecordingMarks marks;  // in memory
  d.settings.marks = &marks;
  d.open({duel("a.rec", "keep", 1'000'000, 20, 10)});
  d.type("l");
  CHECK(d.page.favourite(0));
  d.type("t");
  CHECK(d.page.tagging());
  d.type("#final watch the end");
  d.press(&RecordingsInput::accept);
  CHECK(d.page.foot().find("#final   watch the end") != std::string::npos);
  marks.change(d.page.row(0), [](RecordingMark& m) { m.watched_ms = 120'000; });
  CHECK(d.page.keys(false).front() == "ENTER GO ON");
  CHECK(d.press(&RecordingsInput::accept) == RecordingsResult::play);
  CHECK(d.page.start().from_ms > 0 && d.page.start().from_ms <= 120'000);
  d.type("b");
  CHECK(d.page.start().from_ms == 0);
}
