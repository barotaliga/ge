// A SPECTATOR'S CONTROLS FOR TUNING IN (docs/tv.md § Tuning in to playlists): the layout of the
// top bar and its two lists, how keyboard and mouse act on them, and the draw calls.
//
//   - Top bar: a sync button on the left; on the right, in order from the edge, PLAYLISTS,
//     PLAYLIST, SHUFFLE, NEXT and PREV; the running title fills the gap. Input keeps it up for a
//     few seconds, after which only a small sync badge remains.
//   - Two lists open over the picture: the menu of playlists (with the schedule as its top row
//     while the node airs one) and the items of whatever is being stepped through. Arrow keys move
//     a cursor; Enter or a mouse click chooses.
//   - Sizes follow the window height, taking 720 rows as scale 1.
//
// ge:summary Spectator controls for tuning in: top bar and buttons, playlist menu, item list,
// ge:summary keyboard and mouse, the sync badge, drawn at the window's scale
// ge:keywords tv playlist viewer screen strip buttons badge live panel page keys pointer layout
// ge:keywords draw scale hid
// ge:skill ui replay
// ge:test tests/tv_air_viewer_screen_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "tv/air_viewer.hpp"
#include "ui/draw.hpp"

namespace ge::tv {

// The top bar's buttons, used as indexes into `AirScreen::buttons`.
enum class AirButton : uint8_t { live, prev, next, shuffle, panel, page };
inline constexpr size_t kAirButtonCount = 6;

// One scrolling list box: its frame, the rows on view and their height.
struct AirList {
  ui::Rect box;
  int first{0}, shown{0};
  float row_h{0};
};

struct AirScreen {
  float s{1};  // multiplier for every size
  float pad{10};
  ui::Rect strip;
  std::array<ui::Rect, kAirButtonCount> buttons{};
  float title_left{0}, title_right{0}, text_y{0};
  AirList panel;  // items of what is stepped through
  AirList page;   // the menu of playlists

  [[nodiscard]] const ui::Rect& at(AirButton b) const { return buttons[static_cast<size_t>(b)]; }
};

// Layout for `v` in a window `width` wide and `height` tall.
AirScreen air_screen(const AirViewer& v, float width, float height);

// Input for one frame: mouse position (negative x when there is no mouse), whether its button is
// held, and HID usages of keys that went down this frame.
struct AirHands {
  float x{-1}, y{-1};
  bool button{false};
  std::span<const uint16_t> keys;
};

// Applies the input at `now_s`; returns true when an open list consumed it.
bool air_hands(AirViewer& v, const AirScreen& screen, const AirHands& hands, double now_s,
               double timeline_s);

// Adds the badge or the bar, plus any open list, to `list`.
void air_draw(ui::DrawList& list, const AirViewer& v, const AirScreen& screen, double now_s,
              double timeline_s);

}  // namespace ge::tv
