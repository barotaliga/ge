// A DEMO'S WORDS AND BARS IN AN UPRIGHT VIDEO (9:16, for Instagram, TikTok and YouTube Shorts):
// every game's HUD is drawn as on any screen, only on a NARROW SCREEN (`PhoneScreen`), as wide as a
// classic status bar, that is then enlarged to the whole picture. So no game needs a second HUD:
// its bar stands on the foot from side to side, its crosshair in the middle, its feed and its words
// by the screen's size. What fills that screen whole (a tint, a scope) fills the picture.
//
// Those sites lay their own buttons and captions over the top, the foot and the right of the
// picture (engine/capture/phone.hpp). The corner's words, which are there to be read, have a screen
// of their own in the part nothing covers, and their lines are broken to it (`wrap_lines`): no more
// than `kPhoneRows` rows each. The bar stays on the foot all the same: one that floats in the
// picture reads as misplaced wherever the video is watched without those captions.
//
// ge:summary An upright demo video's HUD over the whole picture, its words in the clear part
// ge:keywords upright vertical phone 9x16 shorts reels tiktok demo-video safe-area clear-part wrap
// ge:keywords chat status-bar stand_in phone_screens wrap_lines fov video_fov_y
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_upright_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

inline constexpr size_t kPhoneRows = 3;   // the most rows one line of chat takes
inline constexpr size_t kCornerRows = 7;  // the most the corner's words take with what is read

// A screen `width` x `height` px drawn `scale` times as large with its corner at (x, y).
struct PhoneScreen {
  int width = 0, height = 0;
  float x = 0, y = 0, scale = 1;
};

struct PhoneScreens {
  PhoneScreen hud, words;
};

// The screens of a `width` x `height` picture. One wider than it is tall has both as itself.
PhoneScreens phone_screens(int width, int height);

// The shared HUD sized for that screen: the classic bar from side to side, no margin beside it.
void fit_phone(hud::Hud& hud);

// THE LENS of a demo's video, as the player's `fov` counts one: degrees across a 4:3 screen, an
// upright picture's then turned on its side (engine/capture/phone.hpp). So one number keeps people
// the same size in both, and an upright picture, which shows less at the sides, is given more.
inline constexpr double kWideFov = 90, kPhoneFov = 110;
inline constexpr double kMostVideoFov = 140;
// The field of view up and down of a `width` x `height` picture, rad. `asked` is
// `demo_video_fov`'s (0: the two above).
double video_fov_y(double asked, int width, int height);

// How far down the HUD's screen, px, the words end that end `bottom` px down their own.
float below_words(const PhoneScreens& s, float bottom);

// What was drawn on the screen `s` added to `out`, the whole picture's list, where `s` stands.
void stand_in(const ge::ui::DrawList& from, const PhoneScreen& s, ge::ui::DrawList& out);

// How many letters of the corner's type a row of `s` holds.
size_t phone_columns(const PhoneScreen& s);

// `text` broken at its spaces into rows of at most `columns` letters, a longer word cut; `rows` at
// the most, the last ending in "..." where more was said. Its own line ends kept.
std::vector<std::string> wrap_text(std::string_view text, size_t columns, size_t rows = kPhoneRows);
std::vector<ge::classic::CaptionLine> wrap_lines(const std::vector<ge::classic::CaptionLine>& lines,
                                                 size_t columns);
// The newest of `lines` broken the same way: whole lines, the oldest left out first, that take no
// more than `rows` rows (the newest always said), so they end above a game's own centre print.
std::vector<ge::classic::CaptionLine> wrap_newest(std::vector<ge::classic::CaptionLine> lines,
                                                  size_t columns, size_t rows);
// A centre print broken to `s`.
std::string phone_centre(std::string_view text, const PhoneScreen& s);

}  // namespace shooters_edge::client
