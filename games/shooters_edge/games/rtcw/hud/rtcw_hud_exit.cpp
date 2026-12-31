// The board at a level's exit: rtcw_hud_exit.hpp.
//
// ge:summary Return to Castle Wolfenstein's exit board laid out: its panel, rows and last line
// ge:keywords rtcw hud exit-board mission-stats rtcw_hud_exit
// ge:skill ui shooter
// ge:test tests/rtcw_hud_exit_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_hud_exit.hpp"

#include <string>
#include <utility>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_words.hpp"

namespace shooters_edge::hud {

namespace {

using ge::classic::RtcwHint;

constexpr int32_t kRiseMs = 250;
// The panel stands in the middle of the field, its rows' boxes the same margin in from both sides.
constexpr float kPanelWide = 340, kMargin = 20;
constexpr RtcwRect kPanel{(640 - kPanelWide) / 2, 104, kPanelWide, 230};
constexpr float kEdge = 2, kTitleTall = 20;
constexpr float kPanelSolid = 0.6F, kPartSolid = kPanelSolid * kPanelSolid;
constexpr RtcwTint kEdgeTint{0.3F, 0.3F, 0.3F, kPartSolid}, kTitleTint{0, 0.3F, 0, kPartSolid},
    kRowTint{0.4F, 0.4F, 0.4F, kPartSolid};
constexpr RtcwTint kGold{158.0F / 255, 143.0F / 255, 0, 1}, kMissing{1, 0, 0, 1};
// A row's box, and where its words stand in it.
constexpr RtcwRect kRow{kPanel.x + kMargin, kPanel.y + 50, kPanelWide - 2 * kMargin, 20};
constexpr float kRowEvery = 28, kRowFoot = 14, kNameIn = 44, kValueIn = 178;
constexpr int32_t kBigFont = 2;
constexpr float kRowScale = 0.3F, kTitleScale = 0.313F, kLastScale = 0.225F;

struct Row {
  std::string_view name;
  std::string value;
  RtcwTint tint;
};

std::string two_digits(int32_t n) { return (n >= 0 && n < 10 ? "0" : "") + std::to_string(n); }
std::string share_of(const RtcwExitNumbers::Share& s) {
  return std::to_string(s.have) + "/" + std::to_string(s.all);
}

std::array<Row, 5> rows_of(const RtcwExitNumbers& n) {
  const bool all_treasure = n.treasure.have >= n.treasure.all && n.treasure.all != 0;
  const bool all_met = n.objectives.have >= n.objectives.all;
  return {{{"end_time",
            two_digits(n.clock[0]) + ":" + two_digits(n.clock[1]) + ":" + two_digits(n.clock[2]),
            kRtcwWhite},
           {"end_objectives", share_of(n.objectives), all_met ? kRtcwWhite : kMissing},
           {"end_secrets", share_of(n.secrets), kRtcwWhite},
           {"end_treasure", share_of(n.treasure), all_treasure ? kGold : kRtcwWhite},
           {"end_attempts", std::to_string(n.attempts), kRtcwWhite}}};
}

struct Board {
  const RtcwHudInput& in;
  RtcwHudOps& out;
  float solid = 0;

  void fill(const RtcwRect& at, const RtcwTint& tint) const {
    put_fill(out, at, faded(tint, solid));
  }
  void line(float x, float foot, float scale, const RtcwTint& tint, std::string text) const {
    RtcwHudOp& op = put(out, RtcwHudOp::Kind::line, {x, foot, 0, 0}, faded(tint, solid));
    op.text = std::move(text);
    op.font = kBigFont;
    op.scale = scale;
    op.shadow = 2;
  }
  std::string said(std::string_view name) const {
    return in.words != nullptr ? rtcw_words_for(*in.words, name) : std::string(name);
  }
};

}  // namespace

bool rtcw_exit_numbers(std::string_view text, RtcwExitNumbers& out) {
  RtcwExitNumbers n;
  int32_t* const places[] = {&n.clock[0],       &n.clock[1],     &n.clock[2],    &n.objectives.have,
                             &n.objectives.all, &n.secrets.have, &n.secrets.all, &n.treasure.have,
                             &n.treasure.all,   &n.attempts};
  for (int32_t* place : places) {
    const size_t comma = text.find(',');
    if (comma == std::string_view::npos) return false;
    text.remove_prefix(comma + 1);
    *place = ge::gen3::read_int(text.substr(0, text.find(',')));
  }
  out = n;
  return true;
}

void rtcw_hud_exit(const RtcwHudInput& in, RtcwHudOps& out) {
  const RtcwHudMemory& m = *in.memory;
  const bool open = m.hint == RtcwHint::kExit;
  if ((!open && m.hint != RtcwHint::kNoExit) || in.paused) return;
  float solid = rtcw_hud_fresh(in.time, m.hint_since, in.on.hint_fade_ms);
  RtcwExitNumbers numbers;
  if (solid <= 0 || !rtcw_exit_numbers(m.exit_numbers, numbers)) return;
  if (const int32_t gone = in.time - m.exit_since; gone >= 0 && gone < kRiseMs)
    solid = float(gone) / float(kRiseMs);
  const Board b{in, out, solid * in.on.alpha};

  b.fill(kPanel, {0, 0, 0, kPanelSolid});
  const float right = kPanel.x + kPanel.w, foot = kPanel.y + kPanel.h, wide = kPanel.w + 2 * kEdge;
  b.fill({kPanel.x - kEdge, kPanel.y, kEdge, kPanel.h}, kEdgeTint);
  b.fill({right, kPanel.y, kEdge, kPanel.h}, kEdgeTint);
  b.fill({kPanel.x - kEdge, kPanel.y - kEdge, wide, kEdge}, kEdgeTint);
  b.fill({kPanel.x - kEdge, foot, wide, kEdge}, kEdgeTint);
  const std::array<Row, 5> rows = rows_of(numbers);
  RtcwRect box = kRow;
  for (size_t i = 0; i < rows.size(); ++i, box.y += kRowEvery) b.fill(box, kRowTint);
  b.fill({kPanel.x, kPanel.y, kPanel.w, kTitleTall}, kTitleTint);

  b.line(kPanel.x + 120, kPanel.y + 16, kTitleScale, kRtcwWhite, b.said("end_title"));
  // The last line is fainter: the HUD's own alpha lies on it twice.
  b.line(kPanel.x + (open ? 100.0F : 110.0F), foot - 14, kLastScale, {1, 1, 1, in.on.alpha},
         b.said(open ? "end_exit" : "end_noexit"));
  box = kRow;
  for (const Row& row : rows) {
    b.line(box.x + kValueIn, box.y + kRowFoot, kRowScale, kRtcwWhite, row.value);
    b.line(box.x + kNameIn, box.y + kRowFoot, kRowScale, row.tint, b.said(row.name) + ":");
    box.y += kRowEvery;
  }
}

}  // namespace shooters_edge::hud
