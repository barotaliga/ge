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
#include <thread>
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
#include "shooters_edge/client/map_pictures.hpp"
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
  const char* const maps[] = {"tower", "halls", "yard"};
  for (int i = 0; i < 3; i++) {  // three maps in an evening, the last recorded twice
    gr::RecordingFacts f = match("series" + std::to_string(i + 1) + ".mvd", maps[i], "2on2", 70,
                                 {p("ada", i == 1 ? 20 : 44, "red"), p("brook", 25, "red"),
                                  p("eli", 40, "blue", 13), p("fern", 18, "blue", 13)},
                                 {{"red", i == 1 ? 45 : 69}, {"blue", 58}});
    f.start_s += int64_t{i} * 900;
    out.push_back(f);
    if (i < 2) continue;
    f.name = f.path = "series3-ada.dem";
    f.recorder = "ada";
    out.push_back(std::move(f));
  }
  for (int i = 1; i <= 20; i++)
    out.push_back(match("practice" + std::to_string(i) + ".dem", i % 2 == 0 ? "halls" : "tower",
                        "1on1", i, {p("ada", 10 + i), p("gus", i, "", 13)}));
  return out;
}

// What the invented recordings' readers would find in them.
ge::shooter::MatchStory invented_story() {
  ge::shooter::MatchStory s;
  s.state = ge::shooter::MatchStory::State::ready;
  s.length_s = 600;
  s.moments = {
      {65, 58, 0, 40, "ada", "takes the lead"},     {132, 122, 0, 90, "ada", "quad, 5 kills"},
      {188, 180, 4, 60, "eli", "3 kills in 2 s"},   {305, 298, 5, 40, "blue", "takes the lead"},
      {441, 430, 1, 80, "brook", "4 kills in 5 s"}, {533, 526, 0, 40, "red", "takes the lead"}};
  s.players = {{0, "ada", "red", 61},
               {1, "brook", "red", 48},
               {4, "eli", "blue", 52},
               {5, "fern", "blue", 49},
               {6, "gus", "blue", 37}};
  s.sides = {{"red", {{0, 0}}}, {"blue", {{0, 0}}}};
  for (int i = 1; i < 59; i++) {  // red pulls away, is caught and wins
    const double at = i * 10;
    s.sides[0].scores.push_back({at, i < 18 ? 2 * i : i > 50 ? 2 * i - 34 : 17 + i});
    s.sides[1].scores.push_back({at + 4, i < 25 ? i : std::min(70, 3 * i - 50)});
  }
  s.powers = {{122, 152, 0, 0, "quad"},
              {180, 210, 4, 1, "quad"},
              {300, 330, 5, 1, "pent"},
              {430, 460, 1, 0, "quad"},
              {520, 540, 0, 0, "quad"}};
  return s;
}

// Two recordings of a site's, one of them being fetched.
std::vector<gr::RecordingFacts> on_the_net() {
  std::vector<gr::RecordingFacts> out;
  out.push_back(match("cup.ged", "halls", "4on4", 88, {}, {{"SR", 231}, {"TST", 187}}));
  out.push_back(match("cup2.ged", "yard", "4on4", 88, {}, {{"SR", 140}, {"TST", 152}}));
  for (gr::RecordingFacts& f : out) {
    f.path = "net:hub:hub.example.org|" + f.name;
    f.bytes = 4u << 20;
  }
  return out;
}

void set_invented(sm::DemosPage& page, gr::MyMatches& mine) {
  page.set_own_folder("/games/base");
  mine.set_names(std::vector<std::string>{"ada"});
  page.set_mine(&mine);
  page.set_net({.sites = [] { return std::vector<std::string>{"hub:hub.example.org"}; },
                .add = [](const std::string&) { return std::string(); },
                .remove = [](const std::string&) {},
                .fetch = [](const std::string&) {},
                .file = [](const std::string&) { return std::string(); },
                .words =
                    [](const std::string& path) {
                      return path.ends_with("cup2.ged")
                                 ? std::string("Fetching it: 42%, it opens once it is here.")
                                 : std::string();
                    },
                .listing = [] { return false; }});
  page.set_videos({.words = [](const std::string&) { return std::string(); }, .saved = {}});
  page.set_packed(invented());
}

struct Window {
  ge::console::Console con;
  sm::GameMenu menu;
  cl::DemoLibrary demos;
  cl::RemixSettings remix;
  sm::Host host;
  gr::RecordingMarks marks;
  gr::MyMatches mine;
  cl::MapPictures pictures;
  bool own = false;  // real recordings: their stories are read, not invented
  Window() {
    for (const char* c : {"playdemo", "map", "sv", "quit", "connect", "screenshot", "newgame",
                          "load", "save", "disconnect"})
      con.add_command(c, "", [](ge::console::Console&, const ge::console::Args&) {});
    menu.add_cvars(con);
    cl::bind_remix(con.cvars(), &remix);  // cr_menu
    host = {.console = &con, .maps = {"start", "halls"}};
  }
  // The selected recording's map drawn by the game's program, waited for (`--se`).
  void wait_for_picture() {
    const gr::RecordingFacts* f = menu.demos().selection();
    for (int i = 0; f != nullptr && i < 1200 && pictures.of(f->map) == nullptr; i++) {
      pictures.frame(i * 0.1, false);
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      if (pictures.idle() && i > 5) break;
    }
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
    if (w.own) w.wait_for_picture();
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
    const sm::DemosPage& page = w.menu.demos();
    if (w.own && page.selection() != nullptr)
      w.demos.stories().now(page.selection()->path, page.selection_packed());
    // A favourite with a tag and a note, and stopped halfway.
    ui::MenuInput m;
    m.letter = 'l';
    w.press(m);
    m.letter = 't';
    w.press(m);
    ui::MenuInput words;
    words.typed = "#final #4on4 the last minute";
    if (w.menu.demos().typed().empty()) w.press(words);  // kept from the walk before
    snap(w, v, "tags", "TAGS AND A NOTE", "T: the selected recording's tags and note being typed.",
         "the words in the search row, a star before the recording");
    w.press(&ui::MenuInput::accept);
    snap(w, v, "marked", "A MARKED RECORDING", "The favourite in the list, its tags at the foot.",
         "the tags and the note in the line over the keys");
    m.letter = 'l';
    w.press(m);
    ui::MenuInput h;
    h.letter = 'h';
    w.press(h);
    w.press(&ui::MenuInput::down);
    snap(
        w, v, "moments", "THE HIGHLIGHTS",
        "H: the selected recording's best moments, each watched from there with ENTER.",
        "each side's score over the match, powers as bars; a time, what happened and who, one lit");
    h.letter = 'p';
    w.press(h);
    snap(w, v, "players", "THROUGH WHOSE EYES",
         "P: the match's players, each one's view picked with ENTER.",
         "a score, a name and a team on each row");
    w.press(h);
    h.letter = 'x';
    w.press(h);
    snap(w, v, "share", "TO SHARE",
         "X: a copy of the demo under a name that says who played, or its best moment as a video.",
         "the name with the day, the sides, the map and the mode; the moment and its time");
    w.press(h);
    h.letter = 'm';
    w.press(h);
    w.press(&ui::MenuInput::down);
    snap(w, v, "mine", "THE PLAYER'S OWN MATCHES",
         "M: won and lost by map; LEFT and RIGHT turn it to by opponent.",
         "all his matches first, then each map with how many and won-lost");
    w.press(h);
    if (!w.own) {
      ui::MenuInput f;
      f.letter = 'f';
      w.press(f);
      ui::MenuInput of;
      of.typed = "red blue 2on2";
      w.press(of);
      w.press(&ui::MenuInput::accept);
      h.letter = 'g';
      w.press(h);
      snap(w, v, "series", "A SERIES",
           "G: the three maps two teams played in an evening, and the last one's two recordings.",
           "the rows joined at the list's left; three maps with who won each, then two views");
      w.press(h);
      w.press(f);
      of.typed = "tst";
      of.erase = 40;
      w.press(of);
      w.press(&ui::MenuInput::accept);
      w.menu.demos().set_net_rows(on_the_net());
      w.press(ui::MenuInput{});
      snap(w, v, "net", "ON THE NET", "A site's demos in the list, one being fetched.",
           "how much of it has come, at the foot");
      w.menu.demos().set_net_rows({});
      w.press(f);
      of.typed.clear();
      w.press(of);
      w.press(&ui::MenuInput::accept);
    }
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
         "system's folder window; ADD FROM THE NET takes a site's address.",
         "ADD FOLDER focused, the site over it");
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
  w.own = true;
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
  if (!lab.arg("se").empty()) {
    w.pictures.show_game({.program = lab.arg("se"),
                          .game = std::string(content->id),
                          .basedir = install,
                          .home = lab.arg("home")},
                         files);
    w.menu.demos().set_pictures([&w](const std::string& map) { return w.pictures.of(map); });
  }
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
  const ge::shooter::MatchStory story = invented_story();
  const auto stories = [&story](const std::string&, bool) -> const ge::shooter::MatchStory& {
    return story;
  };
  for (const Viewport& v : viewports) {
    Window w;
    set_invented(w.menu.demos(), w.mine);
    w.menu.demos().set_stories(stories);
    w.menu.demos().set_marks(&w.marks);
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
  set_invented(w.menu.demos(), w.mine);
  w.menu.demos().set_stories(stories);
  w.menu.demos().set_marks(&w.marks);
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
     {"se", "", "with --basedir: the game's program, which draws the map behind the scores"},
     {"home", "/tmp/se-demos-home", "with --se: the folder its map pictures are kept in"},
     {"modern", "0", "with --basedir: 1 the modern look too"}},
    "--viewports=1280x720,390x844",
    run,
};
GE_LAB(kSpec);

}  // namespace
