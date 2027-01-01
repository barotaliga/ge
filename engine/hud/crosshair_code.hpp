// A CROSSHAIR AS A SHORT TEXT, to share in chat or on a page: `CH-` and four groups of five letters
// and digits. It carries everything that shapes one of the ten styles (`CrosshairLook`): the
// style, its colour as red, green and blue, its size, opacity, gap, thickness and outline, so the
// same code gives the same crosshair in every game. What is not in it: where the crosshair stands
// (`crosshair_x`, `crosshair_y`), and a mark or a picture of the game's own or the player's, which
// another game does not have: `crosshair_look` is false for those, with words for the player.
//
// THE TEXT is 100 bits, five a letter, the highest first: version 4, style 6, red, green and blue 8
// each, size 10 (hundredths), opacity 7 (hundredths), gap 9 (quarter pixels from `kGapLeast`),
// thickness 10 and outline 10 (hundredths), then a 20-bit check over the 80 before it. The letters
// are 0-9 and A-Z without I, L, O and U; reading takes either case, an O as 0, an I or L as 1, and
// passes over spaces and dashes, so a code read aloud or broken over a line still works.
//
// A WRONG CODE changes nothing and says why in plain words (`why`).
//
// ge:summary A crosshair as a short code to share: written, read back, worn, the console command
// ge:keywords crosshair crosshair_code crosshair-code share-code crosshair-look copy paste base32
// ge:keywords wear_crosshair read_crosshair_code
// ge:skill ui
// ge:test tests/hud_crosshair_code_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>

#include "console/console.hpp"
#include "hud/crosshair.hpp"

namespace ge::hud {

struct CrosshairLook {
  int32_t style = 1;  // 1..kCrosshairStyles
  std::array<uint8_t, 3> rgb = {255, 255, 255};
  double size = 1, alpha = 1;
  double gap = 0, thickness = 1, outline = 1;
  bool operator==(const CrosshairLook&) const = default;
};

// The look `s` has now, its colour worked out from `palette` and the game's shades. False, with the
// words for the player, when it is no style (the game's own mark, or a picture).
bool crosshair_look(const CrosshairSettings& s, std::span<const uint8_t> palette,
                    CrosshairLook* out, std::string* why);

// `look` as its code; each value is held to its setting's range and the code's steps.
std::string crosshair_code(const CrosshairLook& look);

// The look `text` carries. False, `*out` untouched and `*why` a sentence for the player, when it is
// not a code, has a letter wrong or missing, or is of a later version.
bool read_crosshair_code(std::string_view text, CrosshairLook* out, std::string* why);

// Puts `look` on through the settings themselves (archived like any change the player makes):
// shows a hidden crosshair, and takes off the player's picture and the game's own colouring
// (`s.plain_colour`), which would stand over it. False with `*why` when a setting is locked
// (classic mode holds the style): nothing is changed then.
bool wear_crosshair(console::Cvars& cvars, const CrosshairSettings& s, const CrosshairLook& look,
                    std::string* why);

// `crosshair_code`: alone it prints the player's crosshair as a code, and with one it puts that
// crosshair on. `palette` gives the loaded game's colours; `copy` (may be empty) puts a text on the
// system clipboard. `s` must outlive `con`.
void add_crosshair_code_command(console::Console& con, CrosshairSettings& s,
                                std::function<std::span<const uint8_t>()> palette,
                                std::function<bool(std::string_view)> copy);

}  // namespace ge::hud
