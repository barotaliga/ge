// THE CONSOLE AT THE KEYBOARD: one frame of the input layer's events (input/state.hpp's Queue)
// fed to the console and its drop-down view, so any game's window drives the console the same
// way. Each key goes to the console's binds by its bind name (`console::usage_key`), held
// modifiers spelled before it (`ctrl+s`), in the `console` table while the view is down and the
// `game` table while it is up; the key under the tilde is bound to `toggleconsole` in both, so
// it opens and closes the view. While the view is down the input line also takes the edit keys
// (Enter, Backspace, Delete, the arrows, Home, End, Tab, Page Up and Down, Escape, Insert; with
// Ctrl: L, C, P, N, Home and End; a held key's repeats too), the wheel over the scrollback (Ctrl a
// page, Shift the history) and the text typed (the code points the platform's text input sends, as
// UTF-8; the tilde's own character is dropped on the frame it toggled).
//
// THE CHAT LINE (a `messagemode`, console/talk.hpp) takes the typed text and the edit keys the
// same way while it is open, the binds then read from the `console` table; the letter of the key
// that opened it types nothing on that frame.
//
// The game reads its own keys only when `ConsoleKeys::held` was false for the frame: a key
// pressed to type a command must not also steer. The window turns text input on while the view
// is down (platform/devices.hpp's `set_text_input`).
//
// A MENU UP (`ConsoleKeys::menu`, the window's to set): the menu has the keys, so only F1 to F12
// and the key under the tilde run their binds; every other key goes to the menu alone. A key let
// go always releases its bind, so a `+` bind held when the menu opened is not left down.
//
// ge:summary The console at the keyboard: keys to binds, edit keys and typed text to the view
// ge:keywords ui console keyboard keys text typing edit-key toggleconsole tilde bind modifier
// ge:keywords feed_console console-keys repeat utf-8 chat-line messagemode menu-keys function-keys
// ge:keywords wheel scroll overstrike ctrl-l ctrl-c ctrl-p ctrl-n shift-insert paste
// ge:skill ui console
// ge:test tests/ui_console_keys_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "console/view.hpp"
#include "input/state.hpp"

namespace ge::ui {

// The modifiers held, kept between frames, and whether the console held the keyboard this frame.
struct ConsoleKeys {
  bool ctrl = false, alt = false, shift = false;
  bool cmd = false;  // the Command (GUI) key: a Mac's paste is Command-V
  float wheel = 0;   // the wheel's motion not yet a whole notch (a touchpad sends parts of one)
  // The clipboard's text for a paste (Command-V or Ctrl-V while typing); null: no paste. The
  // platform's `clipboard_text` in a window, a fixed string in a test.
  std::function<std::string()> paste = {};
  // The selected scrollback text put on the clipboard (Command-C or Ctrl-C while the console has a
  // selection, ConsoleView::selected_text); null: no copy.
  std::function<void(const std::string&)> copy = {};
  bool held = false;  // the view was down at some point this frame: the game reads no keys
  bool menu = false;  // a menu has the keys: only F1..F12 (and the tilde's key) run their binds
  // Keys (HID usages) the game reads itself this frame: they press no bind (a lobby's F1 ready
  // and F4 warmup over a pack's `bind F4 menu_keys`).
  std::vector<uint16_t> taken = {};
};

// The input line's key for a keyboard key by its HID usage; none for a key it does not edit.
std::optional<console::EditKey> edit_key(uint16_t usage);

// Text pasted into the input line as one line: each line break a `;` (a pasted cfg runs line by
// line), other control characters dropped.
std::string paste_line(std::string_view text);

// THE EVENT'S OWN TIME on the console's clock (`console::steady_now_ns`), for `Console::key`'s
// `at_ns`: now less the event's age in its queue (`read_ns - t_ns`). 0 (the console's "now") when
// the queue does not say when it was read. A game that presses binds for other buttons (the
// mouse's) passes this too, so a tap shorter than a frame keeps its length. `now_ns` (default: the
// clock read here) is the console clock's reading at `read_ns`: pass one reading for a frame's
// events so the gaps between them are exactly the events' own.
int64_t console_time(const input::Queue& queue, const input::Event& e, int64_t now_ns = 0);

// Feed `queue`'s keyboard and text events, in order, to `c`'s binds and `view`'s input line, each
// key's edges at the key's own time (`console_time`).
void feed_console(console::Console& c, console::ConsoleView& view, const input::Queue& queue,
                  ConsoleKeys& keys);

}  // namespace ge::ui
