// THE BARS OF A CHOICE: the weapons of the group in hand down the right edge, and the held items in
// a row over the foot of the screen with the chosen one framed and named. Each stands for a while
// after a key for one of its kind, then fades. (`rtcw_hud_bars` in rtcw_hud.hpp.)
//
// ge:summary Return to Castle Wolfenstein's weapon bar and held items' bar on the HUD
// ge:keywords rtcw hud weapon-bar holdable-bar rtcw_hud_bars rtcw_held_picture no-ammo
// ge:skill ui shooter
// ge:test tests/rtcw_hud_bars_test.cpp
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_words.hpp"

namespace shooters_edge::hud {
namespace {

namespace gc = ge::classic;

constexpr int32_t kBarMs = 1400;

void draw_weapons(const RtcwHudInput& in, RtcwHudOps& out) {
  const float fresh = rtcw_hud_fresh(in.time, in.memory->bar_since, kBarMs);
  if (fresh <= 0) return;
  const RtcwTint tint{1, 1, 1, fresh};
  const size_t first = out.size();
  for (const RtcwBarIcon& icon : in.memory->bar) {
    std::string name(gc::rtcw_sp_items()[size_t(gc::rtcw_sp_find_weapon_item(icon.weapon))].icon);
    if (name.empty()) continue;
    if (icon.lit) name += "_select";
    put_picture(out, icon.at, name, tint);
    if (icon.crossed) put_picture(out, icon.at, "icons/noammo", tint);
  }
  for (size_t i = first; i < out.size(); ++i) out[i].side = RtcwHudOp::Side::right;
}

void draw_held_items(const RtcwHudInput& in, float fresh, RtcwHudOps& out) {
  // A row of squares on the middle of the field; the frame stands out round the chosen one.
  constexpr float kStep = 40, kIcon = 32, kFrame = 4, kTop = 370, kMiddle = 320, kLetter = 10;
  const gc::RtcwPlayerState& ps = *in.player;
  const RtcwTint tint{1, 1, 1, fresh};
  std::vector<std::pair<int32_t, int32_t>> carried;  // which, and its uses left
  for (int32_t held = gc::kRtcwHoldNone + 1; held < gc::kRtcwHoldCount; ++held) {
    const bool owned = (ps.stats[gc::kRtcwStatHoldable] >> held & 1) != 0;
    if (owned && ps.holdable[held] != 0) carried.emplace_back(held, ps.holdable[held]);
  }
  if (carried.empty()) return;
  RtcwRect at{kMiddle - float(carried.size()) * kStep / 2, kTop, kIcon, kIcon};
  for (const auto& [held, uses] : carried) {
    put_picture(out, at, rtcw_held_picture(held, uses), tint);
    if (uses > 1)
      put_letters(out, {at.x + 6, kTop + kStep, kRtcwBigLetter, kRtcwBigLetter},
                  std::to_string(uses), tint);
    if (held == in.memory->held)
      put_picture(out, {at.x - kFrame, kTop - kFrame, kStep, kStep}, "gfx/2d/select", tint);
    at.x += kStep;
  }
  const int32_t chosen = gc::rtcw_sp_find_holdable_item(in.memory->held);
  if (in.memory->held <= gc::kRtcwHoldNone || chosen <= 0) return;
  std::string name = in.words != nullptr ? rtcw_item_words(*in.words, chosen) : std::string();
  if (name.empty()) name = gc::rtcw_sp_items()[size_t(chosen)].pickup_name;
  const float wide = float(shown_letters(name)) * kLetter;
  put_letters(out, {kMiddle - wide / 2, kTop + 74, kLetter, kLetter}, std::move(name), tint);
}

}  // namespace

std::string rtcw_held_picture(int32_t held, int32_t uses) {
  if (held <= gc::kRtcwHoldNone || held >= gc::kRtcwHoldCount || uses <= 0) return {};
  std::string name(gc::rtcw_sp_items()[size_t(gc::rtcw_sp_find_holdable_item(held))].icon);
  // The bottle empties: its second picture with two glasses left, its third with one.
  if (held == gc::kRtcwHoldWine && uses < 3) name += std::to_string(4 - uses);
  return name;
}

bool rtcw_hud_choosing_held(const RtcwHudInput& in) {
  return rtcw_hud_fresh(in.time, in.memory->held_bar_since, kBarMs) > 0;
}

void rtcw_hud_bars(const RtcwHudInput& in, RtcwHudOps& out) {
  if (!in.over) draw_weapons(in, out);  // its own weapons, which no other bar names
  const float fresh = rtcw_hud_fresh(in.time, in.memory->held_bar_since, kBarMs);
  if (fresh > 0) draw_held_items(in, fresh, out);
}

}  // namespace shooters_edge::hud
