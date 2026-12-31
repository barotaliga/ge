// Tests: Return to Castle Wolfenstein's scripted moves
// (games/shooters_edge/games/rtcw/server/rtcw_script_mover.hpp). A gotomarker's path for a mover
// and for any other entity, the ramps, the turn to the target's angles, the rounding to the
// server's frame without `wait`, and the arrival.
//
// ge:summary Tests of Return to Castle Wolfenstein's scripted moves: paths, rounding, arrival
// ge:keywords rtcw gotomarker mover-path turntotarget rounding arrival
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_entity.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace cl = ge::classic;

// One start: the way to go (from the origin), the speed, the command's flags and kind of entity,
// and what the path must hold.
struct StartCase {
  float to_x;
  float speed;
  int32_t kind;      // the place's path
  int32_t duration;  // ms
  float delta_x;     // units a second
  uint16_t flags;
  bool mover;
  bool beside;
};

constexpr uint16_t kWait = sv::kRtcwCommandWait;
constexpr uint16_t kAccel = sv::kRtcwCommandAccel;

const StartCase kStarts[] = {
    // a mover: distance * 1000 / speed, the rate that covers it
    {100, 50, cl::kRtcwTrLinearStop, 2000, 50, kWait, true, false},
    // no speed: 100
    {100, 0, cl::kRtcwTrLinearStop, 1000, 100, kWait, true, false},
    // accel: the time of half the speed, the rate kept
    {100, 50, cl::kRtcwTrAccelerate, 4000, 50, kWait | kAccel, true, false},
    // any other entity: speed along the way, and no ramp
    {200, 100, cl::kRtcwTrLinearStop, 2000, 100, kWait | kAccel, false, false},
    // without wait, 1330 ms rounds up to 1350 and the rate slows to match
    {133, 100, cl::kRtcwTrLinearStop, 1350, 98.5185242f, 0, false, true},
};

}  // namespace

TEST(starts) {
  const float origin[3] = {0, 0, 0};
  const float angles[3] = {0, 0, 0};
  for (const StartCase& c : kStarts) {
    const float target[3] = {c.to_x, 0, 0};
    sv::RtcwGotoFrom from;
    from.origin = origin;
    from.angles = angles;
    from.target_origin = target;
    from.target_angles = angles;
    from.speed = c.speed;
    from.flags = c.flags;
    from.mover = c.mover;
    const sv::RtcwGoto g = sv::rtcw_goto_start(from, 500);
    CHECK(g.pos.kind == c.kind);
    CHECK(g.pos.time == 500);
    CHECK(g.pos.duration == c.duration);
    CHECK(g.pos.delta[0] > c.delta_x - 0.001f && g.pos.delta[0] < c.delta_x + 0.001f);
    CHECK(g.beside == c.beside);
    CHECK(!g.turns);
  }
}

// turntotarget: the angles turn the short way round over the move's time.
TEST(turn_to_target) {
  const float origin[3] = {0, 0, 0};
  const float target[3] = {0, 100, 0};
  const float angles[3] = {0, 170, 0};
  const float target_angles[3] = {0, -170, 0};
  sv::RtcwGotoFrom from;
  from.origin = origin;
  from.angles = angles;
  from.target_origin = target;
  from.target_angles = target_angles;
  from.speed = 100;
  from.flags = sv::kRtcwCommandTurn | sv::kRtcwCommandWait;
  from.mover = true;
  const sv::RtcwGoto g = sv::rtcw_goto_start(from, 0);
  CHECK(g.turns);
  CHECK(g.apos.duration == 1000);
  CHECK(g.apos.base[1] == 170.0f);
  CHECK(g.apos.delta[1] == 20.0f);
}

// Arrival: before the time runs out the paths are read; then both rest at their ends.
TEST(arrive) {
  cl::RtcwTrajectory pos;
  pos.kind = cl::kRtcwTrLinearStop;
  pos.time = 0;
  pos.duration = 1000;
  pos.delta[0] = 100;
  cl::RtcwTrajectory apos = pos;
  apos.delta[0] = 0;
  apos.delta[1] = 90;
  float origin[3], angles[3];
  CHECK(!sv::rtcw_goto_arrive(pos, apos, 500, origin, angles));
  CHECK(origin[0] == 50.0f && angles[1] == 45.0f);
  CHECK(sv::rtcw_goto_arrive(pos, apos, 1050, origin, angles));
  CHECK(origin[0] == 100.0f && angles[1] == 90.0f);
  CHECK(pos.kind == cl::kRtcwTrStationary && pos.base[0] == 100.0f && pos.time == 1050);
  CHECK(apos.kind == cl::kRtcwTrStationary && apos.base[1] == 90.0f);
}
