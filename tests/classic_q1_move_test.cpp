// QUAKE'S OWN MOVE HELD TO THE RECORDINGS: every scenario of tests/golden/shooter_recording.txt
// replayed through the copy of the move Quake and QuakeWorld keep for themselves
// (games/shooters_edge/q1/defs/q1_move.hpp), named in each scenario's settings, each command's
// result within the recordings' tolerance. So a change to the shooter kit's own steps that these
// games must not feel leaves this test as it was, and a change to their copy answers here.
//
// ge:summary Tests: Quake's own player move against every recorded line, and the seam naming it
// ge:keywords test q1-move q1_player_move q1_plays recording tolerance move-step own-copy
// ge:skill classic testing
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "check.hpp"
#include "shooter/recording.hpp"
#include "shooters_edge/q1/defs/q1_move.hpp"

namespace sh = ge::shooter;

namespace {

int calls = 0;

sh::MoveResult counted(sh::MoveState& s, const sh::MoveCmd& cmd, const sh::MoveSettings& set,
                       const sh::MoveWorld& world) {
  calls++;
  return ge::classic::q1_player_move(s, cmd, set, world);
}

}  // namespace

TEST(the_kit_hands_a_command_to_the_move_the_settings_name) {
  sh::MoveSettings set;
  CHECK(set.step == nullptr);
  ge::classic::q1_plays(set);
  CHECK(set.step == &ge::classic::q1_player_move);
  set.step = &counted;
  sh::MoveState s;
  s.type = sh::MoveType::spectator;
  sh::MoveCmd cmd;
  cmd.msec = 120;  // split in four by run_command: each piece goes to the named move
  cmd.forward = 400;
  const sh::MoveWorld world{};
  calls = 0;
  sh::run_command(s, cmd, set, world);
  CHECK(calls == 4);
  CHECK(s.velocity.x != 0);
}

TEST(quakes_own_move_keeps_every_recorded_line) {
  std::ifstream f(ge::test::root_path("tests/golden/shooter_recording.txt"));
  std::stringstream text;
  text << f.rdbuf();
  sh::Recording rec;
  std::string error;
  CHECK_MSG(sh::parse_recording(text.str(), rec, error), error);
  int lines = 0, failed = 0;
  for (sh::RecordedScenario& sc : rec.scenarios) {
    ge::classic::q1_plays(sc.settings);
    const sh::ReplayResult r = sh::replay(rec, sc);
    lines += static_cast<int>(r.lines.size());
    if (r.failed == 0) continue;
    failed++;
    std::printf("%s: %d of %zu lines out of tolerance\n", sc.name.c_str(), r.failed,
                r.lines.size());
  }
  CHECK(lines == 4033);
  CHECK_MSG(failed == 0,
            std::to_string(failed) +
                " scenarios leave the recordings' tolerance on Quake's own move: read the step "
                "each names in games/shooters_edge/q1/defs/q1_move.cpp");
}
