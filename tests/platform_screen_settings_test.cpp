// The chosen screen (engine/platform/screen_settings.hpp): planned on the displays there are, on
// trial without touching the settings, kept or gone back. No window is opened.
//
// ge:summary Tests the screen's settings: the plan, the unplugged display, the trial and its end
// ge:keywords test screen-settings vid_resolution vid_try vid_keep vid_back plan_full unplugged
// ge:skill platform testing
#include "platform/screen_settings.hpp"

#include "check.hpp"
#include "console/console.hpp"
#include "platform/window_cvars.hpp"

using namespace ge::platform;
using ge::ui::ScreenChoice;
using ge::ui::ScreenCover;
using ge::ui::ScreenFacts;

namespace {

constexpr uint64_t kSecond = 1'000'000'000;

const std::vector<ScreenFacts> kTwo{
    {"Desk", {2560, 1440, 60}, {{2560, 1440, 144}, {1920, 1080, 60}}},
    {"Laptop", {1920, 1200, 60}, {{1920, 1200, 60}}}};

struct Game {
  ge::console::Console con;
  WindowCvars w;
  Game() {
    add_window_cvars(con, w);
    w.screen.screens = kTwo;
    w.screen.under = 1;
    w.screen.window_width = 1280, w.screen.window_height = 720;
  }
  std::string value(const char* name) { return con.cvars().find(name)->value; }
};

}  // namespace

TEST(a_mode_the_display_lists_is_used_and_any_other_is_its_own) {
  const auto plan = [](int full, const char* mode, int display,
                       const std::vector<ScreenFacts>& all = kTwo, int under = 1) {
    return plan_full({full, mode, display, ""}, "desktop 640x480", all, under);
  };
  const FullPlan fast = plan(1, "2560x1440@144", 0);
  CHECK(!fast.own_mode && fast.mode.width == 2560 && fast.mode.hz == 144 && fast.why.empty());
  CHECK(plan(1, "desktop", 0).own_mode && plan(1, "", 0).own_mode);
  CHECK(plan(1, "desktop", 0).why.empty() && plan(1, "", 0).why.empty());
  CHECK(!plan(2, "2560x1440@144", 0).own_mode);  // vid_modelist's second, listed or not
  CHECK(plan(2, "2560x1440@144", 0).mode.width == 640);
  for (const char* none : {"2560x1440@240", "800x600", "fast"})
    CHECK_MSG(plan(1, none, 0).own_mode && !plan(1, none, 0).why.empty(), none);

  // On the second display, then with it pulled out, then plugged in again.
  CHECK(!plan(1, "1920x1200@60", 2).own_mode && plan(1, "1920x1200@60", 2).display == 2);
  const std::vector<ScreenFacts> one{kTwo[0]};
  const FullPlan gone = plan(1, "1920x1200@60", 2, one);
  CHECK(gone.own_mode && gone.display == 0 && !gone.why.empty());
  CHECK(!plan(1, "1920x1200@60", 2).own_mode);
  // The window's own display pulled out: the one left does not list the mode.
  CHECK(!plan(1, "2560x1440@144", 0).own_mode);
  CHECK(plan(1, "2560x1440@144", 0, {kTwo[1]}).own_mode);
}

TEST(a_choice_on_trial_is_not_in_the_settings_until_it_is_kept) {
  Game g;
  const ScreenChoice fast{ScreenCover::full, 0, {2560, 1440, 144}};
  const std::string before = g.con.save_text();
  try_screen(g.w, fast, kSecond);
  CHECK(screen_wanted(g.w, 2 * kSecond).resolution == "2560x1440@144");
  CHECK(screen_wanted(g.w, 2 * kSecond).fullscreen == 1);
  CHECK(trial_left(g.w, 2 * kSecond) == kTrialSeconds - 1);
  CHECK(g.con.save_text() == before && g.w.fullscreen == 0);  // quitting now keeps nothing
  CHECK(choice_now(g.w).cover == ScreenCover::window);
  CHECK(screen_wanted(g.w, 20 * kSecond) == want_of(g.w));  // nobody answered
  CHECK(trial_left(g.w, 20 * kSecond) == 0);

  try_screen(g.w, fast, 30 * kSecond);
  keep_screen(g.w, g.con);
  CHECK(g.value("vid_fullscreen") == "1" && g.value("vid_resolution") == "2560x1440@144");
  CHECK(choice_now(g.w) == fast);
  CHECK(screen_wanted(g.w, 90 * kSecond).resolution == "2560x1440@144");

  ge::console::Console next;
  WindowCvars again;
  add_window_cvars(next, again);
  next.execute(g.con.save_text());
  CHECK(again.resolution == "2560x1440@144" && again.fullscreen == 1);
}

TEST(a_setting_changed_meanwhile_ends_the_trial) {
  Game g;
  try_screen(g.w, {ScreenCover::borderless, 0, {}}, 0);
  CHECK(screen_wanted(g.w, kSecond).resolution == "desktop");
  g.con.execute("vid_display 2");
  CHECK(screen_wanted(g.w, kSecond).fullscreen == 0 && !g.w.screen.on_trial);
}

TEST(a_window_keeps_its_place_when_its_size_is_chosen) {
  const ScreenChoice small{ScreenCover::window, 0, {1280, 720, 0}};
  CHECK(want_for(small, {1, "desktop", 0, "800x600+10-20"}).geometry == "1280x720+10-20");
  CHECK(want_for(small, {1, "desktop", 0, ""}).geometry == "1280x720");
  CHECK(want_for(small, {1, "desktop", 0, ""}).fullscreen == 0);
}

TEST(the_console_tries_keeps_and_goes_back) {
  Game g;
  g.con.execute("vid_try 1920x1080@60");
  CHECK(g.w.screen.on_trial && g.w.screen.trial.resolution == "1920x1080@60");
  g.con.execute("vid_back");
  CHECK(!g.w.screen.on_trial && g.value("vid_resolution").empty());
  g.con.execute("vid_try desktop 2; vid_keep");
  CHECK(g.value("vid_display") == "2" && g.value("vid_resolution") == "desktop");
  g.con.execute("vid_try nonsense");
  CHECK(!g.w.screen.on_trial);
}

TEST(what_the_display_cannot_do_is_never_on_trial) {
  Game g;
  for (const char* line : {"vid_try 1920x1200@60", "vid_try 1920x1080@144", "vid_try desktop 3"}) {
    g.con.execute(line);
    CHECK(!g.w.screen.on_trial);
  }
  g.con.execute("vid_try 1920x1200@60 2");  // the other display has it
  CHECK(g.w.screen.on_trial);
}
