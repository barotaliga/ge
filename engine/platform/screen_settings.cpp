// The chosen screen planned, tried, kept and followed (screen_settings.hpp).
//
// ge:summary The screen's settings turned into what the window does; the trial; its commands
// ge:keywords plan_full try_screen keep_screen undo_screen follow_screen vid_modes vid_try
// ge:skill platform
// ge:test tests/platform_screen_settings_test.cpp
#include "platform/screen_settings.hpp"

#include <algorithm>
#include <cstdlib>

#include "console/console.hpp"
#include "core/output.hpp"
#include "platform/window_cvars.hpp"

namespace ge::platform {

namespace {

constexpr std::string_view kDesktop = "desktop";

const ui::ScreenFacts* facts_of(const std::vector<ui::ScreenFacts>& all, int display, int under) {
  const int n = display > 0 ? display : under;
  return n >= 1 && n <= static_cast<int>(all.size()) ? &all[static_cast<size_t>(n - 1)] : nullptr;
}

std::string signed_text(int v) { return (v < 0 ? "" : "+") + std::to_string(v); }

// Whether a display came or went, whatever else about them changed: our own change of mode may be
// told as one of the desktop's.
bool other_displays(const std::vector<ui::ScreenFacts>& a, const std::vector<ui::ScreenFacts>& b) {
  return !std::equal(a.begin(), a.end(), b.begin(), b.end(),
                     [](const auto& x, const auto& y) { return x.name == y.name; });
}

}  // namespace

FullPlan plan_full(const ScreenWant& want, std::string_view modelist,
                   const std::vector<ui::ScreenFacts>& screens, int under) {
  FullPlan plan;
  if (want.display > static_cast<int>(screens.size()) && !screens.empty()) {
    plan.why = "Display " + std::to_string(want.display) +
               " is not connected, so the game is on the one it is on, in its own mode.";
    return plan;
  }
  plan.display = want.display;
  if (want.fullscreen != 1 || want.resolution.empty()) {
    plan.own_mode = !full_mode_of(modelist, want.fullscreen, plan.mode, &plan.why);
    if (!plan.why.empty()) plan.why += "; the display's own mode is used.";
    return plan;
  }
  if (want.resolution == kDesktop) return plan;
  ui::ScreenMode mode;
  if (!ui::mode_of(want.resolution, mode)) {
    plan.why = want.resolution + " is not a resolution; the display's own is used.";
    return plan;
  }
  const ui::ScreenFacts* on = facts_of(screens, want.display, under);
  if (on == nullptr || !ui::lists_mode(*on, mode)) {
    plan.why = "This display has no " + want.resolution +
               " mode; its own is used. vid_modes lists what it has.";
    return plan;
  }
  plan.own_mode = false;
  plan.mode = {.width = mode.width, .height = mode.height, .hz = mode.hz};
  return plan;
}

ScreenWant want_of(const WindowCvars& w) {
  return {w.fullscreen, w.resolution, w.display, w.geometry};
}

ScreenWant want_for(const ui::ScreenChoice& choice, const ScreenWant& before) {
  ScreenWant want = before;
  want.display = choice.display;
  if (choice.cover != ui::ScreenCover::window) {
    want.fullscreen = 1;
    want.resolution =
        choice.cover == ui::ScreenCover::full ? ui::mode_text(choice.mode) : std::string(kDesktop);
    return want;
  }
  want.fullscreen = 0;
  WindowPlace place;
  const bool placed = window_place_of(before.geometry, place) && place.has_place;
  want.geometry = ui::mode_text({choice.mode.width, choice.mode.height, 0});
  if (placed) want.geometry += signed_text(place.x) + signed_text(place.y);
  return want;
}

ui::ScreenChoice choice_now(const WindowCvars& w) {
  const ScreenState& s = w.screen;
  const ScreenWant want = want_of(w);
  ui::ScreenChoice c;
  c.display = want.display;
  if (want.fullscreen <= 0) {
    // While a trial is on the screen the window's size is the trial's.
    c.mode = s.on_trial && s.was_width > 0 ? ui::ScreenMode{s.was_width, s.was_height, 0}
                                           : ui::ScreenMode{s.window_width, s.window_height, 0};
    return c;
  }
  const FullPlan plan = plan_full(want, w.modelist, s.screens, s.under);
  c.cover = plan.own_mode ? ui::ScreenCover::borderless : ui::ScreenCover::full;
  if (!plan.own_mode)
    c.mode = {plan.mode.width, plan.mode.height, plan.mode.hz};
  else if (const ui::ScreenFacts* on = facts_of(s.screens, plan.display, s.under))
    c.mode = on->own;
  if (plan.own_mode) c.display = plan.display;
  return c;
}

void try_screen(WindowCvars& w, const ui::ScreenChoice& choice, uint64_t now_ns) {
  ScreenState& s = w.screen;
  if (!s.on_trial) s.was_width = s.applied.fullscreen > 0 ? 0 : s.window_width;
  if (!s.on_trial) s.was_height = s.applied.fullscreen > 0 ? 0 : s.window_height;
  s.before = want_of(w);
  s.trial = want_for(choice, s.before);
  s.on_trial = true;
  s.clock_runs = false;
  s.until_ns = now_ns + static_cast<uint64_t>(kTrialSeconds * 1e9);
}

double trial_left(const WindowCvars& w, uint64_t now_ns) {
  const ScreenState& s = w.screen;
  return s.on_trial && s.until_ns > now_ns ? static_cast<double>(s.until_ns - now_ns) / 1e9 : 0;
}

void keep_screen(WindowCvars& w, console::Console& con) {
  ScreenState& s = w.screen;
  if (!s.on_trial) return;
  s.on_trial = false;
  s.was_width = s.was_height = 0;
  const ScreenWant kept = s.trial;
  const auto set = [&con](const char* name, const std::string& value) {
    con.cvars().set(name, value, console::Source::local);
  };
  set("vid_display", std::to_string(kept.display));
  set("vid_resolution", kept.resolution);
  set("vid_geometry", kept.geometry);
  set("vid_fullscreen", std::to_string(kept.fullscreen));
}

void undo_screen(WindowCvars& w) {
  ScreenState& s = w.screen;
  s.going_back = s.going_back || s.on_trial;
  s.on_trial = false;
}

ScreenWant screen_wanted(WindowCvars& w, uint64_t now_ns) {
  ScreenState& s = w.screen;
  const ScreenWant settings = want_of(w);
  // Over in time, or overtaken: the player set something else meanwhile (ALT+ENTER, the console).
  if (s.on_trial && settings != s.before) s.on_trial = false;
  if (s.on_trial && now_ns >= s.until_ns) undo_screen(w);
  return s.on_trial ? s.trial : settings;
}

bool covers_screen(const WindowCvars& w) { return w.screen.applied.fullscreen > 0; }

bool screen_settling(const WindowCvars& w, uint64_t now_ns) {
  const uint64_t since = w.screen.changed_ns;
  return since > 0 && now_ns < since + static_cast<uint64_t>(kSettleSeconds * 1e9);
}

void follow_screen(Window& window, WindowCvars& w, console::Console* con) {
  ScreenState& s = w.screen;
  bool plugged = false;
  if (const uint32_t moved = displays_moved(window); !s.known || moved != s.moved) {
    if (s.known) s.changed_ns = now_ns();
    std::vector<ui::ScreenFacts> now = screens();
    plugged = s.known && other_displays(s.screens, now);
    s.screens = std::move(now);
    s.moved = moved;
    s.known = true;
  }
  s.under = display_under(window);
  if (s.applied.fullscreen == 0) window_size(window, s.window_width, s.window_height);

  const ScreenWant want = screen_wanted(w, now_ns());
  const bool list_moved = want.fullscreen > 0 && w.modelist != w.modes_applied;
  w.modes_applied = w.modelist;
  const bool full = want.fullscreen > 0;
  const bool other_mode =
      full && (want.resolution != s.applied.resolution || want.display != s.applied.display);
  if (want.fullscreen != s.applied.fullscreen || other_mode || list_moved || (full && plugged)) {
    FullPlan plan;
    if (full) plan = plan_full(want, w.modelist, s.screens, s.under);
    if (!plan.why.empty()) {
      if (con != nullptr) con->print(plan.why);
      core::output::debug("platform: " + plan.why);
    }
    bool done = set_fullscreen(window, full, plan.display, plan.own_mode ? nullptr : &plan.mode);
    if (!done && !plan.own_mode) done = set_fullscreen(window, full, plan.display);
    s.changed_ns = now_ns();  // after the call, which may itself take the second
    if (!done) {              // the window stays as it was, and so do the settings
      if (s.on_trial)
        s.on_trial = false;
      else
        w.fullscreen = s.applied.fullscreen;
      return;
    }
  }
  if (!full && want.geometry != s.applied.geometry) {
    WindowPlace place;
    if (s.going_back && s.was_width > 0)  // as it stood, wherever its edges had been dragged to
      set_window_place(window, {.width = s.was_width, .height = s.was_height});
    else if (window_place_of(want.geometry, place))
      set_window_place(window, place);
  }
  s.going_back = false;
  if (s.on_trial && !s.clock_runs) {
    s.clock_runs = true;
    s.until_ns = now_ns() + static_cast<uint64_t>(kTrialSeconds * 1e9);
  }
  const std::string geometry = full ? s.applied.geometry : want.geometry;
  s.applied = want;
  s.applied.geometry = geometry;  // a window's place waits until there is a window
}

const std::vector<ui::ScreenFacts>& WindowDesk::screens() const { return w_.screen.screens; }
int WindowDesk::screen_under() const { return std::max(1, w_.screen.under); }

namespace {

void list_modes(console::Console& c, const WindowCvars& w) {
  const ScreenState& s = w.screen;
  const ui::ScreenFacts* on = facts_of(s.screens, w.display, s.under);
  if (on == nullptr || on->modes.empty()) {
    c.print("No full-screen modes: the display lists none.");
    return;
  }
  c.print((on->name.empty() ? "This display" : on->name) + ", its own mode " +
          ui::mode_text(on->own) + ":");
  for (const std::string_view aspect : ui::aspects_in(on->modes)) {
    std::string line(aspect);
    line += ":";
    for (const ui::ScreenMode& size : ui::sizes_in(on->modes, aspect)) {
      line += " " + ui::mode_text(size) + "@";
      std::string rates;
      for (const int hz : ui::rates_in(on->modes, size.width, size.height))
        rates += (rates.empty() ? "" : "/") + std::to_string(hz);
      line += rates;
    }
    c.print(line);
  }
}

void try_words(console::Console& c, const console::Args& a, WindowCvars& w) {
  ui::ScreenChoice choice = choice_now(w);
  const std::string_view what = a.size() > 1 ? std::string_view(a[1]) : std::string_view();
  ui::ScreenMode mode;
  if (a.size() > 2) choice.display = std::max(0, std::atoi(std::string(a[2]).c_str()));
  if (what == kDesktop) {
    choice.cover = ui::ScreenCover::borderless;
  } else if (ui::mode_of(what, mode)) {
    choice.cover = ui::ScreenCover::full;
    choice.mode = mode;
  } else {
    c.print("vid_try <WxH@Hz or desktop> [display]: covers the screen that way for " +
            std::to_string(static_cast<int>(kTrialSeconds)) +
            " seconds; vid_keep keeps it, vid_back goes back at once.");
    return;
  }
  // What the display cannot do is refused here: on trial it would be fifteen seconds of its own
  // mode.
  const ScreenState& s = w.screen;
  if (!s.screens.empty()) {
    const ui::ScreenFacts* on = facts_of(s.screens, choice.display, s.under);
    if (on == nullptr && choice.display > 0) {
      c.print("Display " + std::to_string(choice.display) + " is not connected.");
      return;
    }
    if (choice.cover == ui::ScreenCover::full &&
        (on == nullptr || !ui::lists_mode(*on, choice.mode))) {
      c.print("This display has no " + ui::mode_text(choice.mode) +
              " mode. vid_modes lists what it has.");
      return;
    }
  }
  try_screen(w, choice, now_ns());
  c.print("vid_keep keeps this screen; it goes back in " +
          std::to_string(static_cast<int>(kTrialSeconds)) + " seconds.");
}

}  // namespace

void add_screen_commands(console::Console& con, WindowCvars& w) {
  con.add_command("vid_modes", "vid_modes: Lists the display's full-screen modes, by aspect ratio.",
                  [&w](console::Console& c, const console::Args&) { list_modes(c, w); });
  con.add_command("vid_try",
                  "vid_try <WxH@Hz or desktop> [display]: Covers the screen in that mode for a few "
                  "seconds; it goes back by itself unless vid_keep keeps it.",
                  [&w](console::Console& c, const console::Args& a) { try_words(c, a, w); });
  con.add_command("vid_keep", "vid_keep: Keeps the screen that vid_try or the menu is showing.",
                  [&w](console::Console& c, const console::Args&) { keep_screen(w, c); });
  con.add_command("vid_back", "vid_back: Goes back from the screen that is being tried.",
                  [&w](console::Console&, const console::Args&) { undo_screen(w); });
}

}  // namespace ge::platform
