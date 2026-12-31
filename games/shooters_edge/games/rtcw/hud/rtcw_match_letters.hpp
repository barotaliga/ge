// The letters a multiplayer match's HUD and scoreboard are written in: the packs' own sheet, in
// four sizes, with or without a black copy two units under them.
//
// ge:summary Writing text in the multiplayer HUD's letters onto Return to Castle Wolfenstein's list
// ge:keywords rtcw multiplayer hud letters hudchars letter-size shadow plain-colour
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"

namespace shooters_edge::hud {

struct RtcwLetter {
  float w = 8, h = 16;
  uint8_t shadow = 0;
};
inline constexpr RtcwLetter kRtcwSmall{8, 16, 0}, kRtcwSmallShaded{8, 16, 2}, kRtcwTiny{8, 8, 0},
    kRtcwTinyShaded{8, 8, 2}, kRtcwBigShaded{16, 16, 2};

inline void put_text(RtcwHudOps& out, float x, float y, const RtcwLetter& letter, std::string text,
                     const RtcwTint& tint) {
  RtcwHudOp& op = put(out, RtcwHudOp::Kind::letters, {x, y, letter.w, letter.h}, tint);
  op.name = "gfx/2d/hudchars";
  op.text = std::move(text);
  op.shadow = letter.shadow;
}
inline void put_centred(RtcwHudOps& out, float middle, float y, const RtcwLetter& letter,
                        std::string text, const RtcwTint& tint) {
  const float w = float(shown_letters(text)) * letter.w;
  put_text(out, middle - w / 2, y, letter, std::move(text), tint);
}

// `text` without its colours, cut after `most` letters.
inline std::string plain(std::string_view text, size_t most = std::string::npos) {
  std::string out;
  for (size_t i = 0; i < text.size() && out.size() < most; ++i) {
    if (text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^')
      ++i;
    else
      out += text[i];
  }
  return out;
}

inline constexpr std::string_view kRtcwSideFlags[] = {"ui_mp/assets/ger_flag",
                                                      "ui_mp/assets/usa_flag"};

}  // namespace shooters_edge::hud
