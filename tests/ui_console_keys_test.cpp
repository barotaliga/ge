// The console at the keyboard: the key under the tilde opens and closes the view, and only while
// it is down do typed text and the edit keys reach the input line; Enter runs what was typed; a
// held modifier is spelled before its key's bind; a held `+` bind is released whatever the
// modifiers do meanwhile; the game is told to read no keys while the view is down.
//
// ge:summary Tests the console's keyboard feed: the toggle, typed text, edit keys, binds, release
// ge:keywords test ui console keyboard keys text edit-key toggleconsole bind modifier usage_key
// ge:skill ui console testing
#include <string>

#include "check.hpp"
#include "console/binds.hpp"
#include "console/talk.hpp"
#include "console/view.hpp"
#include "input/event.hpp"
#include "ui/console_keys.hpp"

using namespace ge;

namespace {

constexpr uint16_t kT = 23, kW = 26, kEscape = 41;
constexpr uint16_t kGrave = 53, kNonUs = 100, kEnter = 40, kBackspace = 42, kS = 22, kCtrl = 224;

void key(input::Queue& q, uint16_t usage, bool down, bool repeat = false) {
  q.push(input::key_event(0, 1, usage, down, repeat));
}

void text(input::Queue& q, std::string_view s) {
  for (char ch : s) q.push({0, 1, input::EventType::text, 0, 0, {static_cast<float>(ch)}});
}

}  // namespace

TEST(bind_names_by_usage) {
  CHECK(console::usage_key(4) == "a" && console::usage_key(29) == "z");
  CHECK(console::usage_key(30) == "1" && console::usage_key(39) == "0");
  CHECK(console::usage_key(53) == "`" && console::usage_key(51) == "semicolon");
  CHECK(console::usage_key(75) == "pgup" && console::usage_key(99) == "kp_del");
  CHECK(console::usage_key(229) == "shift" && console::usage_key(224) == "ctrl");
  CHECK(console::usage_key(100) == "nonus");
  CHECK(console::usage_key(83) == "kp_numlock" && console::usage_key(103) == "kp_equals");
  CHECK(console::usage_key(227) == "command" && console::usage_key(231) == "command");
  CHECK(console::usage_key(50).empty() && console::usage_key(0).empty());
  // Every name it gives is one a bind takes.
  for (uint16_t u = 0; u < 256; ++u) {
    const std::string_view k = console::usage_key(u);
    if (!k.empty()) CHECK(console::known_key(k));
  }
}

TEST(the_tilde_opens_it_and_only_then_text_is_typed) {
  console::Console c;
  console::ConsoleView v(c);
  ui::ConsoleKeys keys;
  input::Queue q;
  text(q, "w");  // closed: the game's key, typed nowhere
  ui::feed_console(c, v, q, keys);
  CHECK(!v.open() && !keys.held && v.input().empty());

  q.clear();
  key(q, kGrave, true);
  text(q, "`");  // the toggle's own character
  key(q, kGrave, false);
  text(q, "/sv");
  ui::feed_console(c, v, q, keys);
  CHECK(v.open() && keys.held);
  CHECK(v.input() == "/sv");

  q.clear();
  key(q, kBackspace, true);
  key(q, kBackspace, true, true);  // a held key's repeat edits too
  ui::feed_console(c, v, q, keys);
  CHECK(v.input() == "/");

  q.clear();
  key(q, kGrave, true);
  ui::feed_console(c, v, q, keys);
  CHECK(!v.open() && keys.held);  // down for part of the frame: still the console's
  q.clear();
  ui::feed_console(c, v, q, keys);
  CHECK(!keys.held);
}

// A Mac that does not recognise its ISO keyboard reports § (under Escape) as the ISO key.
TEST(the_iso_key_opens_it_too_and_types_nothing) {
  console::Console c;
  console::ConsoleView v(c);
  ui::ConsoleKeys keys;
  input::Queue q;
  key(q, kNonUs, true);
  q.push({0, 1, input::EventType::text, 0, 0, {static_cast<float>(0xa7)}});  // §
  key(q, kNonUs, false);
  text(q, "map");
  ui::feed_console(c, v, q, keys);
  CHECK(v.open() && v.input() == "map");

  q.clear();
  key(q, kNonUs, true);
  ui::feed_console(c, v, q, keys);
  CHECK(!v.open());
}

TEST(enter_runs_the_line) {
  console::Console c;
  console::ConsoleView v(c);
  c.cvars().add({.name = "sv_deathmatch", .fallback = "0"});
  ui::ConsoleKeys keys;
  input::Queue q;
  key(q, kGrave, true);
  text(q, "/sv_deathmatch 2");
  key(q, kEnter, true);
  ui::feed_console(c, v, q, keys);
  CHECK(c.cvars().find("sv_deathmatch")->value == "2");
  CHECK(v.input().empty());
}

TEST(command_v_pastes_the_clipboard_as_one_line_and_presses_no_bind) {
  console::Console c;
  console::ConsoleView v(c);
  c.cvars().add({.name = "sv_deathmatch", .fallback = "0"});
  c.cvars().add({.name = "fraglimit", .fallback = "0"});
  c.binds().set(console::BindMode::game, "v", "+voice");
  ui::ConsoleKeys keys;
  keys.paste = [] { return std::string("/sv_deathmatch 3\r\nfraglimit 20\n"); };
  constexpr uint16_t kV = 25, kCommand = 227;
  input::Queue q;
  key(q, kGrave, true);
  key(q, kCommand, true);
  key(q, kV, true);
  key(q, kV, false);
  key(q, kCommand, false);
  ui::feed_console(c, v, q, keys);
  CHECK(v.input() == "/sv_deathmatch 3; fraglimit 20");
  input::Queue run;
  key(run, kEnter, true);
  ui::feed_console(c, v, run, keys);
  CHECK(c.cvars().find("sv_deathmatch")->value == "3");
  CHECK(c.cvars().find("fraglimit")->value == "20");
  CHECK(ui::paste_line("a\tb\x01"
                       "c") == "a bc");
}

TEST(a_modifier_is_spelled_before_its_key_and_a_held_bind_lets_go) {
  console::Console c;
  console::ConsoleView v(c);
  c.binds().set(console::BindMode::game, "ctrl+s", "+voice_prox");
  console::Button& talk = c.add_button("voice_prox", "talk to the players near you");
  ui::ConsoleKeys keys;
  input::Queue q;
  key(q, kCtrl, true);
  key(q, kS, true);
  ui::feed_console(c, v, q, keys);
  CHECK(talk.down());
  q.clear();
  key(q, kCtrl, false);  // ctrl let go first: the bind went down as ctrl+s
  key(q, kS, false);
  ui::feed_console(c, v, q, keys);
  CHECK(!talk.down());
}

// T opens the chat line (messagemode): its own letter types nothing, what follows is typed into
// the line, the game reads no keys meanwhile (W moves nothing), Enter says it, Escape drops it.
TEST(the_chat_line_takes_the_keys_while_open) {
  console::Console c;
  console::ConsoleView v(c);
  console::Talk talk;
  console::add_talk(c, v, talk);
  std::string said;
  v.set_chat([&](console::ChatTo, std::string_view, std::string_view t) {
    said = std::string(t);
    return true;
  });
  const console::Button& fwd = c.add_button("forward", "+forward");
  c.binds().set(console::BindMode::game, "w", "+forward");
  ui::ConsoleKeys keys;
  input::Queue q;
  key(q, kT, true);
  text(q, "t");  // the key's own letter, on the frame it opened the line
  key(q, kT, false);
  ui::feed_console(c, v, q, keys);
  CHECK(v.chatting() && v.chat_input().empty() && keys.held && !v.open());
  q.clear();
  key(q, kW, true);
  text(q, "we go");
  key(q, kW, false);
  ui::feed_console(c, v, q, keys);
  CHECK(v.chat_input() == "we go" && !fwd.down());
  q.clear();
  key(q, kEnter, true);
  ui::feed_console(c, v, q, keys);
  CHECK(!v.chatting() && said == "we go");
  q.clear();
  key(q, kT, true);
  key(q, kT, false);
  ui::feed_console(c, v, q, keys);
  q.clear();
  text(q, "never");
  key(q, kEscape, true);
  ui::feed_console(c, v, q, keys);
  CHECK(!v.chatting() && said == "we go");
}

// A menu up has the keys: W presses nothing, F1 still runs its bind, and a key held when the menu
// opened is let go under it.
TEST(a_menu_up_lets_only_the_function_keys_press_their_binds) {
  constexpr uint16_t kF1 = 58;
  console::Console c;
  console::ConsoleView v(c);
  c.binds().set(console::BindMode::game, "w", "+forward");
  c.binds().set(console::BindMode::game, "f1", "+help");
  console::Button& forward = c.add_button("forward", "move forward");
  console::Button& help = c.add_button("help", "the help");
  ui::ConsoleKeys keys;
  input::Queue q;
  key(q, kW, true);
  ui::feed_console(c, v, q, keys);
  CHECK(forward.down());
  keys.menu = true;
  q.clear();
  key(q, kW, false);  // let go under the menu: released
  ui::feed_console(c, v, q, keys);
  CHECK(!forward.down());
  q.clear();
  key(q, kW, true);  // pressed under the menu: the menu's alone
  key(q, kF1, true);
  ui::feed_console(c, v, q, keys);
  CHECK(!forward.down() && help.down());
  q.clear();
  key(q, kF1, false);
  ui::feed_console(c, v, q, keys);
  CHECK(!help.down());
}

TEST(ctrl_keys_clear_walk_the_history_and_jump_and_insert_types_over) {
  console::Console c;
  console::ConsoleView v(c);
  ui::ConsoleKeys keys;
  keys.paste = [] { return std::string("pasted"); };
  input::Queue q;
  constexpr uint16_t kL = 15, kC = 6, kP = 19, kN = 17, kInsert = 73, kHome = 74, kShift = 225;
  key(q, kGrave, true);
  key(q, kGrave, false);
  text(q, "/echo one");
  key(q, kEnter, true);
  text(q, "/echo two");
  key(q, kEnter, true);
  ui::feed_console(c, v, q, keys);
  CHECK(v.history().size() == 2 && !v.lines().empty());

  q.clear();  // Ctrl-P twice: the first line typed; Ctrl-N: the second
  key(q, kCtrl, true);
  key(q, kP, true);
  key(q, kP, true);
  ui::feed_console(c, v, q, keys);
  CHECK(v.input() == "/echo one");
  q.clear();
  key(q, kN, true);
  ui::feed_console(c, v, q, keys);
  CHECK(v.input() == "/echo two");

  q.clear();  // Ctrl-C empties the line (nothing is selected); Ctrl-L the scrollback
  key(q, kC, true);
  key(q, kL, true);
  key(q, kCtrl, false);
  ui::feed_console(c, v, q, keys);
  CHECK(v.input().empty() && v.lines().empty());

  q.clear();  // Insert: typing over; Home then "x" replaces the first letter
  text(q, "abc");
  key(q, kInsert, true);
  key(q, kHome, true);
  text(q, "x");
  ui::feed_console(c, v, q, keys);
  CHECK(v.overstrike() && v.input() == "xbc");

  q.clear();              // Shift-Insert pastes, at the cursor, typing over
  key(q, kInsert, true);  // back to inserting
  key(q, kShift, true);
  key(q, kInsert, true);
  key(q, kShift, false);
  ui::feed_console(c, v, q, keys);
  CHECK(!v.overstrike() && v.input() == "xpastedbc");
}

TEST(the_wheel_scrolls_the_open_console_and_ctrl_home_and_end_jump) {
  console::Console c;
  console::ConsoleView v(c);
  for (int i = 0; i < 40; ++i) c.print("line " + std::to_string(i));
  ui::ConsoleKeys keys;
  input::Queue q;
  const auto wheel = [&](float y) {
    q.push({0, 1, input::EventType::mouse_wheel, 0, 0, {0.0f, y}});
  };
  wheel(1);  // closed: nothing scrolls
  ui::feed_console(c, v, q, keys);
  CHECK(v.scroll() == 0);
  q.clear();
  key(q, kGrave, true);
  key(q, kGrave, false);
  wheel(1);
  wheel(0.5f);  // half a notch: held until the other half
  ui::feed_console(c, v, q, keys);
  CHECK(v.scroll() == 3);
  q.clear();
  wheel(0.5f);
  ui::feed_console(c, v, q, keys);
  CHECK(v.scroll() == 6);
  q.clear();
  constexpr uint16_t kHome = 74, kEnd = 77;
  key(q, kCtrl, true);
  wheel(1);  // with Ctrl: a page
  ui::feed_console(c, v, q, keys);
  CHECK(v.scroll() == 14);
  q.clear();
  key(q, kHome, true);
  ui::feed_console(c, v, q, keys);
  CHECK(v.scroll() == static_cast<int>(v.lines().size()) - 1);
  q.clear();
  key(q, kEnd, true);
  key(q, kCtrl, false);
  ui::feed_console(c, v, q, keys);
  CHECK(v.scroll() == 0);
}

TEST(a_tap_shorter_than_a_frame_keeps_its_length) {
  console::Console c;
  console::ConsoleView v(c);
  ui::ConsoleKeys keys;
  c.add_button("attack", "fire");
  c.execute("bind w +attack");
  input::Queue q;
  // Down at 1.000 ms and up at 1.002 ms on the backend's clock, read at 9 ms: both edges in one
  // frame, 2 µs apart, put on the console's clock by their ages.
  q.push(input::key_event(1'000'000, 1, kW, true));
  q.push(input::key_event(1'002'000, 1, kW, false));
  q.read_ns = 9'000'000;
  const int64_t before = console::steady_now_ns();
  ui::feed_console(c, v, q, keys);
  const console::Button* b = c.button("attack");
  CHECK(b != nullptr);
  if (b == nullptr) return;
  CHECK(!b->down());
  CHECK(b->down_at_ns <= before - 8'000'000 + 1'000'000);  // put 8 ms back, not at the frame
  CHECK(b->held_ns == 2'000);
  // A queue that does not say when it was read gives "now".
  CHECK(ui::console_time(input::Queue{}, input::key_event(5, 1, kW, true)) == 0);
}
