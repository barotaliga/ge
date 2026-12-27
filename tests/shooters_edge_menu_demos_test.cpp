// DEMOS on Shooter's Edge's main menu (games/shooters_edge/menu/demos_page.hpp): the recordings of
// a player's folders searched, their scores shown, one played or refused; folders added, changed
// and removed; drawn at every screen shape in the modern and the classic look.
//
// ge:summary Tests the DEMOS page: search, places, folders, the board, playing, both looks
// ge:keywords test demos menu_demos search folders add-folder scoreboard space take_demo wants_text
// ge:keywords take_video save-video
// ge:skill ui replay testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "replay/library.hpp"
#include "replay/library_settings.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/q1/menu/q1_menu.hpp"
#include "shooters_edge/q1/menu/q1_menu_art.hpp"
#include "ui/draw.hpp"

namespace {

namespace fs = std::filesystem;
namespace gr = ge::replay;
namespace sm = shooters_edge::menu;
using ge::ui::MenuInput;

// A recording here is a line: map, mode, then a name and a score each: "halls 1on1 ada 21 eli 9";
// a team's match has a team before each name: "halls 2on2 red ada 5 ...".
bool read_line(const std::string& path, gr::RecordingFacts& out, std::string& why) {
  std::ifstream in(path);
  std::string word;
  if (!(in >> out.map >> out.mode)) {
    why = "It is no recording.";
    return false;
  }
  out.teamplay = out.mode == "2on2";
  while (in >> word) {
    if (word[0] == '@') {  // when it was played, and whose eyes it has
      out.start_s = std::stoll(word.substr(1));
      in >> out.recorder;
      continue;
    }
    gr::RecordedPlayer p;
    if (out.teamplay) {
      p.team = word;
      in >> word;
      if (out.teams.empty() || out.teams.back().name != p.team) out.teams.push_back({p.team, 0});
    }
    p.name = word;
    in >> p.score;
    if (out.teamplay) out.teams.back().score += p.score;
    out.players.push_back(std::move(p));
  }
  out.duration_ms = 600000;
  return true;
}

// The menu over a player's folders: the game's own and two more.
struct World {
  fs::path root = fs::temp_directory_path() / "ge_se_menu_demos";
  ge::console::Console con;
  gr::RecordingLibrary library;
  gr::LibrarySettings settings;
  sm::GameMenu menu;
  sm::Host host{.console = &con};
  int day = 0;

  void put(const std::string& name, const std::string& text) {
    fs::create_directories((root / name).parent_path());
    std::ofstream(root / name) << text;
    fs::last_write_time(root / name,
                        fs::file_time_type::clock::now() - std::chrono::hours(24 * ++day));
  }
  World() {
    std::error_code ec;
    fs::remove_all(root, ec);
    put("game/new.dem", "halls 1on1 ada 21 eli 9");
    put("game/bad.dem", "");
    put("league/final.dem", "tower 2on2 red ada 30 red cleo 12 blue eli 25 blue gus 9");
    put("league/old/semi.dem", "halls 2on2 red ada 11 red cleo 8 blue dag 14 blue gus 9");
    put("other/fun.dem", "yard ffa ada 3 eli 2 gus 1");
    con.add_command("playdemo", "", [](ge::console::Console&, const ge::console::Args&) {});
    menu.add_cvars(con);
    library.set_extensions({".dem"});
    library.set_reader(read_line, "line 1");
    settings.library = &library;
    settings.own = {dir("game")};
    gr::add_library_settings(con, settings);
    menu.demos().set_library(&library);
    menu.demos().set_own_folder(dir("game"));
    menu.demos().set_check([](const std::string& path, std::string& facts, std::string& why) {
      if (path.ends_with("bad.dem")) why = "It is no recording.";
      facts = "checked";
      return why.empty();
    });
    gr::add_recording_folder(con.cvars(), dir("league"));
    library.run_now();
  }
  ~World() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  std::string dir(const char* name) const { return (root / name).string(); }
  sm::DemosPage& page() { return menu.demos(); }
  void open() {
    con.execute("menu_demos");
    press({});
  }
  void press(const MenuInput& in) { menu.update(in, false, host, 0.016); }
  void key(bool MenuInput::*k, int times = 1) {
    for (int i = 0; i < times; i++) {
      MenuInput in;
      in.*k = true;
      press(in);
    }
  }
  void letter(char c) {
    MenuInput in;
    in.letter = c;
    in.accept = c == ' ';  // the window reads SPACE as both
    press(in);
  }
  void type(const std::string& s) {
    MenuInput in;
    in.typed = s;
    press(in);
  }
  std::string rows() {
    std::string out;
    for (int i = 0; i < page().count(); i++) out += page().row(i)->name + " ";
    return out;
  }
};

}  // namespace

TEST(demos_tell_how_each_ended_and_the_newest_is_first) {
  World w;
  w.open();
  CHECK(w.menu.in_demos());
  CHECK_MSG(w.rows() == "new.dem bad.dem final.dem semi.dem ", w.rows());
  const sm::DemoLine duel = w.page().line(0), bad = w.page().line(1), match = w.page().line(2);
  CHECK(duel.map == "halls" && duel.mode == "1on1" && duel.who == "ada vs eli" &&
        duel.score == "21-9");
  CHECK(duel.day.size() == 10);
  CHECK(bad.refused && bad.named && bad.ended == "bad.dem");
  CHECK_MSG(match.ended == "red vs blue 42-34", match.ended);
  w.letter('o');  // the oldest first
  CHECK_MSG(w.rows() == "semi.dem final.dem bad.dem new.dem ", w.rows());
}

TEST(demos_are_searched_as_the_words_are_typed) {
  World w;
  w.open();
  CHECK(!w.menu.wants_text());
  w.letter('f');
  CHECK(w.menu.wants_text());
  w.type("cleo ");
  CHECK_MSG(w.rows() == "final.dem semi.dem ", w.rows());
  w.type("map:tower");
  CHECK_MSG(w.rows() == "final.dem ", w.rows());
  MenuInput erase;
  erase.erase = 14;
  w.press(erase);
  CHECK(w.page().search().empty() && w.page().count() == 4);
  w.type("nobody");
  CHECK(w.page().count() == 0);
  w.key(&MenuInput::back);  // the search first, then the page
  CHECK(w.menu.in_demos() && w.page().search().empty() && w.page().count() == 4);
  w.type("42-34");
  w.key(&MenuInput::accept);
  CHECK(!w.menu.wants_text() && w.page().selected() == 0 && w.rows() == "final.dem ");
  // Watched and come back to: the search still stands. Left by ESCAPE: the next visit lists all.
  w.key(&MenuInput::accept);
  CHECK(!w.menu.take_demo().empty());
  w.open();
  CHECK(w.page().search() == "42-34");
  w.key(&MenuInput::back);
  w.open();
  CHECK(w.page().search().empty() && w.page().count() == 4);
}

TEST(demos_turn_through_the_places) {
  World w;
  gr::RecordingFacts own;
  own.path = "demos/attract.dem";
  own.name = "attract.dem";
  w.page().set_packed({own});
  w.open();
  CHECK(w.page().place_name() == "ALL DEMOS" && w.page().count() == 5);
  w.key(&MenuInput::right);
  CHECK(w.page().place_name() == "GAME FOLDER" && w.rows() == "new.dem bad.dem ");
  w.key(&MenuInput::right);
  CHECK(w.page().place_name() == "league" && w.rows() == "final.dem semi.dem ");
  w.key(&MenuInput::right);
  CHECK(w.page().place_name() == "IN THE GAME" && w.rows() == "attract.dem ");
  w.key(&MenuInput::accept);  // a pack's recording is the game's own: played unchecked
  CHECK(w.menu.take_demo() == "demos/attract.dem" && !w.menu.open());
}

TEST(demos_show_their_scores_small_and_whole) {
  World w;
  w.open();
  CHECK(w.page().board() != nullptr && w.page().board()->rows.size() == 2);
  w.key(&MenuInput::down);
  CHECK(w.page().board() == nullptr);  // refused: it has none
  w.letter(' ');
  CHECK(!w.page().board_up() && !w.page().note().empty());
  w.key(&MenuInput::down);
  w.letter(' ');
  CHECK(w.page().board_up() && w.page().board()->teamplay && w.page().board()->rows.size() == 4);
  w.letter(' ');
  CHECK(!w.page().board_up() && w.menu.in_demos());
  w.letter(' ');
  w.key(&MenuInput::back);  // the board alone goes
  CHECK(!w.page().board_up() && w.menu.in_demos());
  w.letter(' ');
  w.key(&MenuInput::accept);
  CHECK(w.menu.take_demo().ends_with("final.dem") && !w.menu.open());
}

TEST(demos_ask_for_a_video_of_the_one_selected_and_show_it) {
  World w;
  w.open();
  w.letter('v');  // a window that makes none: nothing is asked
  CHECK(w.menu.take_video().empty());
  std::string stands, file;
  w.page().set_videos({.words = [&](const std::string&) { return stands; },
                       .saved = [&](const std::string&) { return file; }});
  w.letter('v');
  CHECK(w.menu.take_video().ends_with("new.dem") && w.menu.in_demos());
  CHECK(w.menu.take_video().empty() && w.menu.take_demo().empty());
  stands = "Saving the video: 40%.";
  w.press({});
  CHECK(w.page().note() == stands && !w.page().video_saved());
  w.letter('e');  // none yet
  CHECK(w.menu.take_video_shown().empty());
  file = "videos/new.webm";
  w.press({});
  w.letter('e');
  CHECK(w.page().video_saved() && w.menu.take_video_shown() == file);
  w.key(&MenuInput::down);  // no recording: refused as a play is
  w.letter('v');
  CHECK(w.menu.take_video().empty() && w.page().note() == "It is no recording.");
}

TEST(demos_are_watched_from_a_highlight_or_through_a_players_eyes) {
  World w;
  w.open();
  w.letter('h');  // nobody reads the recordings: nothing opens
  CHECK(!w.page().in_panel());
  ge::shooter::MatchStory story;
  w.page().set_stories(
      [&story](const std::string&, bool) -> const ge::shooter::MatchStory& { return story; });
  w.letter('h');
  CHECK(w.page().in_panel() && w.page().panel_rows().empty() && !w.page().panel_note().empty());
  w.key(&MenuInput::accept);  // still being read
  CHECK(w.menu.take_demo().empty());
  story.state = ge::shooter::MatchStory::State::ready;
  story.moments = {{65, 58, 0, 1, "ada", "takes the lead"}, {132, 122, 4, 1, "eli", "quad"}};
  story.players = {{0, "ada", "red", 21}, {4, "eli", "blue", 9}};
  CHECK(w.page().panel_rows().size() == 2 && w.page().panel_rows()[0].at == "1:05");
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK(w.menu.take_demo().ends_with("new.dem"));
  sm::DemosStart from = w.menu.take_demo_start();
  CHECK(from.at_s == 122 && from.slot == 4);

  w.open();
  w.letter('h');
  CHECK(w.page().timeline() == nullptr);  // no score is known
  story.length_s = 200;
  story.sides = {{"red", {{0, 0}, {60, 1}, {150, 21}}}, {"blue", {{0, 0}, {80, 9}}}};
  w.page().panel_rows();
  ge::ui::DrawList list;
  w.page().draw_match(list, {100, 50, 400, 80}, 1);
  MenuInput click;
  click.click = true;
  click.pointer_x = 300;
  click.pointer_y = 60;
  w.press(click);  // half way through the match
  CHECK(!w.menu.take_demo().empty() && w.menu.take_demo_start().at_s == 100);

  w.open();
  w.letter('h');
  w.key(&MenuInput::right);  // ada's alone
  CHECK(w.page().panel_rows().size() == 1 && w.page().panel_title() == "highlights of ada");
  w.letter('p');
  CHECK(w.page().panel_rows().size() == 2 && w.page().panel_rows()[1].words == "eli");
  w.key(&MenuInput::back);
  CHECK(!w.page().in_panel() && w.menu.in_demos());
  w.letter('p');
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK(!w.menu.take_demo().empty());
  from = w.menu.take_demo_start();
  CHECK(from.at_s == 0 && from.slot == 4);
}

TEST(demos_keep_favourites_tags_and_where_one_was_stopped) {
  World w;
  gr::RecordingMarks marks;
  w.page().set_marks(&marks);
  w.open();
  w.letter('l');
  CHECK(marks.find(*w.page().row(0))->favourite && w.page().line(0).who == "* ada vs eli");
  w.letter('t');
  CHECK(w.page().wants_text() && w.page().typed_label() == "tags and note");
  w.type("#Final a close one #duel");
  w.key(&MenuInput::accept);
  const gr::RecordingMark* m = marks.find(*w.page().row(0));
  CHECK(!w.page().wants_text() && m->tags.size() == 2 && m->note == "a close one");
  w.letter('t');  // as it stands, and left as it was
  CHECK_MSG(w.page().typed() == "#Final #duel a close one", w.page().typed());
  w.type("x");
  w.key(&MenuInput::back);
  CHECK(marks.find(*w.page().row(0))->note == "a close one" && w.menu.in_demos());

  w.letter('f');
  w.type("tag:final is:favourite");
  CHECK_MSG(w.rows() == "new.dem ", w.rows());
  w.key(&MenuInput::back);
  w.key(&MenuInput::down, 2);

  w.key(&MenuInput::accept);  // new: from its start
  CHECK(!w.menu.take_demo().empty() && w.menu.take_demo_start().at_s == 0);
  w.open();
  marks.change(*w.page().row(0), [](gr::RecordingMark& r) { r.watched_ms = 90000; });
  CHECK(w.page().keys(false).front() == "enter goes on");
  CHECK_MSG(w.page().about().find("stopped at 1:30") != std::string::npos, w.page().about());
  w.key(&MenuInput::accept);
  CHECK(!w.menu.take_demo().empty() && w.menu.take_demo_start().at_s == 87);
  w.open();
  w.letter('b');
  CHECK(!w.menu.take_demo().empty() && w.menu.take_demo_start().at_s == 0);
}

TEST(demos_of_one_match_or_series_belong_together) {
  World w;
  w.put("game/one.dem", "halls 1on1 ada 12 gus 10 @1200000000");
  w.put("game/two-a.dem", "tower 1on1 ada 8 gus 15 @1200000900 ada");
  w.put("game/two-g.dem", "tower 1on1 ada 8 gus 15 @1200000930 gus");
  w.put("game/three.dem", "yard 1on1 ada 20 gus 1 @1200001800");
  gr::MyMatches mine;
  mine.set_names(std::vector<std::string>{"Ada"});
  w.page().set_mine(&mine);
  w.library.run_now();
  w.open();
  w.letter('f');
  w.type("gus 2008");
  w.key(&MenuInput::accept);
  CHECK_MSG(w.page().count() == 3, w.rows());  // the match recorded twice is one row
  CHECK(w.page().series_goes_on(0) && w.page().series_goes_on(1) && !w.page().series_goes_on(2));
  w.key(&MenuInput::down);
  CHECK_MSG(w.page().about().find("you lost  series of 3  recorded 2 times") != std::string::npos,
            w.page().about());
  w.letter('g');
  CHECK(w.page().in_panel() && w.page().panel_rows().size() == 5);
  CHECK_MSG(w.page().panel_title() == "ada 2-1 gus", w.page().panel_title());
  CHECK(w.page().panel_selected() == 1);  // the match it was opened on
  CHECK(w.page().panel_rows()[1].words == "tower  15-8" && w.page().panel_rows()[1].who == "gus");
  CHECK(w.page().panel_rows()[4].words == "gus's view" ||
        w.page().panel_rows()[3].words == "gus's view");
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK(w.menu.take_demo().ends_with("three.dem"));

  w.open();  // his own, by map and by opponent
  w.letter('m');
  const auto& rows = w.page().panel_rows();
  CHECK(!rows.empty() && rows[0].at == "6" && rows[0].who == "4-2");
  w.key(&MenuInput::right);
  CHECK_MSG(w.page().panel_rows()[1].words == "gus" && w.page().panel_rows()[1].who == "2-1",
            w.page().panel_rows()[1].words + " " + w.page().panel_rows()[1].who);
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK_MSG(!w.page().in_panel() && w.page().count() == 3, w.rows());
  CHECK_MSG(w.page().search() == "is:mine \"gus\" 1on1", w.page().search());
}

TEST(demos_are_shared_under_a_proper_name) {
  World w;
  ge::shooter::MatchStory story;
  story.state = ge::shooter::MatchStory::State::ready;
  story.moments = {{10, 6, 0, 1, "ada", "double kill"}, {300, 290, 1, 9, "eli", "quad, 5 kills"}};
  w.page().set_stories(
      [&](const std::string&, bool) -> const ge::shooter::MatchStory& { return story; });
  w.page().set_videos({.words = [](const std::string&) { return std::string(); }, .saved = {}});
  w.open();
  w.letter('x');
  const auto& rows = w.page().panel_rows();
  CHECK(rows.size() == 2);
  CHECK_MSG(rows[0].words.find("ada_vs_eli_halls_1on1") != std::string::npos, rows[0].words);
  CHECK_MSG(rows[1].words == "eli: quad, 5 kills" && rows[1].who == "5:00", rows[1].words);
  w.key(&MenuInput::accept);
  const auto copy = w.menu.take_share();
  CHECK(copy && copy->what == sm::DemosShare::What::copy && copy->path.ends_with("new.dem"));
  w.letter('x');
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  const sm::DemosShare clip = w.menu.take_share().value_or(sm::DemosShare{});
  CHECK(clip.what == sm::DemosShare::What::moment && clip.slot == 1);
  CHECK(clip.from_s == 290 && clip.to_s == 304);
  CHECK_MSG(clip.name.ends_with("_eli_quad_5_kills"), clip.name);
}

TEST(demos_columns_are_moved_hidden_and_remembered) {
  World w;
  const auto kept = [&] { return w.con.cvars().find("menu_demo_columns")->value; };
  w.open();
  w.letter('c');
  CHECK(w.page().in_columns() && w.menu.in_demos());
  w.key(&MenuInput::down, 3);  // the mode
  w.key(&MenuInput::left, 2);
  CHECK_MSG(kept() == "date mode who score map", kept());
  w.key(&MenuInput::accept);  // hidden, and shown again where it was
  CHECK_MSG(kept() == "date who score map", kept());
  w.key(&MenuInput::accept);
  CHECK_MSG(kept() == "date mode who score map", kept());
  w.key(&MenuInput::back);  // the columns alone go
  CHECK(!w.page().in_columns() && w.menu.in_demos());
  w.con.execute("menu_demo_columns \"map nonsense who\"");
  const auto& rows = w.page().columns().rows();
  CHECK(rows.size() == 5 && rows[0].column == sm::DemosColumn::map && rows[0].shown);
  CHECK(rows[1].column == sm::DemosColumn::who && !rows[2].shown && !rows[4].shown);
  w.con.execute("menu_demo_columns who");
  w.letter('c');
  w.key(&MenuInput::up, 5);
  w.key(&MenuInput::accept);  // the last one stays
  CHECK(kept() == "who" && !w.page().note().empty());
}

TEST(demos_refuse_what_the_check_refuses) {
  World w;
  w.open();
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK(w.menu.in_demos() && w.menu.take_demo().empty());
  CHECK(w.page().note() == "It is no recording.");
  w.key(&MenuInput::up);
  CHECK(w.page().note().empty());
}

TEST(demos_folders_are_added_changed_and_removed) {
  World w;
  w.open();
  w.key(&MenuInput::up);
  CHECK(w.page().selected() == sm::DemosPage::kFolders);
  w.key(&MenuInput::accept);
  CHECK(w.page().in_folders() && w.page().folders().size() == 3);
  // ADD FOLDER is the one focused: the window is asked for the system's chooser.
  w.key(&MenuInput::accept);
  CHECK(w.menu.take_demo_folder() && !w.menu.take_demo_folder());
  CHECK(!w.page().folder_picked("", ""));  // the player cancelled
  CHECK(w.page().folders().size() == 3);
  w.key(&MenuInput::accept);
  CHECK(w.page().folder_picked(w.dir("other"), ""));
  CHECK(w.page().folders().size() == 4 && w.page().folders()[2].path == w.dir("other"));
  CHECK(w.con.cvars().find("demo_folders")->value.find("other") != std::string::npos);
  w.library.run_now();
  w.key(&MenuInput::back);
  CHECK_MSG(w.page().count() == 5, w.rows());
  // Twice is said, not added.
  w.key(&MenuInput::accept);
  w.key(&MenuInput::accept);
  CHECK(!w.page().folder_picked(w.dir("game"), "") && !w.page().note().empty());
  // The league's folder changed for the one inside it.
  w.key(&MenuInput::up, 2);
  CHECK(w.page().folders()[static_cast<size_t>(w.page().selected())].path == w.dir("league"));
  w.key(&MenuInput::accept);
  CHECK(w.page().pick_from() == w.dir("league"));
  CHECK(w.page().folder_picked(w.dir("league/old"), ""));
  CHECK(w.page().folders()[1].path == w.dir("league/old") && w.page().folders().size() == 4);
  // The game's own stays; a player's goes.
  w.key(&MenuInput::up, 3);
  w.key(&MenuInput::del);
  CHECK(w.page().folders().size() == 4);
  w.key(&MenuInput::down);
  w.key(&MenuInput::del);
  CHECK(w.page().folders().size() == 3);
  CHECK(fs::exists(w.root / "league/old/semi.dem"));
}

TEST(demos_are_drawn_at_every_shape_in_both_looks) {
  World w;
  const auto files = sm::q1_menu_fixture_files();
  const sm::FindFile find = [&files](std::string_view p,
                                     std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(p);
    return it == files.end() ? std::span<const uint8_t>{} : std::span<const uint8_t>(it->second);
  };
  const auto draw = [&](const char* what) {
    for (const auto& [width, height] :
         {std::pair{1280, 720}, std::pair{390, 844}, std::pair{844, 390}, std::pair{640, 480}}) {
      ge::ui::DrawList dl;
      dl.begin(width, height);
      w.menu.draw(dl, width, height, 0);
      CHECK(!dl.cmds().empty());
      for (const std::string& p : w.menu.problems()) CHECK_MSG(false, what + (": " + p));
    }
  };
  for (const bool classic : {false, true}) {
    if (classic) {
      sm::ClassicArt art;
      std::string error;
      CHECK_MSG(sm::load_q1_menu_art(find, &art, &error), error);
      w.host.table = &w.menu.set_table(sm::q1_menu());
      w.menu.set_art(std::move(art));
      CHECK(w.menu.classic());
    }
    w.open();
    draw("list");
    w.letter('c');
    draw("columns");
    w.letter('c');
    w.letter(' ');
    draw("board");
    w.letter(' ');
    w.letter('f');
    w.type("nobody");
    draw("nothing found");
    w.key(&MenuInput::back);
    w.key(&MenuInput::down);
    w.key(&MenuInput::accept);
    CHECK(w.page().in_folders());
    draw("folders");
    w.key(&MenuInput::back, 2);
  }
}
