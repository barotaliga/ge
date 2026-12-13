// The console at the keyboard (console_keys.hpp).
//
// ge:summary Feeds a frame's key and text events to the console's binds and the view's input line
// ge:keywords ui console keyboard keys text edit-key bind modifier repeat utf-8 feed_console
// ge:skill ui console
// ge:test tests/ui_console_keys_test.cpp
#include "ui/console_keys.hpp"

#include <algorithm>
#include <string>
#include <string_view>

#include "console/binds.hpp"

namespace ge::ui {
namespace {

namespace con = ge::console;

constexpr uint16_t kGrave = 53;   // the key under the tilde
constexpr uint16_t kNonUs = 100;  // the ISO key, the key under Escape on some Macs (binds.cpp)
constexpr uint16_t kF1 = 58, kF12 = 69;        // the function keys run their binds over a menu
constexpr uint16_t kC = 6;                     // C: with Command or Ctrl, a copy
constexpr uint16_t kV = 25;                    // V: with Command or Ctrl, a paste
constexpr uint16_t kL = 15, kN = 17, kP = 19;  // with Ctrl: clear the screen, the history
constexpr uint16_t kInsert = 73, kHome = 74, kEnd = 77;
constexpr uint16_t kLeftGui = 227, kRightGui = 231;  // the Command keys

// The code point as UTF-8.
std::string utf8(uint32_t cp) {
  std::string s;
  if (cp < 0x80) {
    s += static_cast<char>(cp);
  } else if (cp < 0x800) {
    s += static_cast<char>(0xc0 | (cp >> 6));
    s += static_cast<char>(0x80 | (cp & 0x3f));
  } else if (cp < 0x10000) {
    s += static_cast<char>(0xe0 | (cp >> 12));
    s += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    s += static_cast<char>(0x80 | (cp & 0x3f));
  } else if (cp < 0x110000) {
    s += static_cast<char>(0xf0 | (cp >> 18));
    s += static_cast<char>(0x80 | ((cp >> 12) & 0x3f));
    s += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    s += static_cast<char>(0x80 | (cp & 0x3f));
  }
  return s;
}

// The key's bind name with the held modifiers before it (none before a modifier itself).
std::string spelled(std::string_view key, const ConsoleKeys& k) {
  if (key == "ctrl" || key == "alt" || key == "shift") return std::string(key);
  std::string s;
  if (k.ctrl) s += "ctrl+";
  if (k.alt) s += "alt+";
  if (k.shift) s += "shift+";
  return s + std::string(key);
}

}  // namespace

int64_t console_time(const input::Queue& queue, const input::Event& e, int64_t now_ns) {
  if (queue.read_ns == 0) return 0;
  const uint64_t age = queue.read_ns > e.t_ns ? queue.read_ns - e.t_ns : 0;
  return (now_ns != 0 ? now_ns : console::steady_now_ns()) - static_cast<int64_t>(age);
}

std::optional<con::EditKey> edit_key(uint16_t usage) {
  switch (usage) {
    case 40:  // enter
    case 88:  // kp_enter
      return con::EditKey::enter;
    case 41:
      return con::EditKey::escape;
    case 42:
      return con::EditKey::backspace;
    case 43:
      return con::EditKey::tab;
    case 73:
      return con::EditKey::insert;
    case 74:
      return con::EditKey::home;
    case 75:
      return con::EditKey::page_up;
    case 76:
      return con::EditKey::del;
    case 77:
      return con::EditKey::end;
    case 78:
      return con::EditKey::page_down;
    case 79:
      return con::EditKey::right;
    case 80:
      return con::EditKey::left;
    case 81:
      return con::EditKey::down;
    case 82:
      return con::EditKey::up;
    default:
      return std::nullopt;
  }
}

std::string paste_line(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (size_t i = 0; i < text.size(); ++i) {
    const char ch = text[i];
    if (ch == '\r' || ch == '\n') {
      if (ch == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;  // CR LF is one break
      if (!out.empty() && i + 1 < text.size()) out += "; ";
      continue;
    }
    if (ch == '\t')
      out += ' ';
    else if (static_cast<unsigned char>(ch) >= 0x20)
      out += ch;
  }
  return out;
}

void feed_console(con::Console& c, con::ConsoleView& view, const input::Queue& queue,
                  ConsoleKeys& keys) {
  keys.held = view.typing();
  const int64_t now_ns = console::steady_now_ns();  // one reading: the events' gaps kept exact
  bool toggled = false;    // the tilde went down this frame: its character types nothing
  bool chat_from = false;  // the chat line opened this frame: the key's own letter types nothing
  for (const input::Event& e : queue.events) {
    if (e.type == input::EventType::text) {
      const auto cp = static_cast<uint32_t>(e.v[0]);
      const bool own = cp == '`' || cp == '~' || cp == 0xa7 || cp == 0xbd || cp == '<' || cp == '>';
      // The chat line takes every letter but the one that opened it; the console every letter
      // but the tilde's own (§ ½ < > on the ISO key).
      const bool chat_takes = view.chatting() && !chat_from;
      const bool console_takes = view.open() && !view.chatting() && !(toggled && own);
      if (chat_takes || console_takes) view.type(utf8(cp));
      continue;
    }
    if (e.type == input::EventType::mouse_wheel) {
      // Over the open console the wheel scrolls its lines (Ctrl a page a notch) or, with Shift,
      // walks the history; a bind of the wheel runs only while it is up.
      if (view.open() && !view.chatting()) {
        keys.wheel += e.v[1];
        const int notches = static_cast<int>(keys.wheel);
        keys.wheel -= static_cast<float>(notches);
        for (int i = 0; i < (notches < 0 ? -notches : notches); ++i) {
          if (keys.shift)
            view.key(notches > 0 ? con::EditKey::history_back : con::EditKey::history_forward);
          else if (keys.ctrl)
            view.key(notches > 0 ? con::EditKey::page_up : con::EditKey::page_down);
          else
            view.wheel(notches > 0 ? 1 : -1);
        }
      }
      continue;
    }
    if (e.type != input::EventType::key) continue;
    const bool down = e.v[0] > 0.5f;
    const std::string_view key = con::usage_key(e.code);
    if (key == "ctrl") keys.ctrl = down;
    if (key == "alt") keys.alt = down;
    if (key == "shift") keys.shift = down;
    if (e.code == kLeftGui || e.code == kRightGui) keys.cmd = down;
    const bool typing = view.typing();
    if (typing && down) {
      // With Ctrl held the editing keys that mean more: the screen and the line cleared, the
      // history walked, the oldest and newest lines; Shift-Insert pastes. None presses a bind.
      std::optional<con::EditKey> held_edit;
      if (keys.ctrl && !keys.alt) {
        if (e.code == kL) held_edit = con::EditKey::clear_screen;
        if (e.code == kP) held_edit = con::EditKey::history_back;
        if (e.code == kN) held_edit = con::EditKey::history_forward;
        if (e.code == kHome) held_edit = con::EditKey::top;
        if (e.code == kEnd) held_edit = con::EditKey::bottom;
        if (e.code == kC && !view.has_selection()) held_edit = con::EditKey::clear_line;
      }
      if (held_edit) {
        view.key(*held_edit);
        continue;
      }
      if (e.code == kInsert && keys.shift && keys.paste) {
        view.type(paste_line(keys.paste()));
        continue;
      }
      if (const auto edit = edit_key(e.code)) view.key(*edit);
      // A paste: the clipboard typed at the cursor; the V presses no bind.
      if (e.code == kV && (keys.cmd || keys.ctrl) && keys.paste) {
        view.type(paste_line(keys.paste()));
        continue;
      }
      // A copy of the text the mouse selected; the C presses no bind.
      if (e.code == kC && (keys.cmd || keys.ctrl) && keys.copy && view.has_selection()) {
        keys.copy(view.selected_text());
        continue;
      }
    }
    if (key.empty() || (down && e.aux != 0)) continue;  // a repeat edits; it presses no bind
    if (down && (e.code == kGrave || e.code == kNonUs)) toggled = true;
    // A menu up has the keys: only the function keys and the console's key press a bind.
    const bool menu_lets = !keys.menu || typing || (e.code >= kF1 && e.code <= kF12) ||
                           e.code == kGrave || e.code == kNonUs;
    if (down && !menu_lets) continue;
    if (!typing && std::find(keys.taken.begin(), keys.taken.end(), e.code) != keys.taken.end())
      continue;  // the game's own this frame
    if (down) {
      // While the chat line has the keys the binds are the console's (the tilde alone), so a
      // letter typed presses nothing in the game.
      const bool was_chatting = view.chatting();
      c.key(spelled(key, keys), true, typing ? con::BindMode::console : con::BindMode::game,
            console_time(queue, e, now_ns));
      c.run();
      if (!was_chatting && view.chatting()) chat_from = true;
    } else {
      // The console keeps a held `+` bind by the name it went down with, whatever modifiers were
      // held then; a release under every spelling finds it (the others are not held: no-ops).
      for (int m = 0; m < 8; ++m) {
        ConsoleKeys held_as;  // the modifiers alone, set one by one (the hooks stay empty)
        held_as.ctrl = (m & 1) != 0;
        held_as.alt = (m & 2) != 0;
        held_as.shift = (m & 4) != 0;
        c.key(spelled(key, held_as), false, con::BindMode::game, console_time(queue, e, now_ns));
      }
    }
    c.run();  // a toggle takes effect before the next event
    keys.held = keys.held || view.typing();
  }
  c.run();
}

}  // namespace ge::ui
