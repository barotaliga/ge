// A DEMO'S WORDS AND BARS IN AN UPRIGHT VIDEO (9:16, for Instagram, TikTok and YouTube Shorts):
// those sites lay their own buttons and captions over the top, the foot and the right of the
// picture (engine/capture/phone.hpp), so nothing a player should read may stand there.
//
// Every game's HUD is drawn as on any screen, only on a SMALL SCREEN OF ITS OWN (`PhoneScreen`)
// that is then stood, enlarged, in the part nothing covers: its foot on the covered foot, its
// sides clear of the buttons. So no game needs a second HUD: its bar, its feed and its words find
// their places by the small screen's size, and what would leave it is cut. What fills the small
// screen whole (a tint, a scope) fills the picture.
//
// The corner's words have a screen of their own, as wide as the picture's upper half allows, and
// their lines are broken to it (`wrap_lines`): no more than `kPhoneRows` rows each.
//
// ge:summary An upright demo video's HUD and words: small screens stood in the clear part
// ge:keywords upright vertical phone 9x16 shorts reels tiktok demo-video safe-area clear-part wrap
// ge:keywords chat status-bar stand_in phone_screens wrap_lines
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_upright_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

inline constexpr size_t kPhoneRows = 3;    // the most rows one line of chat takes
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

// The picture's middle on `s`, px from the middle of `s` (where the crosshair belongs).
ge::ui::Vec2 middle_from(const PhoneScreen& s, int width, int height);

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
