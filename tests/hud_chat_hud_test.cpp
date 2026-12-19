// engine/hud/chat_hud: the chat lines' three settings, a line held then faded over the last second
// of scr_chathud_time (never with no time), and scr_chathud 2's light green.
//
// ge:summary Tests the chat lines on screen: settings, fade, colour
// ge:keywords test chat chathud scr_chathud scr_chathud_time fade
// ge:skill ui testing
#include "check.hpp"
#include "console/console.hpp"
#include "hud/chat_hud.hpp"

namespace con = ge::console;
using namespace ge::hud;

TEST(a_line_holds_then_fades_over_the_last_second_and_never_with_no_time) {
  con::Console c;
  ChatHud h;
  add_chat_hud_cvars(c, h);
  CHECK(chat_hud_alpha(h, 1000) == 1);
  c.execute("scr_chathud_time 5; scr_chathud_lines 8; scr_chathud 2");
  CHECK(h.lines == 8);
  CHECK(chat_hud_alpha(h, 3.9) == 1);
  CHECK(chat_hud_alpha(h, 4.5) > 0.49f && chat_hud_alpha(h, 4.5) < 0.51f);
  CHECK(chat_hud_alpha(h, 6) == 0);
  const ge::ui::Color own{1, 0, 0, 0.5f};
  const ge::ui::Color seen = chat_hud_colour(h, own);
  CHECK(seen.r == 0.45f && seen.g == 1 && seen.a == 0.5f);
  c.execute("scr_chathud 1");
  CHECK(chat_hud_colour(h, own).r == 1);
}
