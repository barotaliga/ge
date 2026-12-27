// LAB `se-demos`: the main menu's DEMOS (menu/demos_page.hpp) LOOKED AT, on the CPU's 2D layer: the
// main menu with its row, the list with the selected recording's scores, the board over the whole
// screen, a search, and the folders.
//
// By itself it lists matches invented here (`invented`), in the modern look at every viewport and
// in the classic pictures' fixture: the same pixels on every machine.
//
//   make lab LAB=se-demos ARGS="--basedir=/games/quake2 --dir=/home/me/demos --find='map:q2dm1'"
//
// shows a player's own: `--basedir`'s game with its own pictures, letters and board, the recordings
// of `--dir` (several with `;` between them) read by the game's reader through the window's own
// library (client/demo_library.hpp), `--pick` rows down the list. Those runs are the player's
// files: measured, kept on this machine.
//
// ge:summary Lab: DEMOS in every look: the list, the board small and whole, the search, the folders
// ge:keywords lab se-demos demos demo-browser search folders scoreboard own-game basedir pictures
// ge:skill ui shooter labs
// ge:test tests/shooters_edge_menu_demos_test.cpp tests/shooters_edge_demo_library_test.cpp
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "lab/lab.hpp"
#include "replay/demo_name.hpp"
#include "replay/library_settings.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/demo_check.hpp"
#include "shooters_edge/client/demo_library.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/game_folder.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/labs/viewports.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/q1/menu/q1_menu.hpp"
#include "shooters_edge/q1/menu/q1_menu_art.hpp"
#include "ui/raster.hpp"

namespace {

namespace ui = ge::ui;
namespace sm = shooters_edge::menu;
namespace cl = shooters_edge::client;
namespace gr = ge::replay;

using shooters_edge::labs::parse_viewports;
using shooters_edge::labs::Viewport;

// Noon of a day in 2024 on this machine's calendar, so its day reads the same everywhere.
int64_t noon(int day) {
  const int64_t t = 1704110400 + int64_t{86400} * day;  // 2024-01-01 12:00, plus the days
  return t - gr::local_utc_offset(t);
}

gr::RecordingFacts match(const std::string& name, const std::string& map, const std::string& mode,
                         int day, std::vector<gr::RecordedPlayer> players,
                         std::vector<gr::RecordedTeam> teams = {}) {
  gr::RecordingFacts f;
  f.name = f.path = name;
  f.map = map;
  f.mode = mode;
  f.start_s = noon(day);
  f.duration_ms = 600000 + 1000 * day;
  f.server = "The Lab's Arena";
  f.teamplay = !teams.empty();
  f.players = std::move(players);
  f.teams = std::move(teams);
  f.read = gr::ReadState::ok;
  return f;
}

std::vector<gr::RecordingFacts> invented() {
  std::vector<gr::RecordingFacts> out;
  const auto p = [](const char* name, int score, const char* team = "", int colour = 4) {
    return gr::RecordedPlayer{.name = name,
                              .team = team,
                              .score = score,
                              .ping = 13 + score % 40,
                              .minutes = 10,
                              .top = static_cast<uint8_t>(colour),
                              .bottom = static_cast<uint8_t>(colour)};
  };
  out.push_back(match("final.mvd", "halls", "4on4", 90,
                      {p("ada", 61, "red"),
                       p("brook", 48, "red"),
                       p("cleo", 40, "red"),
                       p("dag", 33, "red"),
                       p("eli", 52, "blue", 13),
                       p("fern", 49, "blue", 13),
                       p("gus", 37, "blue", 13),
                       p("hedda", 21, "blue", 13),
                       {.name = "caster", .team = {}, .spectator = true}},
                      {{"red", 182}, {"blue", 159}}));
  out.push_back(match("duel.mvd", "tower", "1on1", 80, {p("ada", 21), p("eli", 9, "", 13)}));
  out.push_back(match("friday.dem", "yard", "ffa", 60,
                      {p("ada", 30), p("brook", 27, "", 2), p("cleo", 25, "", 3),
                       p("dag", 19, "", 6), p("eli", 11, "", 13), p("fern", 4, "", 12)}));
  gr::RecordingFacts broken;
  broken.name = broken.path = "broken.mvd";
  broken.start_s = noon(50);
  broken.read = gr::ReadState::refused;
  broken.why = "It is no recording: no format starts like this.";
  out.push_back(std::move(broken));
  for (int i = 1; i <= 20; i++)
    out.push_back(match("practice" + std::to_string(i) + ".dem", i % 2 == 0 ? "halls" : "tower",
                        "1on1", i, {p("ada", 10 + i), p("gus", i, "", 13)}));
  return out;
}

struct Window {
  ge::console::Console con;
  sm::GameMenu menu;
  cl::DemoLibrary demos;
  cl::RemixSettings remix;
  sm::Host host;
  Window() {
    for (const char* c : {"playdemo", "map", "sv", "quit", "connect", "screenshot", "newgame",
                          "load", "save", "disconnect"})
      con.add_command(c, "", [](ge::console::Console&, const ge::console::Args&) {});
    menu.add_cvars(con);
    cl::bind_remix(con.cvars(), &remix);  // cr_menu
    host = {.console = &con, .maps = {"start", "halls"}};
  }
  void press(const ui::MenuInput& in) { menu.update(in, false, host, 0.016); }
  void press(bool ui::MenuInput::*key, int times = 1) {
    for (int i = 0; i < times; i++) {
      ui::MenuInput in;
      in.*key = true;
      press(in);
    }
  }
};

struct Shots {
  ge::lab::Lab& lab;
  ge::lab::Det det;
  std::string look;
  int problems = 0;

  void snap(Window& w, const Viewport& v, const std::string& id, const std::string& title,
            const std::string& caption, const std::string& look_for) {
    w.menu.settle();
    ui::DrawList dl;
    dl.begin(v.w, v.h);
    w.menu.draw(dl, v.w, v.h, 0.25);
    std::string where = look;
    where += "-";
    where += id;
    where += "-";
    where += v.name();
    for (const std::string& p : w.menu.problems()) {
      problems++;
      std::string fault = where;
      fault += ": ";
      fault += p;
      lab.fail(fault,
               "fix the page's layout in games/shooters_edge/menu/demos_modern.cpp, "
               "demos_classic.cpp or the game's own look; rerun `make lab LAB=se-demos`. Skill: "
               "ui.");
    }
    ui::Image img = ui::make_image(v.w, v.h, ui::hex(0x1c1712));
    ui::render(dl, img);
    ge::lab::Picture pic;
    pic.width = img.width, pic.height = img.height, pic.rgba = std::move(img.rgba);
    lab.shot({where, title, caption, look_for, {{"viewport", v.name()}, {"look", look}}}, pic, det);
  }

  // DEMOS walked as a player walks it, a picture of each stop.
  void walk(Window& w, const Viewport& v, int pick, const std::string& find) {
    w.menu.show(w.host);
    w.menu.main().focus("demos");
    snap(w, v, "root", "DEMOS ON THE MAIN MENU", "The game's main menu with DEMOS focused.",
         "DEMOS among the root's rows, lit");
    w.menu.show(w.host, "demos");
    w.press(&ui::MenuInput::down, pick);
    snap(w, v, "list", "THE RECORDINGS",
         "Every recording by its day, who played, score, mode and map, the newest first; the "
         "selected "
         "one's scores and what it is.",
         "the search and SELECT FOLDER over the rows; the selected one's scores");
    ui::MenuInput c;
    c.letter = 'c';
    w.press(c);
    snap(w, v, "columns", "THE COLUMNS",
         "C: the list's columns beside it, moved, hidden and shown as the list shows it.",
         "the five columns where the board stood, the first one lit");
    w.press(c);
    ui::MenuInput space;
    space.accept = true, space.letter = ' ';
    w.press(space);
    snap(w, v, "board", "THE BOARD OVER THE WHOLE SCREEN",
         "SPACE on a recording: its scoreboard whole, as the game draws a match's end.",
         "every player with his score");
    w.press(space);
    ui::MenuInput f;
    f.letter = 'f';
    w.press(f);
    ui::MenuInput typed;
    typed.typed = find;
    w.press(typed);
    snap(w, v, "search", "THE SEARCH", "F, then \"" + find + "\" typed: the rows it finds.",
         "the words in the search row; only rows that match");
    w.press(&ui::MenuInput::down);
    w.press(&ui::MenuInput::accept);
    snap(w, v, "folders", "THE FOLDERS",
         "SELECT FOLDER: the game's own folder, the player's, and ADD FOLDER, which opens the "
         "system's folder window.",
         "ADD FOLDER last, focused");
    w.press(&ui::MenuInput::back, 2);  // out of DEMOS, so the next walk searches for nothing
  }
};

void run_own(ge::lab::Lab& lab, const std::vector<Viewport>& viewports) {
  std::string install, error;
  const ge::classic::content::Profile* content =
      cl::install_of(lab.arg("basedir"), &install, &error);
  cl::SearchPath files;
  if (content == nullptr ||
      !cl::open_game_dir(install, cl::game_of(install, *content), files, error, *content)) {
    lab.fail(error,
             "run make lab LAB=se-demos ARGS=--basedir=<your game's folder>. Skill: shooter.");
    return;
  }
  const cl::GameAdapter& adapter = cl::adapter_of(content->id);
  const std::string find = lab.arg("find").empty() ? "4on4" : lab.arg("find");
  Shots shots{lab, ge::lab::Det::measured, std::string(content->id)};
  Window w;
  w.demos.attach(w.con, w.menu.demos(), {});
  w.con.execute("demo_folders \"" + [&] {
    std::vector<std::string> dirs;
    const std::string& all = lab.arg("dir");
    for (size_t at = 0; at <= all.size();) {
      const size_t end = std::min(all.find(';', at), all.size());
      dirs.push_back(all.substr(at, end - at));
      at = end + 1;
    }
    return gr::folder_setting(dirs);
  }() + "\"");
  w.demos.show_game(adapter, files.vfs, install);
  const auto t0 = std::chrono::steady_clock::now();
  const auto ms = [&t0] {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  };
  w.demos.library().run_now();
  lab.metric("read-ms", ms(), "ms", ge::lab::Det::measured);
  const gr::LibraryState s = w.demos.library().state();
  lab.metric("found", static_cast<double>(s.found), "count", ge::lab::Det::measured);
  lab.metric("read", static_cast<double>(s.read), "count", ge::lab::Det::measured);
  lab.metric("refused", static_cast<double>(s.refused), "count", ge::lab::Det::measured);
  ge::lab::LabTable t;
  t.title = "WHAT WAS NOT READ";
  t.columns = {"file", "why"};
  for (const gr::RecordingRef& r : w.demos.library().rows()->list)
    if (r->facts.read == gr::ReadState::refused) t.rows.push_back({r->facts.name, r->facts.why});
  lab.table(t, ge::lab::Det::measured);

  w.host.table = &w.menu.set_table(adapter.menu(adapter), files);
  w.host.maps = adapter.list_maps(adapter, files);
  w.menu.set_art(std::move(cl::load_classic_pictures(files, false, {}, &adapter).menu));
  // The packs' own recordings are read beside the page once it is up; waited for here alone.
  w.menu.show(w.host, "demos");
  w.demos.finish_packed();
  for (const Viewport& v : viewports) shots.walk(w, v, static_cast<int>(lab.arg_num("pick")), find);
  if (lab.arg("modern") == "1") {
    w.con.execute("cr_menu se");
    shots.look += "-modern";
    for (const Viewport& v : viewports)
      shots.walk(w, v, static_cast<int>(lab.arg_num("pick")), find);
  }
  lab.metric("problems", shots.problems, "count");
}

void run(ge::lab::Lab& lab) {
  const std::vector<Viewport> viewports = parse_viewports(lab.arg("viewports"));
  if (viewports.empty()) {
    lab.fail("--viewports=" + lab.arg("viewports") + " named no WxH size",
             "run make lab LAB=se-demos ARGS=--viewports=1280x720,390x844");
    return;
  }
  if (!lab.arg("basedir").empty()) return run_own(lab, viewports);
  Shots shots{lab, ge::lab::Det::deterministic, "modern"};
  for (const Viewport& v : viewports) {
    Window w;
    w.menu.demos().set_own_folder("/games/base");
    w.menu.demos().set_packed(invented());
    shots.walk(w, v, 0, "halls ada");
  }
  Window w;
  const auto files = sm::q1_menu_fixture_files();
  const sm::FindFile find = [&files](std::string_view p,
                                     std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(p);
    return it == files.end() ? std::span<const uint8_t>{} : std::span<const uint8_t>(it->second);
  };
  sm::ClassicArt art;
  std::string error;
  if (!sm::load_q1_menu_art(find, &art, &error)) {
    lab.fail(
        "the menu's classic pictures did not load: " + error,
        "see q1_menu_fixture_files in games/shooters_edge/q1/menu/q1_menu_art.cpp. Skill: ui.");
    return;
  }
  w.host.table = &w.menu.set_table(sm::q1_menu());
  w.menu.set_art(std::move(art));
  w.menu.demos().set_own_folder("/games/base");
  w.menu.demos().set_packed(invented());
  shots.look = "classic";
  shots.walk(w, {1280, 800}, 0, "halls ada");
  lab.metric("problems", shots.problems, "count");
}

const ge::lab::LabSpec kSpec{
    "se-demos",
    ge::lab::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/menu/demos_page (the main menu's DEMOS)",
    "ui",
    "Does DEMOS list, search and show the scores of a player's recordings in each game's own look, "
    "at every screen shape?",
    {{"viewports", "1280x720,390x844,844x390", "the screen sizes, comma-separated WxH"},
     {"basedir", "", "a game's install: its own pictures, and the recordings read by its reader"},
     {"dir", "", "with --basedir: the folders with recordings, `;` between two"},
     {"find", "", "with --basedir: the words searched for"},
     {"pick", "0", "with --basedir: how many rows down the pictures' recording is"},
     {"modern", "0", "with --basedir: 1 the modern look too"}},
    "--viewports=1280x720,390x844",
    run,
};
GE_LAB(kSpec);

}  // namespace
