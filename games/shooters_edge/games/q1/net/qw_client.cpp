// The scripted QuakeWorld client (qw_client.hpp): the connectionless start, the moves' settings
// and clock, and the tick that reads the server and sends the moves.
//
// ge:summary The scripted QuakeWorld client's steps: start, the tick, the clock and the moves
// ge:keywords client_tick client_start client_command default_script move-clock
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/games/q1/net/qw_client.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "shooters_edge/games/q1/net/qw_client_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_client;

namespace detail::qw_client {

// The move's settings the server info tells, read afresh: a key gone is its default again.
void read_told_move(QwClientEnd& c) {
  sh::ServerSettings told;
  std::vector<std::pair<std::string, std::string>> pairs;
  if (info_pairs(c.serverinfo, pairs))
    for (const auto& [key, value] : pairs) sh::take_told(told, key, value);
  c.told_move = told.move;
  // Another engine's server may name these keys for people to read, its server data the truth.
  const bool ours = !info_get(c.serverinfo, "*ge_ext").empty();
  for (size_t i = 0; i < kMoveVars.size(); i++) {
    const std::string value = ours ? info_get(c.serverinfo, std::string(kMoveVars[i])) : "";
    char* end = nullptr;
    const float v = std::strtof(value.c_str(), &end);
    c.movevars_told[i].reset();
    if (!value.empty() && *end == '\0' && std::isfinite(v)) c.movevars_told[i] = v;
  }
}

constexpr double kFullLink = 0.75;  // of the rate asked for: what comes in on a full link
constexpr double kHeldS = 0.035;    // moves overtaken on their way up rarely span so long

void meter_in(QwClientEnd& c, int bytes) {
  c.in_rate_bytes += bytes;
  const double passed = c.now - c.in_rate_at;
  if (passed < 1) return;
  c.in_rate = static_cast<double>(c.in_rate_bytes) / passed;
  c.in_rate_at = c.now;
  c.in_rate_bytes = 0;
}

// Whether the `told` packets before the one that answers move `ack` were held back for the rate.
// A classic server says "held back" of a move the next one overtook before it was answered as well
// (two that bunched on a shaky line, or that one slow frame sent together), so the line must carry
// about the rate asked for, or have held them for long (a server with a lower limit of its own).
// Our own protocol's server says it of the rate alone.
bool full_link(const QwClientEnd& c, uint32_t ack, uint32_t told) {
  if (told == 0) return false;
  if (c.native_moved || (c.cfg.rate > 0 && c.in_rate > kFullLink * c.cfg.rate)) return true;
  const uint32_t first = ack - told;
  return told < 64 && c.sent_seq[first & 63] == first && c.sent_seq[ack & 63] == ack &&
         c.sent_at[ack & 63] - c.sent_at[first & 63] > kHeldS;
}

std::string hex32(uint32_t v) {
  char b[16];
  std::snprintf(b, sizeof b, "0x%x", v);
  return b;
}

void send_raw(QwClientEnd& c, const uint8_t* data, size_t size) {
  gn::transport_send(*c.transport, c.server, data, size, static_cast<int64_t>(c.now * 1e6));
  c.bytes_out += static_cast<int64_t>(size);
}

void send_oob_text(QwClientEnd& c, const std::string& text) {
  std::vector<uint8_t> b = {0xff, 0xff, 0xff, 0xff};
  b.insert(b.end(), text.begin(), text.end());
  b.push_back(0);
  send_raw(c, b.data(), b.size());
}

std::string userinfo_of(const QwClientEnd& c) {
  std::string u;
  info_set(u, "name", c.cfg.name);
  info_set(u, "skin", c.cfg.skin);
  if (!c.cfg.model.empty()) info_set(u, "model", c.cfg.model);
  info_set(u, "topcolor", std::to_string(c.cfg.topcolor));
  info_set(u, "bottomcolor", std::to_string(c.cfg.bottomcolor));
  info_set(u, "rate", std::to_string(c.cfg.rate));
  info_set(u, "msg", std::to_string(c.cfg.msg));
  if (c.cfg.noaim) info_set(u, "noaim", "1");
  if (!c.cfg.team.empty()) info_set(u, "team", c.cfg.team);
  if (!c.cfg.w_switch.empty()) info_set(u, "w_switch", c.cfg.w_switch);
  if (!c.cfg.b_switch.empty()) info_set(u, "b_switch", c.cfg.b_switch);
  if (c.cfg.spectator)
    info_set(u, "spectator", c.cfg.spectator_password.empty() ? "1" : c.cfg.spectator_password);
  if (c.cfg.speedjump)
    info_set(u, "cl_speedjump", "1");  // a server that does not know it ignores it
  if (!c.cfg.password.empty()) info_set(u, "password", c.cfg.password);
  if (!c.cfg.prx.empty()) info_set(u, "prx", c.cfg.prx);
  if (!c.cfg.ruleset.empty() && c.cfg.ruleset != "default")
    info_set(u, std::string(ge::classic::ruleset_info_key(false)), c.cfg.ruleset);
  for (const auto& [k, v] : c.cfg.extra_info)
    if (info_get(u, k).empty()) info_set(u, k, v);
  if (c.cfg.ask[ExtFamily::z]) info_set(u, "*z_ext", std::to_string(c.cfg.ask[ExtFamily::z]));
  if (c.cfg.ask[ExtFamily::ge]) info_set(u, "*ge_ext", std::to_string(c.cfg.ask[ExtFamily::ge]));
  return u;
}

void send_connect(QwClientEnd& c) {
  std::string t = "connect " + std::to_string(kProtocolVersion) + " " +
                  std::to_string(c.cfg.qport) + " " + std::to_string(c.challenge) + " \"" +
                  userinfo_of(c) + "\"\n";
  if (c.cfg.mode == ClientExtMode::lines)
    for (ExtFamily f : {ExtFamily::x, ExtFamily::x2, ExtFamily::mvd}) {
      const uint32_t bits = c.cfg.ask[f] & c.offered[f];
      if (bits) t += hex32(family_magic(f)) + " " + hex32(bits) + "\n";
    }
  send_oob_text(c, t);
}

}  // namespace detail::qw_client

sh::MoveCmd default_script(int tick, int seed) {
  // Runs and turns in a slow circle, strafes every other second, jumps and fires now and then.
  sh::MoveCmd c;
  const int t = tick + seed * 37;
  c.angles = {sh::quantize_angle(static_cast<float>((t / 7) % 20) - 10.0f),
              sh::quantize_angle(static_cast<float>((t * 2) % 360) - 180.0f), 0};
  c.forward = sh::quantize_axis(400);
  c.side = sh::quantize_axis((t / 77) % 2 ? 200.0f : -200.0f);
  if (t % 154 < 3) c.buttons |= sh::kButtonJump;
  if (t % 100 < 2) c.buttons |= sh::kButtonAttack;
  return c;
}

namespace {

// The node opened through the rendezvous by the listing's session (ClientConfig::reach_session),
// with the token a sealed host wants; the game's transport is the tunnel's from then on.
bool open_reached(QwClientEnd& c, const gn::ConnectToken* token) {
  gn::ReachConfig rc;
  rc.rendezvous = c.cfg.rendezvous;
  rc.session = c.cfg.reach_session;
  rc.seed = static_cast<uint64_t>(c.cfg.seed) * 40503u + 3u;
  rc.sealed = token != nullptr;
  if (token != nullptr) rc.token = *token;
  c.tunnel = std::make_unique<gn::Tunnel>();
  if (!gn::tunnel_reach(*c.tunnel, *c.outer, c.server, rc,
                        native_config(static_cast<uint64_t>(c.cfg.seed) * 2654435761u + 7u),
                        static_cast<int64_t>(c.now * 1e6))) {
    c.tunnel.reset();
    return false;
  }
  c.transport = &c.tunnel->inner;
  return true;
}

}  // namespace

void client_start(QwClientEnd& c, gn::Transport& t, const gn::Address& server,
                  const ClientConfig& cfg, double now) {
  c = QwClientEnd{};
  c.cfg = cfg;
  c.transport = &t;
  c.outer = &t;
  c.server = server;
  c.now = now;
  if (cfg.native && cfg.reach_session != 0 && cfg.rendezvous.family != gn::Family::none) {
    if (cfg.reach_host != 0) {  // a sealed node: the window's account buys the token first
      c.join.waiting = true;
      c.join.host_id = cfg.reach_host;
      c.join.tag = tag_text(cfg.reach_tag);
      c.join.since = now;
    } else {
      open_reached(c, nullptr);
    }
  }
  if (cfg.voice) {
    c.cfg.ask[ExtFamily::x2] |= kX2Voice;
    voice_out_open(c.voice);
    if (!cfg.live_mic)
      c.speech = cfg.speech ? *cfg.speech
                            : gn::voice_trial_speech(static_cast<uint32_t>(cfg.seed) * 7919u + 17u,
                                                     6.0, 100.0 + 25.0 * (cfg.seed % 5));
  }
}

void client_rcon(QwClientEnd& c, const std::string& password, const std::string& line) {
  send_oob_text(c, "rcon \"" + password + "\" " + line + "\n");
}

void qw_voice_target(QwClientEnd& c, const std::string& word) {
  if (word.empty() || word == c.voice_to) return;
  c.voice_to = word;
  if (c.begun) client_command(c, "voicetarg " + word);
}

void client_command(QwClientEnd& c, const std::string& line) {
  uint8_t buf[1100];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  write_byte(w, clc::stringcmd);
  write_string(w, line);
  channel_reliable(c.ch, buf, w.size);
}

void client_upload_start(QwClientEnd& c, std::vector<uint8_t> picture) {
  c.up.asked = false;
  if (picture.empty()) {
    client_command(c, "snap");
    return;
  }
  c.up.said.push_back("Upload starting of " + std::to_string(picture.size()) + "...");
  c.up.data = std::move(picture);
  c.up.at = 0;
  c.up.sending = true;
  send_upload_block(c);
}

sh::MoveSettings client_move_settings(const QwClientEnd& c) {
  sh::MoveSettings m = c.told_move;
  float v[kMoveVars.size()] = {};
  for (size_t i = 0; i < kMoveVars.size(); i++) v[i] = c.movevars_told[i].value_or(c.movevars[i]);
  m.gravity = v[0];
  m.stopspeed = v[1];
  m.maxspeed = v[2];
  m.spectatormaxspeed = v[3];
  m.accelerate = v[4];
  m.airaccelerate = v[5];
  m.wateraccelerate = v[6];
  m.friction = v[7];
  m.waterfriction = v[8];
  ge::classic::q1_plays(m);  // the game's own move, as its servers run
  return m;
}

sh::ServerSettings client_original_settings(const QwClientEnd& c) {
  sh::ServerSettings set;
  set.move = client_move_settings(c);
  ge::classic::q1_plays(set);  // the game's own steps, as its servers run
  return set;
}

sh::NetPlayer client_net_player(const PlayerState& p) {
  sh::NetPlayer n;
  const float at[3] = {p.origin.x, p.origin.y, p.origin.z};
  const float speed[3] = {p.velocity.x, p.velocity.y, p.velocity.z};
  for (int i = 0; i < 3; i++) {
    n.origin8[i] = static_cast<int32_t>(at[i] * 8);
    n.velocity[i] = static_cast<int16_t>(speed[i]);
  }
  n.type = move_type_of(p);
  n.onground = p.onground;
  n.jump_held = p.pm == PmType::normal_jump_held;
  return n;
}

double client_move_rate(const QwClientEnd& c) {
  double server = std::atof(info_get(c.serverinfo, "maxfps").c_str());
  if (server <= 0) server = kServerMovesDefault;
  const int own = c.cfg.spectator ? c.cfg.physfps_spectator : c.cfg.physfps;
  const double rate = own > 0 ? std::min(static_cast<double>(own), server) : server;
  return std::max(rate, kLeastMoves);
}

namespace {

// A packet taken in or a command made, by the client's clock (kGeClock): kept through the signon,
// where the bit is not known yet, and dropped once joined to a server that did not offer it.
void clock_note(QwClientEnd& c, bool packet, uint32_t seq, const sh::MoveCmd& cmd = {}) {
  const bool live = c.ext.has(ExtFamily::ge, kGeClock);
  if (!live && c.stage == ClientStage::active) {
    c.clock_notes.clear();
    c.clock_sent.clear();
    return;
  }
  if (c.clock_notes.size() >= 1024) return;  // the server stopped acknowledging: kept at a cap
  c.clock_notes.push_back(
      {packet, false, static_cast<uint16_t>(seq & 0x3fff), static_cast<float>(c.now), cmd});
  c.clock_sent.push_back(0);
  c.clock_seq.push_back(seq);
}

// The notes the server has not yet had, as clc::ge_clock (those a packet it acknowledged carried
// are dropped first).
void write_clock(QwClientEnd& c, gn::Writer& w) {
  if (!c.ext.has(ExtFamily::ge, kGeClock)) return;
  size_t done = 0;
  while (done < c.clock_notes.size() && c.clock_sent[done] != 0 &&
         c.clock_sent[done] <= c.ch.incoming_acknowledged)
    done++;
  c.clock_notes.erase(c.clock_notes.begin(), c.clock_notes.begin() + static_cast<long>(done));
  c.clock_sent.erase(c.clock_sent.begin(), c.clock_sent.begin() + static_cast<long>(done));
  c.clock_seq.erase(c.clock_seq.begin(), c.clock_seq.begin() + static_cast<long>(done));
  c.clock_first = static_cast<uint16_t>(c.clock_first + done);
  if (c.clock_notes.empty()) return;
  // A command older than the three this move carries goes with its bytes: the packets that
  // carried it may all have been lost.
  const uint32_t oldest_carried = c.ch.outgoing_sequence - 2;
  const size_t room = w.capacity > w.size + 4 ? w.capacity - w.size - 4 : 0;
  ClcMsg m;
  m.id = clc::ge_clock;
  m.clock_first = c.clock_first;
  size_t used = 0;
  for (size_t i = 0; i < c.clock_notes.size() && m.clock.size() < 255; i++) {
    ClockNote note = c.clock_notes[i];
    note.has_cmd = !note.packet && c.clock_seq[i] < oldest_carried;
    const size_t bytes = note.has_cmd ? 6 + 20 : 6;  // a command against an empty one, at most
    if (used + bytes > room) break;                  // the rest wait for the next move
    used += bytes;
    m.clock.push_back(note);
  }
  const size_t n = m.clock.size();
  if (n == 0) return;
  write_clc(w, m);
  for (size_t i = 0; i < n; i++)
    if (c.clock_sent[i] == 0) c.clock_sent[i] = c.ch.outgoing_sequence;
}

}  // namespace

bool client_hold_move(QwClientEnd& c, double move_s) {
  if (c.cfg.c2spps <= 0) return false;
  const double cost = 1.0 / std::clamp(c.cfg.c2spps, kLeastPackets, kMostPackets);
  c.send_balance = std::clamp(c.send_balance + move_s, -kPacketBalanceS, kPacketBalanceS);
  bool impulse = false;
  for (int i = 0; i < std::clamp(c.cfg.c2s_impulse_backup, 0, 3); i++)
    impulse = impulse || c.cmds[2 - i].impulse != 0;
  if (c.send_balance <= 0 && c.held < kMostHeld && !impulse) {
    c.held++;
    c.moves_held++;
    return true;
  }
  c.held = 0;
  c.send_balance = std::max(c.send_balance - cost, -kPacketBalanceS);
  return false;
}

namespace {
void tick_body(QwClientEnd& c, int64_t now_us);
}

void client_tick(QwClientEnd& c, int64_t now_us) {
  if (c.tunnel) {
    gn::tunnel_update(*c.tunnel, now_us);
    if (!c.native_ents.on && gn::tunnel_joined(*c.tunnel))
      native_ents_join(c.native_ents, *c.tunnel->node, c.tunnel->server_peer);
    native_ents_tick(c.native_ents);
  }
  tick_body(c, now_us);
  if (c.tunnel) gn::tunnel_flush(*c.tunnel, now_us);
}

namespace {
void tick_body(QwClientEnd& c, int64_t now_us) {
  c.now = static_cast<double>(now_us) / 1e6;
  c.tick++;
  c.heard.clear();
  c.hurt.clear();
  gn::transport_pump(*c.transport, now_us);
  uint8_t buf[gn::kMaxDatagram];
  gn::Address from;
  while (true) {
    const int n = gn::transport_receive(*c.transport, buf, sizeof buf, from, now_us);
    if (n <= 0) break;
    const auto size = static_cast<size_t>(n);
    c.datagrams_in++;
    c.bytes_in += n;
    if (from != c.server) {
      if (is_out_of_band(buf, size) && size > 4 && buf[4] == 'B')
        command_packet(c, from, buf, size);
      continue;
    }
    if (is_out_of_band(buf, size) || (size == 1 && buf[0] == 'l')) {
      read_oob(c, buf, size);
      continue;
    }
    if (c.stage != ClientStage::signon && c.stage != ClientStage::active) continue;
    size_t at = 0;
    const uint32_t acked = c.ch.incoming_acknowledged;
    if (!channel_process(c.ch, buf, size, c.now, at)) continue;
    const uint32_t ack = c.ch.incoming_acknowledged;
    if (ack != acked && c.sent_seq[ack & 63] == ack) {
      c.latency = c.now - c.sent_at[ack & 63];
      c.latency_avg =
          c.latency_avg <= 0 ? c.latency : c.latency_avg + (c.latency - c.latency_avg) / 16;
    }
    const int64_t misses = c.delta_misses;
    clock_note(c, true, c.ch.incoming_sequence);
    if (c.ch.carried) {  // a recording keeps the header whole, as an uncarried link has it
      uint8_t whole[sizeof buf + 8];
      channel_whole_header(c.ch, whole);
      std::memcpy(whole + 8, buf + at, size - at);
      read_payload(c, whole, size - at + 8, 8);
    } else {
      read_payload(c, buf, size, at);
    }
    meter_in(c, n);
    // The frames the server says it held back are no loss.
    const uint32_t told = std::exchange(c.choked, 0u);
    const uint32_t held = std::min(c.ch.last_drop, told);
    c.ch.dropped -= held;
    if (full_link(c, ack, told)) ge::hud::net_choked(c.net, told);
    ge::hud::net_lost(c.net, c.ch.last_drop - held);
    ge::hud::net_arrived(c.net, c.latency > 0 ? c.latency * 1e3 : -1, c.delta_misses != misses);
    if (!c.error.empty()) {
      c.stage = ClientStage::dropped;
      c.refused = "could not read the server: " + c.error;
    }
  }
  if (!c.sent_on.empty()) {  // a server sent it elsewhere: the handshake again, there
    gn::Address to;
    const int sent = c.redirects + 1;
    if (sent > 3 || !gn::parse_address(c.sent_on, to)) {
      c.stage = ClientStage::dropped;
      c.refused = sent > 3 ? "sent from server to server too many times"
                           : "sent to an address that cannot be read: " + c.sent_on;
      c.sent_on.clear();
      return;
    }
    const ClientConfig cfg = c.cfg;
    client_start(c, *c.outer, to, cfg, c.now);
    c.redirects = sent;
    return;
  }
  if (wd::web_busy(c.web)) step_web(c);
  if (c.repo.state == ge::shooter::MapRepoState::running &&
      ge::shooter::map_repo_step(c.repo, c.now)) {
    take_map_repo(c);
    next_content_or_prespawn(c);
  }
  // A match behind a router the rendezvous could not get us through: its listed address answers
  // no stranger, so asking it again would only wait forever. Said, so the player can pick another.
  if (c.cfg.reach_session != 0 && c.tunnel && c.tunnel->failed && c.tunnel->reach &&
      (c.stage == ClientStage::challenge || c.stage == ClientStage::connect)) {
    c.stage = ClientStage::dropped;
    c.refused = reach_refusal(c.tunnel->reach->why);
    return;
  }
  // A connected server that has gone quiet: given up, so the game can say so and leave.
  if ((c.stage == ClientStage::signon || c.stage == ClientStage::active) && c.cfg.timeout > 0 &&
      c.now - c.ch.last_received > c.cfg.timeout) {
    c.stage = ClientStage::dropped;
    c.refused = "the server stopped answering";
    return;
  }
  if (c.begun && c.stage == ClientStage::signon && c.ch.reliable.size == 0 &&
      c.ch.pending_count == 0) {
    c.stage = ClientStage::active;
    c.active_at = c.now;
  }

  switch (c.stage) {
    case ClientStage::challenge:
      if (c.join.waiting) {  // a sealed offer: the token, or the classic way without one
        if (c.join.have) {
          c.join.waiting = false;
          if (c.cfg.reach_session != 0) {  // a listing's sealed node, through the rendezvous
            if (open_reached(c, &c.join.token)) {
              c.last_ask = -1;
              return;
            }
          } else {
            c.tunnel = std::make_unique<gn::Tunnel>();
            if (gn::tunnel_connect(
                    *c.tunnel, *c.outer, c.server,
                    native_config(static_cast<uint64_t>(c.cfg.seed) * 2654435761u + 7u),
                    static_cast<int64_t>(c.now * 1e6), &c.join.token)) {
              c.transport = &c.tunnel->inner;
              c.last_ask = -1;
              return;
            }
            c.tunnel.reset();
          }
        } else if (!c.join.skip && c.now - c.join.since < kTokenWait_s) {
          return;
        }
        c.join.waiting = false;
        if (c.cfg.reach_session != 0) {  // no token: the reach without one, the challenge after
          open_reached(c, nullptr);
          c.last_ask = -1;
          return;
        }
        c.join.plain = true;
        c.last_ask = -1;
      }
      if (c.last_ask < 0 || c.now - c.last_ask >= kRetry) {
        c.last_ask = c.now;
        // Asking for the native link too: a server without it reads the plain ask.
        send_oob_text(c, c.cfg.native && !c.tunnel && !c.join.plain
                             ? "getchallenge native " + std::to_string(kNativeVersion) + "\n"
                             : std::string("getchallenge\n"));
      }
      return;
    case ClientStage::connect:
      if (c.now - c.last_ask >= kRetry) {
        c.last_ask = c.now;
        send_connect(c);
      }
      return;
    case ClientStage::dropped:
      return;
    default:
      break;
  }

  uint8_t payload[kMaxMsgLen];
  gn::Writer w = gn::make_writer(payload, sizeof payload);
  if (c.stage == ClientStage::active) {
    c.cmds[0] = c.cmds[1];
    c.cmds[1] = c.cmds[2];
    sh::MoveCmd cmd =
        usercmd_grid(c.cfg.brain ? c.cfg.brain(c.tick) : c.cfg.script(c.tick, c.cfg.seed));
    c.clock.period = 1 / client_move_rate(c);
    cmd.msec = sh::next_msec(c.clock);  // whole milliseconds, the fraction carried
    c.cmds[2] = cmd;
    // Through the node (qw_native_ents.hpp) each move is an input of its own, and the classic
    // packet carries none.
    const bool native = c.native_ents.on;
    if (native)
      native_ents_move(c.native_ents, {cmd, c.ch.outgoing_sequence, c.ch.incoming_sequence});
    // Through the node the classic packet carries no move: with nothing else for it (no reliable
    // message, teleport, voice or download), it goes at most every kQuietClassicS.
    const bool quiet = native && c.classic_at >= 0 && c.now - c.classic_at < kQuietClassicS &&
                       c.ch.reliable.size == 0 && c.ch.pending_count == 0 && !c.tmove &&
                       !c.dl.active && !(c.cfg.voice && c.ext.has(ExtFamily::x2, kX2Voice));
    if (quiet || client_hold_move(c, cmd.msec / 1000.0)) {  // its sequence spent
      const uint32_t seq = c.ch.outgoing_sequence++;
      c.sent[seq & 63] = cmd;
      c.sent_seq[seq & 63] = seq;
      c.sent_at[seq & 63] = c.now;
      clock_note(c, false, seq, cmd);
      if (c.record) c.record->on_command(*c.record, c.now, cmd);
      if (c.level_recorder) c.level_recorder->on_command(*c.level_recorder, c.now, cmd);
      if (c.cfg.voice && c.ext.has(ExtFamily::x2, kX2Voice))
        speak(c, cmd.msec * gn::kVoiceRate / 1000);  // sent with the next packet
      return;
    }
    const int loss =
        c.ch.accepted ? static_cast<int>(100 * c.ch.dropped / (c.ch.accepted + c.ch.dropped)) : 0;
    if (native)
      c.classic_at = c.now;
    else
      write_move(w, c.cmds, static_cast<uint8_t>(loss), c.ch.outgoing_sequence);
    c.sent[c.ch.outgoing_sequence & 63] = cmd;
    c.sent_seq[c.ch.outgoing_sequence & 63] = c.ch.outgoing_sequence;
    c.sent_at[c.ch.outgoing_sequence & 63] = c.now;
    clock_note(c, false, c.ch.outgoing_sequence, cmd);
    if (c.record) c.record->on_command(*c.record, c.now, cmd);
    if (c.level_recorder) c.level_recorder->on_command(*c.level_recorder, c.now, cmd);
    if (c.tmove) {  // a spectator's teleport (qw_follow.hpp)
      ClcMsg t;
      t.id = clc::tmove;
      t.origin = c.tmove_to;
      write_clc(w, t);
      c.tmove = false;
    }
    if (c.valid_frame >= 0) {
      write_byte(w, clc::delta);
      write_byte(w, c.valid_frame & 0xff);
    }
    if (c.cfg.voice && c.ext.has(ExtFamily::x2, kX2Voice)) {
      speak(c, cmd.msec * gn::kVoiceRate / 1000);
      if (w.size + c.voice_out.size() <= w.capacity)
        gn::write_bytes(w, c.voice_out.data(), c.voice_out.size());
      c.voice_out.clear();
    }
    write_clock(c, w);
  } else {
    write_byte(w, clc::nop);
  }
  if (c.dl.active && c.dl.chunked && c.dl.size > 0) {
    int asked = 0;
    for (size_t i = 0;
         i < c.dl.have.size() && asked < kChunksPerTick && w.size + 32 <= kChunkAsksBytes; i++) {
      if (c.dl.have[i] || (c.dl.asked[i] >= 0 && c.now - c.dl.asked[i] < kChunkRetry)) continue;
      c.dl.asked[i] = c.now;
      int held = 0;
      for (bool h : c.dl.have) held += h ? 1 : 0;
      const int percent =
          static_cast<int>(size_t{100} * static_cast<size_t>(held) / c.dl.have.size());
      write_byte(w, clc::stringcmd);
      write_string(w, "nextdl " + std::to_string(i) + " " + std::to_string(percent) + " " +
                          std::to_string(c.dl.number));
      asked++;
    }
  }
  uint8_t packet[kMaxPacket];
  const size_t n = channel_transmit(c.ch, payload, w.overflow ? 0 : w.size, c.now, packet);
  send_raw(c, packet, n);
}
}  // namespace

}  // namespace shooters_edge::net
