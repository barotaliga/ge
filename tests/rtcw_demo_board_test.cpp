// What a recording of Return to Castle Wolfenstein is listed with (rtcw_demo_board): the sides by
// their own names, the scores the server last told over those counted from the fight, what each
// side has won, the kind of match; and nothing but its mode for one of the campaign.
//
// ge:summary Tests a Wolfenstein recording's board: sides, told scores, rounds won, mode
// ge:keywords test rtcw demo-board rtcw_demo_board axis allies told-scores objective stopwatch
// ge:skill replay testing
#include <memory>
#include <string>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_board.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_sample_match.hpp"

namespace shooters_edge::client {
extern const ClientModule rtcw_client_module;
}

namespace {

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;

// Two players of a side and one watching, as the shared state names them, and one who is told of
// and gone.
struct Match {
  std::shared_ptr<cl::RtcwDemoView> view = std::make_shared<cl::RtcwDemoView>();
  cl::DemoState s;

  explicit Match(int32_t game) {
    view->release = ge::classic::RtcwRelease::kMulti;
    hud::RtcwMatchTexts texts;
    texts.game = game;
    view->match.texts = std::make_shared<const hud::RtcwMatchTexts>(texts);
    s.names[3] = "Hans", s.teams[3] = "red";
    s.names[7] = "Joe", s.teams[7] = "blue";
    s.names[9] = "Eve", s.spectator[9] = true;
  }

  cl::DemoBoard board() {
    s.module = &cl::rtcw_client_module;
    s.module_view = view;
    cl::DemoBoard b;
    for (const size_t slot : {3, 7, 9}) {
      shooters_edge::menu::ScoreRow r;
      r.name = s.names[slot], r.team = s.teams[slot], r.spectator = s.spectator[slot];
      r.score = 1;
      b.board.add(std::move(r), {});
    }
    cl::rtcw_client_module.demo_board(s, b);
    return b;
  }
};

}  // namespace

TEST(the_scores_told_stand_over_those_counted) {
  Match m(6);
  m.view->match.rows = {{.client = 7, .score = 34, .ping = 48, .minutes = 12},
                        {.client = 40, .score = 90, .ping = 5, .minutes = 1}};
  m.view->match.side_scores = {2, 1};
  const cl::DemoBoard b = m.board();
  CHECK(b.mode == "stopwatch" && b.board.teamplay);
  CHECK(b.board.rows.size() == 3);
  CHECK(b.board.rows[0].team == "Axis" && b.board.rows[0].score == 1);
  CHECK(b.board.rows[1].team == "Allies" && b.board.rows[1].score == 34);
  CHECK(b.board.rows[1].ping_ms == 48 && b.board.rows[1].minutes == 12);
  CHECK(b.board.rows[2].team.empty());
  CHECK(b.teams.size() == 2 && b.teams[0].name == "Axis" && b.teams[0].score == 2);
  CHECK(b.teams[1].name == "Allies" && b.teams[1].score == 1);
}

TEST(each_kind_of_match_has_its_word) {
  CHECK(Match(5).board().mode == "objective");
  CHECK(Match(7).board().mode == "checkpoint");
  CHECK(Match(8).board().mode == "hold");
}

TEST(the_campaign_is_listed_as_one_players) {
  Match m(2);
  m.view->release = ge::classic::RtcwRelease::kSingle;
  const cl::DemoBoard b = m.board();
  CHECK(b.mode == "single" && b.teams.empty() && !b.board.teamplay);
}

TEST(a_whole_recording_is_read_to_its_board) {
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::rtcw_sample_match(), d, error), error);
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  const cl::DemoBoard b = cl::board_now(d.state);
  CHECK(b.map == "sample" && b.mode == "objective");
  CHECK(b.board.rows.size() == 2 && b.teams.size() == 2);
}
