// engine/console/chat_shape: a chat line cut and cleaned by cl_chat_filter, kept out of the notify
// lines by cl_chat_notify 0, flagged and marked when it names the player (from its third
// character, letter for letter), and stamped with the local time by con_timestamps, seconds only
// between matches; a line that is not chat is only ever highlighted.
//
// ge:summary Tests chat lines shaped: filter, notify, highlight and its mark, time stamps
// ge:keywords test chat cl_chat_filter cl_chat_notify con_highlight con_timestamps
// ge:skill console testing
#include <ctime>
#include <string>

#include "check.hpp"
#include "console/chat_shape.hpp"
#include "console/console.hpp"

namespace con = ge::console;

namespace {

std::tm at(int h, int m, int s) {
  std::tm t{};
  t.tm_hour = h;
  t.tm_min = m;
  t.tm_sec = s;
  return t;
}

}  // namespace

TEST(the_filter_cuts_at_the_first_break_and_drops_control_codes_but_not_coloured_letters) {
  CHECK(con::chat_filtered("anna: hi\nthere") == "anna: hi");
  CHECK(con::chat_filtered(std::string("a\x01"
                                       "b\x7f"
                                       "c\x81"
                                       "d\xe1",
                                       8)) == "abcd\xe1");
}

TEST(a_line_names_the_player_from_its_third_character_letter_for_letter) {
  CHECK(con::names_player("bob: hi anna", "anna"));
  CHECK(!con::names_player("anna: hi bob", "anna"));
  CHECK(!con::names_player("bob: hi ANNA", "anna"));
  CHECK(!con::names_player("bob: hi", ""));
}

TEST(the_stamp_pads_the_hour_and_adds_seconds_when_asked) {
  CHECK(con::chat_stamp(at(9, 4, 7), false) == " 9:04 ");
  CHECK(con::chat_stamp(at(21, 30, 5), true) == "21:30:05 ");
}

TEST(the_settings_shape_a_chat_line_and_leave_other_lines_but_the_highlight) {
  con::Console c;
  con::ChatShape s;
  con::add_chat_shape(c, s);
  const std::tm now = at(9, 4, 7);
  const con::ChatFacts chat{.chat = true, .name = "anna"};
  CHECK(con::shape_chat_line(s, "bob: hi anna\nx", chat, now).text == "bob: hi anna\nx");
  c.execute(
      "cl_chat_filter 1; con_timestamps 1; con_highlight 3; con_highlight_mark \">> \"; "
      "cl_chat_notify 0");
  const con::ShapedLine l = con::shape_chat_line(s, "bob: hi anna\nx", chat, now);
  CHECK(l.text == " 9:04 >> bob: hi anna");
  CHECK(l.names_you && !l.notify);
  c.execute("con_timestamps 2");
  CHECK(con::shape_chat_line(s, "bob: hi", chat, now).text == " 9:04 bob: hi");
  con::ChatFacts watching = chat;
  watching.between_matches = true;
  CHECK(con::shape_chat_line(s, "bob: hi", watching, now).text == " 9:04:07 bob: hi");
  const con::ChatFacts other{.chat = false, .name = "anna"};
  const con::ShapedLine o = con::shape_chat_line(s, "anna joined, anna\n", other, now);
  CHECK(o.text == ">> anna joined, anna\n" && o.notify);
}
