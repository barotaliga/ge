// QUAKE'S OWN ORIGINAL MOVE HELD TO THE RECORDINGS: every scenario of
// tests/golden/shooter_framemove.txt replayed through the copy of the steps Quake keeps for itself
// (games/shooters_edge/games/q1/defs/q1_framemove.hpp), each step within the recordings' tolerance.
// So a change to the shooter kit's own steps that Quake must not feel leaves this test as it was,
// and a change to Quake's copy answers here.
//
// ge:summary Tests: Quake's own original move against every recorded step, and the seam naming it
// ge:keywords test q1-framemove q1_frame_steps q1_plays frame-steps recording tolerance own-copy
// ge:skill classic testing
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "check.hpp"
#include "shooter/frame_recording.hpp"
#include "shooters_edge/games/q1/defs/q1_framemove.hpp"

namespace sh = ge::shooter;

namespace {

std::string read_file(const char* path) {
  std::ifstream f(ge::test::root_path(path));
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

int thinks = 0;

void counted_think(sh::Server& sv, int e, const sh::FrameCommand& cmd,
                   const sh::FrameMoveSettings& set, double dt) {
  thinks++;
  ge::classic::q1_frame_steps()->think(sv, e, cmd, set, dt);
}

}  // namespace

TEST(a_server_names_quakes_moves_together) {
  sh::ServerSettings set;
  CHECK(set.frame_steps == nullptr && set.move.step == nullptr);
  ge::classic::q1_plays(set);
  CHECK(set.frame_steps == ge::classic::q1_frame_steps());
  CHECK(set.move.step == &ge::classic::q1_player_move);
}

TEST(quakes_own_original_move_keeps_every_recorded_step) {
  sh::Recording scenes;
  sh::FrameRecording rec;
  std::string error;
  CHECK_MSG(sh::parse_recording(read_file("tests/golden/shooter_recording.txt"), scenes, error),
            error);
  CHECK_MSG(sh::parse_frame_recording(read_file("tests/golden/shooter_framemove.txt"), rec, error),
            error);
  CHECK(rec.scenarios.size() == 35);
  sh::FrameSteps counted = *ge::classic::q1_frame_steps();
  counted.think = &counted_think;
  size_t lines = 0;
  int failed = 0;
  thinks = 0;
  for (const sh::FrameScenario& f : rec.scenarios) {
    const sh::FrameReplay r = sh::replay_frames(scenes, f, &counted);
    CHECK_MSG(r.error.empty(), r.error);
    lines += r.lines.size();
    if (r.failed == 0) continue;
    failed++;
    std::printf("%s: %d of %zu steps out of tolerance\n", f.name.c_str(), r.failed, r.lines.size());
  }
  CHECK(lines > 5000);
  CHECK_MSG(static_cast<size_t>(thinks) == lines, "the kit did not hand every step to the copy");
  CHECK_MSG(failed == 0,
            std::to_string(failed) +
                " scenarios leave the recordings' tolerance on Quake's own original move: read "
                "the step each names in games/shooters_edge/games/q1/defs/q1_framemove.cpp");
}
