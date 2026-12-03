// The client's prediction on the original move (predict_original.hpp).
//
// ge:summary The original move predicted on a client: the stand-in server, placed, then stepped
// ge:keywords prediction original-move stand-in-server predict_player_original
// ge:skill classic shooter net
// ge:test tests/classic_predict_original_test.cpp
#include "shooters_edge/classic/predict_original.hpp"

#include <algorithm>

#include "shooter/frame_recording.hpp"
#include "shooter/framemove.hpp"
#include "shooter/push.hpp"

namespace ge::classic {

using namespace ge::shooter;  // the kit this reads, by its own names

namespace {

constexpr int kPlaceMax = 64;  // movers, and players, each
constexpr int kPieceMs = 50;   // a command longer than this is split in halves, as the server does
constexpr int kPlayer = 1;     // the player's entity

void run_piece(Server& sv, const MoveCmd& cmd) {
  const double dt = cmd.msec * 0.001;
  const FrameMoveSettings set = frame_settings(sv.set);
  Edict& ed = sv.edicts[kPlayer];
  ed.button2 = static_cast<float>((cmd.buttons & kButtonJump) >> 1);
  frame_think(sv, kPlayer, frame_command(cmd), set, dt);
  if (!sv.set.program_jumps) frame_program_move(sv, kPlayer, ed.button2 != 0, dt);
  frame_move(sv, kPlayer, set, dt);
}

void run_split(Server& sv, const MoveCmd& cmd) {
  if (cmd.msec <= kPieceMs) {
    run_piece(sv, cmd);
    return;
  }
  MoveCmd half = cmd;
  half.msec = static_cast<uint8_t>(cmd.msec / 2);
  run_split(sv, half);
  run_split(sv, half);
}

// Slot `e` as a fresh entity in use.
Edict& take(Server& sv, int e) {
  Edict fresh;
  fresh.free = false;
  sv.edicts[static_cast<size_t>(e)] = fresh;
  return sv.edicts[static_cast<size_t>(e)];
}

}  // namespace

void original_prediction_level(OriginalPrediction& p, const std::vector<BrushModel>& models,
                               const ServerSettings& set) {
  ServerSettings s = set;
  s.maxclients = 1;
  s.max_edicts = 2 + 2 * kPlaceMax;
  s.first_dynamic = 2;
  s.single_player_clock = false;
  s.playermove = PlayerMove::original;
  s.start_time = 1;
  create_server(p.sv, s, models, Program{});
  p.sv.num_edicts = s.max_edicts;
  take(p.sv, kPlayer);
  p.placed = 0;
}

void original_prediction_place(OriginalPrediction& p, const ModelAt* movers, int mover_count,
                               const Vec3f* players, int player_count) {
  Server& sv = p.sv;
  for (int i = 0; i < p.placed; i++) free_edict(sv, 2 + i);
  int e = 2;
  for (int i = 0; i < mover_count && i < kPlaceMax; i++) {
    const int index = movers[i].model + 1;  // the server's modelindex: 0 none, 1 the world
    if (movers[i].model <= 0 || static_cast<size_t>(index) >= sv.models.size()) continue;
    Edict& ed = take(sv, e);
    ed.solid = kSolidBsp;
    ed.movetype = kMovetypePush;
    set_brush_model(sv, e, index);
    set_origin(sv, e, movers[i].origin);
    p.mover_velocity[e - 2] = movers[i].velocity;
    p.mover_reach[e - 2] = movers[i].reach;
    e++;
  }
  p.movers = e - 2;
  for (int i = 0; i < player_count && i < kPlaceMax; i++) {
    Edict& ed = take(sv, e);
    ed.solid = kSolidSlidebox;
    ed.movetype = kMovetypeWalk;
    set_size(sv, e, kPlayerMins, kPlayerMaxs);
    set_origin(sv, e, players[i]);
    e++;
  }
  p.placed = e - 2;
}

MoveState predict_player_original(OriginalPrediction& p, const NetPlayer& acked,
                                  const MoveCmd* cmds, int count, MoveState* each,
                                  const Teleporters* tele, int skip, TeleHit* hit,
                                  const float* mover_at) {
  Server& sv = p.sv;
  const MoveState from = unquantize_player(acked, sv.set.move);
  unlink_edict(sv, kPlayer);
  take(sv, kPlayer);
  stand_frame_player(sv, kPlayer, from.origin, from.velocity);
  Edict& ed = sv.edicts[kPlayer];
  if (from.ground != -1) ed.flags |= kFlagOnGround;
  if (acked.jump_held) ed.flags &= ~kFlagJumpReleased;
  const auto state = [&] {
    MoveState out = from;
    out.origin = ed.origin;
    out.velocity = ed.velocity;
    out.ground = (ed.flags & kFlagOnGround) != 0 ? 0 : -1;
    out.jump_held = (ed.flags & kFlagJumpReleased) == 0;
    return out;
  };
  if (hit != nullptr) *hit = {};
  // The movers start each replay where the frame put them, so a replay's push is undone after it.
  Vec3f placed_at[kPlaceMax];
  for (int m = 0; m < p.movers; m++) placed_at[m] = sv.edicts[2 + static_cast<size_t>(m)].origin;
  float gone[kPlaceMax] = {};
  float movers_now = 0;  // seconds the movers have run on
  for (int i = 0; i < count; i++) {
    const float to = mover_at != nullptr ? mover_at[i] : movers_now + cmds[i].msec * 0.001f;
    const float dt = to > movers_now ? to - movers_now : 0;
    movers_now += dt;
    for (int m = 0; m < p.movers && dt > 0; m++) {
      const Vec3f v = p.mover_velocity[m];
      const float speed = length(v);
      const float step = std::min(speed * dt, p.mover_reach[m] - gone[m]);
      if (speed <= 0 || step <= 0) continue;
      gone[m] += step;
      push_move(sv, 2 + m, v * (step / speed));
    }
    run_split(sv, cmds[i]);
    if (tele != nullptr && ed.movetype == kMovetypeWalk) {
      const int pk = pusher_at(*tele, ed.origin, kPlayerMins, kPlayerMaxs, kTeleLinkGrow);
      if (pk >= 0) ed.velocity = (*tele)[static_cast<size_t>(pk)].velocity;  // the push's touch
      const int k = teleporter_at(*tele, ed.origin, kPlayerMins, kPlayerMaxs, kTeleLinkGrow, skip);
      if (k >= 0) {  // as the server's teleporter: there, at its speed, off the ground
        const Teleporter& t = (*tele)[static_cast<size_t>(k)];
        set_origin(sv, kPlayer, t.dest);
        ed.velocity = t.velocity;
        ed.flags &= ~kFlagOnGround;
        if (hit != nullptr && hit->cmd < 0) *hit = {i, k};
      }
    }
    if (each != nullptr) each[i] = state();
  }
  const MoveState out = state();
  for (int m = 0; m < p.movers; m++)
    if (!(sv.edicts[2 + static_cast<size_t>(m)].origin == placed_at[m]))
      set_origin(sv, 2 + m, placed_at[m]);
  return out;
}

}  // namespace ge::classic
