// Chat lines shaped for the player: the five settings, the filter, the name test, the stamp.
//
// ge:summary Chat lines shaped: the settings, the control-code filter, the name test, the stamp
// ge:keywords chat cl_chat_filter cl_chat_notify con_highlight con_timestamps shape_chat_line
// ge:skill console
// ge:test tests/console_chat_shape_test.cpp
#include "console/chat_shape.hpp"

#include <cstdio>

namespace ge::console {

void add_chat_shape(Console& con, ChatShape& s) {
  Cvars& v = con.cvars();
  v.bind({.name = "cl_chat_filter",
          .fallback = "0",
          .flags = kArchive,
          .help = "Whether a chat line is cut at its first line break and cleaned of letters that "
                  "do not print.",
          .kind = CvarKind::boolean,
          .values = "0: shown as sent (the default); 1: cut and cleaned",
          .related = "cl_chat_notify msg_filter"},
         &s.filter);
  v.bind({.name = "cl_chat_notify",
          .fallback = "1",
          .flags = kArchive,
          .help = "Whether chat lines also show in the messages at the top of the screen.",
          .kind = CvarKind::boolean,
          .values = "1: they do (the default); 0: only the console and the chat lines on screen "
                    "have them",
          .related = "cl_chat_filter con_notify"},
         &s.notify);
  v.bind({.name = "con_highlight",
          .fallback = "0",
          .flags = kArchive,
          .help = "Whether a line that names you stands out.",
          .kind = CvarKind::integer,
          .min = 0,
          .max = 3,
          .values = "0: not marked (the default); 1: drawn apart; 2: begun with "
                    "con_highlight_mark; 3: both",
          .related = "con_highlight_mark name"},
         &s.highlight);
  v.bind({.name = "con_highlight_mark",
          .fallback = "",
          .flags = kArchive,
          .help = "The words a line that names you begins with (con_highlight 2 or 3).",
          .kind = CvarKind::text,
          .values = "TEXT: the words, as written; \"\": none (the default)",
          .related = "con_highlight"},
         &s.mark);
  v.bind({.name = "con_timestamps",
          .fallback = "0",
          .flags = kArchive,
          .help = "Whether each chat line begins with the time it came.",
          .kind = CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: no time (the default); 1: hours and minutes; 2: seconds too while you "
                    "watch or before the match",
          .related = "con_clock"},
         &s.stamps);
}

std::string chat_filtered(std::string_view text) {
  const std::string_view first = text.substr(0, text.find('\n'));
  std::string out;
  out.reserve(first.size());
  for (const char ch : first) {
    const unsigned low = static_cast<unsigned char>(ch) & 0x7fu;
    if (low >= 32 && low != 127) out.push_back(ch);
  }
  return out;
}

bool names_player(std::string_view line, std::string_view name) {
  return !name.empty() && line.size() > 2 && line.substr(2).find(name) != std::string_view::npos;
}

std::string chat_stamp(const std::tm& now, bool seconds) {
  char buf[16];
  if (seconds)
    std::snprintf(buf, sizeof buf, "%2d:%02d:%02d ", now.tm_hour, now.tm_min, now.tm_sec);
  else
    std::snprintf(buf, sizeof buf, "%2d:%02d ", now.tm_hour, now.tm_min);
  return buf;
}

ShapedLine shape_chat_line(const ChatShape& s, std::string_view text, const ChatFacts& facts,
                           const std::tm& now) {
  ShapedLine out;
  const bool named = s.highlight != 0 && names_player(text, facts.name);
  out.names_you = named && (s.highlight & 1) != 0;
  out.text = named && (s.highlight & 2) != 0 ? s.mark + std::string(text) : std::string(text);
  if (!facts.chat) return out;
  if (s.filter) out.text = chat_filtered(out.text);
  if (s.stamps > 0) out.text = chat_stamp(now, s.stamps == 2 && facts.between_matches) + out.text;
  out.notify = s.notify;
  return out;
}

}  // namespace ge::console
