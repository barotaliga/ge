// Return to Castle Wolfenstein's scoreboard for the hub: rtcw_hub_board.hpp.
//
// ge:summary Return to Castle Wolfenstein's scoreboard for the hub: a record's rows turned to items
// ge:keywords rtcw hub scoreboard side-panel hub_board hudchars
// ge:skill net ui
// ge:test tests/rtcw_hub_board_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_hub_board.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/games/rtcw/hud/rtcw_match_board.hpp"

namespace shooters_edge::client {

namespace gn = ge::net;

namespace {

constexpr std::string_view kPanel = "panel", kLetters = "letters";
// The panel's material draws this picture.
constexpr HubBoardPicture kPictures[] = {
    {kPanel, "ui_mp/assets/limbo_player_background.tga"},
    {kLetters, "gfx/2d/hudchars.tga"},
};
constexpr uint32_t kWhite = 0xffffff;

int32_t side_of(std::string_view team) {
  return team == "axis" ? hud::kRtcwAxis : team == "allies" ? hud::kRtcwAllies : 0;
}

bool layout(const gn::Status& s, const HubBoardArt& /*art*/, ge::hub::BoardSheet& out) {
  std::vector<hud::RtcwScoreRow> rows;
  std::vector<hud::RtcwMatchPlayerText> players;
  hud::RtcwBoardAfar board;
  board.scored = board.sided = false;
  bool playing = false;
  for (const gn::StatusPlayer& p : s.players) {
    if ((p.flags & gn::kPlayerViewer) != 0) continue;
    const bool watches = (p.flags & gn::kPlayerSpectator) != 0;
    const int32_t side = watches ? hud::kRtcwWatchers : side_of(p.team);
    playing = playing || !watches;
    board.sided = board.sided || (!watches && side != 0);
    rows.push_back({.client = int32_t(players.size()), .score = p.score, .ping = p.ping_ms});
    players.push_back({.name = p.name, .side = side});
  }
  if (!playing) return false;
  std::ranges::stable_sort(rows, [](const auto& a, const auto& b) { return a.score > b.score; });
  // One still choosing his side among those who have one stands with the watchers.
  if (board.sided)
    for (hud::RtcwMatchPlayerText& p : players)
      if (p.side == 0) p.side = hud::kRtcwWatchers;
  for (const gn::StatusTeam& t : s.teams)
    if (const int32_t side = side_of(t.name); side != 0) {
      board.side_scores[size_t(side - 1)] = t.score;
      board.scored = true;
    }
  board.rows = rows;
  board.players = players;

  hud::RtcwHudOps ops;
  hud::rtcw_match_board_afar(board, ops);
  for (hud::RtcwHudOp& op : ops) {
    ge::hub::BoardItem i;
    i.x = op.at.x, i.y = op.at.y, i.w = op.at.w, i.h = op.at.h;
    if (op.kind == hud::RtcwHudOp::Kind::letters) {
      i.coloured = true;
      i.rgb = kWhite;
      i.text = std::move(op.text);
    } else {
      i.kind = ge::hub::BoardItem::Kind::picture;
      i.text = kPanel;
    }
    out.items.push_back(std::move(i));
  }
  cut_sheet(out, 4, 640);
  return true;
}

}  // namespace

const HubBoard kRtcwHubBoard{.layout = layout, .pictures = kPictures, .letters = kLetters};

}  // namespace shooters_edge::client
