// Teleports a client foresees (teleport_ahead.hpp).
//
// ge:summary Teleports a client foresees: the table, the prediction's hit, the guess and its answer
// ge:keywords teleport teleporter predict-teleport tele_guess teleporter_at
// ge:skill shooter net
// ge:test tests/shooter_teleport_ahead_test.cpp
#include "shooter/teleport_ahead.hpp"

#include <algorithm>
#include <utility>

namespace ge::shooter {

namespace {

float wrap180(float d) {
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

bool overlaps(const Teleporter& t, Vec3f lo, Vec3f hi) {
  return !(lo.x > t.hi.x || lo.y > t.hi.y || lo.z > t.hi.z || hi.x < t.lo.x || hi.y < t.lo.y ||
           hi.z < t.lo.z);
}

float magnitude(float d) { return d < 0 ? -d : d; }

Vec3f middle(const Teleporter& t) { return (t.lo + t.hi) * 0.5f; }

float distance(Vec3f a, Vec3f b) { return length(a - b); }

}  // namespace

int teleporter_at(const Teleporters& t, Vec3f origin, Vec3f mins, Vec3f maxs, float grow,
                  int skip) {
  const Vec3f g{grow, grow, grow};
  const Vec3f lo = origin + mins - g, hi = origin + maxs + g;
  for (size_t i = 0; i < t.size(); i++)
    if (!t[i].push && static_cast<int>(i) != skip && overlaps(t[i], lo, hi))
      return static_cast<int>(i);
  return -1;
}

int pusher_at(const Teleporters& t, Vec3f origin, Vec3f mins, Vec3f maxs, float grow) {
  const Vec3f g{grow, grow, grow};
  const Vec3f lo = origin + mins - g, hi = origin + maxs + g;
  for (size_t i = 0; i < t.size(); i++)
    if (t[i].push && overlaps(t[i], lo, hi)) return static_cast<int>(i);
  return -1;
}

void TeleTables::fill(Teleporters teleporters, const Teleporters& pushes) {
  tele = std::move(teleporters);
  with_push = tele;
  with_push.insert(with_push.end(), pushes.begin(), pushes.end());
  push_only = pushes;
}

const Teleporters* TeleTables::table(bool teleports, bool pushes) const {
  const Teleporters* t = teleports ? (pushes ? &with_push : &tele) : pushes ? &push_only : nullptr;
  return t != nullptr && !t->empty() ? t : nullptr;
}

void teleport_state(MoveState& s, const Teleporter& t) {
  s.origin = t.dest;
  s.velocity = t.velocity;
  s.ground = -1;
}

MoveState predict_player_teleports(const NetPlayer& acked, const MoveCmd* cmds, int count,
                                   const MoveSettings& set, const MoveWorld& world, MoveState* each,
                                   const Teleporters* tele, int skip, TeleHit* hit,
                                   const ClientModel* movers, int mover_count,
                                   const float* mover_at) {
  MoveState s = unquantize_player(acked, set);
  acked_crouch(s, set, world);
  if (hit != nullptr) *hit = {};
  MoveWorld ahead;  // the movers run on (a copy only when there are some)
  if (mover_count > 0) ahead = world;
  const MoveWorld& w = mover_count > 0 ? ahead : world;
  float movers_now = 0;  // seconds the movers have run on
  for (int i = 0; i < count; i++) {
    if (mover_count > 0) {
      const float to = mover_at != nullptr ? mover_at[i] : movers_now + cmds[i].msec * 0.001f;
      if (to > movers_now) advance_movers(ahead, s, movers, mover_count, to - movers_now);
      movers_now = to > movers_now ? to : movers_now;
    }
    run_command(s, cmds[i], set, w);
    if (tele != nullptr && s.type == MoveType::normal) {
      const int pk = pusher_at(*tele, s.origin, kPlayerMins, kPlayerMaxs, kTeleLinkGrow);
      if (pk >= 0) s.velocity = (*tele)[static_cast<size_t>(pk)].velocity;
      const int k = teleporter_at(*tele, s.origin, kPlayerMins, kPlayerMaxs, kTeleLinkGrow, skip);
      if (k >= 0) {
        teleport_state(s, (*tele)[static_cast<size_t>(k)]);
        if (hit != nullptr && hit->cmd < 0) *hit = {i, k};
      }
    }
    if (each != nullptr) each[i] = s;
  }
  return s;
}

Vec3f tele_guess_hit(TeleGuess& g, const Teleporters& t, uint32_t seq, int index, Vec3f cmd_angles,
                     Vec3f& view) {
  if (index < 0 || static_cast<size_t>(index) >= t.size()) return {};
  if (g.seq != 0 && g.index == index) {  // the same one, its command found again
    g.seq = seq;
    return {};
  }
  const Teleporter& tl = t[static_cast<size_t>(index)];
  const Vec3f to{tl.angles.x, view.y + wrap180(tl.angles.y - cmd_angles.y), 0};
  const Vec3f turn = to - view;
  view = to;
  g.seq = seq;
  g.index = index;
  g.turn = turn;
  g.undone = false;
  return turn;
}

Vec3f tele_guess_acked(TeleGuess& g, const Teleporters& t, uint32_t acked, Vec3f server_origin,
                       Vec3f mins, Vec3f maxs, Vec3f& view) {
  if (g.skip >= 0 && teleporter_at(t, server_origin, mins, maxs, kTeleLinkGrow) != g.skip)
    g.skip = -1;  // out of the box the server kept him in
  if (g.seq == 0 || g.index < 0 || static_cast<size_t>(g.index) >= t.size()) return {};
  if (acked < g.seq) return {};
  const Teleporter& tl = t[static_cast<size_t>(g.index)];
  if (distance(server_origin, tl.dest) < distance(server_origin, middle(tl))) {
    g.seq = 0;  // the server has him there: right
    g.index = -1;
    return {};
  }
  if (acked - g.seq < kTeleUndoAfter) return {};
  // Wrong: the turn taken back, his own turning since kept, within what a view may look: one who
  // walked in looking down and looked down again since would be left upside down.
  const Vec3f turned = view;
  view = view - g.turn;
  view.x = std::clamp(view.x, -kTelePitchLimit, kTelePitchLimit);
  g.turn = turned - view;  // as undone, for a turn the server sends after all
  g.undone = true;
  g.skip = g.index;
  g.seq = 0;
  return -g.turn;
}

bool tele_guess_setangle(TeleGuess& g, const Teleporters& t, Vec3f server_angles, Vec3f& view) {
  if (g.index < 0 || static_cast<size_t>(g.index) >= t.size()) return false;
  const Teleporter& tl = t[static_cast<size_t>(g.index)];
  const bool same = magnitude(wrap180(server_angles.y - tl.angles.y)) < kTeleSameDeg &&
                    magnitude(wrap180(server_angles.x - tl.angles.x)) < kTeleSameDeg;
  if (!same) {
    const int skip = g.skip;
    g = TeleGuess{};
    g.skip = skip;
    return false;
  }
  if (g.undone) {  // undone too soon: turned again
    view = view + g.turn;
    g.skip = -1;
  }
  g.seq = 0;
  g.index = -1;
  g.undone = false;
  return true;
}

}  // namespace ge::shooter
