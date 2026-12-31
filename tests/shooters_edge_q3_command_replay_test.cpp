// Tests: a Quake III Arena player's recorded commands run again through the move
// (games/shooters_edge/games/q3/net/q3_command_replay.hpp). A run of commands moved through the
// move as the server moves them, kept as the commands track keeps them (each command's length since
// the one before, the view in degrees), comes back as the same commands, and run again from the
// first state lands on every state of the run to the bit; a frame the rules moved the player is
// told apart from one his commands moved him in.
//
// ge:summary Tests: Quake III Arena commands rebuilt off the track and replayed through the move
// ge:keywords test q3 commands-track replay-inputs keyframe move bit-exact moved-by-rules
// ge:skill replay shooter testing
#include <bit>
#include <cstdint>
#include <cstring>
#include <vector>

#include "check.hpp"
#include "replay/commands.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/games/q3/net/q3_command_replay.hpp"

namespace gc = ge::classic;
namespace rp = ge::replay;
namespace se = shooters_edge::net;

namespace {

// The command the n-th of a run is: forward and a side changing, a jump now and then, the view
// turning; the times step by 8 to 17 ms as a client's frames do.
gc::Q3Command scripted(int n, int32_t time) {
  gc::Q3Command c{};
  c.server_time = time;
  c.angles[0] = gc::q3_angle_to_short(float(n % 30) - 10.0f);
  c.angles[1] = gc::q3_angle_to_short(float(n * 3 % 360) - 180.0f);
  c.forward_move = 127;
  c.right_move = static_cast<int8_t>((n / 40) % 2 == 0 ? 127 : -127);
  c.up_move = static_cast<int8_t>(n % 50 < 3 ? 127 : 0);
  c.buttons = n % 70 < 10 ? gc::kQ3ButtonAttack : 0;
  c.weapon = 2;
  return c;
}

// The command as the server keeps it for a recording (q3_serve.cpp's `arrived`).
rp::PlayerCommand kept(const gc::Q3Command& c, int32_t before) {
  rp::PlayerCommand p;
  p.msec = uint32_t(c.server_time - before);
  p.buttons = uint32_t(c.buttons);
  for (int k = 0; k < 3; k++) p.view[k] = gc::q3_short_to_angle(int16_t(c.angles[k]));
  p.move[0] = c.forward_move;
  p.move[1] = c.right_move;
  p.move[2] = c.up_move;
  p.select = c.weapon;
  return p;
}

// Three floats the same to the bit.
bool same_bits(const float a[3], const float b[3]) {
  for (int k = 0; k < 3; k++)
    if (std::bit_cast<uint32_t>(a[k]) != std::bit_cast<uint32_t>(b[k])) return false;
  return true;
}

}  // namespace

TEST(a_kept_command_comes_back_as_sent) {
  for (int n = 0; n < 400; n++) {
    const gc::Q3Command c = scripted(n, 1000 + n * 11);
    const gc::Q3Command back = se::q3_command_of(kept(c, 0), c.server_time);
    CHECK(std::memcmp(&back, &c, sizeof c) == 0);
  }
}

TEST(a_run_replayed_from_its_first_state_lands_on_every_state) {
  const gc::Q3World world = gc::q3_flat_world();
  gc::Q3PlayerState served = gc::q3_spawn_state({0, 0, 40});
  se::Q3CommandReplay replay;
  replay.state = served;
  int32_t time = served.command_time;
  int jumps = 0;
  for (int n = 0; n < 600; n++) {
    const int32_t before = time;
    time += 8 + n % 10;
    const gc::Q3Command c = scripted(n, time);
    gc::Q3Move m;
    m.cmd = c;
    gc::q3_move(served, m, world);
    jumps += (served.move_flags & gc::kQ3MfJumpHeld) != 0 ? 1 : 0;
    se::q3_command_replay_run(replay, kept(c, before), time, world);
    CHECK_MSG(same_bits(served.origin, replay.state.origin) &&
                  same_bits(served.velocity, replay.state.velocity) &&
                  served.command_time == replay.state.command_time,
              "command " + std::to_string(n));
  }
  CHECK(replay.run == 600);
  CHECK(jumps > 0);
}

TEST(a_command_covering_no_time_is_passed_by) {
  const gc::Q3World world = gc::q3_flat_world();
  se::Q3CommandReplay replay;
  replay.state = gc::q3_spawn_state({0, 0, 40});
  rp::PlayerCommand c;
  c.msec = 0;
  se::q3_command_replay_run(replay, c, replay.state.command_time, world);
  CHECK(replay.idle == 1 && replay.run == 0);
}

TEST(the_rules_moving_a_player_are_told_apart) {
  gc::Q3PlayerState a = gc::q3_spawn_state({0, 0, 40});
  a.velocity[0] = 120;
  gc::Q3PlayerState b = a;
  CHECK(!se::q3_moved_by_rules(a, b));
  b.stats[gc::kQ3StatHealth] = a.stats[gc::kQ3StatHealth] - 1;  // the count down over the most
  CHECK(!se::q3_moved_by_rules(a, b));
  b = a;
  b.stats[gc::kQ3StatHealth] -= 7;  // a hit
  CHECK(se::q3_moved_by_rules(a, b));
  b = a;
  b.velocity[1] = 31.5f;  // a push after the last move
  CHECK(se::q3_moved_by_rules(a, b));
  b = a;
  b.move_flags |= gc::kQ3MfTimeKnockback;
  b.move_time = 50;
  CHECK(se::q3_moved_by_rules(a, b));
  b = a;
  b.entity_flags ^= gc::kQ3EfTeleportBit;
  CHECK(se::q3_moved_by_rules(a, b));
  b = a;
  b.move_type = gc::kQ3MoveDead;
  CHECK(se::q3_moved_by_rules(a, b));
}
