// The QuakeWorld server reading its clients (qw_server.hpp): the strafes guarded, the moves read
// into the mod's frame, the voice relayed, a client's packet and its clc messages, the lag
// rewound for a shot, and what the server sends back to one client.
//
// ge:summary The QuakeWorld server reading clients: moves, voice, clc messages, lag rewind, replies
// ge:keywords clc-dispatch move-checksum strafe-guard lag-rewind voice-relay stuff client-print
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/games/q1/net/qw_server_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_server;

namespace detail::qw_server {

// The packet's commands the loop will run (the lost ones' copies first, as it runs them) through
// the safe strafe; the two it ran last packet stay as guarded, so the copies agree.
void guard_strafes(int n, StrafeGuard& g, sh::Packet& p) {
  const uint32_t lost = g.seq == 0 ? 0 : p.sequence - g.seq - 1;
  if (lost == 0 && g.seq != 0) {
    p.cmds[0] = g.last[0];
    p.cmds[1] = g.last[1];
  } else {
    if (lost > 1) p.cmds[0].side = safe_strafe(g, p.cmds[0].side, n);
    if (lost > 0) p.cmds[1].side = safe_strafe(g, p.cmds[1].side, n);
  }
  p.cmds[2].side = safe_strafe(g, p.cmds[2].side, n);
  g.seq = p.sequence;
  g.last[0] = p.cmds[1];
  g.last[1] = p.cmds[2];
}

// A move's three commands (the newest last) under its sequence, `acked` the newest server frame
// the client had: into the loop's packets, through the guards every move passes.
void take_move(QwServer& s, int slot, const sh::MoveCmd (&cmds)[3], uint32_t sequence,
               uint32_t acked) {
  QwClient& c = s.clients[slot];
  if (c.state != ConnState::spawned || !s.game->sv.clients[static_cast<size_t>(slot)].active)
    return;
  sh::Packet p;
  p.client = slot;
  p.sequence = sequence;
  for (int i = 0; i < 3; i++) p.cmds[i] = cmds[i];
  ge::server::idle_move(c.idle, s.now, cmds[2].buttons, cmds[2].forward, cmds[2].side, cmds[2].up);
  if (!c.spectator) {
    const int msec[3] = {cmds[0].msec, cmds[1].msec, cmds[2].msec};
    ge::server::skew_packet(c.skew, s.now, sequence, msec);
  }
  if (s.buttons != nullptr && !c.spectator)
    for (sh::MoveCmd& cmd : p.cmds) cmd.buttons = s.buttons(s.game_ctx, slot, cmd.buttons);
  if (s.impulse != nullptr && !c.spectator)
    for (int i = 0; i < 3; i++)
      if (p.cmds[i].impulse != 0)
        p.cmds[i].impulse = s.impulse(s.move_ctx, slot, p.cmds[i].impulse, i == 2);
  if (s.cfg.safe_strafe > 0 && !c.spectator) guard_strafes(s.cfg.safe_strafe, c.strafe, p);
  // His moves made before he saw the server's turn of him go where he now faces.
  c.moves_turned += cp::lag_turn_moves(c.lag, sequence, acked, p.cmds);
  c.last_yaw = cmds[2].angles.y;
  const ServerFrame& had = c.frames[acked & 63];
  if (had.sequence == acked) c.turns_taken = std::max(c.turns_taken, had.turns);
  if (s.game->turns_by_offset) p.turns_taken = c.turns_taken;
  s.packets.push_back(p);
}

// A move through the node (qw_native_ents.hpp): the two before it the ones that came before it,
// as a classic packet carries them.
void take_native_move(QwServer& s, int slot, const NativeMove& m) {
  QwClient& c = s.clients[slot];
  if (!c.native_moves) {
    c.native_moves = true;
    c.moved_before[0] = c.moved_before[1] = m.cmd;
  }
  const sh::MoveCmd cmds[3] = {c.moved_before[0], c.moved_before[1], m.cmd};
  c.moved_before[0] = c.moved_before[1];
  c.moved_before[1] = m.cmd;
  c.moved = m.sequence;
  c.moves++;
  if (s.pov != nullptr) pov_move(*s.pov, s, slot, cmds, m.sequence);
  c.heard = true;  // answered with a frame, as a classic packet is: his classic ones go quieter
  // The frame he had, widened from its low 16 bits by the frames sent him since.
  const uint32_t sent = c.ch.outgoing_sequence;
  uint32_t acked = (sent & ~0xffffu) | m.acked;
  if (acked > sent) acked -= 0x10000u;
  take_move(s, slot, cmds, m.sequence, acked);
}

// A move: the checksum's verdict, then the loop's packet.
void read_move(QwServer& s, int slot, const ClcMsg& m, const uint8_t* payload, bool& moved) {
  QwClient& c = s.clients[slot];
  if (moved) return;  // at most one move a packet
  moved = true;
  if (c.native_moves) {  // his moves come through the node: each is run once
    c.classic_moves_ignored++;
    return;
  }
  if (s.pov != nullptr) pov_move(*s.pov, s, slot, m.cmds, c.ch.incoming_sequence);
  c.moves++;
  if (s.cfg.verify_move_checksum) {
    const uint8_t want =
        move_checksum(payload + m.body_at, m.body_end - m.body_at, c.ch.incoming_sequence);
    if (want != m.checksum) {
      c.moves_bad_checksum++;
      return;
    }
  } else {
    c.moves_unchecked++;
  }
  c.loss_pct = m.loss;
  const sh::MoveCmd cmds[3] = {m.cmds[0], m.cmds[1], m.cmds[2]};
  take_move(s, slot, cmds, c.ch.incoming_sequence, c.ch.incoming_acknowledged);
}

// A client's voice relayed to those who hear it, and into a multiview recording.
void relay_voice(QwServer& s, int slot, const ClcMsg& m) {
  const QwClient& c = s.clients[slot];
  if (!s.cfg.voice || !c.ext.has(ExtFamily::x2, kX2Voice) || c.state != ConnState::spawned ||
      m.data.size() > kMostVoiceBytes) {
    s.counts.voice_refused++;
    return;
  }
  s.counts.voice_in++;
  SvcMsg v;
  v.id = svc::voice;
  v.ints = {slot, m.gen, m.seq};
  v.data = m.data;
  uint8_t buf[kMaxMsgLen + 8];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  write_svc(w, v, WireCtx{});
  for (int j = 0; j < sh::kMaxClients && !w.overflow; j++) {
    QwClient& d = s.clients[j];
    if ((j == slot && !s.cfg.voice_echo) || d.state != ConnState::spawned ||
        !d.ext.has(ExtFamily::x2, kX2Voice) || talk_mutes(d.talk, slot))
      continue;
    // By the talker's target (qw_talk.hpp): everyone, his team, the players near, one.
    if (j != slot && !talk_hears(s, slot, j, c.talk.to, c.talk.one)) continue;
    if (d.local) {  // the listen server's own player: handed over, no packet carries it
      if (s.local_voice == nullptr) continue;
      s.local_voice(s.local_ctx, j, v);
      s.counts.voice_out++;
      continue;
    }
    if (d.datagram.size() + w.size > kMaxMsgLen / 2) {
      s.counts.voice_dropped++;
      continue;
    }
    d.datagram.insert(d.datagram.end(), buf, buf + w.size);
    s.counts.voice_out++;
  }
  if (s.mvd) mvd_voice(*s.mvd, v);
  for (MultiviewRecorder* r : s.streams) mvd_voice(*r, v);
}

namespace {

// THE REPLY CARRIES THE NUMBER OF THE PACKET IT ANSWERS. A classic client looks up what it asked
// of a frame (which older frame to be sent the changes since, or a whole one) by the frame's own
// number, so a reply under any other number is read against the wrong entities. Each packet says
// anew whether changes will do: silence asks for the whole list. A packet a later one overtook
// before it was answered is told as choked, not left to look lost.
void answer_by_number(QwClient& c) {
  if (c.native_moves) {  // his frames come through the node, numbered on their own
    c.heard = true;
    return;
  }
  if (c.heard) c.chokecount++;
  c.delta_byte = -1;
  c.heard = c.ch.outgoing_sequence <= c.ch.incoming_sequence;  // else it waits to catch up
  if (c.heard) c.ch.outgoing_sequence = c.ch.incoming_sequence;
}

}  // namespace

void handle_packet(QwServer& s, int slot, const uint8_t* data, size_t size) {
  QwClient& c = s.clients[slot];
  size_t at = 0;
  if (!channel_process(c.ch, data, size, s.now, at)) return;
  answer_by_number(c);
  ServerFrame& acked = c.frames[c.ch.incoming_acknowledged & 63];
  if (acked.sequence == c.ch.incoming_acknowledged && acked.sequence != 0 && acked.sent > 0) {
    const double ping = s.now - acked.sent;
    c.ping_s = c.ping_samples == 0 ? ping : c.ping_s + (ping - c.ping_s) / 16.0;
    c.ping_samples++;
    acked.sent = -acked.sent;  // counted once
    // The rules read it too (the weapon state's ping byte, a program's `ping` info).
    if (slot >= 0 && slot < ge::shooter::kMaxClients)
      s.game->clients[slot].ping_ms = static_cast<int>(ge::core::num::round(c.ping_s * 1000));
  }
  // The hold toward the minimum ping (sv_minping), 1 ms a packet; never for a spectator.
  if (s.cfg.min_ping_ms > 0 && !c.spectator && !s.game->paused && c.ping_samples > 0) {
    const double ms = c.ping_s * 1000;
    if (ms < s.cfg.min_ping_ms) c.hold_s = std::min(1.0, c.hold_s + 0.001);
    if (ms > s.cfg.min_ping_ms + 1) c.hold_s = std::max(0.0, c.hold_s - 0.001);
  } else if (s.cfg.min_ping_ms <= 0 || c.spectator) {
    c.hold_s = 0;
  }
  gn::Reader r = gn::make_reader(data, size);
  r.at = at;
  bool moved = false;
  while (remaining(r) > 0) {
    ClcMsg m;
    std::string error;
    if (!read_clc(r, m, error)) {
      qw_drop(s, slot, error);
      return;
    }
    switch (m.id) {
      case clc::move:
        read_move(s, slot, m, data, moved);
        break;
      case clc::stringcmd:
        string_command(s, slot, m.text);
        if (c.state == ConnState::free) return;
        break;
      case clc::delta:
        c.delta_byte = m.delta;
        break;
      case clc::tmove:
        if (c.spectator && c.rules_active)
          s.game->sv.edicts[static_cast<size_t>(slot) + 1].origin = m.origin;
        break;
      case clc::upload:
        qw_upload_block(s, slot, m);
        break;
      case clc::voice:
        relay_voice(s, slot, m);
        break;
      case clc::ge_clock:
        if (s.pov != nullptr) pov_clock(*s.pov, s, slot, m.clock_first, m.clock);
        break;
      default:
        break;
    }
  }
}

// The players a rewind moves (sh::antilag_rewind's bodies), by slot.
struct LagBodies {
  QwServer& s;
  sh::Edict& body(int j) const { return s.game->sv.edicts[static_cast<size_t>(j) + 1]; }
  int count() const { return sh::kMaxClients; }
  bool meets(int j) const {
    return s.clients[j].rules_active && !s.clients[j].spectator && body(j).health > 0;
  }
  sh::AntilagPlace at(int j) const { return {body(j).origin, body(j).mins, body(j).maxs}; }
  void put(int j, const sh::AntilagPlace& p) const { sh::set_origin(s.game->sv, j + 1, p.origin); }
};

// Puts the players a rewind moved back where they are.
void lag_restore(QwServer& s) {
  LagBodies bodies{s};
  sh::antilag_restore(bodies, s.lag_moved);
}

// Moves each other live player to where client `me` saw him; false when `me` is not rewound (a
// bot, not in the game, or his userinfo's `cl_antilag 0`).
bool lag_move(QwServer& s, int me) {
  if (me < 0 || me >= sh::kMaxClients) return false;
  const QwClient& sc = s.clients[me];
  if (sc.state != ConnState::spawned || sc.local) return false;  // a bot aims at where players are
  if (!sh::antilag_wanted(info_get(sc.userinfo, "cl_antilag"))) return false;
  const ServerFrame& f = sc.frames[sc.ch.incoming_acknowledged & 63];
  const double acked = f.sequence == sc.ch.incoming_acknowledged ? f.server_time : s.game->sv.time;
  const std::string maxfps = info_get(s.serverinfo, "maxfps");
  const double target =
      sh::antilag_target(acked, sc.ping_s, maxfps.empty() ? 77 : std::atoi(maxfps.c_str()),
                         s.game->sv.time, s.cfg.antilag_exact, s.cfg.antilag_max_ms / 1000.0);
  s.lag_rewinds++;
  LagBodies bodies{s};
  sh::antilag_rewind(bodies, s.lag_moved, me, [&](int j, sh::AntilagPlace& at) {
    return sh::antilag_place(sh::antilag_ring(s.antilag, j), target, bodies.body(j).velocity, at);
  });
  return true;
}

// Moves each other live player to where the shooter saw him (begin) or back (end). The saved
// origins live in the server: one lagged trace at a time, restored before it returns.
void lag_rewind(void* ctx, int shooter, bool begin) {
  QwServer& s = *static_cast<QwServer*>(ctx);
  if (begin)
    lag_move(s, shooter - 1);
  else
    lag_restore(s);
}

// A missile's flight (sh::Server::lag_push): a toss, bounce or fly mover owned by a player is
// moved against the players where its owner saw them, when it carries the lag flag (65536) or
// with sv_antilag 2 and sv_antilag_projectiles.
bool lag_push(void* ctx, sh::Server& sv, int e, bool begin) {
  QwServer& s = *static_cast<QwServer*>(ctx);
  if (!begin) {
    lag_restore(s);
    return false;
  }
  const sh::Edict& m = sv.edicts[static_cast<size_t>(e)];
  if (m.movetype != sh::kMovetypeToss && m.movetype != sh::kMovetypeBounce &&
      m.movetype != sh::kMovetypeFly && m.movetype != sh::kMovetypeFlyMissile)
    return false;
  const bool flagged = (m.flags & sh::kAntilagFlag) != 0;
  if (!flagged && !(s.cfg.antilag >= 2 && s.cfg.antilag_projectiles)) return false;
  if (m.owner < 1 || m.owner > sh::kMaxClients) return false;
  return lag_move(s, m.owner - 1);
}

}  // namespace detail::qw_server

void send_oob(QwServer& s, const gn::Address& to, const uint8_t* data, size_t size) {
  gn::transport_send(*s.transport, to, data, size, static_cast<int64_t>(s.now * 1e6));
  s.counts.oob_out++;
  s.counts.datagrams_out++;
  s.counts.bytes_out += static_cast<int64_t>(size);
}

void send_oob_print(QwServer& s, const gn::Address& to, const std::string& text) {
  // A long text goes in several packets, each under the smallest MTU.
  size_t at = 0;
  do {
    const size_t n = text.size() - at < kMinMtu - 10 ? text.size() - at : kMinMtu - 10;
    std::vector<uint8_t> buf = {0xff, 0xff, 0xff, 0xff, 'n'};
    buf.insert(buf.end(), text.begin() + static_cast<std::ptrdiff_t>(at),
               text.begin() + static_cast<std::ptrdiff_t>(at + n));
    buf.push_back(0);
    send_oob(s, to, buf.data(), buf.size());
    at += n;
  } while (at < text.size());
}

void reliable_bytes(QwServer& s, int slot, const uint8_t* data, size_t size) {
  QwClient& c = s.clients[slot];
  if (c.state == ConnState::free || c.local) return;
  channel_reliable(c.ch, data, size);
}

void reliable_svc(QwServer& s, int slot, const SvcMsg& m) {
  uint8_t buf[kMaxMsgLen];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  WireCtx ctx;
  ctx.ext = s.clients[slot].ext;
  ctx.chunked = ctx.ext.has(ExtFamily::x, kXChunkedDl);
  write_svc(w, m, ctx);
  if (!w.overflow) reliable_bytes(s, slot, buf, w.size);
}

void stuff(QwServer& s, int slot, const std::string& text) {
  SvcMsg m;
  m.id = svc::stufftext;
  m.strings = {text};
  reliable_svc(s, slot, m);
}

void client_print(QwServer& s, int slot, int level, const std::string& text) {
  if (s.clients[slot].local) {
    if (s.local_print != nullptr) s.local_print(s.local_ctx, slot, level, text);
    return;
  }
  if (!ge::classic::protocol::print_reaches(level, s.clients[slot].msg_level, true)) return;
  SvcMsg m;
  m.id = svc::print;
  m.ints = {level};
  m.strings = {text};
  reliable_svc(s, slot, m);
}

}  // namespace shooters_edge::net
