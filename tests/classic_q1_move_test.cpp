// QUAKE'S OWN MOVE HELD TO THE RECORDINGS: every scenario of tests/golden/shooter_recording.txt
// replayed through the copy of the move Quake and QuakeWorld keep for themselves
// (games/shooters_edge/games/q1/defs/q1_move.hpp), named in each scenario's settings, each
// command's result within the recordings' tolerance. So a change to the shooter kit's own steps
// that these games must not feel leaves this test as it was, and a change to their copy answers
// here.
//
// ge:summary Tests: Quake's own player move against every recorded line, and the seam naming it
// ge:keywords test q1-move q1_player_move q1_plays recording tolerance move-step own-copy
// ge:skill classic testing
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/body_boxes.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/predict.hpp"
#include "shooter/recording.hpp"
#include "shooters_edge/games/q1/defs/q1_move.hpp"

namespace sh = ge::shooter;

namespace {

int calls = 0;

sh::MoveResult counted(sh::MoveState& s, const sh::MoveCmd& cmd, const sh::MoveSettings& set,
                       const sh::MoveWorld& world) {
  calls++;
  return ge::classic::q1_player_move(s, cmd, set, world);
}

sh::Brush slab(sh::Vec3f lo, sh::Vec3f hi) {
  sh::Brush b;
  b.planes = {{{1, 0, 0}, hi.x},   {{-1, 0, 0}, -lo.x}, {{0, 1, 0}, hi.y},
              {{0, -1, 0}, -lo.y}, {{0, 0, 1}, hi.z},   {{0, 0, -1}, -lo.z}};
  return b;
}

// A floor at z 0 and a low roof (a box solid, which takes any body's size) over x 200..400,
// its underside at z 45: a Quake III crouch (top 16 over the origin at 24) fits under it,
// standing (top 32) does not.
struct LowRoof {
  sh::HullData point, clip;
  sh::MoveWorld world;
  LowRoof() {
    const std::vector<sh::Brush> brushes = {slab({-2048, -1024, -64}, {2048, 1024, 0})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    sh::Solid& roof = world.solids[1];
    roof.kind = sh::SolidKind::box;
    roof.origin = {300, 0, 100};
    roof.mins = {-100, -1024, -55};
    roof.maxs = {100, 1024, 55};
    world.count = 2;
  }
};

// Quake's move under `body` (nullptr: Quake's own box): a player standing at x, facing +x.
struct Walker {
  sh::MoveSettings set;
  sh::MoveState s;
  explicit Walker(const sh::BodyBoxes* body, float x = 0) {
    ge::classic::q1_plays(set);
    set.body = body;
    s.origin = {x, 0, 24};
  }
  void step(const sh::MoveWorld& world, int forward, int up, int frames) {
    sh::MoveCmd cmd;
    cmd.msec = 13;
    cmd.forward = static_cast<int16_t>(forward);
    cmd.up = static_cast<int16_t>(up);
    for (int i = 0; i < frames; i++) sh::run_command(s, cmd, set, world);
  }
  float speed() const {
    return std::sqrt(s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y);
  }
};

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
                "each names in games/shooters_edge/games/q1/defs/q1_move.cpp");
}

TEST(quakes_own_box_never_crouches) {
  const LowRoof room;
  Walker w(nullptr, -800);
  w.step(room.world, 0, -400, 20);
  CHECK(!w.s.ducked);
  w.step(room.world, 400, 0, 80);
  CHECK(w.speed() > 300);
}

TEST(a_quake_ii_body_crouches_on_the_ground_and_walks_at_its_crouch_speed) {
  const LowRoof room;
  Walker w(&sh::kQ2Body, -800);
  w.step(room.world, 400, -400, 120);
  CHECK(w.s.ducked);
  CHECK_MSG(w.speed() <= 100.5f, std::to_string(w.speed()));
  CHECK(w.speed() > 90);
  w.step(room.world, 400, 0, 120);  // let go in the open: stands, runs again
  CHECK(!w.s.ducked);
  CHECK(w.speed() > 300);
}

TEST(a_quake_ii_body_does_not_crouch_in_the_air_but_quake_iii_does) {
  const LowRoof room;
  Walker q2(&sh::kQ2Body, -800), q3(&sh::kQ3Body, -800);
  q2.s.origin.z = q3.s.origin.z = 400;
  q2.step(room.world, 0, -400, 3);
  q3.step(room.world, 0, -400, 3);
  CHECK(q2.s.ground == -1 && q3.s.ground == -1);
  CHECK(!q2.s.ducked);
  CHECK(q3.s.ducked);
}

TEST(a_crouched_quake_iii_body_passes_under_a_low_roof_and_stands_beyond_it) {
  const LowRoof room;
  Walker w(&sh::kQ3Body, 150);
  w.step(room.world, 400, -400, 100);  // 0.25 x 320 = 80 units/s: under the roof by then
  CHECK(w.s.ducked);
  CHECK_MSG(w.s.origin.x > 210 && w.s.origin.x < 390, std::to_string(w.s.origin.x));
  w.step(room.world, 0, 0, 10);  // let go under the roof: no room to stand
  CHECK(w.s.ducked);
  w.step(room.world, 400, -400, 200);
  CHECK(w.s.origin.x > 420);
  w.step(room.world, 0, 0, 10);
  CHECK(!w.s.ducked);
}

TEST(a_prediction_from_under_the_low_roof_starts_crouched) {
  // The wire carries no crouch: a player the server holds crouched under the roof is predicted
  // from a state that says only where he is; his standing box does not fit there, so he starts
  // crouched and walks on under the roof, keys let go or not.
  const LowRoof room;
  Walker w(&sh::kQ3Body, 300);
  w.step(room.world, 0, -400, 5);
  CHECK(w.s.ducked);
  const sh::NetPlayer acked = sh::quantize_player(w.s);
  sh::MoveCmd cmds[30];
  for (sh::MoveCmd& c : cmds) {
    c.msec = 13;
    c.forward = 400;
  }
  const sh::MoveState ahead = sh::predict_player(acked, cmds, 30, w.set, room.world, nullptr);
  CHECK(ahead.ducked);
  CHECK_MSG(ahead.origin.x > 310, std::to_string(ahead.origin.x));
  // In the open the state starts standing, as before.
  Walker open(&sh::kQ3Body, -800);
  const sh::MoveState out =
      sh::predict_player(sh::quantize_player(open.s), cmds, 1, open.set, room.world, nullptr);
  CHECK(!out.ducked);
}

TEST(standing_a_quake_iii_body_stops_at_the_low_roof) {
  const LowRoof room;
  Walker w(&sh::kQ3Body, 0);
  w.step(room.world, 400, 0, 200);
  CHECK(!w.s.ducked);
  CHECK_MSG(w.s.origin.x < 200 - 14, std::to_string(w.s.origin.x));
}
