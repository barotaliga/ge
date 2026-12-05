// ge:summary Quake III Arena's key numbers and their names: the table and both directions
// ge:keywords q3 keys key-name q3_key_name q3_key_number
// ge:skill classic input
// ge:test tests/classic_q3_keys_test.cpp
#include "shooters_edge/q3/defs/q3_keys.hpp"

#include <array>
#include <cstdio>

namespace ge::classic {

namespace {

// The named keys from 128, in number order; the joystick's and the extra buttons' are made.
constexpr std::array<std::string_view, 56> kNamed = {"COMMAND",   "CAPSLOCK",
                                                     "POWER",     "PAUSE",
                                                     "UPARROW",   "DOWNARROW",
                                                     "LEFTARROW", "RIGHTARROW",
                                                     "ALT",       "CTRL",
                                                     "SHIFT",     "INS",
                                                     "DEL",       "PGDN",
                                                     "PGUP",      "HOME",
                                                     "END",       "F1",
                                                     "F2",        "F3",
                                                     "F4",        "F5",
                                                     "F6",        "F7",
                                                     "F8",        "F9",
                                                     "F10",       "F11",
                                                     "F12",       "F13",
                                                     "F14",       "F15",
                                                     "KP_HOME",   "KP_UPARROW",
                                                     "KP_PGUP",   "KP_LEFTARROW",
                                                     "KP_5",      "KP_RIGHTARROW",
                                                     "KP_END",    "KP_DOWNARROW",
                                                     "KP_PGDN",   "KP_ENTER",
                                                     "KP_INS",    "KP_DEL",
                                                     "KP_SLASH",  "KP_MINUS",
                                                     "KP_PLUS",   "KP_NUMLOCK",
                                                     "KP_STAR",   "KP_EQUALS",
                                                     "MOUSE1",    "MOUSE2",
                                                     "MOUSE3",    "MOUSE4",
                                                     "MOUSE5",    "MWHEELDOWN"};
constexpr int32_t kFirstNamed = 128, kWheelUp = 184, kJoy1 = 185, kAux1 = 217;

bool same(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const auto lo = [](char c) {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    };
    if (lo(a[i]) != lo(b[i])) return false;
  }
  return true;
}

}  // namespace

std::string q3_key_name(int32_t key) {
  if (key < 0 || key > 255) return {};
  switch (key) {
    case kQ3KeyTab:
      return "TAB";
    case kQ3KeyEnter:
      return "ENTER";
    case kQ3KeyEscape:
      return "ESCAPE";
    case kQ3KeySpace:
      return "SPACE";
    case kQ3KeyBackspace:
      return "BACKSPACE";
    case ';':
      return "SEMICOLON";
    default:
      break;
  }
  if (key > 32 && key < 127) {
    const char c = static_cast<char>(key);
    return std::string(1, c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
  }
  if (key >= kFirstNamed && key < kFirstNamed + static_cast<int32_t>(kNamed.size()))
    return std::string(kNamed[static_cast<size_t>(key - kFirstNamed)]);
  if (key == kWheelUp) return "MWHEELUP";
  if (key >= kJoy1 && key < kAux1) return "JOY" + std::to_string(key - kJoy1 + 1);
  if (key >= kAux1 && key < kQ3KeyCount) return "AUX" + std::to_string(key - kAux1 + 1);
  char hex[8];
  std::snprintf(hex, sizeof hex, "0x%02x", key);
  return hex;
}

int32_t q3_key_number(std::string_view name) {
  if (name.size() == 1) {
    const char c = name[0];
    return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : static_cast<unsigned char>(c);
  }
  if (name.size() == 4 && name[0] == '0' && (name[1] == 'x' || name[1] == 'X')) {
    int32_t n = 0;
    for (size_t i = 2; i < 4; ++i) {
      const char c = name[i];
      const int d = c >= '0' && c <= '9'   ? c - '0'
                    : c >= 'a' && c <= 'f' ? c - 'a' + 10
                    : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                           : -1;
      if (d < 0) return -1;
      n = n * 16 + d;
    }
    return n;
  }
  for (int32_t key = 0; key < kQ3KeyCount; ++key)
    if (key > 32 && key < 127 && key != ';')
      continue;
    else if (same(q3_key_name(key), name))
      return key;
  return -1;
}

}  // namespace ge::classic
