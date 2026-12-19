// THE CHAT LINES ON SCREEN: the last chat lines kept over the picture (a HUD feed element a game
// places like any other, `hud_element chat ...`), by three settings the player keeps
// (`add_chat_hud_cvars`):
//   scr_chathud 0..2        0 off (the default); 1 each line in its own colour; 2 every line in a
//                           light green
//   scr_chathud_lines 1..32 how many lines stay (4 the default); a new line pushes the oldest off
//   scr_chathud_time        seconds a line stays: it holds for that time less one second, then
//                           fades over the last second; 0 (the default) never fades
// Only chat lines go there, in a demo as in a live game. A change takes the next frame.
//
// ge:summary The chat lines on screen: scr_chathud, scr_chathud_lines, scr_chathud_time
// ge:keywords chat chathud scr_chathud scr_chathud_lines scr_chathud_time chat-lines fade feed
// ge:skill ui console
// ge:test tests/hud_chat_hud_test.cpp
#pragma once

#include "console/console.hpp"
#include "ui/paint.hpp"

namespace ge::hud {

struct ChatHud {
  int mode = 0;       // scr_chathud
  int lines = 4;      // scr_chathud_lines
  double time_s = 0;  // scr_chathud_time
};

// The three settings over `h` (`h` must outlive `con`).
void add_chat_hud_cvars(console::Console& con, ChatHud& h);
// A line's opacity at `age_s` seconds old: 1 while it holds, then down to 0 over the last second
// of scr_chathud_time (over the whole of a time under a second); always 1 with no time.
float chat_hud_alpha(const ChatHud& h, double age_s);
// A line's colour: its own (`own`), or the light green of scr_chathud 2.
ui::Color chat_hud_colour(const ChatHud& h, ui::Color own);

}  // namespace ge::hud
