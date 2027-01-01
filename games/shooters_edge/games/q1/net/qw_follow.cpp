// A spectator following the play (qw_follow.hpp).
//
// ge:summary A spectator following the play: the choice, the server told, the move and teleport
// ge:keywords follow ptrack tmove track
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_follow_test.cpp
#include "shooters_edge/games/q1/net/qw_follow.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

// The top fragger in the game (-1: nobody); a tie goes to the lowest slot.
int top_fragger(const QwClientEnd& c) {
  int best = -1;
  for (int k = 0; k < 32; k++) {
    if (!follow_candidate(c, k)) continue;
    if (best < 0 || c.frags[k] > c.frags[best]) best = k;
  }
  return best;
}

// The server told whom the camera is on, when that changed or the player's records stay away.
void tell_server(QwFollow& f, QwClientEnd& c) {
  const bool seen = follow_seen(f, c);
  const bool lost = f.slot >= 0 && !seen && c.now - f.told_at >= kFollowLostS;
  const bool came = seen && f.told_unseen;
  if (f.slot == f.told && !lost && !came) return;
  client_command(c, f.slot >= 0 ? "ptrack " + std::to_string(f.slot) : "ptrack");
  f.told = f.slot;
  f.told_unseen = f.slot >= 0 && !seen;
  f.told_at = c.now;
}

}  // namespace

bool follow_candidate(const QwClientEnd& c, int k) {
  // By the user info alone: a player out of the spectator's sight is sent no record until the
  // server is told to track him, and one who leaves has his name cleared.
  if (k < 0 || k >= 32 || k == c.playernum) return false;
  if (info_get(c.userinfos[k], "name").empty()) return false;
  const std::string spec = info_get(c.userinfos[k], "*spectator");
  return spec.empty() || spec == "0";
}

bool follow_seen(const QwFollow& f, const QwClientEnd& c) {
  if (f.slot < 0 || f.slot >= 32 || !c.player_seen[f.slot]) return false;
  const double at = c.player_at[f.slot];
  return at >= f.since && c.now - at < kFollowLostS;
}

void follow_tick(QwFollow& f, QwClientEnd& c) {
  if (c.stage != ClientStage::active) return;
  const bool in = follow_candidate(c, f.slot);
  if (in && c.player_seen[f.slot] && c.players[f.slot].dead) {
    if (f.died_at < 0) f.died_at = c.now;
  } else {
    f.died_at = -1;
  }
  const int top = top_fragger(c);
  // Gone, or dead long enough: the top fragger at once; else one with more frags after the dwell.
  const bool lost = !in || (f.died_at >= 0 && c.now - f.died_at >= f.deathwait_s);
  const bool beaten =
      in && top >= 0 && c.frags[top] > c.frags[f.slot] && c.now - f.since >= f.dwell_s;
  const int want = lost || beaten ? top : f.slot;
  if (want != f.slot) {
    if (f.slot >= 0 && want >= 0) f.switches++;
    f.slot = want;
    f.since = c.now;
    f.died_at = -1;
    f.moved = false;
  }
  tell_server(f, c);
}

sh::MoveCmd follow_command(QwFollow& f, QwClientEnd& c) {
  sh::MoveCmd cmd;
  if (f.slot < 0 || !c.player_seen[f.slot]) return cmd;
  const PlayerState& p = c.players[f.slot];
  if (p.has_command) cmd.angles = p.command.angles;
  if (!f.moved ||
      !(p.origin.x == f.moved_to.x && p.origin.y == f.moved_to.y && p.origin.z == f.moved_to.z)) {
    c.tmove = true;
    c.tmove_to = p.origin;
    f.moved_to = p.origin;
    f.moved = true;
  }
  return cmd;
}

void follow_eye(FollowEye& e, int slot, sh::Vec3f origin, sh::Vec3f velocity, sh::Vec3f angles,
                double dt) {
  constexpr float kPlacePerS = 12, kTurnPerS = 45;  // the share of what is off made up, a second
  const auto step = static_cast<float>(dt);
  const sh::Vec3f carried = e.at + velocity * step;
  if (e.slot != slot || sh::length(origin - carried) > kFollowSnapU) {
    e = {slot, origin, angles};
    return;
  }
  e.at = carried + (origin - carried) * std::min(1.0f, kPlacePerS * step);
  const float turn = std::min(1.0f, kTurnPerS * step);
  const auto toward = [turn](float from, float to) {  // the short way round
    return from + std::remainder(to - from, 360.0f) * turn;
  };
  e.angles = {toward(e.angles.x, angles.x), toward(e.angles.y, angles.y), angles.z};
}

int follow_next(const QwClientEnd& c, int from, int step) {
  const int start = from < 0 ? (step > 0 ? -1 : 0) : from;
  for (int n = 1; n <= 32; n++) {
    const int k = ((start + step * n) % 32 + 32) % 32;
    if (follow_candidate(c, k)) return k;
  }
  return -1;
}

bool follow_by_hand(QwHandFollow& h, QwClientEnd& c, sh::MoveCmd& cmd, sh::Vec3f& view) {
  QwFollow& f = h.camera;
  const uint8_t was = std::exchange(h.buttons, cmd.buttons);
  if (c.stage != ClientStage::active) {
    f.told = -2;  // a new level: the server is told again once in
    return false;
  }
  const auto pressed = [&](uint8_t bit) { return (cmd.buttons & bit) != 0 && (was & bit) == 0; };
  if (h.high && (pressed(sh::kButtonAttack) || pressed(sh::kButtonJump))) {
    h.high = false;  // the player's own pick: cam_hightrack off, as a demo's pick turns it off
    h.high_dropped = true;
  }
  const int before = f.slot;
  if (h.first) {
    const bool own = pressed(sh::kButtonAttack) || pressed(sh::kButtonJump) || cmd.forward != 0 ||
                     cmd.side != 0 || cmd.up != 0;
    if (!own && !h.high) f.slot = top_fragger(c);
    if (own || h.high || f.slot >= 0) h.first = false;
  }
  if (h.high) {
    follow_tick(f, c);  // the top fragger, told to the server
  } else if (pressed(sh::kButtonAttack)) {
    const bool free = f.slot < 0;
    f.slot = free ? follow_next(c, h.last, 1) : -1;
    if (free && f.slot < 0) h.said.push_back("No target found ...\n");
  } else if (f.slot >= 0 && pressed(sh::kButtonJump)) {
    f.slot = follow_next(c, f.slot, cmd.up < 0 ? -1 : 1);
  }
  if (f.slot >= 0 && !follow_candidate(c, f.slot)) f.slot = follow_next(c, f.slot, 1);
  if (f.slot >= 0) h.last = f.slot;
  if (f.slot != f.told) f.moved = false;
  if (f.slot != before) f.since = c.now;
  tell_server(f, c);
  if (f.slot < 0) return false;
  sh::MoveCmd follow = follow_command(f, c);
  const PlayerState& p = c.players[f.slot];
  if (c.player_seen[f.slot] && p.has_command) view = p.command.angles;
  follow.angles = view;
  follow.msec = cmd.msec;
  follow.impulse = cmd.impulse;
  cmd = follow;
  return true;
}

}  // namespace shooters_edge::net
