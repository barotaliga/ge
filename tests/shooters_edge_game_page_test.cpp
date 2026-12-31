// Tests: a game's own page over the level (games/shooters_edge/client/module/game_screen.hpp):
// which screen's is up, that it is drawn, that no bind runs under it while the console's key still
// opens the console, and that a game without one asks nothing.
//
// ge:summary Tests a game's page over the level: the one up, drawn, and no bind pressed under it
// ge:keywords view_box
// ge:keywords test page page_screen page_takes_keys draw_page game-screen briefing notebook binds
// ge:skill ui testing
// ge:test tests/shooters_edge_game_page_test.cpp
#include <memory>
#include <string>
#include <utility>

#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "input/state.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "ui/console_keys.hpp"
#include "ui/draw.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace in = ge::input;

const cl::ClientModule kNone{};

struct Paper final : cl::GameScreen {
  Paper() : GameScreen(kNone) {}
  cl::PageAsk ask;
  int drawn = 0;
  cl::PageAsk page() const override { return ask; }
  void draw_page(ge::ui::DrawList&, double, int, int) override { ++drawn; }
  cl::ViewRect view_box(int width, int height) const override {
    return ask.up ? cl::ViewRect{width / 8, height / 4, width / 2, height / 2} : cl::ViewRect{};
  }
};

struct Plain final : cl::GameScreen {
  Plain() : GameScreen(kNone) {}
};

}  // namespace

TEST(the_first_screen_whose_page_is_up_has_it_and_is_drawn) {
  cl::GameScreens screens;
  screens.push_back(std::make_unique<Plain>());
  auto paper = std::make_unique<Paper>();
  Paper* const p = paper.get();
  screens.push_back(std::move(paper));
  ge::ui::DrawList dl;
  CHECK(cl::page_screen(screens) == nullptr);
  cl::draw_screens_page(screens, dl, 0, 640, 480);
  CHECK(p->drawn == 0);
  p->ask = {.up = false, .stands = true};
  CHECK(!cl::page_stands(screens));  // asked only of a page that is up
  p->ask = {.up = true};
  CHECK(cl::page_screen(screens) == p && !cl::page_stands(screens));
  p->ask.stands = true;
  CHECK(cl::page_screen(screens) == p && cl::page_stands(screens));
  cl::draw_screens_page(screens, dl, 0, 640, 480);
  CHECK(p->drawn == 1);
  // A screen with no page of its own leaves ESCAPE to the menu.
  CHECK(!screens[0]->page_input({}));
  CHECK(!screens[0]->page().up && !screens[0]->page().stands);
}

TEST(a_page_says_where_the_game_goes_on_only_while_it_is_up) {
  cl::GameScreens screens;
  screens.push_back(std::make_unique<Plain>());
  auto paper = std::make_unique<Paper>();
  Paper* const p = paper.get();
  screens.push_back(std::move(paper));
  CHECK(cl::screens_view_box(screens, 640, 480).w == 0);
  p->ask.up = true;
  const cl::ViewRect box = cl::screens_view_box(screens, 640, 480);
  CHECK(box.x == 80 && box.y == 120 && box.w == 320 && box.h == 240);
}

TEST(no_bind_runs_under_a_page) {
  constexpr uint16_t kE = 8, kF5 = 62;
  ge::console::Console c;
  ge::console::ConsoleView view(c);
  for (const char* name : {"on_letter", "on_function"})
    c.cvars().add({.name = name, .fallback = "0"});
  c.binds().set(ge::console::BindMode::game, "e", "on_letter 1");
  c.binds().set(ge::console::BindMode::game, "f5", "on_function 1");
  const auto press = [&](bool page) {
    for (const char* name : {"on_letter", "on_function"})
      c.cvars().set(name, "0", ge::console::Source::local);
    ge::ui::ConsoleKeys keys;
    keys.menu = page;
    if (page) cl::page_takes_keys(keys.taken);
    in::Queue q;
    for (const uint16_t code : {kE, kF5}) {
      q.push(in::key_event(0, 1, code, true));
      q.push(in::key_event(0, 1, code, false));
    }
    ge::ui::feed_console(c, view, q, keys);
    return c.cvars().find("on_letter")->value + c.cvars().find("on_function")->value;
  };
  CHECK(press(false) == "11");
  CHECK(press(true) == "00");
  // The console's key still opens the console.
  constexpr uint16_t kGrave = 53;
  ge::ui::ConsoleKeys keys;
  keys.menu = true;
  cl::page_takes_keys(keys.taken);
  in::Queue q;
  q.push(in::key_event(0, 1, kGrave, true));
  ge::ui::feed_console(c, view, q, keys);
  CHECK(view.open());
}
