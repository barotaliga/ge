// Tests: the campaign's pages over the window (games/shooters_edge/games/rtcw/client/
// rtcw_window_pages.hpp): a level told by a tape waits behind its briefing until the click that
// begins it, the notebook opens at its word and closes at its own key, a paper at any, and what a
// page tests is what the server told.
//
// ge:summary Tests of the campaign's pages in the window: briefing, notebook, papers, their keys
// ge:keywords test rtcw window-pages briefing notebook paper page-input escape pointer
// ge:skill testing ui
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "gen3/keys.hpp"
#include "hud/net_graph.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_game_screen.hpp"
#include "ui/draw.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace in = ge::input;
using rtcw_tape::Tape;
using rtcw_tape::Watch;
using shooters_edge::menu::RtcwPage;

constexpr uint16_t kUsageN = 17, kUsageEscape = 41, kUsageA = 4, kUsageSpace = 44;

constexpr const char* kPages = R"({
  menuDef { name "notebook" visible 0 rect 0 0 640 480
    onOpen { play "sound/notebook/open.wav"; hide "page*"; showpage 0 }
    itemDef { name page1 rect 0 0 9 9 visible 0 decoration text "one" } }
  menuDef { name "clipboard" visible 0 rect 100 100 300 300
    onOpen { hide "clip_*"; clipboard }
    itemDef { name clip_a group clip_a rect 0 0 9 9 visible 0 decoration text "paper" } }
  menuDef { name "pregame" visible 1 fullscreen 1 rect 0 0 640 480
    itemDef { name one cvarTest "mapname" showcvar { "village1" } rect 0 0 9 9 visible 1
              decoration text "the village" }
    itemDef { name met cvarTest "g_objective2" showcvar { "1" } rect 0 0 9 9 visible 1
              decoration text "met" }
    itemDef { name go type 1 rect 500 400 50 50 visible 1 style 1
              action { uiScript playerstart } } }
})";

constexpr const char* kCredits = R"({
  menuDef { name "credit" visible 0 fullscreen 1 rect 0 0 640 480
    onEsc { close credit; open menu }
    itemDef { name who rect 0 0 9 9 visible 1 decoration text "made by" } }
})";

constexpr const char* kCellar = R"(cameraPathDef {
  time 4
  camera_Fixed { time 4000 type 0 pos ( 10 20 30 ) }
  target_Fixed { time 4000 type 0 pos ( 10 90 30 ) }
})";

std::vector<uint8_t> bytes_of(std::string_view s) { return {s.begin(), s.end()}; }

cl::SearchPath packs() {
  cl::SearchPath path;
  std::string error;
  const auto zip =
      ge::vfs::write_stored_zip({{"ui/ingame.txt", bytes_of("{ loadMenu { \"ui/all.menu\" } }")},
                                 {"ui/all.menu", bytes_of(kPages)},
                                 {"ui/credit.menu", bytes_of(kCredits)},
                                 {"cameras/cellar.camera", bytes_of(kCellar)}});
  CHECK_MSG(ge::classic::content::add_archive(path, "pak0.pk3", zip, error), error);
  return path;
}

struct Window {
  cl::SearchPath files = packs();
  cl::Screen2D shared;
  ge::console::Console console;
  std::map<std::string, std::string> binds{{"n", "notebook"}};
  cl::RtcwGameScreen screen{
      *cl::client_module("rtcw"),
      {.files = &files, .binds = &binds, .shared_2d = &shared, .console = &console}};
  ge::hud::NetHistory lag;
  ge::ui::DrawList list;
  in::Queue queue;

  void show(const cl::DemoState& s, bool played = true) {
    list.begin(1280, 960);
    screen.draw_recorded(list, s, played ? &lag : nullptr, 0, 1, 1280, 960, {}, nullptr);
    screen.draw_page(list, 1, 1280, 960);
  }
  bool send(const in::Event& e, float x = 0, float y = 0) {
    queue.clear();
    queue.push(e);
    return screen.page_input({.queue = &queue,
                              .pointer = true,
                              .pointer_x = x,
                              .pointer_y = y,
                              .width = 1280,
                              .height = 960});
  }
  bool press(uint16_t usage) { return send(in::key_event(0, 1, usage, true)); }
  void click(float x, float y) {
    send(in::button_event(0, 1, in::EventType::mouse_button, 0, true), x, y);
    send(in::button_event(0, 1, in::EventType::mouse_button, 0, false), x, y);
  }
  bool says(std::string_view text) const {
    std::vector<ge::gen3::MenuPiece> pieces;
    screen.pages.pages.draw(pieces);
    for (const auto& piece : pieces)
      if (piece.text.text == text) return true;
    return false;
  }
};

Watch level(const std::vector<std::vector<std::string>>& said) {
  Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[1] = "\\sv_serverid\\7\\g_objective2\\1";
  t.begin();
  for (const auto& words : said) t.tick(words);
  return Watch(std::move(t.file));
}

}  // namespace

TEST(a_level_waits_behind_its_briefing_until_the_click_that_begins_it) {
  Watch play = level({{}, {"rockandroll"}, {}, {}});
  Window w;
  play.next();
  w.show(play.demo.state);
  CHECK(!w.screen.page().up);
  CHECK(play.next().waits);
  w.show(play.demo.state);
  CHECK(w.screen.page().up && w.screen.page().stands);
  CHECK(w.says("the village"));
  CHECK_MSG(w.says("met"), "an objective the server told of is not known to the page");
  CHECK_MSG(w.press(kUsageEscape), "ESCAPE under a briefing opened the menu");
  w.click(100, 100);
  CHECK(w.screen.page().up);
  w.click(1050, 850);
  CHECK(!w.screen.page().up);
  const cl::RtcwDemoView& v = play.next();
  CHECK(!v.waits);
  CHECK(v.hud.fade_to == 0 && v.hud.fade_ms > 0);
}

// A recording of the player's controls passes the briefing for him (NetModule::serve_past_opening).
TEST(a_briefing_goes_away_when_the_level_is_begun_without_its_button) {
  Watch play = level({{"rockandroll"}, {}, {}});
  Window w;
  CHECK(play.next().waits);
  w.show(play.demo.state);
  CHECK(w.screen.page().up);
  cl::rtcw_play_starts();
  w.show(play.demo.state);  // still the frame before: the page held the world
  CHECK(!w.screen.page().up);
  CHECK(!play.next().waits);
  w.show(play.demo.state);
  CHECK(!w.screen.page().up);
}

TEST(a_watched_level_begins_with_nobody_asked) {
  Watch play = level({{"rockandroll"}, {}});
  Window w;
  CHECK(play.next().waits);
  w.show(play.demo.state, false);
  CHECK(!w.screen.page().up);
  CHECK(!play.next().waits);
}

TEST(the_notebook_opens_at_its_word_and_closes_at_its_key) {
  Watch play = level({{}, {"oid 0 \"found\""}});
  Window w;
  w.console.execute("notebook");
  CHECK_MSG(!w.screen.page().up, "the notebook opened with no level played");
  play.next();
  w.show(play.demo.state);
  play.next();
  w.show(play.demo.state);
  CHECK(w.screen.pages.pages.notebook.news == 2);
  w.console.execute("notebook");
  CHECK(w.screen.pages.pages.showing() == RtcwPage::notebook);
  CHECK(w.screen.pages.pages.notebook.news == 0);
  CHECK(w.says("one"));
  // Its own pointer gives way to one the player picked.
  CHECK(w.screen.page().own_pointer);
  w.screen.pointer_worn = true;
  w.show(play.demo.state);
  CHECK(!w.screen.page().own_pointer && !w.screen.pages.pointed);
  w.screen.pointer_worn = false;
  CHECK(!w.press(kUsageA) && w.screen.page().up);
  CHECK(!w.press(kUsageN) && !w.screen.page().up);
}

TEST(the_credits_put_away_leave_the_game) {
  Watch play = level({{}});
  Window w;
  int left = 0;
  w.console.add_command("disconnect", "",
                        [&](ge::console::Console&, const ge::console::Args&) { ++left; });
  w.console.execute("credits");
  CHECK_MSG(!w.screen.page().up && left == 0, "the credits rolled with no level played");
  play.next();
  w.show(play.demo.state);
  w.console.execute("credits");
  CHECK(w.screen.page().up && w.screen.page().stands);
  w.show(play.demo.state);
  CHECK(w.press(kUsageEscape));
  CHECK(!w.screen.page().up && left == 1);
}

TEST(a_paper_goes_away_at_any_key) {
  Watch play = level({{}});
  Window w;
  play.next();
  w.show(play.demo.state);
  CHECK(w.screen.pages.pages.open_paper("clip_a"));
  CHECK(w.says("paper"));
  w.press(kUsageA);
  CHECK(!w.screen.page().up);
  w.screen.set_aside();
}

TEST(a_scene_is_asked_to_end_by_escape_and_space_and_the_menu_stays_shut) {
  Watch play = level({{}, {"startCam cellar 0"}, {}, {"stopCam"}, {}});
  Window w;
  std::vector<std::string> asked;
  w.console.add_command("cmd", "", [&](ge::console::Console&, const ge::console::Args& a) {
    asked.emplace_back(a.size() > 1 ? a[1] : std::string_view{});
  });
  play.next();
  w.show(play.demo.state);
  CHECK(!w.press(kUsageEscape) && asked.empty());
  while (!play.next().camera) w.show(play.demo.state);
  w.show(play.demo.state);
  CHECK(w.screen.page().up && !w.screen.page().stands);
  CHECK(!w.press(kUsageA) && asked.empty());
  CHECK(!w.press(kUsageSpace) && asked.size() == 1);
  CHECK_MSG(w.press(kUsageEscape), "ESCAPE in a scene opened the menu");
  CHECK(asked.size() == 2 && asked[1] == "cameraInterrupt");
  w.show(play.demo.state, false);
  while (play.next().camera) w.show(play.demo.state);
  w.show(play.demo.state);
  CHECK(!w.screen.page().up);
  w.screen.set_aside();
}
