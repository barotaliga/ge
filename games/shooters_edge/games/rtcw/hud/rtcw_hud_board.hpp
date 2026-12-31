// The few shapes Return to Castle Wolfenstein's HUD is written with: rtcw_hud.hpp.
//
// ge:summary Writing pictures, fills, bars and text onto Return to Castle Wolfenstein's HUD list
// ge:keywords rtcw hud board fill picture bar letters line
// ge:skill ui shooter
// ge:test tests/rtcw_hud_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace shooters_edge::hud {

inline constexpr RtcwTint kRtcwWhite{};
inline constexpr RtcwTint kRtcwBlack{0, 0, 0, 1};
inline constexpr float kRtcwBigLetter = 16;

inline RtcwTint faded(RtcwTint t, float by) {
  t.a *= by;
  return t;
}
inline RtcwTint between(const RtcwTint& a, const RtcwTint& b, float at) {
  const auto mix = [at](float from, float to) { return from + (to - from) * at; };
  return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a)};
}

inline RtcwHudOp& put(RtcwHudOps& out, RtcwHudOp::Kind kind, const RtcwRect& at,
                      const RtcwTint& tint) {
  RtcwHudOp& op = out.emplace_back();
  op.kind = kind;
  op.at = at;
  op.tint = tint;
  return op;
}
inline void put_fill(RtcwHudOps& out, const RtcwRect& at, const RtcwTint& tint) {
  put(out, RtcwHudOp::Kind::fill, at, tint);
}
inline void put_picture(RtcwHudOps& out, const RtcwRect& at, std::string_view name,
                        const RtcwTint& tint = kRtcwWhite) {
  if (!name.empty()) put(out, RtcwHudOp::Kind::picture, at, tint).name = name;
}
// A line of the console's letters with their black copy two units under them.
inline void put_letters(RtcwHudOps& out, const RtcwRect& cell, std::string text,
                        const RtcwTint& tint) {
  RtcwHudOp& op = put(out, RtcwHudOp::Kind::letters, cell, tint);
  op.text = std::move(text);
  op.shadow = 2;
}

// The outline of `r`, one unit thick.
inline void put_outline(RtcwHudOps& out, const RtcwRect& r, const RtcwTint& tint) {
  put_fill(out, {r.x, r.y, r.w, 1}, tint);
  put_fill(out, {r.x, r.y + r.h - 1, r.w, 1}, tint);
  put_fill(out, {r.x, r.y, 1, r.h}, tint);
  put_fill(out, {r.x + r.w - 1, r.y, 1, r.h}, tint);
}

// How many letters a line shows: a caret and the character after it are a colour, not letters.
inline int shown_letters(std::string_view text) {
  int n = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^') {
      ++i;
    } else {
      ++n;
    }
  }
  return n;
}

}  // namespace shooters_edge::hud
