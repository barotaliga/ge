// The chat lines on screen: the settings, a line's fade and its colour.
//
// ge:summary The chat lines on screen: the three settings, the fade, the colour
// ge:keywords chat chathud scr_chathud chat_hud_alpha chat_hud_colour
// ge:skill ui console
// ge:test tests/hud_chat_hud_test.cpp
#include "hud/chat_hud.hpp"

#include <algorithm>

namespace ge::hud {

void add_chat_hud_cvars(console::Console& con, ChatHud& h) {
  console::Cvars& v = con.cvars();
  v.bind({.name = "scr_chathud",
          .fallback = "0",
          .flags = console::kArchive,
          .help = "Whether the last chat lines stay on screen.",
          .kind = console::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: off (the default); 1: each in its own colour; 2: all in a light green",
          .related = "scr_chathud_lines scr_chathud_time hud_element"},
         &h.mode);
  v.bind({.name = "scr_chathud_lines",
          .fallback = "4",
          .flags = console::kArchive,
          .help = "How many chat lines stay on screen.",
          .kind = console::CvarKind::integer,
          .min = 1,
          .max = 32,
          .values = "4: four (the default); 1..32: that many",
          .related = "scr_chathud"},
         &h.lines);
  v.bind({.name = "scr_chathud_time",
          .fallback = "0",
          .flags = console::kArchive,
          .help = "How long a chat line stays on screen, in seconds, fading over its last one.",
          .min = 0,
          .max = 3600,
          .values = "0: until newer lines push it off (the default); SECONDS: that long",
          .related = "scr_chathud"},
         &h.time_s);
}

float chat_hud_alpha(const ChatHud& h, double age_s) {
  if (h.time_s <= 0) return 1;
  const double fade = std::min(1.0, h.time_s);
  return static_cast<float>(std::clamp((h.time_s - age_s) / fade, 0.0, 1.0));
}

ui::Color chat_hud_colour(const ChatHud& h, ui::Color own) {
  return h.mode == 2 ? ui::Color{0.45f, 1.0f, 0.45f, own.a} : own;
}

}  // namespace ge::hud
