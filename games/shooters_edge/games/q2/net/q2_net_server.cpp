// Quake II's net server (q2_net_server.hpp): out of band, the start, the frame, a level, and
// the calls the rest of the game makes (print, rename, drop, stop, loss and status). The
// signon, a client's moves and the frames out are in q2_net_server_signon.cpp,
// q2_net_server_moves.cpp and q2_net_server_frames.cpp.
//
// ge:summary Quake II's net server's steps: challenges, connects, the frame and its calls
// ge:keywords q2-server q2_net_frame net-start oob status loss forget_written_events
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/games/q2/net/q2_net_server.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "shooters_edge/games/q2/net/q2_net_server_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_net_server;

namespace q2sv {

void note(Q2NetServer& s, std::string line) {
  if (s.log.size() < kLogKept) s.log.push_back(std::move(line));
}

void send_to(Q2NetServer& s, const gn::Address& to, const uint8_t* data, size_t size) {
  gn::transport_send(*s.transport, to, data, size, static_cast<int64_t>(s.now * 1e6));
  s.bytes_out += static_cast<int64_t>(size);
}

void send_oob(Q2NetServer& s, const gn::Address& to, const std::string& text) {
  const std::vector<uint8_t> b = q2_oob(text);
  send_to(s, to, b.data(), b.size());
}

void refuse(Q2NetServer& s, const gn::Address& to, const std::string& why) {
  s.refused++;
  send_oob(s, to, "print\n" + why + "\n");
}

// The rate bounds a client from `from` is held to (sv_lanrate frees the LAN's).
ge::server::RateLimits limits_of(const Q2NetServer& s, const gn::Address& from) {
  return ge::server::rate_limits_for({s.cfg.min_rate, s.cfg.max_rate}, s.cfg.lan_rate, from);
}

int q2_rate_of(const Q2NetServer& s, const Q2NetClient& c) {
  const ge::server::RateLimits l = ge::server::download_limits(
      {s.cfg.min_rate, s.cfg.max_rate}, s.cfg.download_max_rate, c.downloading);
  return ge::server::rate_in_force(info_get(c.userinfo, "rate"),
                                   ge::server::rate_limits_for(l, s.cfg.lan_rate, c.address),
                                   kRateBounds);
}

void reliable(Q2NetClient& c, const std::vector<uint8_t>& b) {
  if (!b.empty()) channel_reliable(c.ch, b.data(), b.size());
}

void stuff(Q2NetClient& c, const std::string& line) {
  std::vector<uint8_t> b = {kSvcStuffText};
  b.insert(b.end(), line.begin(), line.end());
  b.push_back(0);
  reliable(c, b);
}

// A client whose `rate` is past sv_maxrate or under sv_minrate told so and set back.
void rate_check(Q2NetServer& s, int slot) {
  Q2NetClient& c = s.clients[slot];
  const ge::server::RateVerdict v =
      ge::server::rate_verdict(info_get(c.userinfo, "rate"), limits_of(s, c.address));
  if (!v.out) return;
  q2_net_print(s, slot, v.said);
  stuff(c, "rate " + std::to_string(v.rate) + "\n");
}

void transmit(Q2NetServer& s, Q2NetClient& c, const uint8_t* data, size_t size) {
  uint8_t out[kMaxPacket];
  const size_t n = channel_transmit(c.ch, data, size, s.now, out);
  send_to(s, c.address, out, n);
  // His own recording (sv_demo_pov): the payload after the header's two words.
  if (s.pov && &c >= s.clients && &c < s.clients + sh::kMaxClients && n >= 8)
    q2_pov_sent(s, static_cast<int>(&c - s.clients), {out + 8, n - 8});
  if (c.packet_dup > 0) c.last_out.assign(out, out + n);
  c.sent = s.now;
}

// A newcomer sent elsewhere (`sv_redirect`, server/admission.hpp): told he is connected, as a stock
// client must be before it reads a message, then in one packet told why and to connect there.
void redirect(Q2NetServer& s, const gn::Address& to, uint16_t qport, std::string_view where,
              bool full) {
  s.redirected++;
  Q2NetClient c;  // a seat for this packet alone
  c.address = to;
  channel_setup(c.ch, false, qport, s.now);
  c.ch.carried = s.tunnel && gn::tunnel_carried(*s.tunnel, to);
  send_oob(s, to, "client_connect");
  const std::string why = std::string(full ? "Server is full. " : "") + "Redirecting you to " +
                          std::string(where) + "...\n";
  std::vector<uint8_t> b = {kSvcPrint, 2};
  b.insert(b.end(), why.begin(), why.end());
  b.push_back(0);
  reliable(c, b);
  stuff(c, "connect " + std::string(where) + "\n");
  transmit(s, c, nullptr, 0);
  note(s, gn::to_string(to) + " sent on to " + std::string(where));
}

void drop(Q2NetServer& s, int slot, const std::string& why, bool logged) {
  Q2NetClient& c = s.clients[slot];
  if (!q2_held(c)) return;
  if (!logged) note(s, c.name + " dropped: " + why);
  // A client signing on again after a level change still holds its slot in the rules.
  if ((**s.rules).clients[slot].active) s.rules->drop(slot);
  // The disconnect, once, with whatever reliable data is still owed.
  const uint8_t bye[] = {kSvcDisconnect};
  channel_reliable(c.ch, bye, sizeof bye);
  transmit(s, c, nullptr, 0);
  q2_pov_end(s, slot);
  // A zombie until `zombie_time` after its last packet: the disconnect resent, nothing read.
  c.stage = Q2Slot::zombie;
  c.downloading = false;
  c.download.clear();
}

// Client `slot` dropped and told so: the line to everyone in the game (when it was) and to the
// client itself before its disconnect, and `<name>[<address>] ...` on the console.
void drop_told(Q2NetServer& s, int slot, const std::string& reason, Told how, bool logged) {
  Q2NetClient& c = s.clients[slot];
  if (!q2_held(c)) return;
  const std::string tail = how == Told::plain ? " " + reason : " was dropped: " + reason;
  if (how != Told::silent) {
    if (c.stage == Q2Slot::active)
      for (int k = 0; k < sh::kMaxClients; k++)
        if (k != slot && q2_told(s, k)) q2_net_print(s, k, c.name + tail + "\n");
    q2_net_print(s, slot, c.name + tail + "\n");
  }
  if (logged) note(s, c.name + "[" + gn::to_string(c.address) + "]" + tail);
  drop(s, slot, reason, true);
}

}  // namespace q2sv

using namespace q2sv;  // NOLINT(google-build-using-namespace): this file's own parts

bool q2_net_start(Q2NetServer& s, const sv::RulesRunner& rules, gn::Transport& t,
                  const Q2NetConfig& cfg, std::string& error) {
  s.cfg = cfg;
  s.rules = &rules;
  s.game = sv::q2_of(rules);
  s.native = sv::native_q2_of(rules);
  s.transport = &t;
  if (s.game == nullptr && s.native == nullptr) {
    error = "the runner is not Quake II's: Quake II's net server serves only its rules";
    return false;
  }
  s.socket = &t;
  if (cfg.native && cfg.join_key == nullptr) {  // ours through the node, the rest plainly
    bool opened = false;
    if (!native_host(s.tunnel, t, cfg.seed, nullptr, nullptr, 0, opened, error)) return false;
    s.transport = &s.tunnel->inner;
  }  // sealed: opened in q2_net_frame once the host key is in
  s.count = 0x10000 + cfg.wire.server_count;
  s.force_reconnect = cfg.force_reconnect;
  s.mvd.cfg = cfg.mvd;
  s.mvd.unix_time = cfg.unix_time;
  s.written_frame = frame_of(s);
  q2_net_antilag(s);
  return true;
}

void q2_net_antilag(Q2NetServer& s) {
  if (s.game == nullptr) return;
  const bool on = s.cfg.antilag > 0;
  s.game->lag_place = on ? &lag_place : nullptr;
  s.game->lag_ctx = on ? &s : nullptr;
  s.game->lag_cover = s.cfg.antilag_cover;
  s.game->lag_missiles = s.cfg.antilag >= 2 && s.cfg.antilag_projectiles;
}

namespace detail::q2_net_server {}  // namespace detail::q2_net_server

// The rules' prints of the frame to the window's own player, in order.
void read_local_prints(Q2NetServer& s) {
  if (s.local_print == nullptr || s.local_seat < 0 || !*s.rules) return;
  const sv::RulesCommon& g = **s.rules;
  if (s.local_read > g.out.events_total) s.local_read = 0;  // another match's rules
  int msg = 0;
  for (const auto& [k, v] : g.clients[s.local_seat].userinfo)
    if (k == "msg") msg = ge::classic::protocol::msg_level_of(v);
  const int64_t first = g.out.events_total - static_cast<int64_t>(g.out.events.size());
  for (size_t i = static_cast<size_t>(std::max<int64_t>(0, s.local_read - first));
       i < g.out.events.size(); i++) {
    const sv::NetEvent& e = g.out.events[i];
    if (e.kind != sv::EventKind::print || ((e.to >> s.local_seat) & 1u) == 0) continue;
    const int level = std::clamp(e.level, 0, 3);
    if (ge::classic::protocol::print_reaches(level, msg, false))
      s.local_print(s.local_ctx, level, e.text);
  }
  s.local_read = g.out.events_total;
}

// What everyone is told, on the console of a server nobody plays at (messages.hpp).
void read_console_prints(Q2NetServer& s) {
  if (s.local_print != nullptr || !*s.rules) return;
  const sv::MessageSink& out = (*s.rules)->out;
  if (s.told_read > out.events_total) s.told_read = 0;  // another match's rules
  const int64_t first = out.events_total - static_cast<int64_t>(out.events.size());
  for (size_t i = static_cast<size_t>(std::max<int64_t>(0, s.told_read - first));
       i < out.events.size(); i++)
    sv::console_told(s.told_part, out.events[i], s.log);
  s.told_read = out.events_total;
}

// The rules keep their events across frames (each reader marks how far it took them): once the
// frame is out, the ones every client's wire and the multiview recorder have written go, so the
// sink holds a frame or so. Events made between frames (a connect, a command) wait for the next.
void forget_written_events(Q2NetServer& s) {
  if (!*s.rules) return;
  sv::MessageSink& out = (*s.rules)->out;
  int64_t done = out.events_total;
  for (const Q2NetClient& c : s.clients)
    if (q2_held(c)) done = std::min(done, c.wire.events_done);
  if (s.mvd.cfg.enable > 0 && s.mvd.have_level) done = std::min(done, s.mvd.live.events_done);
  const int64_t first = out.events_total - static_cast<int64_t>(out.events.size());
  const int64_t gone =
      std::clamp<int64_t>(done - first, 0, static_cast<int64_t>(out.events.size()));
  out.events.erase(out.events.begin(), out.events.begin() + static_cast<std::ptrdiff_t>(gone));
}

void q2_net_frame(Q2NetServer& s, int64_t now_us) {
  if (s.cfg.native && !s.tunnel && s.cfg.join_key != nullptr) {
    bool opened = false;
    std::string error;
    if (native_host(s.tunnel, *s.socket, s.cfg.seed, s.cfg.join_key, s.cfg.unix_us, now_us, opened,
                    error) &&
        opened)
      s.transport = &s.tunnel->inner;
  }
  if (s.tunnel) {
    gn::tunnel_update(*s.tunnel, now_us);
    if (!s.native_ents.on && s.native == nullptr)
      q2_native_ents_start(s.native_ents, *s.tunnel->node);
    q2_native_ents_receive(s.native_ents, s.native_in);
  }
  const int64_t fast_was = s.written_fast;
  frame_body(s, now_us);
  if (s.tunnel) {
    if (s.written_fast != fast_was) q2_native_ents_frame(s.native_ents, s);
    gn::tunnel_flush(*s.tunnel, now_us);
  }
}

namespace detail::q2_net_server {

// A player who does nothing (sv_idlekick_time): warned, then dropped, or put among the
// spectators; still playing when his time is up again (they are full), he is dropped after all.
void idle_turn(Q2NetServer& s, int slot) {
  Q2NetClient& c = s.clients[slot];
  if (c.spectator) c.idle_asked = false;
  ge::server::IdleRule rule = s.cfg.idle;
  const ge::server::IdleVerdict v = ge::server::idle_check(c.idle, s.now, rule, c.spectator);
  if (v == ge::server::IdleVerdict::none) return;
  if (v == ge::server::IdleVerdict::warn)
    return q2_net_print(s, slot, ge::server::idle_words(v, rule));
  const bool ask = rule.watch && !std::exchange(c.idle_asked, true);
  if (!ask) rule.watch = false;
  for (int k = 0; k < sh::kMaxClients; k++)
    if (k != slot && q2_told(s, k)) q2_net_print(s, k, ge::server::idle_notice(c.name, rule));
  q2_net_print(s, slot, ge::server::idle_words(v, rule));
  if (!ask) return drop(s, slot, "idling");
  const std::string& word = s.cfg.spectator_password;
  const std::string asked = word.empty() || word == "none" ? "1" : word;
  stuff(c, "spectator 1\n");  // his own setting, so his next change of name keeps him there
  s.rules->user_info(slot, "spectator", asked);
  ge::server::idle_start(c.idle, s.now);
  c.idle.warned = true;  // the rules may take a few seconds to move him: not warned meanwhile
}

void frame_body(Q2NetServer& s, int64_t now_us) {
  s.now = static_cast<double>(now_us) / 1e6;
  if (s.started < 0) s.started = s.now;
  gn::transport_pump(*s.transport, now_us);
  std::vector<sh::Packet> packets;
  uint8_t buf[gn::kMaxDatagram];
  gn::Address from;
  for (;;) {
    const int n = gn::transport_receive(*s.transport, buf, sizeof buf, from, now_us);
    if (n <= 0) break;
    const auto size = static_cast<size_t>(n);
    s.datagrams_in++;
    s.bytes_in += n;
    if (!s.blackholes.entries.empty() &&
        ge::server::blackholed(s.blackholes, from, s.cfg.unix_time ? s.cfg.unix_time() : 0)) {
      s.blackholed++;
      continue;
    }
    if (is_out_of_band(buf, size)) {
      read_oob(s, from, buf, size);
      continue;
    }
    if (s.killed) continue;  // `killserver`: no player's packets until the next map
    const int slot = find_client(s, from, buf, size);
    if (slot < 0) continue;
    Q2NetClient& c = s.clients[slot];
    c.address = from;  // a router may have moved its port
    std::span<const uint8_t> payload;
    if (!channel_read(c.ch, buf, size, s.now, payload)) continue;
    c.heard = s.now;
    c.heard_once = true;
    if (c.native_moves) {  // the sequences skipped are spent on moves through the node: not lost
      c.ch.dropped -= c.ch.last_drop;
      c.ch.last_drop = 0;
    }
    if (c.ch.last_drop > 0) c.frame_flags |= 2;  // 36's frame flag: the client's packets lost
    if (q2_held(c)) read_messages(s, slot, payload.data(), payload.size(), packets);
  }
  // The moves through the node, each to the client at its peer's address.
  if (s.tunnel && !s.native_in.empty()) {
    const gn::Node& node = *s.tunnel->node;
    for (const Q2NativeMoveIn& in : s.native_in) {
      if (in.peer < 0 || in.peer >= static_cast<int>(node.peers.size())) continue;
      const gn::Address& at = node.peers[static_cast<size_t>(in.peer)].address;
      for (int i = 0; i < sh::kMaxClients; i++)
        if (s.clients[i].stage == Q2Slot::active && s.clients[i].address == at)
          take_native_move(s, i, in.move, packets);
    }
  }
  s.native_in.clear();
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2NetClient& c = s.clients[i];
    if (c.stage == Q2Slot::signon && !c.heard_once && s.cfg.ghost_time > 0 &&
        s.now - c.heard > s.cfg.ghost_time) {  // sv_ghosttime: a slot taken and never used
      note(s, c.name + " [" + gn::to_string(c.address) + "] never came: its slot is free again");
      c = Q2NetClient{};
      continue;
    }
    if (q2_held(c) && c.ch.outgoing_sequence >= 0x7FFFFF00u)
      drop_told(s, i, "outgoing sequence too big", Told::dropped);
    if (q2_held(c) && s.now - c.heard > s.cfg.timeout) {  // freed at once: no zombie
      drop_told(s, i, "timed out", Told::plain);
      c = Q2NetClient{};
      continue;
    }
    lag_tick(s, c);
    double ratio = 0;
    const ge::server::Skew skew = c.stage == Q2Slot::active
                                      ? ge::server::skew_check(c.skew, s.now, s.cfg.skew, ratio)
                                      : ge::server::Skew::fine;
    if (skew != ge::server::Skew::fine)
      note(s, c.name + " [" + gn::to_string(c.address) + "]: time skew " +
                  ge::core::num::to_fixed(ratio, 3));
    if (skew == ge::server::Skew::kick) {
      for (int k = 0; k < sh::kMaxClients; k++)
        if (k != i && q2_told(s, k))
          q2_net_print(s, k, c.name + " was dropped for a fast clock.\n");
      drop(s, i, "time skew too high");
    } else if (c.stage == Q2Slot::active) {
      idle_turn(s, i);
    }
    if (c.stage == Q2Slot::zombie && s.now - c.heard > s.cfg.zombie_time) c = Q2NetClient{};
  }
  if (s.killed) return;   // `killserver`: no game runs until the next map
  if (s.resting) return;  // only bots on: the match stands
  if (s.game != nullptr)  // what the rules check a switch to or from watching against
    s.game->gate = {s.cfg.password, s.cfg.spectator_password,
                    s.cfg.max_spectators > 0 ? s.cfg.max_spectators : sh::kMaxClients};
  packets.insert(packets.end(), s.local_moves.begin(), s.local_moves.end());  // the bots'
  s.local_moves.clear();
  s.rules->frame(packets.data(), static_cast<int>(packets.size()));
  if (s.local_tap != nullptr) s.local_tap(s.local_ctx, **s.rules);
  read_local_prints(s);
  read_console_prints(s);
  if (s.game != nullptr)  // a seat watches as the rules say: a switch mid-match lands here
    for (int i = 0; i < sh::kMaxClients; i++)
      if (s.clients[i].stage == Q2Slot::active)
        s.clients[i].spectator = s.game->clients[i].spectator;
  if (s.game != nullptr && s.cfg.antilag)  // where each player stands now, for the rewinds
    for (int i = 0; i < sh::kMaxClients; i++) {
      if (s.clients[i].stage != Q2Slot::active) {
        sh::antilag_clear(s.antilag, i);
        continue;
      }
      const sv::Q2Player& p = s.game->players[i];
      const int32_t* o = p.move.origin;
      sh::antilag_record(s.antilag, i, s.now,
                         {float(o[0]) * 0.125f, float(o[1]) * 0.125f, float(o[2]) * 0.125f}, p.mins,
                         p.maxs);
    }
  send_frames(s);
  record_multiview(s);
  forget_written_events(s);           // after the window took its own (`local_tap`) and every wire
  for (Q2NetClient& c : s.clients) {  // the voices relayed this tick: a frame late is lost
    if (c.voice_out.empty()) continue;
    if (c.stage == Q2Slot::active) transmit(s, c, c.voice_out.data(), c.voice_out.size());
    c.voice_out.clear();
  }
  s.ticks++;
}

}  // namespace detail::q2_net_server

void q2_net_level(Q2NetServer& s, const sv::Q2WireOptions& wire) {
  s.killed = false;
  s.force_reconnect = s.cfg.force_reconnect;          // latched: from this map on
  const int32_t count = s.cfg.wire.server_count + 1;  // the server data carries it too
  s.cfg.wire = wire;
  s.cfg.wire.server_count = count;
  s.count = 0x10000 + count;
  s.written_frame = frame_of(s);
  s.written_fast = fast_of(s);
  s.mvd_level = true;
  for (Q2NetClient& c : s.clients) {
    std::fill(std::begin(c.frame_sizes), std::end(c.frame_sizes), 0);  // the numbers start again
    for (Q2NetClient::SentFrame& f : c.sent_frames) f.number = -1;
    if (!q2_held(c)) continue;
    c.stage = Q2Slot::signon;  // the rules keep the slot until `begin` seats it again
    c.acked = -1;
    stuff(c, "changing\n");
    stuff(c, "reconnect\n");
  }
  note(s, "the level changed to " + (**s.rules).map_name);
}

void q2_net_print(Q2NetServer& s, int slot, const std::string& text) {
  if (slot < 0 || slot >= sh::kMaxClients) return;
  if (slot == s.local_seat) {
    if (s.local_print != nullptr) s.local_print(s.local_ctx, 2, text);
    return;
  }
  if (!q2_held(s.clients[slot])) return;
  std::vector<uint8_t> b = {kSvcPrint, 2};
  b.insert(b.end(), text.begin(), text.end());
  b.push_back(0);
  reliable(s.clients[slot], b);
}

void q2_net_rename(Q2NetServer& s, int slot, const std::string& name) {
  if (slot < 0 || slot >= sh::kMaxClients) return;
  Q2NetClient& c = s.clients[slot];
  if (!q2_held(c) || c.name == name) return;
  c.name = name;
  if (c.stage == Q2Slot::active) s.rules->user_info(slot, "name", name);
}

void q2_net_ask_settings(Q2NetServer& s, int slot) { ask_settings(s, s.clients[slot]); }

void q2_net_drop(Q2NetServer& s, int slot, const std::string& why) {
  if (slot < 0 || slot >= sh::kMaxClients) return;
  drop(s, slot, why);
}

void q2_net_stop(Q2NetServer& s) {
  for (int i = 0; i < sh::kMaxClients; i++) {
    drop(s, i, "the server stopped");
    s.clients[i] = Q2NetClient{};  // no zombies past the end
  }
}

void q2_net_oob(Q2NetServer& s, const gn::Address& to, const std::string& text) {
  send_oob(s, to, text);
}

namespace detail::q2_net_server {

// `status t`'s and the misc block's connection time: `mm.ss`, `h:mm.ss`, `d+h:mm.ss`.
std::string span_text(double seconds) {
  const auto t = static_cast<int64_t>(seconds < 0 ? 0 : seconds);
  const int64_t sec = t % 60, min = t / 60 % 60, hour = t / 3600 % 24, day = t / 86400;
  char b[48];
  if (t < 3600)
    std::snprintf(b, sizeof b, "%02d.%02d", int(min), int(sec));
  else if (t < 86400)
    std::snprintf(b, sizeof b, "%d:%02d.%02d", int(hour), int(min), int(sec));
  else
    std::snprintf(b, sizeof b, "%d+%d:%02d.%02d", int(day), int(hour), int(min), int(sec));
  return b;
}

std::string padded(const char* label, const std::string& value) {
  char b[32];
  std::snprintf(b, sizeof b, "%-21s", label);
  return b + value + "\n";
}

}  // namespace detail::q2_net_server

std::string q2_span_text(double seconds) { return span_text(seconds); }

double q2_loss_down(const Q2NetClient& c) {
  return c.frames == 0
             ? 0.0
             : 100.0 * (1.0 - static_cast<double>(c.frames_acked) / static_cast<double>(c.frames));
}

double q2_loss_up(const Q2NetClient& c) {
  return c.ch.accepted == 0
             ? 0.0
             : 100.0 * static_cast<double>(c.ch.dropped) / static_cast<double>(c.ch.accepted);
}

int q2_rtt_avg(const Q2NetClient& c) {
  return c.rtt_samples == 0 ? c.ping_ms : static_cast<int>(c.rtt_sum / c.rtt_samples);
}

namespace detail::q2_net_server {

// A number or two as text by a printf form.
template <typename... Values>
std::string formed(const char* form, Values... values) {
  char text[96];
  std::snprintf(text, sizeof text, form, values...);
  return text;
}

}  // namespace detail::q2_net_server

std::string q2_misc_lines(const Q2NetServer& s, int slot) {
  const Q2NetClient& c = s.clients[slot];
  const double connected = c.new_at < 0 ? 0 : s.now - c.new_at;
  const std::pair<const char*, std::string> rows[] = {
      {"version", c.version_heard ? c.version : "-"},
      {"protocol (maj/min)", formed("%d/%d", c.protocol, c.minor)},
      {"maxmsglen", std::to_string(c.msglen)},
      {"zlib support", c.zlib ? "yes" : "no"},
      {"netchan type", c.ch.fragments ? "new" : "old"},
      {"ping", std::to_string(c.ping_ms)},
      {"movement fps", std::to_string(c.move_fps)},
      {"RTT (min/avg/max)", formed("%d/%d/%d ms", c.rtt_min, q2_rtt_avg(c), c.rtt_max)},
      {"PL server to client", formed("%.2f%% (approx)", q2_loss_down(c))},
      {"PL client to server", formed("%.2f%%", q2_loss_up(c))},
      {"packetdup", std::to_string(c.packet_dup)},
      {"timescale", formed("%.3f", c.scale)},
      {"connection time", span_text(connected)},
  };
  std::string block;
  for (const auto& [label, value] : rows) block += padded(label, value);
  return block;
}

std::string q2_lag_lines(const Q2NetServer& s, int slot) {
  const Q2NetClient& c = s.clients[slot];
  char b[160];
  std::string t = "Lag stats for:       " + c.name + "\n";
  std::snprintf(b, sizeof b, "RTT (min/avg/max):   %d/%d/%d ms\n", c.rtt_min, q2_rtt_avg(c),
                c.rtt_max);
  t += b;
  std::snprintf(b, sizeof b, "Server to client PL: %.2f%% (approx)\n", q2_loss_down(c));
  t += b;
  std::snprintf(b, sizeof b, "Client to server PL: %.2f%%\n", q2_loss_up(c));
  t += b;
  std::snprintf(b, sizeof b, "Timescale          : %.3f\n", c.scale);
  return t + b;
}

std::string q2_info_lines(const Q2NetServer& s) {
  std::vector<std::pair<std::string, std::string>> pairs;
  info_pairs(q2_status_text(s).substr(0, q2_status_text(s).find('\n')), pairs);
  for (auto& [k, v] : pairs)
    if (k == "maxclients") v = std::to_string(s.cfg.max_clients);  // whole here
  std::sort(pairs.begin(), pairs.end());
  std::string t;
  char b[32];
  for (const auto& [k, v] : pairs) {
    if (v.empty()) continue;
    std::snprintf(b, sizeof b, "%-20s ", k.c_str());
    t += b + v + "\n";
  }
  return t;
}

int q2_public_slots(const Q2NetServer& s) {
  return std::max(0, s.cfg.max_clients - std::clamp(s.cfg.vip_slots, 0, s.cfg.max_clients - 1));
}

void q2_net_stuff(Q2NetServer& s, int slot, const std::string& text) {
  if (slot < 0 || slot >= sh::kMaxClients || !q2_held(s.clients[slot])) return;
  stuff(s.clients[slot], text);
}

void q2_net_kick(Q2NetServer& s, int slot, bool logged) {
  drop_told(s, slot, "was kicked", Told::plain, logged);
}

void q2_net_ask_setting(Q2NetServer& s, int slot, const std::string& name) {
  if (slot < 0 || slot >= sh::kMaxClients || !q2_held(s.clients[slot])) return;
  Q2NetClient& c = s.clients[slot];
  c.cvars_asked++;
  stuff(c,
        "cmd " + std::string(ge::server::kSettingAnswer) + " console " + name + " $" + name + "\n");
}

void q2_net_shutdown(Q2NetServer& s, const std::string& text, bool reconnect) {
  q2_mvd_shutdown(s.mvd, reconnect);
  std::vector<uint8_t> b = {kSvcPrint, 2};
  b.insert(b.end(), text.begin(), text.end());
  b.push_back(0);
  b.push_back(reconnect ? kSvcReconnect : kSvcDisconnect);
  for (int pass = 0; pass < 2; pass++)
    for (Q2NetClient& c : s.clients)
      if (q2_held(c)) transmit(s, c, b.data(), b.size());
  if (s.tunnel) gn::tunnel_flush(*s.tunnel, static_cast<int64_t>(s.now * 1e6));  // no frame follows
  for (int i = 0; i < sh::kMaxClients; i++) {
    q2_pov_end(s, i);
    if ((**s.rules).clients[i].active && q2_held(s.clients[i])) s.rules->drop(i);
    s.clients[i] = Q2NetClient{};
  }
}

}  // namespace shooters_edge::net
