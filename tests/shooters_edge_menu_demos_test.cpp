// DEMOS on Shooter's Edge's main menu (the engine's page, replay/recordings_page.hpp, over
// menu/game_menu.hpp): the presses that reach it, what the menu asks of the window for it, a
// match's story as the page's, and its drawing at every screen shape in the letters lent.
//
// ge:summary Tests DEMOS on the main menu: presses, playing, folders, a story, both looks
// ge:keywords test demos menu_demos search folders add-folder scoreboard space take_demo wants_text
// ge:keywords files_to_join click-a-name page_story lend_letters list-keys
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
#include "shooters_edge/client/demos/demo_library.hpp"
#include "shooters_edge/client/demos/together_play.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "ui/draw.hpp"

namespace {

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;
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
  std::vector<gr::RecordingFacts> packed;
  const gr::RecordingStory* told = nullptr;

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
    con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
    library.set_extensions({".dem"});
    library.set_reader(read_line, "line 1");
    settings.library = &library;
    settings.own = {dir("game")};
    gr::add_library_settings(con, settings);
    menu.set_demos([this] {
      gr::RecordingsSetup s;
      s.library = &library;
      s.settings = &settings;
      s.cvars = &con.cvars();
      s.packed = packed;
      s.check = [](const gr::RecordingFacts& f, std::string& why) {
        if (f.name == "semi.dem") why = "It is no recording.";
        return why.empty();
      };
      if (told != nullptr) s.story = [this](const gr::RecordingFacts&) { return told; };
      return s;
    });
    gr::add_recording_folder(con.cvars(), dir("league"));
    library.run_now();
  }
  ~World() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  std::string dir(const char* name) const { return (root / name).string(); }
  gr::RecordingsPage& page() { return menu.demos(); }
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
    for (size_t i = 0; i < page().count(); i++) out += page().row(i).name + " ";
    return out;
  }
};

}  // namespace

TEST(demos_are_searched_shown_whole_and_played) {
  World w;
  w.open();
  CHECK(w.menu.in_demos() && !w.menu.wants_text());
  CHECK_MSG(w.rows() == "new.dem bad.dem final.dem semi.dem ", w.rows());
  w.letter('f');
  CHECK(w.menu.wants_text());
  w.type("cleo map:tower");
  CHECK_MSG(w.rows() == "final.dem ", w.rows());
  MenuInput erase;
  erase.erase = 9;  // held down: several letters in a frame
  w.press(erase);
  CHECK_MSG(w.page().words() == "cleo " && w.page().count() == 2, w.page().words());
  w.key(&MenuInput::accept);
  w.letter(' ');  // SPACE, which the window reads as ENTER too, plays nothing
  CHECK(w.page().view() == gr::RecordingsView::board && w.menu.take_demo().empty());
  w.letter(' ');
  CHECK(w.page().view() == gr::RecordingsView::list && w.menu.in_demos());
  w.key(&MenuInput::accept);
  CHECK(w.menu.take_demo().ends_with("final.dem") && !w.menu.open());
  // Come back to, it stands as it was; left by ESCAPE, the next visit lists all.
  w.open();
  CHECK(w.page().words() == "cleo ");
  w.key(&MenuInput::back);
  w.key(&MenuInput::back);
  CHECK(!w.menu.in_demos() && w.menu.open());
  w.open();
  CHECK(w.page().words().empty() && w.page().count() == 4);
}

TEST(demos_long_list_keys_and_the_games_own) {
  World w;
  w.packed.resize(1);
  w.packed[0].path = "demos/attract.dem";
  w.packed[0].name = "attract.dem";
  w.open();
  CHECK(w.page().count() == 5);
  w.menu.set_list_keys({.end = true});
  w.press({});
  CHECK(w.page().selected() == 4);
  w.press({});  // the key was that frame's alone
  w.key(&MenuInput::accept);
  CHECK(w.menu.take_demo() == "demos/attract.dem");
}

TEST(demos_refuse_what_the_check_refuses) {
  World w;
  w.open();
  w.key(&MenuInput::down, 3);
  w.key(&MenuInput::accept);
  CHECK(w.menu.in_demos() && w.menu.take_demo().empty());
  CHECK(w.page().note() == "It is no recording.");
}

TEST(demos_are_watched_from_a_moment_or_through_a_players_eyes) {
  World w;
  ge::shooter::MatchStory story;
  story.state = ge::shooter::MatchStory::State::ready;
  story.moments = {{65, 58, 0, 1, "ada", "takes the lead"}, {132, 122, 4, 1, "eli", "quad"}};
  story.players = {{0, "ada", "red", 21}, {4, "eli", "blue", 9}};
  story.length_s = 200;
  story.sides = {{"red", {{0, 0}, {60, 1}, {150, 21}}}, {"blue", {{0, 0}, {80, 9}}}};
  gr::RecordingStory told;
  cl::page_story(story, told);
  CHECK(told.state == gr::RecordingStory::State::ready && !told.one_view);
  CHECK(told.graph_time({100, 50, 400, 80}, {300, 60}) == 100000);
  w.told = &told;
  w.open();
  w.letter('h');
  CHECK(w.page().side_rows().size() == 2);
  ge::ui::DrawList list;
  told.graph(list, {100, 50, 400, 80}, -1);
  CHECK(!list.cmds().empty());
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK(!w.menu.take_demo().empty() && w.menu.take_demo_start().from_ms == 122000);
  w.open();
  w.letter('p');
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK(!w.menu.take_demo().empty() && w.menu.take_demo_start().eyes == 4);
}

TEST(demos_ask_the_window_for_a_folder) {
  World w;
  w.open();
  w.menu.set_list_keys({.tab = true});
  w.press({});
  CHECK(w.page().view() == gr::RecordingsView::folders);
  w.key(&MenuInput::accept);
  CHECK(w.menu.take_demo_folder() && !w.menu.take_demo_folder());
  w.page().folder_picked(w.dir("other"));
  CHECK(w.con.cvars().find("demo_folders")->value.find("other") != std::string::npos);
  w.library.run_now();
  w.key(&MenuInput::back);
  CHECK_MSG(w.page().count() == 5, w.rows());
}

// A match two players recorded, each through his own eyes: a name clicked in the panel and on the
// game's own board plays his recording, with the other's handed over to be joined to it.
TEST(a_players_name_clicked_plays_his_own_demo_of_the_match) {
  const auto files = sm::q1_menu_fixture_files();
  const sm::FindFile find = [&files](std::string_view p,
                                     std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(p);
    return it == files.end() ? std::span<const uint8_t>{} : std::span<const uint8_t>(it->second);
  };
  for (const bool board : {false, true}) {
    World w;
    w.put("duel/ada.dem", "keep 1on1 @1000000 ada ada 20 eli 9");
    w.put("duel/eli.dem", "keep 1on1 @1000030 eli ada 20 eli 9");
    gr::add_recording_folder(w.con.cvars(), w.dir("duel"));
    w.library.run_now();
    sm::ClassicArt art;
    std::string error;
    CHECK_MSG(sm::load_q1_menu_art(find, &art, &error), error);
    w.host.table = &w.menu.set_table(sm::q1_menu());
    w.menu.set_art(std::move(art));
    w.open();
    w.letter('f');
    w.type("keep");
    w.key(&MenuInput::down);
    CHECK_MSG(w.page().count() == 1 && w.page().views(0) == 2, w.rows());
    if (board) w.letter(' ');
    const auto point = [&](int x, int y, bool click) {
      ge::ui::DrawList dl;
      dl.begin(1280, 720);
      w.menu.draw(dl, 1280, 720, 0);
      MenuInput in;
      in.pointer_x = static_cast<float>(x), in.pointer_y = static_cast<float>(y);
      in.pointer_moved = !click, in.click = click;
      w.press(in);
    };
    for (const std::string who : {"eli", "ada"}) {
      bool lit = false;
      for (int y = 4; y < 720 && !lit; y += 6)
        for (int x = 8; x < 1280 && !lit; x += 16) {
          point(x, y, false);
          const int player = w.page().lit_player();
          if (player < 0) continue;
          lit = w.page().selection()->players[static_cast<size_t>(player)].name == who;
          if (lit) point(x, y, true);
        }
      CHECK_MSG(lit, who + (board ? " on the board" : " in the panel"));
      CHECK(fs::path(w.menu.take_demo()).filename() == who + ".dem");
      CHECK(w.menu.take_demo_start().who == who);
      const std::vector<std::string> others = cl::files_to_join(w.menu.take_demo_copies());
      CHECK(others.size() == 1 &&
            fs::path(others[0]).filename() == (who == "ada" ? "eli.dem" : "ada.dem"));
      w.menu.show(w.host, "demos");
    }
  }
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
    w.key(&MenuInput::back, 2);
    w.menu.set_list_keys({.tab = true});
    w.press({});
    CHECK(w.page().view() == gr::RecordingsView::folders);
    draw("folders");
    w.key(&MenuInput::back, 2);
  }
}
