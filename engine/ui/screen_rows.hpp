// THE SCREEN'S ROWS ON A VIDEO PAGE, the same in every game: Display Mode (window, borderless, full
// screen), Display (with more than one), Aspect Ratio, Resolution and Refresh Rate, each a list of
// what the display can show, and Apply. Stepping through them changes nothing on the screen; Apply
// puts the choice on trial and opens the page that asks whether to keep it. Nobody answering, or
// going back, leaves the settings as they were: a mode the display cannot show never locks a player
// out.
//
// The rows know no window: the game's `ScreenDesk` does (the platform layer's window settings,
// platform/window_cvars.hpp, behind a few lines). Use: `add` the rows to the video page once,
// `refresh` each frame before the menu's input, `handle` its events.
//
// ge:summary The video page's screen rows (mode, display, aspect, resolution, refresh) and the
// ge:summary page that asks to keep a choice
// ge:keywords screen-rows video-page resolution refresh-rate aspect-ratio display-mode apply
// ge:keywords keep-settings confirm-resolution revert countdown screen-desk monitor
// ge:skill ui platform
// ge:test tests/ui_screen_rows_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ui/menu.hpp"
#include "ui/screen_modes.hpp"

namespace ge::ui {

// The game's window, as the rows ask it.
class ScreenDesk {
 public:
  virtual ~ScreenDesk() = default;
  virtual const std::vector<ScreenFacts>& screens() const = 0;  // empty: no display known
  virtual int screen_under() const = 0;                         // the one the window is on, from 1
  virtual ScreenChoice now() const = 0;  // what the settings say (not a trial)
  virtual void try_out(const ScreenChoice& choice) = 0;
  virtual double trial_left() const = 0;  // seconds; 0 when nothing is on trial
  virtual void keep() = 0;
  virtual void go_back() = 0;
};

// The words, each replaceable by a game's own strings.
struct ScreenWords {
  std::string cover = "Display Mode", window = "Window", borderless = "Borderless",
              full = "Fullscreen";
  std::string display = "Display", aspect = "Aspect Ratio", size = "Resolution",
              rate = "Refresh Rate", hz = " Hz", any_rate = "Display";
  std::string apply = "Apply", keep_title = "Keep these display settings?",
              back_in = "Going back in ", keep = "Keep", back = "Go Back";
};

class ScreenRows {
 public:
  // The rows' ids, and the page the question stands on.
  static constexpr std::string_view kCover = "screen_mode", kDisplay = "screen_display",
                                    kAspect = "screen_aspect", kSize = "screen_size",
                                    kRate = "screen_rate", kApply = "screen_apply";
  static constexpr std::string_view kKeepPage = "screen_keep";

  // Both references outlive this. `add` puts the rows on `page` after the item `after` ("": at the
  // page's end), and makes the question's page.
  ScreenRows(Menu& menu, ScreenDesk& desk, ScreenWords words = {});
  bool add(std::string_view page, std::string_view after = {});

  // The rows brought up to date with the display and the settings; the question closed when its
  // time is up.
  void refresh();
  void handle(const std::vector<MenuEvent>& events);

  // What the rows show, and whether it differs from the settings.
  const ScreenChoice& picked() const { return pick_; }
  bool edited() const { return edited_; }

 private:
  const ScreenFacts& facts() const;
  ScreenMode typed_mode() const;
  void show_display(Page& page, bool several);
  void fill(Page& page);
  void step(std::string_view row, int choice);

  Menu& menu_;
  ScreenDesk& desk_;
  ScreenWords words_;
  std::string page_;
  ScreenChoice pick_, seen_;  // `seen_`: the settings `pick_` started from
  bool edited_ = false;
  // The lists behind the rows as last filled.
  std::vector<ScreenMode> modes_, sizes_;
  std::vector<std::string_view> aspects_;
  std::vector<int> rates_;
};

}  // namespace ge::ui
