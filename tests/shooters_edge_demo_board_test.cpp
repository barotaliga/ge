// What a recording is of, for the DEMOS page's list
// (games/shooters_edge/client/demos/demo_board.hpp): each game's own sample recording read to its
// board, and the day out of a match mod's line and a name.
//
// ge:summary Tests: a recording's final board, mode and length in each game, and its day
// ge:keywords test demo-board read_demo_board matchdate demo_day_name demo_day_line final-score
// ge:skill shooter replay testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/demo_name.hpp"
#include "shooters_edge/client/demos/demo_board.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;

namespace {

cl::DemoBoard board_of(std::vector<uint8_t> bytes) {
  cl::Demo d;
  cl::DemoBoard b;
  std::string error;
  CHECK_MSG(cl::open_demo(std::move(bytes), d, error), error);
  CHECK(cl::read_demo_board(d, b));
  return b;
}

// The clock on the wall `t` was read from, as if it were UTC.
int64_t wall(std::optional<int64_t> t) { return t ? *t + ge::replay::local_utc_offset(*t) : 0; }

}  // namespace

TEST(demo_board_holds_a_match_as_it_ended) {
  const cl::MatchScript m = cl::highlight_match();
  const cl::DemoBoard b = board_of(cl::write_multiview_match(m));
  CHECK(!b.map.empty());
  CHECK(b.recorder.empty());  // a server's recording has nobody's eyes
  CHECK(b.length_s > 0);
  // The last frame's scores, as playing it to the end shows them.
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_multiview_match(m), d, error));
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  int found = 0;
  for (size_t i = 0; i < d.state.names.size(); i++)
    for (const auto& r : b.board.rows)
      if (!r.name.empty() && r.name == d.state.names[i]) {
        found++;
        CHECK_MSG(r.score == d.state.frags[i], r.name);
      }
  CHECK_MSG(found == 4, std::to_string(found));
}

TEST(demo_board_reads_every_games_own_recording) {
  for (const cl::ClientModule* m : cl::client_modules()) {
    if (m->sample_recording == nullptr) continue;
    const cl::DemoBoard b = board_of(m->sample_recording());
    const std::string id(m->id);
    CHECK_MSG(b.game == id, id + " read as '" + b.game + "'");
    CHECK_MSG(!b.map.empty() && b.length_s > 0, id);
    CHECK_MSG(b.board.rows.size() >= 2, id + ": " + std::to_string(b.board.rows.size()) + " rows");
    CHECK_MSG(!b.mode.empty(), id + " names no mode");
    CHECK_MSG(std::ranges::is_sorted(b.teams, std::ranges::greater{}, &cl::DemoTeamScore::score),
              id);
  }
}

TEST(demo_board_day_comes_from_the_matchs_line_or_the_name) {
  constexpr int64_t kNight = 1218500478;   // 2008-08-12 00:21:18
  constexpr int64_t kSunday = 1203888647;  // 2008-02-24 21:30:47
  CHECK(wall(cl::demo_day_line("matchdate: 2008-08-12 00:21:18 EEST\n")) == kNight);
  CHECK(wall(cl::demo_day_line("matchdate: Sun Feb 24, 21:30:47 2008\n")) == kSunday);
  CHECK(!cl::demo_day_line("the match begins\n"));
  CHECK(wall(cl::demo_day_name("20080812-002118_duel_dm6.ged")) == kNight);
  CHECK(wall(cl::demo_day_name("4on4_sa_vs_koff[dm2]240208-2130.mvd")) == kSunday - 47);
  CHECK(wall(cl::demo_day_name("2008-08-12_a_vs_b_dm6.qwd")) == kNight - 1278 + int64_t{12} * 3600);
  CHECK(!cl::demo_day_name("duel_a_vs_b[dm6]99_tmp458.mvd"));
  CHECK(!cl::demo_day_name("2008-13-41_a.qwd"));
}
