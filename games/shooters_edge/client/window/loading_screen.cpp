// The window's loading screen (loading_screen.hpp).
//
// ge:summary The loading screen's runs, the plate's bake on a thread, the shell's console
// ge:keywords loading-screen progress plate bake thread console-background
// ge:skill ui shooter
// ge:test tests/shooters_edge_loading_page_test.cpp
#include "shooters_edge/client/window/loading_screen.hpp"

#include <algorithm>
#include <chrono>

#include "shooters_edge/menu/shell_logo.hpp"
#include "shooters_edge/menu/shell_plate.hpp"
#include "ui/console.hpp"

namespace shooters_edge::client {

namespace {

// The plate's longer side at most: a larger window draws it scaled up, soft as it is.
constexpr int kPlateMost = 1920;
// A load this much behind the bar is another's, begun in its place.
constexpr float kAnother = 0.25f;

}  // namespace

void loading_begin(LoadingScreen& s, std::string_view game) {
  s.up = true;
  s.idle_s = 0;
  s.bar.restart();
  s.work = {std::string(game), "", 0};
}

void loading_step(LoadingScreen& s, std::string_view what, float done) {
  if (!s.up) return;
  s.work.what = what;
  s.work.done = kStepsShare * std::clamp(done, 0.0f, 1.0f);
  s.bar.shown = std::max(s.bar.shown, s.work.done);
  s.idle_s = 0;
}

void loading_end(LoadingScreen& s) { s.up = s.showing = false; }

bool loading_frame(LoadingScreen& s, const menu::LoadingWork* now, std::string_view game, double dt,
                   double idle_most) {
  dt = std::clamp(dt, 0.0, 0.1);  // the first frame after a long step
  if (now == nullptr) s.idle_s += dt;
  if (now != nullptr) {
    if (!s.up && !s.showing) s.bar.restart();  // a later map: a run of its own
    s.idle_s = 0;
    s.work.game = game;
    s.work.what = now->what;
    s.work.done = s.up ? kStepsShare + (1 - kStepsShare) * now->done : now->done;
    // Another map asked for before this one was in: its own run, not the bar stood where it was.
    if (s.work.done + kAnother < s.bar.shown) s.bar.restart();
  } else if (!s.up || s.idle_s > idle_most) {
    loading_end(s);
    return false;
  }
  s.bar.step(s.work.done, dt);
  return s.showing = true;
}

const ge::ui::Image* shell_plate(LoadingScreen& s, int w, int h, bool wait) {
  if (s.baking.valid() &&
      (wait || s.baking.wait_for(std::chrono::seconds(0)) == std::future_status::ready))
    s.plate = s.baking.get();
  if (!s.baking.valid() && w > 0 && h > 0 && (w != s.baked_w || h != s.baked_h)) {
    s.baked_w = w, s.baked_h = h;
    const double by = std::min(1.0, double(kPlateMost) / std::max(w, h));
    s.baking = std::async(std::launch::async, menu::bake_plate, std::max(1, int(w * by)),
                          std::max(1, int(h * by)));
    if (wait) s.plate = s.baking.get();
  }
  return s.plate.empty() ? nullptr : &s.plate;
}

void draw_loading_screen(ge::ui::DrawList& dl, LoadingScreen& s, int w, int h, bool wait) {
  menu::draw_loading_page(dl, s.work, s.bar.shown, shell_plate(s, w, h, wait), w, h);
}

void draw_shell_console(ge::ui::DrawList& dl, const ge::console::ConsoleView& view,
                        const menu::ClassicConsole& look, LoadingScreen& s, int w, int h,
                        double t) {
  if (look.on()) return menu::draw_game_console(dl, view, look, t);
  ge::ui::ConsoleStyle style;
  style.edge = menu::kShellAccent;
  ge::ui::draw_console(dl, view, style, shell_plate(s, w, h), t);
}

}  // namespace shooters_edge::client
