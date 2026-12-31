// QUAKE III ARENA'S BOARD FOR A RECORDING'S LISTING (client/demos/demo_board.hpp's `demo_board`):
// the scores the server last sent (they come when a player asks for them and when the level ends),
// the two teams' own and the game's mode. Before any came, the player's own score and the two best
// it states every frame are all there is, and those the shared state has.
//
// ge:summary Quake III Arena's scores, team scores and mode for a recording's listing
// ge:keywords q3 demo-board scores red blue game-type tournament capture-the-flag listing
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_board_test.cpp
#include <string>

#include "shooters_edge/client/demos/demo_board.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

const char* mode_word(int type) {
  switch (type) {
    case ge::classic::kQ3GameTournament:
      return "1on1";
    case ge::classic::kQ3GameSinglePlayer:
      return "single";
    case ge::classic::kQ3GameCaptureTheFlag:
      return "ctf";
    case ge::classic::kQ3GameOneFlag:
      return "1fctf";
    case ge::classic::kQ3GameObelisk:
      return "overload";
    case ge::classic::kQ3GameHarvester:
      return "harvester";
    default:
      return "";  // told by the sides
  }
}

}  // namespace

void q3_demo_board(const DemoState& s, DemoBoard& b) {
  const auto* view = dynamic_cast<const Q3DemoView*>(s.module_view.get());
  if (view == nullptr) return;
  b.mode = mode_word(view->game_type);
  b.board.teamplay = view->game_type >= ge::classic::kQ3GameTeam;
  for (const Q3ScoreLine& line : view->scores) {
    if (line.client < 0 || line.client >= static_cast<int>(s.names.size())) continue;
    for (menu::ScoreRow& r : b.board.rows) {
      if (r.name != s.names[static_cast<size_t>(line.client)]) continue;
      r.score = line.score;
      r.ping_ms = line.ping;
      r.minutes = line.minutes;
    }
  }
  // The list comes when the scores are asked for; the player seen always has his own.
  const int seen = view->player.client;
  if (seen >= 0 && seen < static_cast<int>(s.names.size()))
    for (menu::ScoreRow& r : b.board.rows)
      if (!r.spectator && r.name == s.names[static_cast<size_t>(seen)])
        r.score = view->player.persistant[ge::classic::kQ3PersScore];
  if (!b.board.teamplay) return;
  // A flag game's two scores are stated as they change; `red_score` came with the last list.
  const auto stated = [](int32_t now, int32_t listed) { return now > -9999 ? now : listed; };
  b.teams = {{"red", stated(view->leader, view->red_score)},
             {"blue", stated(view->runner_up, view->blue_score)}};
}

// Its power for a recording's moments (`demo_power`): the seen player's own, else the glow a
// figure in sight carries.
const char* q3_demo_power(const DemoState& s, int slot) {
  const auto* view = dynamic_cast<const Q3DemoView*>(s.module_view.get());
  if (view == nullptr) return nullptr;
  constexpr int kQuad = ge::classic::kQ3PowerQuad;
  if (view->player.client == slot) return view->player.powerups[kQuad] != 0 ? "quad" : nullptr;
  for (const Q3SceneFigure& f : view->scene.figures)
    if (f.client == slot && (f.powers & (1 << kQuad)) != 0) return "quad";
  return nullptr;
}

}  // namespace shooters_edge::client
