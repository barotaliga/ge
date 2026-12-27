// RETURN TO CASTLE WOLFENSTEIN'S BOARD FOR A RECORDING'S LISTING (client/demo_board.hpp's
// `demo_board`): the scores the server last sent (they come when the player asks for them and when
// a round ends), what each side has won, and the kind of match. The sides go by their own names. A
// recording of the campaign has nobody to name: it is listed by its map.
//
// ge:summary Return to Castle Wolfenstein's scores, sides and mode for a recording's listing
// ge:keywords rtcw demo-board rtcw_demo_board scores axis allies objective stopwatch checkpoint
// ge:keywords listing demo-browser
// ge:skill shooter replay
// ge:test tests/rtcw_demo_board_test.cpp
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

#include "shooters_edge/client/demo_board.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

void rtcw_demo_board(const DemoState& s, DemoBoard& b);

namespace {

constexpr const char* kSideNames[] = {"Axis", "Allies"};

const char* mode_word(int32_t type) {
  switch (type) {
    case ge::classic::kRtcwGameStopwatch:
      return "stopwatch";
    case ge::classic::kRtcwGameCheckpoint:
      return "checkpoint";
    case ge::classic::kRtcwGameCaptureHold:
      return "hold";
    default:
      return "objective";
  }
}

const hud::RtcwScoreRow* told_of(const hud::RtcwMatchTold& m, const DemoState& s,
                                 const std::string& name) {
  const auto at = std::ranges::find_if(m.rows, [&](const hud::RtcwScoreRow& r) {
    const auto slot = static_cast<size_t>(r.client);
    return slot < s.names.size() && s.names[slot] == name;
  });
  return at == m.rows.end() ? nullptr : &*at;
}

}  // namespace

void rtcw_demo_board(const DemoState& s, DemoBoard& b) {
  const RtcwDemoView* view = rtcw_demo_view(s);
  if (view == nullptr) return;
  if (view->release != ge::classic::RtcwRelease::kMulti) {
    b.mode = "single";
    return;
  }
  const hud::RtcwMatchTold& m = view->match;
  if (m.texts == nullptr) return;
  b.mode = mode_word(m.texts->game);
  b.board.teamplay = true;
  for (menu::ScoreRow& r : b.board.rows) {
    if (!r.spectator && !r.team.empty()) r.team = kSideNames[r.team == "blue" ? 1 : 0];
    const hud::RtcwScoreRow* told = told_of(m, s, r.name);
    if (told == nullptr) continue;
    r.score = told->score;
    r.ping_ms = told->ping;
    r.minutes = told->minutes;
  }
  for (size_t side = 0; side < m.side_scores.size(); ++side)
    b.teams.push_back({kSideNames[side], m.side_scores[side]});
}

}  // namespace shooters_edge::client
