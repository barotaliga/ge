// Quake's join on the window's remote (q1_join.hpp): the QuakeWorld client driven by the hands,
// read back as a live demo, predicted, and drawn; a Quake server of protocol 15 through
// q1_remote.hpp; the row's other calls.
//
// ge:summary Quake's join on the window's remote: the QuakeWorld client driven by hands, predicted
// ge:keywords q1-join quake-join remote_step prediction own-missiles take-turn snap user-info
// ge:skill shooter net
#include "shooters_edge/games/q1/net/q1_join.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "shooter/body_boxes.hpp"
#include "shooter/speedjump_assist.hpp"
#include "shooters_edge/classic/teleporters.hpp"
#include "shooters_edge/games/q1/net/q1_remote.hpp"
#include "shooters_edge/games/q1/net/qw_remote_movers.hpp"
#include "shooters_edge/games/q1/net/qw_remote_weapon.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/remote_predict.hpp"
#include "shooters_edge/net/remote_rulesets.hpp"

namespace shooters_edge::net {

Q1Join& q1_join(Remote& r) { return *static_cast<Q1Join*>(remote_state(r, q1_net_module)); }

const Q1Join& q1_join(const Remote& r) { return q1_join(const_cast<Remote&>(r)); }

bool q1_joined(const Remote& r) { return r.joined == &q1_net_module; }

NqClientEnd* q1_nq(Remote& r) { return q1_joined(r) ? q1_join(r).nq.get() : nullptr; }

const NqClientEnd* q1_nq(const Remote& r) { return q1_nq(const_cast<Remote&>(r)); }

namespace {

// The live recording's reader: a client recording with nothing read yet, as open_demo would set
// one up, its command records known to be the 24-byte struct this client writes.
void open_live(client::Demo& d) {
  d = client::Demo{};
  d.state.format = client::DemoFormat::client;
  d.state.protocol = 28;
  d.state.view_height = 22;
  d.state.players.resize(32);
  d.ring.resize(64);
  d.cmd_size = 24;
  d.named_effects = true;  // ids 120 and 121 the game's own (the server sends them only if agreed)
}

// The most joins again with another version of a server's map (map_versions.hpp): the player's
// copy, one kept, the server's own.
constexpr int kMostMapTries = 3;

// The server's map as a player names it ("dm3").
std::string map_shown(const QwClientEnd& c) {
  if (c.models.size() < 2) return "its map";
  std::string m = c.models[1];
  if (m.starts_with("maps/")) m.erase(0, 5);
  if (m.ends_with(".bsp")) m.resize(m.size() - 4);
  return m;
}

// The server's turn of the player (a spawn, a teleport: `setangle`) taken by the view once, as
// soon as it is read (a command made after it carries it). A teleport's under the high-lag
// teleport keeps the turning he did since the command that touched it (qw_client.hpp's
// `set_turn`); else the view is the server's.
void take_turn(Remote& r) {
  Q1Join& qj = q1_join(r);
  if (qj.end.setangles == r.setangles) return;
  r.setangles = qj.end.setangles;
  // The turn of a teleport the prediction foresaw: the view already has it (and his turning since).
  const sh::Vec3f told{qj.end.set_angles[0], qj.end.set_angles[1], qj.end.set_angles[2]};
  if (r.predict_teleports && sh::tele_guess_setangle(r.tele_guess, r.tele.tele, told, r.view))
    return;
  if (qj.end.set_kind == 1 && qj.end.cfg.lag_turn)
    r.view = {qj.end.set_angles[0], r.view.y + qj.end.set_turn, 0};
  else
    r.view = {qj.end.set_angles[0], qj.end.set_angles[1], 0};
}

void quake_start(Remote& r, const ClientConfig& cfg) {
  Q1Join& qj = q1_join(r);
  r.kept = false;
  qj.follow = QwHandFollow{};
  qj.follow.first = true;  // a spectator just joined sees through a player's eyes at once
  ClientConfig c = cfg;
  c.brain = [&r, &qj](int) {
    take_turn(r);
    sh::MoveCmd m = r.hands;
    m.angles = r.view;
    m.buttons |= std::exchange(r.taps, uint8_t{0});  // a quick click between two ticks
    r.hands.impulse = 0;                             // an impulse goes once
    if (qj.end.cfg.spectator && follow_by_hand(qj.follow, qj.end, m, r.view)) return m;
    // The easy jump (shooter/speedjump_assist.hpp): the client strafes off its newest prediction,
    // at the share the server granted this player (`*speedjump`), else pm_speedjump, else stock.
    if (qj.end.cfg.speedjump && r.predicted) {
      const int me = qj.end.playernum;
      std::string said = me >= 0 && me < 32 ? info_get(qj.end.userinfos[me], "*speedjump") : "";
      if (said.empty()) said = info_get(qj.end.serverinfo, "pm_speedjump");
      const float share = said.empty() ? kStockShare : static_cast<float>(std::atof(said.c_str()));
      m = sh::assisted_command(m, r.ahead, share, r.speedjump_view, r.jump_aid);
    }
    remote_keep_sent(r, m);
    return m;
  };
  client_start(qj.end, *r.transport, r.server, c, 0);
  qj.recording = ClientRecorder{};
  record_start(qj.recording, false);
  qj.recording.live = true;  // read at once by the view (never written to a file)
  qj.end.record = &qj.recording;
  qj.end.voice_on = c.voice;      // the voice asked for: our servers' only
  remote_record_restart(r);       // the level kept for `record` (match_record.hpp)
  record_start(qj.level, false);  // kept by Quake's own recorder (JoinQuirks::level_kept)
  qj.end.level_recorder = &qj.level;
  open_live(r.demo);
  r.active = true;
  r.now_us = 0;
  r.owed_s = 0;
  r.levels = 0;
  r.setangles = 0;
  r.said = ClientStage::challenge;
  r.why.clear();
  r.world = nullptr;
  r.smooth = sh::Smoothing{};
  r.predicted = false;
  r.replayed = 0;
  r.others = 0;
  r.others_msec = 0;
  r.lerped = 0;
  r.ents_old.clear();
  r.ents_new.clear();
  r.frame_old_s = r.frame_new_s = -1;
  if (r.login) {
    r.login->asked = false;
    r.login->done = false;
    r.login->presence_tried = false;
  }
}

sh::MoveSettings settings_of(const QwClientEnd& c) { return client_move_settings(c); }

// Whether the server says it steps the original move (its sv_playermove in the server info).
bool original_move(const QwClientEnd& c) {
  return info_get(c.serverinfo, "sv_playermove") == "original";
}

sh::NetPlayer net_of(const PlayerState& p) { return client_net_player(p); }

// Whether the level's solids are there to predict over (a level loaded, playing).
bool can_predict(const Remote& r) {
  const Q1Join& qj = q1_join(r);
  const QwClientEnd& c = qj.end;
  return r.predict && r.world != nullptr && !r.world->empty() && c.stage == ClientStage::active &&
         c.playernum >= 0;
}

// The player's place `acked`'s reply put him (`own`), with every move sent since run through the
// move, steering round the other players where they are drawn. False when there is nothing to
// predict from. `movers_then` (when given): the movers as an earlier prediction had them, else the
// newest frame's (`remote_movers`); the main pass (`full`) keeps the ones it used in `movers_last`.
bool predict_from(Remote& r, const PlayerState& own, uint32_t acked, sh::Vec3f& out, int& replayed,
                  sh::MoveState* full = nullptr,
                  const std::vector<sh::ClientModel>* movers_then = nullptr) {
  Q1Join& qj = q1_join(r);
  const QwClientEnd& c = qj.end;
  if (!can_predict(r) || !c.player_seen[c.playernum] || acked == 0) return false;
  const sh::NetPlayer n = net_of(own);
  sh::MoveCmd cmds[64];
  uint32_t seqs[64];
  int count = 0;
  for (uint32_t q = acked + 1; q < c.ch.outgoing_sequence && count < 64; q++)
    if (c.sent_seq[q & 63] == q) {
      seqs[count] = q;
      cmds[count++] = c.sent[q & 63];
    }
  // The main pass keeps the state after each move (the missiles' places, the jump's sound).
  sh::MoveState* each = full != nullptr ? r.ahead_each : nullptr;
  // The solids where the last frame put them: the movers, then the other players.
  const client::DemoState& st = r.demo.state;
  const std::vector<sh::ClientModel> movers =
      movers_then != nullptr ? *movers_then : remote_movers(r);
  float mover_at[64];
  const float* timed = remote_mover_times(r, acked, seqs, cmds, count, mover_at);
  if (full != nullptr) remote_movers_keep(r, movers, mover_at, count);
  std::vector<sh::Vec3f> others;
  for (size_t i = 0; r.solid_players && i < st.players.size(); i++)  // cl_predict_solid
    if (static_cast<int>(i) != c.playernum && st.players[i].present && !st.players[i].dead)
      others.push_back(st.players[i].origin);
  sh::MoveState ahead;
  const sh::Teleporters* tele = r.tele.table(r.predict_teleports, r.predict_pushes);
  sh::TeleHit hit;
  if (original_move(c)) {
    // The server steps the original move: the same step on the stand-in, built once a level.
    if (r.original_for != r.world || r.original_level != r.levels) {
      const sh::ServerSettings set = client_original_settings(c);
      ge::classic::original_prediction_level(r.original, *r.world, set);
      r.original_for = r.world;
      r.original_level = r.levels;
    }
    std::vector<ge::classic::ModelAt> at;
    at.reserve(movers.size());
    for (const sh::ClientModel& m : movers)
      at.push_back({static_cast<int>(m.model - r.world->data()), m.origin, m.velocity, m.reach});
    ge::classic::original_prediction_place(r.original, at.data(), static_cast<int>(at.size()),
                                           others.data(), static_cast<int>(others.size()));
    ahead = ge::classic::predict_player_original(r.original, n, cmds, count, each, tele,
                                                 r.tele_guess.skip, &hit, timed);
  } else {
    sh::MoveWorld world;
    sh::client_world((*r.world)[0], movers.data(), static_cast<int>(movers.size()), others.data(),
                     static_cast<int>(others.size()), world);
    ahead = sh::predict_player_teleports(n, cmds, count, settings_of(c), world, each, tele,
                                         r.tele_guess.skip, &hit, movers.data(),
                                         static_cast<int>(movers.size()), timed);
  }
  out = ahead.origin;
  if (full != nullptr) {
    *full = ahead;
    std::copy(seqs, seqs + count, r.ahead_seq);
    r.ahead_count = count;
    r.ahead_from_held = n.jump_held;
    r.tele_hit_cmd = hit.cmd;
    r.tele_hit_index = hit.index;
  }
  replayed = count;
  return true;
}

// The teleport the main prediction went through, if any: the server's answer to an earlier one
// taken (a wrong one's turn undone, shooter/teleport_ahead.hpp), a new one turning the view to the
// far end's facing at once, keeping the turning made since the command that walked in. The drawn
// view follows.
void foresee_teleport(Remote& r, client::DemoState& st) {
  Q1Join& qj = q1_join(r);
  if (!r.predict_teleports || r.tele.tele.empty()) return;
  const QwClientEnd& c = qj.end;
  const sh::Vec3f before = r.view;
  sh::tele_guess_acked(r.tele_guess, r.tele.tele, moves_applied(c), c.players[c.playernum].origin,
                       sh::kPlayerMins, sh::kPlayerMaxs, r.view);
  if (r.tele_hit_cmd >= 0 && r.tele_hit_cmd < r.ahead_count) {
    const uint32_t seq = r.ahead_seq[r.tele_hit_cmd];
    sh::tele_guess_hit(r.tele_guess, r.tele.tele, seq, r.tele_hit_index, c.sent[seq & 63].angles,
                       r.view);
  }
  if (r.view.x != before.x || r.view.y != before.y) {
    st.angles = r.view;
    st.angles.y = st.angles.y + r.jump_aid.shown;
  }
}

// The other players run forward to the drawn time `now_s` from their newest records, each with
// its last command, over the world and the movers; their drawn places set in the demo's state.
void predict_others(Remote& r, double now_s) {
  Q1Join& qj = q1_join(r);
  r.others = 0;
  r.others_msec = 0;
  const QwClientEnd& c = qj.end;
  if (!r.predict_players || !can_predict(r)) return;
  const std::vector<sh::ClientModel> movers = remote_movers(r);
  sh::MoveWorld world;
  sh::client_world((*r.world)[0], movers.data(), static_cast<int>(movers.size()), nullptr, 0,
                   world);
  const sh::MoveSettings set = settings_of(c);
  std::vector<client::DemoEntity>& drawn = r.demo.state.players;
  for (int i = 0; i < 32; i++) {
    const PlayerState& p = c.players[i];
    if (i == c.playernum || !c.player_seen[i] || !p.has_msec || !p.has_command || p.dead || p.gib ||
        static_cast<size_t>(i) >= drawn.size() || !drawn[static_cast<size_t>(i)].present)
      continue;
    const sh::NetPlayer n = net_of(p);
    if (n.type != sh::MoveType::normal && n.type != sh::MoveType::fly) continue;
    const int msec = sh::other_msec(c.player_at[i], p.msec, now_s, c.latency);
    drawn[static_cast<size_t>(i)].origin = sh::predict_other(n, p.command, msec, set, world).origin;
    r.others++;
    if (msec > r.others_msec) r.others_msec = msec;
  }
}

// An eased place never inside a wall: the player's box swept to it from where he is.
sh::Vec3f clear_of_walls(const Remote& r, sh::Vec3f from, sh::Vec3f to) {
  if (r.world == nullptr || r.world->empty()) return to;
  const sh::HullTrace tr = sh::trace_hull((*r.world)[0].hulls[1], from, to);
  return tr.allsolid || tr.startsolid ? to : tr.endpos;
}

// The view through the followed player's eyes (qw_follow.hpp): his place as drawn, his view and
// his speed, after `predict_others` and the spectator's own prediction, whose eye it takes over.
void see_followed(Remote& r, double wall_s) {
  Q1Join& qj = q1_join(r);
  client::DemoState& st = r.demo.state;
  const auto him = static_cast<size_t>(st.player);
  if (!st.following || st.intermission || him >= st.players.size() || him >= 32) {
    qj.follow.eye.slot = -1;
    return;
  }
  const PlayerState& p = qj.end.players[him];
  const sh::Vec3f at = st.players[him].origin;
  FollowEye& e = qj.follow.eye;
  follow_eye(e, st.player, at, p.velocity, p.has_command ? p.command.angles : r.view, wall_s);
  e.at = clear_of_walls(r, at, e.at);
  st.players[him].origin = e.at;
  st.eye = {e.at.x, e.at.y, e.at.z + st.view_height};
  st.eye_unset = false;
  st.angles = e.angles;
  st.velocity = p.velocity;
  st.velocity_read = true;
}

// THE PLAYER'S OWN JUMP AND MISSILES, at the weapon prediction's shown command: a jump the
// predicted move took on a command shown for the first time plays its sound at once (the server's
// copy on the player dropped, `cl_predict_jump`); each nail, rocket, grenade or pack missile the
// weapon pass fired is thrown ahead of the server (client/held/own_missiles.hpp,
// `cl_predict_projectiles`) from the player's predicted place and view on its command; then every
// stand-in flies to `now_s`, is handed to the server's copy near it and is drawn into the demo's
// state.
void own_ahead(Remote& r, client::DemoState& d, double now_s) {
  Q1Join& qj = q1_join(r);
  const QwClientEnd& c = qj.end;
  const int me = c.playernum;
  const uint32_t acked = moves_applied(c), next = c.ch.outgoing_sequence;
  if (r.missiles_level != d.levels) {
    client::own_missiles_clear(r.missiles);
    r.missiles_level = d.levels;
  }
  if (static_cast<int32_t>(r.jump_played_to - acked) < 0) r.jump_played_to = acked;
  if (r.weapon.on && r.predict_jump && me >= 0) {
    constexpr std::string_view kJump = "player/plyrjmp8.wav";
    std::erase_if(d.started, [&](const client::DemoSound& s) {
      return s.entity == me + 1 && s.channel == 4 && s.name == nullptr && s.sound > 0 &&
             static_cast<size_t>(s.sound) < d.sounds.size() &&
             d.sounds[static_cast<size_t>(s.sound)] == kJump;
    });
    uint32_t shown = next - 1 - static_cast<uint32_t>(std::max(r.weapon.buffer, 0));
    if (static_cast<int32_t>(shown - (acked + 2)) < 0) shown = next - 1;
    bool held = r.ahead_from_held;
    for (int i = 0; i < r.ahead_count; i++) {
      const uint32_t q = r.ahead_seq[i];
      const bool jumped = !held && r.ahead_each[i].jump_held;
      held = r.ahead_each[i].jump_held;
      if (!jumped || static_cast<int32_t>(q - r.jump_played_to) <= 0 ||
          static_cast<int32_t>(q - shown) > 0)
        continue;
      client::DemoSound snd;
      snd.entity = me + 1;
      snd.channel = 4;
      for (size_t k = 1; k < d.sounds.size() && snd.sound == 0; k++)
        if (d.sounds[k] == kJump) snd.sound = static_cast<int>(k);
      if (snd.sound == 0) snd.name = "player/plyrjmp8.wav";
      snd.attenuation = 0;
      snd.origin = r.ahead_each[i].origin;
      d.started.push_back(snd);
      r.jumps_played++;
    }
    if (static_cast<int32_t>(shown - r.jump_played_to) > 0) r.jump_played_to = shown;
  }
  const int ping = me >= 0 && me < 32 ? c.players[me].weapon.ping_ms : 0;
  const bool deathmatch = info_get(c.serverinfo, "deathmatch") != "0";
  for (const RemoteWeapon::Fired& f : r.weapon.fired) {
    client::OwnShot shot;
    const int throws =
        client::own_shot_kind(f.shot.sound, f.shot.copies, f.weapon, f.rules, shot.kind);
    if (throws == 0) continue;
    shot.deathmatch = deathmatch;
    shot.origin = r.prediction;
    for (int i = 0; i < r.ahead_count; i++)
      if (r.ahead_seq[i] == f.command) shot.origin = r.ahead_each[i].origin;
    shot.angles = c.sent[f.command & 63].angles;
    shot.side = f.shot.side;
    shot.midair = f.midair;
    if (f.rules == ge::classic::WeaponRules::own)
      shot.speed = ge::classic::weapon_own_speed(f.shot.sound);
    for (uint32_t q = f.command + 1; static_cast<int32_t>(q - next) < 0; q++)
      if (c.sent_seq[q & 63] == q) shot.age_s += c.sent[q & 63].msec * 0.001;
    for (int k = 0; k < throws; k++) {
      shot.spread = k;
      if (shot.kind == client::OwnMissileKind::laser) shot.side = throws > 1 ? 1 - 2 * k : 0;
      client::own_missile_fire(r.missiles, shot, now_s, c.latency, ping, r.prediction);
    }
  }
  const sh::Hull* world =
      r.world != nullptr && !r.world->empty() ? &(*r.world)[0].hulls[0] : nullptr;
  client::own_missiles_step(r.missiles, world, settings_of(c).gravity, now_s);
  // The copies hidden last step shown as the newest frame has them before they are matched again.
  const auto restore = [&](int n) {
    if (n > 0 && static_cast<size_t>(n) < r.ents_new.size() &&
        static_cast<size_t>(n) < d.entities.size())
      d.entities[static_cast<size_t>(n)].present = r.ents_new[static_cast<size_t>(n)].present;
  };
  for (const client::OwnMissile& o : r.missiles.flying) restore(o.adopted);
  for (const int n : r.missiles.hidden) restore(n);
  client::own_missiles_handover(r.missiles, d);
  client::own_missiles_draw(r.missiles, d, now_s);
}

// A screenshot the server asked for: the window's frame grabbed (800 by 600, JPEG at 70), then
// sent; the upload's lines said.
void snap_step(Remote& r, std::vector<std::string>& said) {
  Q1Join& qj = q1_join(r);
  ClientUpload& u = qj.end.up;
  for (std::string& line : u.said) said.push_back(std::move(line));
  u.said.clear();
  if (!u.asked) return;
  if (!r.snap_grabbing) {
    if (!r.snap_grab || !r.snap_take || !r.snap_grab(800, 600, 70)) {
      client_upload_start(qj.end, {});  // no frame to grab: the server told no
      return;
    }
    r.snap_grabbing = true;
  }
  std::vector<uint8_t> picture;
  if (!r.snap_take(picture)) return;
  r.snap_grabbing = false;
  client_upload_start(qj.end, std::move(picture));
}

constexpr double kTypingGapS = 1;  // between two words of it, so a menu flicked through is one

// The others' signs over his head (client/hud/signs.hpp) read the user info's `chat`: told as his
// keys go to a chat line or a menu and as they come back, while he shows signs himself.
void tell_typing(Remote& r, Q1Join& qj) {
  const bool typing = r.keys_caught && r.setting("r_player_signs") == "1";
  if (typing == qj.typing_told || std::abs(qj.end.now - qj.typing_told_s) < kTypingGapS) return;
  qj.typing_told = typing;
  qj.typing_told_s = qj.end.now;
  client_command(qj.end, typing ? "setinfo chat 1" : "setinfo chat \"\"");
}

// `rate` and `password` as the window's settings now have them, told to the server joined when
// they moved since the join (Quake's `setinfo`, Quake II's whole user info again).
void quake_user_info(Remote& r) {
  Q1Join& qj = q1_join(r);
  if (!r.setting || q1_nq(r) != nullptr) return;
  tell_typing(r, qj);
  const std::string rate_text = r.setting("rate");
  const int rate = rate_text.empty() ? 0 : std::atoi(rate_text.c_str());
  const std::string password = r.setting("password");
  ClientConfig& c = qj.end.cfg;
  const bool rate_moved = rate > 0 && rate != c.rate;
  const bool password_moved = password != c.password;
  if (rate_moved) c.rate = rate;
  if (password_moved) c.password = password;
  if (rate_moved) client_command(qj.end, "setinfo rate " + std::to_string(rate));
  // The colours (`color`, `topcolor`, `bottomcolor`): Quake's server shows them to everyone.
  // Only a change of the setting itself: a team colour the server set is left alone.
  for (const auto& [key, seen, held] :
       {std::tuple{"topcolor", &r.seen_top, &c.topcolor},
        std::tuple{"bottomcolor", &r.seen_bottom, &c.bottomcolor}}) {
    const std::string now = r.setting(key);
    if (now == *seen) continue;
    const bool first = seen->empty();
    *seen = now;
    if (first || now.empty()) continue;
    *held = std::atoi(now.c_str());
    client_command(qj.end, std::string("setinfo ") + key + " " + std::to_string(*held));
  }
  if (password_moved) client_command(qj.end, "setinfo password \"" + password + "\"");
  // A new name or skin: the server shows it at once.
  for (const auto& [key, held] : {std::pair{"name", &c.name}, std::pair{"skin", &c.skin}}) {
    const std::string now = r.setting(key);
    if (now.empty() || now == *held) continue;
    *held = now;
    client_command(qj.end, std::string("setinfo ") + key + " \"" + now + "\"");
  }
  for (size_t i = 0; i < std::size(kGameInfoSettings); ++i) {
    const std::string now = r.setting(kGameInfoSettings[i]);
    if (now.empty() || now == r.seen_game_info[i]) continue;
    r.seen_game_info[i] = now;
    client_command(qj.end, std::string("setinfo ") + kGameInfoSettings[i] + " " + now);
  }
  // `msg` and `noaim` as they now are.
  if (const std::string m = r.setting("msg"); !m.empty() && std::atoi(m.c_str()) != c.msg) {
    c.msg = std::atoi(m.c_str());
    client_command(qj.end, "setinfo msg " + std::to_string(c.msg));
  }
  if (const std::string n = r.setting("noaim"); !n.empty() && (n == "1") != c.noaim) {
    c.noaim = n == "1";
    client_command(qj.end, std::string("setinfo noaim ") + (c.noaim ? "1" : "0"));
  }
}

// The QuakeWorld client's config from the join's: the extensions asked for by the player's
// switches.
ClientConfig quake_config(const JoinConfig& join) {
  ClientConfig c;
  static_cast<JoinConfig&>(c) = join;
  ask_by_switches(c);
  return c;
}

}  // namespace

RemoteStep q1_remote_step(Remote& r, double wall_s, std::vector<std::string>& said) {
  Q1Join& qj = q1_join(r);
  if (q1_nq(r) != nullptr) return nq_remote_step(r, wall_s, said);
  if (qj.end.cfg.live_mic) {
    qj.end.mic_talking = remote_talking(r);
    // The key held names who hears it (everyone, the team, the players near).
    if (qj.end.mic_talking && r.talk != nullptr && ge::console::talk_voice(*r.talk).on)
      qw_voice_target(qj.end,
                      std::string(ge::console::chat_to_word(ge::console::talk_voice(*r.talk).to)));
  }
  r.owed_s += wall_s;
  // What the player's place was before this frame's packets, for the correction they make.
  const int me = qj.end.playernum;
  const PlayerState own_before = me >= 0 ? qj.end.players[me] : PlayerState{};
  const uint32_t acked_before = moves_applied(qj.end);
  int ticks = 0;
  qj.end.cfg.physfps = r.physfps;  // cl_physfps, live
  qj.end.localid = r.localid;      // a command packet with the wrong id clears it
  qj.end.cfg.physfps_spectator = r.physfps_spectator;
  qj.end.cfg.c2spps = r.c2spps;          // cl_c2spps, live
  qj.end.cfg.allow_snap = r.allow_snap;  // scr_allowsnap, live
  snap_step(r, said);
  for (;;) {
    const double tick_s = 1 / client_move_rate(qj.end);
    if (r.owed_s < tick_s) break;
    r.owed_s -= tick_s;
    if (ticks++ >= kMostTicks) continue;  // a stall: the time is dropped, not paid down
    // The network's clock in whole microseconds, the fraction carried.
    r.tick_frac_us += tick_s * 1e6;
    const auto whole = static_cast<int64_t>(r.tick_frac_us);
    r.tick_frac_us -= static_cast<double>(whole);
    r.now_us += whole;
    client_tick(qj.end, r.now_us);
  }
  for (std::string& line : qj.end.oob_prints) {  // rcon's answers, a line each
    for (size_t at = 0; at < line.size();) {
      const size_t end = std::min(line.find('\n', at), line.size());
      if (end > at) said.push_back(line.substr(at, end - at));
      at = end + 1;
    }
  }
  qj.end.oob_prints.clear();
  for (std::string& line : std::exchange(qj.end.web.said, {})) said.push_back(std::move(line));
  for (std::string& line : std::exchange(qj.end.repo_said, {})) said.push_back(std::move(line));
  for (std::string& line : std::exchange(qj.end.to_run, {}))
    r.stuffed_run.push_back(std::move(line));
  // The server refused this version of its map: joined again at once with another (the next one
  // kept, else the server's own fetched; the classic layer's map_versions.hpp), while there is one.
  if (qj.end.stage == ClientStage::dropped && qj.end.map_refused && !qj.end.version_unfetched &&
      r.map_tries < kMostMapTries) {
    ClientConfig cfg = qj.end.cfg;
    cfg.refused.push_back(qj.end.map_sum);
    cfg.wanted = qj.end.map_wanted;
    r.map_tries++;
    said.push_back("The server plays another version of " + map_shown(qj.end) +
                   ". Joining again with its version.");
    quake_start(r, cfg);
    return RemoteStep::waiting;
  }
  if (qj.end.stage == ClientStage::active && r.said != ClientStage::active &&
      qj.end.models.size() >= 2 && qj.end.cfg.keep_choice)  // the version this server took
    qj.end.cfg.keep_choice(r.server_name, qj.end.models[1], qj.end.map_sum);
  if (qj.end.stage != r.said) {
    const bool news = remote_stage_news(r.said, qj.end.stage);
    const bool never_joined = r.said == ClientStage::challenge || r.said == ClientStage::connect;
    r.said = qj.end.stage;
    // Turned away before ever joining (refused, or a match that could not be reached) is not a
    // drop.
    std::string line =
        (r.said == ClientStage::dropped && never_joined ? std::string("couldn't join ")
                                                        : std::string(remote_stage_words(r.said))) +
        r.server_name;
    if (r.said == ClientStage::dropped && !qj.end.refused.empty()) line += ": " + qj.end.refused;
    if (news) said.push_back(line);
  }
  if (qj.end.stage == ClientStage::dropped) {
    r.why = qj.end.refused.empty() ? "the connection was lost" : qj.end.refused;
    remote_disconnect(r);  // let go: the window is no longer on the server
    return RemoteStep::dropped;
  }
  take_turn(r);
  // The recording read up to its newest packet, and what was read dropped.
  client::Demo& d = r.demo;
  d.bytes.insert(d.bytes.end(), qj.recording.bytes.begin(), qj.recording.bytes.end());
  qj.recording.bytes.clear();
  bool any = false;
  std::string error;
  // Every frame read's own news, kept together (next_frame empties it for each frame).
  std::vector<client::DemoSound> started;
  std::vector<std::pair<int, int>> stopped;
  std::vector<client::DemoVoice> voice;
  std::vector<client::DemoPrint> prints;
  std::vector<client::DemoEffect> effects;
  std::string centre;
  weapon_restore(r.weapon, d.state);  // the server's stats and frame back before its news
  for (;;) {
    const client::DemoRead got = client::next_frame(d, error);
    if (got == client::DemoRead::error) {
      // The reader's words are a recording's; a live server's message is the server's.
      if (const size_t cut = error.find(": the recording is damaged"); cut != std::string::npos)
        error.resize(cut);
      r.why = "the server sent a message this game cannot read (" + error +
              "); the server may be newer than the game";
      said.push_back("dropped: " + r.why);
      remote_disconnect(r);
      return RemoteStep::dropped;
    }
    if (got != client::DemoRead::frame) break;
    any = true;
    client::DemoState& st = d.state;
    // The entity list is the frame's own (rebuilt each frame), kept before anything drawn moves it.
    r.ents_old.swap(r.ents_new);
    r.ents_new = st.entities;
    r.frame_old_s = r.frame_new_s;
    r.frame_new_s = st.time;
    if (st.levels != r.levels) {  // a new level: nothing to draw between
      r.ents_old.clear();
      r.frame_old_s = -1;
      r.movers_track = {};
    }
    sh::mover_track_frame(r.movers_track, st.time);
    for (size_t i = 0; i < st.entities.size(); i++)
      if (st.entities[i].present && client::brush_model(st, st.entities[i].model))
        sh::mover_track_seen(r.movers_track, i, st.entities[i].model, st.entities[i].origin);
    started.insert(started.end(), st.started.begin(), st.started.end());
    stopped.insert(stopped.end(), st.stopped.begin(), st.stopped.end());
    voice.insert(voice.end(), st.voice.begin(), st.voice.end());
    prints.insert(prints.end(), st.prints.begin(), st.prints.end());
    effects.insert(effects.end(), st.effects.begin(), st.effects.end());
    if (!st.centre.empty()) centre = st.centre;
    if (st.aim_bend >= 0) sh::aim_turn_bent(r.aim_turn, st.aim_bend);
  }
  d.state.started = std::move(started);
  d.state.stopped = std::move(stopped);
  d.state.voice = std::move(voice);
  r.ignore.chat.relay = false;
  // A listing asked for the settings page (remote_sheet.hpp), on the tick clock its asks keep; the
  // map repositories the server names, for its map row.
  r.sheet.map_repo_told = info_get(qj.end.serverinfo, "*maprepo");
  remote_sheet_step(r, prints, static_cast<double>(r.now_us) * 1e-6 + r.owed_s);
  remote_fair_step(r, prints, wall_s);  // f_ruleset answered (remote_rulesets.hpp)
  for (std::string& line : std::exchange(qj.follow.said, {}))
    prints.push_back({2, std::move(line)});
  client::drop_ignored(r.ignore, d.state, prints, wall_s, &centre);  // chat_ignore.hpp
  d.state.prints = std::move(prints);
  d.state.effects = std::move(effects);
  d.state.centre = std::move(centre);
  if (d.ended) {
    r.why = "the server disconnected";
    said.push_back(r.why);
    remote_disconnect(r);
    return RemoteStep::dropped;
  }
  d.bytes.erase(d.bytes.begin(), d.bytes.begin() + static_cast<std::ptrdiff_t>(d.pos));
  d.pos = 0;
  d.state.angles = r.view;  // the drawn view is the hands', never a tick behind
  // A spectator following a player is him to everything drawn: his eyes, his weapon, no body of his
  // in the way (qw_follow.hpp); free, or until his records come, the spectator's own.
  d.state.following = qj.end.cfg.spectator && follow_seen(qj.follow.camera, qj.end);
  if (qj.end.cfg.spectator && qj.end.playernum >= 0)
    d.state.player = d.state.following ? qj.follow.camera.slot : qj.end.playernum;
  d.state.angles.y = d.state.angles.y + r.jump_aid.shown;  // and the easy jump's swing as shown
  // The other players run forward to the drawn time, then the player's own place predicted round
  // them (the last correction decaying over it), then the other entities drawn between frames.
  const double draw_s = static_cast<double>(r.now_us) * 1e-6 + r.owed_s;
  if (!any) {  // nothing new read: the entities back at the newest frame's places before the lerp
    std::vector<client::DemoEntity>& ents = d.state.entities;
    for (size_t i = 0; i < ents.size() && i < r.ents_new.size(); i++)
      ents[i].origin = r.ents_new[i].origin;
  }
  if (d.state.following)
    d.state.watched.at = qj.end.players[static_cast<size_t>(d.state.player)].origin;
  predict_others(r, draw_s);
  sh::Vec3f now;
  // The movers the last step's prediction ran over: the newest command predicted from the old
  // frame again over them, not over the new frame's (which would count their move as a miss).
  remote_movers_turn(r);
  r.predicted =
      me >= 0 && me == qj.end.playernum &&
      predict_from(r, qj.end.players[me], moves_applied(qj.end), now, r.replayed, &r.ahead);
  if (r.predicted) {
    sh::Vec3f before;
    int unused = 0;
    // cl_predict_smoothview: 0 snapped; above, the decay's pace by 2 less it (at least 0.1).
    r.smooth.off = r.smoothview <= 0;
    r.smooth.scale = static_cast<float>(std::clamp(2 - r.smoothview, 0.1, 2.0));
    r.smooth.drop = kSmoothDropU;
    if (moves_applied(qj.end) != acked_before &&
        predict_from(r, own_before, acked_before, before, unused, nullptr,
                     r.movers_prev_level == r.levels ? &r.movers_prev : nullptr)) {
      sh::smoothing_frame(r.smooth, before, now, qj.end.latency);
      if (const float miss = sh::length(before - now); miss > 0) {
        r.misses++;
        r.miss_units = miss;
      }
    }
    sh::smoothing_decay(r.smooth, wall_s);
    r.prediction = now;
    foresee_teleport(r, d.state);
    sh::Vec3f drawn = sh::smoothed(r.smooth, now);
    if (sh::length(r.smooth.correction) > 0) drawn = clear_of_walls(r, now, drawn);
    if (static_cast<size_t>(me) < d.state.players.size())
      d.state.players[static_cast<size_t>(me)].origin = drawn;
    // A crouch the prediction took (cr_player_collision's body) drops the eye by the body's drop.
    float eye = d.state.view_height;
    if (const sh::BodyBoxes* body = settings_of(qj.end).body; body != nullptr && r.ahead.ducked)
      eye -= body->crouch_eye_drop;
    if (!d.state.intermission) d.state.eye = {drawn.x, drawn.y, drawn.z + eye};
  }
  see_followed(r, wall_s);
  if (r.predicted) {
    std::string w_rank = r.setting ? r.setting("w_rank") : std::string();
    for (const auto& [k, v] : r.extra_info)
      if (k == "w_rank" && w_rank.empty()) w_rank = v;
    weapon_predict(r.weapon, qj.end, d.state, r.ahead.waterlevel, r.prediction, w_rank);
  } else {
    r.weapon.on = false;
    r.weapon.played_to = moves_applied(qj.end);
    r.weapon.fired.clear();
  }
  remote_lerp_entities(r, draw_s);
  remote_draw_movers_ahead(r);
  if (!r.predicted) r.ahead_count = 0;
  own_ahead(r, d.state, draw_s);
  if (!any || d.state.map.empty()) return RemoteStep::waiting;
  // The level is loaded once the files it needs are here: while its map or models still come
  // (the content fetched before prespawn, or the model list in pieces) the window shows the
  // console.
  if (qj.end.prespawn_held || !qj.end.lists_done) return RemoteStep::waiting;
  if (d.state.levels != r.levels || (r.kept && qj.end.begun)) {
    r.levels = d.state.levels;
    if (qj.end.begun) r.kept = false;  // what was fetched joining is read with the level
    return RemoteStep::new_level;
  }
  return RemoteStep::frame;
}

void q1_remote_start(Remote& r, const JoinConfig& cfg) {
  Q1Join& qj = q1_join(r);
  qj.typing_told = false;  // a new server was told nothing
  qj.typing_told_s = -1;
  ClientConfig c = quake_config(cfg);
  if (qj.given) {  // QuakeWorld's own asks kept as given, the join's part as the join passed it
    c = *qj.given;
    static_cast<JoinConfig&>(c) = cfg;
    qj.given.reset();
  }
  if (r.server.port == kPortNetQuake) {  // a server of Quake's own protocol 15
    nq_remote_start(r, c);
    return;
  }
  q1_join(r).nq.reset();
  quake_start(r, c);
}

bool remote_connect(Remote& r, const std::string& address, const ClientConfig& cfg,
                    std::string& error) {
  q1_join(r).given = std::make_unique<ClientConfig>(cfg);
  const bool ok = remote_connect(r, address, static_cast<const JoinConfig&>(cfg), error);
  q1_join(r).given.reset();  // not taken: another game's join
  return ok;
}

void remote_start(Remote& r, gn::Transport& t, const gn::Address& server, const ClientConfig& cfg) {
  q1_join(r).given = std::make_unique<ClientConfig>(cfg);
  remote_start(r, t, server, static_cast<const JoinConfig&>(cfg));
  q1_join(r).given.reset();
}

void q1_remote_stop(Remote& r) {
  Q1Join& qj = q1_join(r);
  // The player's own copy of the map read again (another version was drawn while joined).
  if (r.use_map && qj.end.models.size() >= 2) r.use_map(qj.end.models[1], "");
  if (qj.nq) {
    nq_stop(*qj.nq, r.now_us);  // the disconnect byte, once
    qj.nq.reset();
    return;
  }
  if (qj.end.stage == ClientStage::signon || qj.end.stage == ClientStage::active) {
    client_command(qj.end, "drop");
    for (int i = 0; i < 3; i++) {  // the reliable drop, sent until it is surely out
      r.now_us += kTickUs;
      client_tick(qj.end, r.now_us);
    }
  }
  qj.end.record = nullptr;
}

JoinedEnd* q1_remote_end(Remote& r) {
  Q1Join& qj = q1_join(r);
  if (qj.nq) return qj.nq.get();
  return &qj.end;
}

void q1_remote_command(Remote& r, const std::string& line) {
  Q1Join& qj = q1_join(r);
  if (qj.nq)
    nq_command(*qj.nq, line);
  else
    client_command(qj.end, line);
}

std::string q1_remote_foot(const Remote& r, double& progress) {
  const Q1Join& qj = q1_join(r);
  const std::string& map = r.demo.state.map;
  const std::string loading = map.empty() ? "Loading..." : "Loading " + map + "...";
  if (qj.nq) return qj.nq->stage == ClientStage::signon ? loading : std::string();
  const QwClientEnd& c = qj.end;
  if (c.stage == ClientStage::active || c.stage == ClientStage::dropped) return {};
  if (std::string web = remote_coming_by_web(c.web, progress); !web.empty()) return web;
  if (c.dl.active) {
    int percent = c.dl.percent;
    if (c.dl.chunked && !c.dl.have.empty())
      percent = static_cast<int>(std::count(c.dl.have.begin(), c.dl.have.end(), true) * 100 /
                                 static_cast<std::ptrdiff_t>(c.dl.have.size()));
    return remote_coming(c.dl.name, percent, progress);
  }
  return c.stage == ClientStage::signon ? loading : std::string();
}

bool q1_remote_fetching(const Remote& r, client::JoinShown& shown) {
  const Q1Join& qj = q1_join(r);
  if (qj.nq) return false;  // a single-player protocol server sends no files
  const QwClientEnd& c = qj.end;
  if (c.stage == ClientStage::active || c.stage == ClientStage::dropped) return false;
  if (ge::classic::content::WebProgress web; ge::classic::content::web_progress(c.web, web)) {
    remote_fetching_web(web, shown);
    return true;
  }
  if (!c.dl.active) return false;
  shown.file = c.dl.name;
  if (c.dl.chunked) {
    const auto have = std::count(c.dl.have.begin(), c.dl.have.end(), true);
    shown.size = c.dl.size;
    shown.got = std::min<int64_t>(int64_t{have} * kChunkBytes, std::max(c.dl.size, 0));
  } else {
    shown.got = static_cast<int64_t>(c.dl.bytes.size());
    shown.size = remote_size_by_share(shown.got, c.dl.percent);
  }
  return true;
}

bool q1_remote_live_mic(const Remote& r) {
  const Q1Join& qj = q1_join(r);
  return !qj.nq && qj.end.cfg.live_mic && qj.end.ext.has(ExtFamily::x2, kX2Voice);
}

bool q1_remote_spectator(const Remote& r) { return q1_join(r).end.cfg.spectator; }

void q1_remote_user_info(Remote& r) { quake_user_info(r); }

const ge::hud::NetHistory* q1_remote_net(const Remote& r) {
  const Q1Join& qj = q1_join(r);
  return qj.nq ? nullptr : &qj.end.net;
}

bool q1_remote_trouble(const Remote& r) {
  const Q1Join& qj = q1_join(r);
  if (qj.nq)
    return qj.nq->stage == ClientStage::active && qj.nq->heard_us >= 0 &&
           r.now_us - qj.nq->heard_us >= 300000;
  const Channel& ch = qj.end.ch;
  return qj.end.stage == ClientStage::active &&
         ch.outgoing_sequence - 1 - ch.incoming_acknowledged >= 63;
}

void q1_remote_console(Remote& r, ge::console::Console& con) {
  Q1Join& qj = q1_join(r);
  // cam_hightrack while spectating, as in a demo and on TV (qw_follow.hpp's QwHandFollow::high).
  if (std::exchange(qj.follow.high_dropped, false))
    con.cvars().set("cam_hightrack", "0", ge::console::Source::code);
  const ge::console::Cvar* high = con.cvars().find("cam_hightrack");
  qj.follow.high = high != nullptr && high->on();
  // A server browser's commands from this machine (`localid`), and the id it got wrong cleared.
  if (std::exchange(qj.end.localid_refused, false)) con.execute("localid \"\"");
  for (const std::string& line : std::exchange(qj.end.local_commands, {})) con.execute(line);
}

void q1_remote_status(const Remote& r, std::vector<std::string>& lines) {
  const Q1Join& qj = q1_join(r);
  if (qj.nq) return;
  lines.push_back("  in " + std::to_string(qj.end.datagrams_in) + " packets, " +
                  std::to_string(qj.end.bytes_in) + " bytes; out " +
                  std::to_string(qj.end.bytes_out) + " bytes; " +
                  std::to_string(qj.end.ch.dropped) + " dropped");
  if (r.predicted)
    lines.push_back("  predicting " + std::to_string(r.replayed) + " moves ahead of the server, " +
                    std::to_string(static_cast<int>(sh::length(r.smooth.correction))) +
                    " units of correction left");
  else
    lines.push_back(!r.predict ? "  not predicting (cl_predict 0)"
                               : "  not predicting yet (no level loaded or not playing)");
  lines.push_back("  " + std::to_string(r.others) + " other players run ahead (at most " +
                  std::to_string(r.others_msec) + " ms), " + std::to_string(r.lerped) +
                  " entities drawn between frames; round trip " +
                  std::to_string(static_cast<int>(qj.end.latency * 1000)) + " ms");
}

void q1_remote_commands(ge::console::Console& con, Remote& r) {
  using Con = ge::console::Console;
  using Args = ge::console::Args;
  // `user <name|id>`: one player's user info on the QuakeWorld server joined, as the server last
  // told it, a key a line in a column of 20; the first by user id or exact name.
  con.add_command(
      "user", "user <name|id>: Prints one player's user info on the server you joined.",
      [&r](Con& c, const Args& a) {
        if (a.size() != 2) {
          c.print("user <name|id>: Prints one player's user info on the server you joined.");
          return;
        }
        if (!r.active || !q1_joined(r) || q1_nq(r) != nullptr) {
          c.print("You aren't on a QuakeWorld server.");
          return;
        }
        const QwClientEnd& e = q1_join(r).end;
        const int id = std::atoi(a[1].c_str());
        for (int i = 0; i < 32; i++) {
          const std::string& info = e.userinfos[i];
          const std::string name = info_get(info, "name");
          if (name.empty() || (e.userids[i] != id && name != a[1])) continue;
          std::vector<std::pair<std::string, std::string>> pairs;
          info_pairs(info, pairs);
          for (const auto& [k, v] : pairs) {
            std::string line = k;
            line.append(k.size() < 20 ? 20 - k.size() : 0, ' ');
            line += v;
            c.print(line);
          }
          return;
        }
        c.print("No player by that name or id is on the server.");
      });
  con.set_command_related("user", "users userinfo");
}

}  // namespace shooters_edge::net
