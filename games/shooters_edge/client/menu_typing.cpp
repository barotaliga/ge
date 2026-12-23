// A menu row of words at the keyboard (menu_typing.hpp).
//
// ge:summary The keyboard on a menu row that takes words: letters typed, BACKSPACE, paste
// ge:keywords menu typing text row backspace paste clipboard utf-8 letters type_in_row
// ge:skill ui input
// ge:test tests/shooters_edge_menu_typing_test.cpp
#include "shooters_edge/client/menu_typing.hpp"

#include <cstdint>

#include "input/names.hpp"

namespace shooters_edge::client {
namespace {

namespace key = ge::input::key;

// USB keyboard usages of the letters a menu reads as presses, V for a paste, and the Command keys.
constexpr uint16_t kA = 4, kD = 7, kS = 22, kV = 25, kW = 26;
constexpr uint16_t kLeftCommand = 227, kRightCtrl = 228, kRightCommand = 231;

void append(std::string& out, uint32_t cp) {
  if (cp < 0x80) {
    out += static_cast<char>(cp);
  } else if (cp < 0x800) {
    out += static_cast<char>(0xC0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xE0 | (cp >> 12));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (cp >> 18));
    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  }
}

void drop_last(std::string& out) {
  while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80) out.pop_back();
  if (!out.empty()) out.pop_back();
}

}  // namespace

void type_in_row(const ge::input::Queue& queue, const ge::input::InputState& held,
                 const std::function<std::string()>& paste, ge::ui::MenuInput& mi) {
  const auto down = [&held](uint16_t usage) { return ge::input::key_held(held, usage); };
  const bool command =
      down(key::left_ctrl) || down(kRightCtrl) || down(kLeftCommand) || down(kRightCommand);
  mi.letter = 0;
  mi.refresh = false;
  for (const ge::input::Event& e : queue.events) {
    if (e.type == ge::input::EventType::text) {
      append(mi.typed, static_cast<uint32_t>(e.v[0]));
      continue;
    }
    if (e.type != ge::input::EventType::key || e.v[0] == 0) continue;
    if (e.code == key::backspace) {
      if (mi.typed.empty())
        mi.erase = true;
      else  // a letter typed in this same frame, taken off again
        drop_last(mi.typed);
    }
    if (e.code == kW) mi.up = false;
    if (e.code == kS) mi.down = false;
    if (e.code == kA) mi.left = false;
    if (e.code == kD) mi.right = false;
    if (e.code == key::space) mi.accept = false;
    if (e.code == kV && command && e.aux == 0 && paste)
      for (char c : paste())
        if (static_cast<unsigned char>(c) >= 0x20) mi.typed += c;  // one line, no control codes
  }
}

}  // namespace shooters_edge::client
