// A Quake III Arena player's recorded commands run again through the move (q3_command_replay.hpp).
//
// ge:summary Recorded Quake III Arena commands made back into the game's and run through the move
// ge:keywords q3 commands-track replay-inputs keyframe rebuild clock-window
// ge:skill replay shooter
#include "shooters_edge/games/q3/net/q3_command_replay.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;

namespace {

constexpr int32_t kBehindMs = 1000, kAheadMs = 200, kLongestMs = 200;

}  // namespace

gc::Q3Command q3_command_of(const ge::replay::PlayerCommand& c, int32_t server_time) {
  gc::Q3Command out{};
  out.server_time = server_time;
  // Each angle is a turn's exactly; rounded, so a float a hair under the turn is never cut down.
  for (int k = 0; k < 3; k++)
    out.angles[k] = static_cast<int32_t>(std::lround(double(c.view[k]) * 65536.0 / 360.0)) & 65535;
  out.buttons = static_cast<int32_t>(c.buttons);
  out.weapon = static_cast<uint8_t>(c.select);
  out.forward_move = static_cast<int8_t>(c.move[0]);
  out.right_move = static_cast<int8_t>(c.move[1]);
  out.up_move = static_cast<int8_t>(c.move[2]);
  return out;
}

void q3_command_replay_run(Q3CommandReplay& r, const ge::replay::PlayerCommand& c, int32_t now_ms,
                           const gc::Q3World& world) {
  if (r.sent_time == 0) r.sent_time = r.state.command_time;
  r.sent_time += static_cast<int32_t>(c.msec);
  gc::Q3Move m;
  m.cmd = q3_command_of(c, std::clamp(r.sent_time, now_ms - kBehindMs, now_ms + kAheadMs));
  // A command covering no time is not run; one covering more is cut to the longest a server runs.
  if (std::min(m.cmd.server_time - r.state.command_time, kLongestMs) < 1) {
    r.idle++;
    return;
  }
  m.feel = r.feel;
  m.no_footsteps = r.no_footsteps;
  m.trace_mask = r.state.move_type == gc::kQ3MoveDead ? gc::kQ3MaskPlayerSolid & ~gc::kQ3Body
                                                      : gc::kQ3MaskPlayerSolid;
  gc::q3_move(r.state, m, world);
  r.mins = m.mins;
  r.maxs = m.maxs;
  r.run++;
}

void q3_match_replay_start(Q3MatchReplay& m, const bool* present, const gc::Q3PlayerState* states,
                           int count) {
  for (int n = 0; n < count && n < gc::kQ3MaxClients; n++) {
    m.in[size_t(n)] = present[n];
    m.players[size_t(n)] = {};
    if (present[n]) m.players[size_t(n)].state = states[n];
  }
}

void q3_match_replay_run(Q3MatchReplay& m, const ge::replay::PlayerCommand& c, int32_t now_ms) {
  if (c.player >= m.in.size() || !m.in[c.player]) return;
  // The others as the server has them: a living player's box where his last move left him.
  m.solids.solids.clear();
  for (size_t n = 0; n < m.in.size(); n++) {
    const Q3CommandReplay& other = m.players[n];
    const gc::Q3PlayerState& ps = other.state;
    if (!m.in[n] || n == c.player || ps.move_type == gc::kQ3MoveDead ||
        ps.move_type == gc::kQ3MoveSpectator || ps.move_type == gc::kQ3MoveNoclip)
      continue;
    Q3Solid s;
    s.number = int32_t(n);
    s.origin = gc::q3_vec(ps.origin);
    s.mins = other.mins;
    s.maxs = other.maxs;
    m.solids.solids.push_back(s);
  }
  q3_command_replay_run(m.players[c.player], c, now_ms, m.solids.world());
}

bool q3_moved_by_rules(const gc::Q3PlayerState& before, const gc::Q3PlayerState& after) {
  // A hit's push marks the move at once (its clock set anew, never run up by the move); the damage
  // is told at the rules' next frame.
  const bool pushed =
      (after.move_flags & gc::kQ3MfTimeKnockback) != 0 &&
      ((before.move_flags & gc::kQ3MfTimeKnockback) == 0 || after.move_time > before.move_time);
  // A hit marks the move for a moment (no friction), which a burst of commands can run out within
  // one frame: the health it took tells it (the count down over the most drops one a second).
  const bool hit = after.stats[gc::kQ3StatHealth] < before.stats[gc::kQ3StatHealth] - 1;
  // A move leaves the speed whole: a part of a unit is a push after the last move.
  bool whole = true;
  for (const float v : after.velocity)
    whole = whole && v == static_cast<float>(static_cast<int32_t>(v));
  return pushed || hit || !whole || after.damage_event != before.damage_event ||
         ((after.entity_flags ^ before.entity_flags) & gc::kQ3EfTeleportBit) != 0 ||
         after.move_type != before.move_type;
}

void q3_match_replay_take(Q3MatchReplay& m, int n, const gc::Q3PlayerState& state) {
  if (n < 0 || size_t(n) >= m.in.size()) return;
  Q3CommandReplay& r = m.players[size_t(n)];
  r.state = state;
  r.sent_time = 0;
  m.in[size_t(n)] = true;
}

}  // namespace shooters_edge::net
