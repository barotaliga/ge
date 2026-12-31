// QUAKE'S OWN ENTITY PHYSICS HELD TO THE RECORDINGS: every flight of
// tests/golden/shooter_toss_recording.txt replayed through the copy of the physics Quake keeps for
// itself (games/shooters_edge/games/q1/defs/q1_physics.hpp), each frame within the recordings'
// tolerance, and the kit's frame handing its calls to the set a server names. So a change to the
// shooter kit's own physics that Quake must not feel leaves this test as it was.
//
// ge:summary Tests: Quake's own entity physics against every recorded flight, and the seam
// ge:keywords test q1-physics q1_physics physics-steps toss recording tolerance own-copy
// ge:skill classic testing
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "check.hpp"
#include "shooter/toss_recording.hpp"
#include "shooters_edge/games/q1/defs/q1_framemove.hpp"

namespace sh = ge::shooter;

namespace {

int tosses = 0;

void counted_toss(sh::Server& sv, int e, double dt, sh::HullTrace* last) {
  tosses++;
  ge::classic::q1_physics()->physics_toss(sv, e, dt, last);
}

}  // namespace

TEST(a_quake_server_names_its_physics_with_its_moves) {
  sh::ServerSettings set;
  CHECK(set.physics == nullptr);
  ge::classic::q1_plays(set);
  CHECK(set.physics == ge::classic::q1_physics());
  const sh::PhysicsSteps& p = *set.physics;
  CHECK(p.run_think && p.run_entity && p.physics_toss && p.physics_step && p.fly_move);
  CHECK(p.push_entity && p.check_water_transition && p.bound_velocity && p.run_new_missile);
  CHECK(p.physics_frame && p.physics_pusher && p.push_move);
}

TEST(quakes_own_physics_keeps_every_recorded_flight) {
  std::ifstream file(ge::test::root_path("tests/golden/shooter_toss_recording.txt"));
  std::stringstream text;
  text << file.rdbuf();
  sh::TossRecording rec;
  std::string error;
  CHECK_MSG(sh::parse_toss_recording(text.str(), rec, error), error);
  sh::PhysicsSteps counted = *ge::classic::q1_physics();
  counted.physics_toss = &counted_toss;
  size_t frames = 0;
  int failed = 0;
  tosses = 0;
  for (const sh::TossFlight& f : rec.flights) {
    const sh::TossReplay r = sh::replay_toss(rec, f, &counted);
    frames += r.frames.size();
    if (r.failed == 0) continue;
    failed++;
    std::printf("%s: %d of %zu frames out of tolerance\n", f.name.c_str(), r.failed,
                r.frames.size());
  }
  CHECK(frames > 0);
  CHECK_MSG(tosses > 0 && static_cast<size_t>(tosses) >= frames,
            "the kit did not hand every flight's frames to the copy");
  CHECK_MSG(failed == 0,
            std::to_string(failed) +
                " flights leave the recordings' tolerance on Quake's own physics: read the toss "
                "in games/shooters_edge/games/q1/defs/q1_physics.cpp");
}
