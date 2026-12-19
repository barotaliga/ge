// CHAT LINES AS THE PLAYER SEES THEM: any multiplayer game's chat line shaped before it is shown,
// by five settings the player keeps (`add_chat_shape`). Which lines are dropped altogether is the
// ignore lists' (chat_ignore.hpp, `msg_filter` among them); this is what a kept line looks like.
//
//   cl_chat_filter 0|1       a chat line cut at its first line break, and every character whose
//                            low seven bits are a control code (below 32, or 127) taken out; the
//                            coloured letters of the high half stay
//   cl_chat_notify 0|1       1 (the default): chat lines also in the notify lines at the top while
//                            the console is closed; 0: only in the scrollback and the chat lines
//   con_highlight 0..3       a line that names you (your name as it is set, letter for letter,
//                            anywhere from the line's third character, so your own line's
//                            opening name does not count): 1 flagged for the console to draw
//                            apart, 2 begun with con_highlight_mark, 3 both
//   con_highlight_mark TEXT  the words put before such a line, as written (no space added)
//   con_timestamps 0..2      chat lines begun with the local time: 1 the hour (padded with a space
//                            to two places), a colon and the minutes, then a space; 2 the seconds
//                            too while the game says no match runs (watching, or before it), else
//                            as 1
// The highlight reads every printed line; the rest only chat lines (a game's chat level). A
// change takes the next line. The order: the highlight's mark, the filter, then the time first.
//
// ge:summary Chat lines shaped for the player: cl_chat_filter, cl_chat_notify, con_highlight,
// ge:summary con_highlight_mark, con_timestamps
// ge:keywords chat chat-filter cl_chat_filter cl_chat_notify con_highlight con_highlight_mark
// ge:keywords con_timestamps timestamps highlight names-you notify control-codes shape_chat_line
// ge:skill console
// ge:test tests/console_chat_shape_test.cpp
#pragma once

#include <ctime>
#include <string>
#include <string_view>

#include "console/console.hpp"

namespace ge::console {

struct ChatShape {
  bool filter = false;  // cl_chat_filter
  bool notify = true;   // cl_chat_notify
  int highlight = 0;    // con_highlight: bit 1 flagged, bit 2 marked
  std::string mark;     // con_highlight_mark
  int stamps = 0;       // con_timestamps
};

// The settings over `s` (`s` must outlive `con`).
void add_chat_shape(Console& con, ChatShape& s);

// What one printed line's facts are.
struct ChatFacts {
  bool chat = false;             // a line at the game's chat level
  std::string_view name;         // the local player's name as set
  bool between_matches = false;  // watching, or no match runs yet: con_timestamps 2 adds seconds
};

// One line as it is shown.
struct ShapedLine {
  std::string text;
  bool notify = true;      // also in the notify lines (cl_chat_notify)
  bool names_you = false;  // flagged for the console to draw apart (con_highlight 1 or 3)
};

ShapedLine shape_chat_line(const ChatShape& s, std::string_view text, const ChatFacts& facts,
                           const std::tm& now);

// The pieces, for a test or a game that shows lines its own way.
std::string chat_filtered(std::string_view text);
bool names_player(std::string_view line, std::string_view name);
std::string chat_stamp(const std::tm& now, bool seconds);

}  // namespace ge::console
