// Tests: the keyboard on a menu row that takes words (client/window/menu_typing.hpp): letters go
// into the row and move nothing, BACKSPACE and its repeats take letters off, a paste is one line.
//
// ge:summary Tests: letters, BACKSPACE and a paste typed into a menu's row of words
// ge:keywords test menu typing text row backspace paste type_in_row
// ge:skill ui testing
#include <string>

#include "check.hpp"
#include "input/names.hpp"
#include "shooters_edge/client/window/menu_typing.hpp"

namespace {

namespace in = ge::input;
using ge::ui::MenuInput;

in::Event letter(uint32_t cp) {
  in::Event e;
  e.type = in::EventType::text;
  e.v[0] = static_cast<float>(cp);
  return e;
}

TEST(letters_go_into_the_row_and_move_nothing) {
  in::Queue q;
  in::InputState held;
  q.events = {in::key_event(0, 1, 22, true), letter('s'), in::key_event(0, 1, in::key::space, true),
              letter(' '), letter(0xE5)};
  MenuInput mi{.down = true, .accept = true, .refresh = true, .letter = 'e'};
  shooters_edge::client::type_in_row(q, held, {}, mi);
  CHECK(mi.typed == "s \xC3\xA5");
  CHECK(!mi.down && !mi.accept && !mi.refresh && mi.letter == 0 && mi.erase == 0);
  // The arrows and ENTER still press.
  q.events = {in::key_event(0, 1, in::key::enter, true)};
  MenuInput enter{.up = true, .accept = true};
  shooters_edge::client::type_in_row(q, held, {}, enter);
  CHECK(enter.up && enter.accept && enter.typed.empty());
  // A held BACKSPACE goes on erasing by its repeats.
  q.events = {in::key_event(0, 1, in::key::backspace, true, true)};
  MenuInput back;
  shooters_edge::client::type_in_row(q, held, {}, back);
  CHECK(back.erase == 1);
  // Two presses in one slow frame take two off; past the letters of that frame, the row's own.
  const in::Event press = in::key_event(0, 1, in::key::backspace, true);
  q.events = {press, press};
  MenuInput two;
  shooters_edge::client::type_in_row(q, held, {}, two);
  CHECK(two.erase == 2);
  q.events = {letter('a'), press, press};
  MenuInput past;
  shooters_edge::client::type_in_row(q, held, {}, past);
  CHECK(past.erase == 1 && past.typed.empty());
  // After a letter of the same slow frame it takes that letter off.
  q.events = {letter('a'), letter(0xE5), in::key_event(0, 1, in::key::backspace, true)};
  MenuInput slow;
  shooters_edge::client::type_in_row(q, held, {}, slow);
  CHECK(slow.erase == 0 && slow.typed == "a");
}

TEST(letters_of_every_length_are_utf8) {
  in::Queue q;
  in::InputState held;
  q.events = {letter(0x7F),   letter(0x80),    letter(0x7FF),  letter(0x800),
              letter(0xFFFF), letter(0x10000), letter(0x1F600)};
  MenuInput mi;
  shooters_edge::client::type_in_row(q, held, {}, mi);
  CHECK(mi.typed == "\x7F\xC2\x80\xDF\xBF\xE0\xA0\x80\xEF\xBF\xBF\xF0\x90\x80\x80\xF0\x9F\x98\x80");
}

TEST(a_paste_is_one_line) {
  in::Queue q;
  in::InputState held;
  q.events = {in::key_event(0, 1, in::key::left_ctrl, true), in::key_event(0, 1, 25, true)};
  in::update(held, q);
  MenuInput mi;
  shooters_edge::client::type_in_row(q, held, [] { return std::string("10.0.0.2\n"); }, mi);
  CHECK_MSG(mi.typed == "10.0.0.2", mi.typed);
}

}  // namespace
