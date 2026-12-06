// The QuakeWorld server's connections (qw_server.hpp): starting over a loaded mod, the
// connectionless packets (ping, status, the challenge, the connect and its checks), reading the
// channels and their clc messages, the moves into the mod's frame, drops and the frame's order.
//
// ge:summary The QuakeWorld server: start, connectionless answers, connect checks, reading clients
// ge:keywords qw_start qw_frame qw_drop getchallenge connect reject status ping
// ge:keywords challenge-table qport reconnect timeout move-checksum clc-dispatch
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/q1/net/qw_server.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string_view>

#include "core/num.hpp"
#include "core/num_text.hpp"
#include "prof/zones.hpp"
#include "progs/file.hpp"
#include "progs/layout.hpp"
#include "progs/text.hpp"
#include "server/admission.hpp"
#include "server/rate.hpp"
#include "shooter/client.hpp"
#include "shooter/settings.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q1/net/qw_admin.hpp"
#include "shooters_edge/q1/net/qw_fraglog.hpp"
#include "shooters_edge/q1/net/qw_pov_record.hpp"
#include "shooters_edge/q1/net/qw_record.hpp"
#include "shooters_edge/q1/net/qw_talk.hpp"
#include "shooters_edge/server/commands.hpp"

namespace shooters_edge::net {

namespace pg = ge::progs;
namespace gs = ge::server;

int64_t qw_unix_time(const QwServer& s) {
  return s.cfg.unix_time != nullptr ? s.cfg.unix_time() : 0;
}

int16_t safe_strafe(StrafeGuard& g, int16_t side, int n) {
  const int8_t dir = side > 0 ? 1 : side < 0 ? -1 : 0;
  if (g.force == 0 && dir != 0 && g.dir != 0 && dir != g.dir && g.zeros < n) g.force = n - g.zeros;
  if (dir != 0) g.dir = dir;
  if (g.force > 0) {
    g.force--;
    if (g.zeros < n) g.zeros++;
    return 0;
  }
  g.zeros = dir == 0 ? g.zeros + 1 : 0;
  if (g.zeros > n) g.zeros = n;
  return side;
}

namespace {

// One an address, the same one asked again (shooters_edge/classic/protocol/challenges.hpp).
int32_t new_challenge(QwServer& s, const gn::Address& from) {
  return ge::classic::challenge_issue(s.challenges, from, [&s] {
    return static_cast<int32_t>(ge::core::next(s.rng) * 2147483647.0);
  });
}

void reply_challenge(QwServer& s, const gn::Address& from, bool ask_native) {
  const int32_t value = new_challenge(s, from);
  uint8_t buf[128];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  gn::write_u32(w, 0xffffffffu);
  const std::string text = "c" + std::to_string(value);
  write_string(w, text);
  for (ExtFamily f : {ExtFamily::x, ExtFamily::x2, ExtFamily::mvd})
    if (s.cfg.offered[f] != 0) {
      gn::write_u32(w, family_magic(f));
      gn::write_u32(w, s.cfg.offered[f]);
    }
  // Our client asked whether this server has the native link, and it is not on it yet: the
  // link's own word says so (a classic client never asks, so never sees the family here).
  if (ask_native && s.tunnel && !gn::tunnel_carried(*s.tunnel, from)) {
    const bool sealed = s.cfg.join_key != nullptr;
    gn::write_u32(w, kMagicNative);
    gn::write_u32(w, kGeNative | (sealed ? kGeNativeSealed : 0));
    if (sealed) {  // which host to ask the master for, and which master
      gn::write_u64(w, s.cfg.join_key->host_id);
      gn::write_u64(w, tag_number(s.cfg.join_key->tag));
    }
  }
  send_oob(s, from, buf, w.size);
}

void reject(QwServer& s, const gn::Address& from, const std::string& why) {
  s.counts.rejects++;
  s.log.push_back("reject " + gn::to_string(from) + ": " + why);
  send_oob_print(s, from, why + "\n");
}

// A newcomer sent elsewhere (`sv_redirect`, server/admission.hpp): accepted, then in one packet
// told why and to connect there, as no seat is made for him.
void redirect(QwServer& s, const gn::Address& to, uint16_t qport, std::string_view where,
              bool full) {
  s.counts.redirects++;
  s.log.push_back("redirect " + gn::to_string(to) + " to " + std::string(where));
  Channel ch;
  channel_setup(ch, false, qport, s.now);
  ch.carried = s.tunnel && gn::tunnel_carried(*s.tunnel, to);
  const uint8_t accept[5] = {0xff, 0xff, 0xff, 0xff, 'j'};
  send_oob(s, to, accept, sizeof accept);
  uint8_t buf[kMaxMsgLen];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  SvcMsg print;
  print.id = svc::print;
  print.ints = {2};
  print.strings = {std::string(full ? "server is full: " : "") + "redirecting you to " +
                   std::string(where) + "\n"};
  SvcMsg go;
  go.id = svc::stufftext;
  go.strings = {"connect " + std::string(where) + "\n"};
  const WireCtx ctx;
  write_svc(w, print, ctx);
  write_svc(w, go, ctx);
  if (w.overflow) return;
  channel_reliable(ch, buf, w.size);
  uint8_t packet[kMaxPacket];
  const size_t n = channel_transmit(ch, nullptr, 0, s.now, packet);
  gn::transport_send(*s.transport, to, packet, n, static_cast<int64_t>(s.now * 1e6));
  s.counts.datagrams_out++;
  s.counts.bytes_out += static_cast<int64_t>(n);
}

// A decimal or 0x-prefixed hex number filling the whole word; false for anything else.
bool parse_number(const std::string& t, uint32_t& out) {
  const bool hex = t.size() > 2 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X');
  const char* first = t.data() + (hex ? 2 : 0);
  const char* last = t.data() + t.size();
  const auto [end, ec] = std::from_chars(first, last, out, hex ? 16 : 10);
  return ec == std::errc{} && end == last && first != last;
}

// The extension lines after a connect's first line: `0x<magic> 0x<bits>` each.
bool read_ext_lines(const std::string& text, Ext& asked) {
  bool any = false;
  size_t at = text.find('\n');
  while (at != std::string::npos && at + 1 < text.size()) {
    const size_t end = text.find('\n', at + 1);
    const std::string line = text.substr(at + 1, end == std::string::npos ? end : end - at - 1);
    pg::Words w;
    pg::tokenize_words(line.c_str(), w);
    uint32_t magic = 0, bits = 0;
    ExtFamily f{};
    if (w.count >= 2 && parse_number(pg::word(w, 0), magic) && parse_number(pg::word(w, 1), bits) &&
        family_of_magic(magic, f)) {
      asked[f] = bits;
      any = true;
    }
    at = end;
  }
  return any;
}

}  // namespace

// The rate bounds a client from `from` is held to (sv_lanrate frees the LAN's).
gs::RateLimits rate_limits_of(const QwServer& s, const gn::Address& from) {
  return gs::rate_limits_for({s.cfg.minrate, s.cfg.maxrate}, s.cfg.lan_rate, from);
}

int rate_of(const QwServer& s, const std::string& info, const gn::Address& from) {
  return gs::rate_in_force(info_get(info, "rate"), rate_limits_of(s, from));
}

void rate_check(QwServer& s, int slot) {
  QwClient& c = s.clients[slot];
  if (c.local) return;
  const gs::RateVerdict v =
      gs::rate_verdict(info_get(c.userinfo, "rate"), rate_limits_of(s, c.address));
  if (!v.out) return;
  client_print(s, slot, 2, v.said);
  stuff(s, slot, "rate " + std::to_string(v.rate) + "\n");
}

namespace {

// A connecting client's VIP level (ServerConfig's notes): by a password word, by the address.
int vip_level(const QwServer& s, const gn::Address& from, const std::string& spec,
              const std::string& password) {
  int level = 0;
  for (size_t i = 0; i < s.cfg.vip_passwords.size(); i++) {
    const std::string& word = s.cfg.vip_passwords[i];
    if (word.empty() || word == "none" || (word != spec && word != password)) continue;
    level = i < s.cfg.vip_values.size() ? s.cfg.vip_values[i] : static_cast<int>(i) + 1;
    break;
  }
  if (const gs::BanEntry* e = gs::ban_match(s.vips, from, qw_unix_time(s)))
    level = std::max(level, e->level);
  return level;
}

void handle_connect(QwServer& s, const gn::Address& from, const std::string& text) {
  if (gs::ban_refuses(s.bans, s.cfg.ban_mode, from, qw_unix_time(s))) {
    reject(s, from, "You are banned from this server.");
    return;
  }
  pg::Words w;
  pg::tokenize_words(text.substr(0, text.find('\n')).c_str(), w);
  const int version = std::atoi(pg::word(w, 1));
  if (version != kProtocolVersion) {
    reject(s, from, "Server is version " + std::to_string(kProtocolVersion) + ".");
    return;
  }
  if (s.cfg.native_only && (!s.tunnel || !gn::tunnel_carried(*s.tunnel, from))) {
    reject(s, from, native_refusal(s.native_asks, from));
    return;
  }
  const auto qport = static_cast<uint16_t>(std::atoi(pg::word(w, 2)));
  const int32_t challenge = std::atoi(pg::word(w, 3));
  std::string userinfo = pg::word(w, 4);
  // sv_highchars 0: a joining player's user info keeps only plain printable characters.
  if (!s.cfg.high_chars)
    std::erase_if(userinfo, [](char ch) {
      const auto b = static_cast<uint8_t>(ch);
      return b < 32 || b > 127;
    });
  // By the host and the number: a port that moved between the two asks still finds it.
  const ge::classic::ChallengeCheck check =
      ge::classic::challenge_check(s.challenges, from, challenge);
  if (check == ge::classic::ChallengeCheck::none) {
    reject(s, from, "No challenge for address.");
    return;
  }
  if (check == ge::classic::ChallengeCheck::bad) {
    reject(s, from, "Bad challenge.");
    return;
  }
  if (userinfo.find("&c") != std::string::npos || userinfo.find("&r") != std::string::npos ||
      !info_valid(userinfo)) {
    reject(s, from, "Invalid userinfo. Restart your client.");
    return;
  }
  bool spectator = false;
  const std::string spec = info_get(userinfo, "spectator");
  const bool watching = !spec.empty() && spec != "0";
  const int vip = vip_level(s, from, watching ? spec : "", info_get(userinfo, "password"));
  if (watching) {
    if (vip == 0 && !s.cfg.spectator_password.empty() && s.cfg.spectator_password != "none" &&
        spec != s.cfg.spectator_password) {
      if (ge::server::limit_take(s.password_tries, s.now, s.cfg.password_rate))
        reject(s, from, "requires a spectator password");
      return;
    }
    spectator = true;
  } else if (vip == 0 && !s.cfg.password.empty() && s.cfg.password != "none" &&
             info_get(userinfo, "password") != s.cfg.password) {
    if (ge::server::limit_take(s.password_tries, s.now, s.cfg.password_rate))
      reject(s, from, "server requires a password");  // past sv_passwordrate: no answer
    return;
  }
  if (const std::string_view to = ge::server::redirect_to(s.cfg.redirect, false, vip > 0);
      !to.empty()) {  // sv_redirect "!": everyone but a VIP
    redirect(s, from, qport, to, false);
    return;
  }
  // A newcomer for whom no seat is free: sent on (sv_redirect), else refused.
  auto full = [&](const std::string& why) {
    if (const std::string_view to = ge::server::redirect_to(s.cfg.redirect, true, vip > 0);
        !to.empty())
      redirect(s, from, qport, to, true);
    else
      reject(s, from, why);
  };
  info_remove(userinfo, "*VIP");
  if (vip > 0) info_set(userinfo, "*VIP", std::to_string(vip));
  info_remove(userinfo, "spectator");
  info_remove(userinfo, "password");
  if (spectator) info_set(userinfo, "*spectator", "1");

  // A reconnect from the same address and qport drops the old slot, unless that slot connected
  // too short a time ago (sv_reconnectwait): then the storm gets no answer at all.
  bool back = false;  // taking back a seat: let in by a locked server (sv_locked)
  for (int i = 0; i < sh::kMaxClients; i++) {
    const QwClient& c = s.clients[i];
    if (c.state == ConnState::free || c.local || !gn::same_host(c.address, from) ||
        (c.ch.qport != qport && c.address.port != from.port))
      continue;
    if (s.cfg.reconnect_wait_s > 0 && s.game->sv.time - c.connect_time < s.cfg.reconnect_wait_s) {
      s.counts.rejects++;
      s.log.push_back("reject " + gn::to_string(from) + ": reconnected too soon");
      return;
    }
    qw_drop(s, i, "reconnected");
    back = true;
  }
  if (s.cfg.locked && !back) {
    reject(s, from, "server is locked");
    return;
  }
  // A competition server's ruleset (sv_ruleset, server/admission.hpp): a player keeps to it, as
  // the client's `*rsn` says (shooters_edge/classic/rulesets.hpp's ruleset_info_key).
  if (const std::string why =
          ge::server::ruleset_refusal(s.cfg.ruleset, info_get(userinfo, "*rsn"), spectator);
      !why.empty()) {
    reject(s, from, why);
    return;
  }
  // One address's seats held to sv_iplimit (server/admission.hpp).
  if (s.cfg.ip_limit > 0) {
    std::vector<ge::server::HeldSeat> held;
    for (const QwClient& c : s.clients)
      if (c.state != ConnState::free && !c.local) held.push_back({c.address, false});
    const std::string refusal = ge::server::admit_refusal(s.cfg.ip_limit, from, held);
    if (!refusal.empty()) {
      reject(s, from, refusal);
      return;
    }
  }
  const int maxclients = s.game->sv.set.maxclients;
  // Spectators in their own slots (sv_maxspectators): the players' and theirs counted apart.
  if (s.cfg.max_spectators > 0 || s.cfg.max_vip_spectators > 0) {
    int players = 0, watchers = 0;
    for (int i = 0; i < maxclients && i < sh::kMaxClients; i++) {
      const QwClient& c = s.clients[i];
      if (c.state != ConnState::free)
        (c.spectator ? watchers : players)++;
      else if (s.game->clients[i].active)
        players++;
    }
    // A VIP may watch from the VIP spectator slots too (sv_maxvipspectators).
    const int vip_seats = std::max(0, s.cfg.max_vip_spectators);
    const int most = maxclients - s.cfg.max_spectators - vip_seats;
    const int watch_seats = s.cfg.max_spectators + (vip > 0 ? vip_seats : 0);
    if (!spectator && players >= most) {
      const int svf = std::atoi(info_get(userinfo, "svf").c_str());
      const bool forced = watchers < watch_seats && ((s.cfg.full_spectate == 1 && (svf & 2) == 0) ||
                                                     (s.cfg.full_spectate == 2 && (svf & 1) != 0));
      if (!forced) {
        full("server is full");
        return;
      }
      send_oob_print(s, from, "server is full: connecting as spectator\n");
      spectator = true;
      info_set(userinfo, "*spectator", "1");
    } else if (spectator && watchers >= watch_seats) {
      full("server is full");
      return;
    }
  }
  int slot = -1;
  for (int i = 0; i < maxclients && i < sh::kMaxClients; i++)
    if (s.clients[i].state == ConnState::free && !s.game->clients[i].active) {
      slot = i;
      break;
    }
  if (s.cfg.most_players > 0) {
    int seated = 0;
    for (int i = 0; i < maxclients && i < sh::kMaxClients; i++)
      if (s.clients[i].state != ConnState::free || s.game->clients[i].active) seated++;
    if (seated >= s.cfg.most_players) slot = -1;
  }
  if (slot < 0) {
    full("server is full");
    return;
  }
  if (!spectator && s.cfg.vip_slots > 0) {  // the players' last slots kept for VIPs (sv_vipslots)
    int players = 0;
    for (int i = 0; i < maxclients && i < sh::kMaxClients; i++)
      if ((s.clients[i].state != ConnState::free && !s.clients[i].spectator) ||
          (s.clients[i].state == ConnState::free && s.game->clients[i].active))
        players++;
    const int most = maxclients - s.cfg.max_spectators - std::max(0, s.cfg.max_vip_spectators);
    if (ge::server::vip_slots_refuse(most, players, s.cfg.vip_slots, vip > 0)) {
      full("server is full");
      return;
    }
  }

  QwClient& c = s.clients[slot];
  c = QwClient{};
  c.state = ConnState::connected;
  c.address = from;
  c.spectator = spectator;
  c.userid = s.next_userid;
  s.next_userid = s.next_userid % 99 + 1;
  channel_setup(c.ch, false, qport, s.now);
  c.ch.carried = s.tunnel && gn::tunnel_carried(*s.tunnel, from);  // the compact header
  Ext asked;
  const bool named = read_ext_lines(text, asked);
  const std::string z = info_get(userinfo, "*z_ext");
  asked[ExtFamily::z] = z.empty() ? 0u : static_cast<uint32_t>(std::atoi(z.c_str()));
  info_remove(userinfo, "*z_ext");
  const std::string ge = info_get(userinfo, "*ge_ext");
  asked[ExtFamily::ge] = ge.empty() ? 0u : static_cast<uint32_t>(std::atoi(ge.c_str()));
  info_remove(userinfo, "*ge_ext");
  // A player aid's grant (qw_admin.hpp) is the server's to give.
  for (const ge::server::AidKind& k : qw_aids()) info_remove(userinfo, k.key);
  c.ext = agree(s.cfg.offered, asked);
  // Our client (one that names the game's own set) sends its clock unasked while every player's
  // recording is written (kGeClock, qw_pov_record.hpp).
  // Read off the server info the client is told, so both ends agree on it.
  const auto told_ge = static_cast<uint32_t>(std::atoi(info_get(s.serverinfo, "*ge_ext").c_str()));
  if (asked[ExtFamily::ge] != 0) c.ext[ExtFamily::ge] |= told_ge & kGeClock;
  if (s.cfg.float_coords && !c.ext.has(ExtFamily::x, kXFloatCoords)) {  // sv_coords_float
    c = QwClient{};
    reject(s, from,
           "This server sends every position as a float, for its large maps. Your client needs "
           "the float coordinates extension: turn it on or update your client.");
    return;
  }
  c.coords = coords_of(c.ext);
  const bool proxy = !info_get(userinfo, "Qizmo").empty() || !info_get(userinfo, "*qtv").empty();
  c.need_pext = !named && !proxy;
  std::vector<std::string> taken;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (i != slot && s.clients[i].state != ConnState::free) taken.push_back(s.clients[i].name);
  c.name = unique_name(sanitize_name(info_get(userinfo, "name"), s.cfg.default_name), taken);
  if (s.name_rule != nullptr) s.name_rule(s.name_ctx, slot, c.name, true);
  info_set(userinfo, "name", c.name);
  c.userinfo = userinfo;
  const std::string msg = info_get(userinfo, "msg");
  c.msg_level = msg.empty() ? 1 : std::atoi(msg.c_str());
  channel_set_rate(c.ch, rate_of(s, userinfo, from), std::atoi(info_get(userinfo, "dupe").c_str()));
  c.connect_time = s.game->sv.time;
  c.talk.to = s.cfg.voice_route == VoiceRoute::all ? VoiceTo::all : VoiceTo::team;
  c.datagram.reserve(kMaxMsgLen);
  s.counts.connects++;
  s.log.push_back("connect " + std::to_string(slot) + " " + c.name + " " + gn::to_string(from) +
                  " ext " + describe_ext(c.ext));
  const uint8_t accept[5] = {0xff, 0xff, 0xff, 0xff, 'j'};
  send_oob(s, from, accept, sizeof accept);
  full_client_update(s, slot, -1);
}

void handle_oob(QwServer& s, const gn::Address& from, const uint8_t* data, size_t size) {
  s.counts.oob_in++;
  const std::string text(reinterpret_cast<const char*>(data) + 4,
                         strnlen(reinterpret_cast<const char*>(data) + 4, size - 4));
  pg::Words w;
  pg::tokenize_words(text.substr(0, text.find('\n')).c_str(), w);
  const std::string cmd = pg::word(w, 0);
  // A ping: "ping", or `k` alone or before a newline (a forwarder's probe).
  if (cmd == "ping" || cmd == "k") {
    const uint8_t l = 'l';
    send_oob(s, from, &l, 1);
  } else if (cmd == "status") {  // sv_status 0 or past sv_statusrate: no answer
    if (s.cfg.status.show > 0 && gs::limit_take(s.status_tries, s.now, s.cfg.status.rate))
      send_oob_print(s, from, status_text(s, std::atoi(pg::word(w, 1))));
  } else if (cmd == "getchallenge") {  // `getchallenge native <n>`: our client asks for the link
    bool ask_native = pg::word(w, 1) == std::string("native");
    if (ask_native && s.tunnel) {  // another version's client: no node, the classic way told
      const uint32_t theirs = native_asked_version(pg::word(w, 2));
      native_ask_keep(s.native_asks, from, theirs == kNativeVersion ? 0 : theirs);
      if (theirs != kNativeVersion) {
        ask_native = false;
        if (!s.cfg.native_only) send_oob_print(s, from, native_version_note(theirs) + "\n");
      }
    }
    reply_challenge(s, from, ask_native);
  } else if (cmd == "connect") {
    handle_connect(s, from, text);
  } else if (cmd == "rcon") {
    qw_rcon(s, from, text.substr(0, text.find('\n')));
  } else if (cmd == "log") {  // the frag log's last buffer (qw_fraglog.hpp)
    qw_log_query(s, from, pg::word(w, 1), w.count == 2);
  }
  // `ip` and the server extras are not answered.
}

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

void handle_packet(QwServer& s, int slot, const uint8_t* data, size_t size) {
  QwClient& c = s.clients[slot];
  size_t at = 0;
  if (!channel_process(c.ch, data, size, s.now, at)) return;
  c.heard = true;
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

// Puts the players a rewind moved back where they are.
void lag_restore(QwServer& s) {
  for (int j = 0; j < sh::kMaxClients; j++)
    if (s.lag_moved[j]) sh::set_origin(s.game->sv, j + 1, s.lag_saved[j]);
  for (bool& m : s.lag_moved) m = false;
}

// Moves each other live player to where client `me` saw him; false when `me` is not rewound (a
// bot, not in the game, or his userinfo's `cl_antilag 0`).
bool lag_move(QwServer& s, int me) {
  if (me < 0 || me >= sh::kMaxClients) return false;
  const QwClient& sc = s.clients[me];
  if (sc.state != ConnState::spawned || sc.local) return false;  // a bot aims at where players are
  if (!antilag_wanted(info_get(sc.userinfo, "cl_antilag"))) return false;
  const ServerFrame& f = sc.frames[sc.ch.incoming_acknowledged & 63];
  const double acked = f.sequence == sc.ch.incoming_acknowledged ? f.server_time : s.game->sv.time;
  const std::string maxfps = info_get(s.serverinfo, "maxfps");
  const double target =
      antilag_target(acked, sc.ping_s, maxfps.empty() ? 77 : std::atoi(maxfps.c_str()),
                     s.game->sv.time, s.cfg.antilag_exact, s.cfg.antilag_max_ms / 1000.0);
  s.lag_rewinds++;
  for (int j = 0; j < sh::kMaxClients; j++) {
    if (j == me || !s.clients[j].rules_active || s.clients[j].spectator) continue;
    sh::Edict& e = s.game->sv.edicts[static_cast<size_t>(j) + 1];
    if (e.health <= 0) continue;
    sh::Vec3f at;
    if (!antilag_position(s.antilag.players[j], target, e.velocity, at)) continue;
    s.lag_saved[j] = e.origin;
    s.lag_moved[j] = true;
    sh::set_origin(s.game->sv, j + 1, at);
  }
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
  const bool flagged = (m.flags & kAntilagFlag) != 0;
  if (!flagged && !(s.cfg.antilag >= 2 && s.cfg.antilag_projectiles)) return false;
  if (m.owner < 1 || m.owner > sh::kMaxClients) return false;
  return lag_move(s, m.owner - 1);
}

}  // namespace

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

// What the endpoint reads off a map's server once: the player model, the mod's fields, the
// map's static sounds and signon writes, the baselines and the server info.
// A bot the rules made themselves (a module's add_bot): a local seat they run, taken only when
// the slot is free here; let go when they remove it; its shown user info told to everyone.
bool rules_bot_seat(void* ctx, sv::RulesCommon::BotSeat what, int slot, const std::string& key,
                    const std::string& value) {
  auto& s = *static_cast<QwServer*>(ctx);
  if (slot < 0 || slot >= sh::kMaxClients) return false;
  QwClient& c = s.clients[slot];
  switch (what) {
    case sv::RulesCommon::BotSeat::take:
      if (c.state != ConnState::free) return false;
      c = QwClient{};
      c.state = ConnState::spawned;
      c.local = true;
      c.rules_bot = true;
      c.rules_active = true;
      c.userinfo = value;
      c.name = info_get(value, "name");
      c.userid = s.next_userid;
      s.next_userid = s.next_userid % 99 + 1;
      c.connect_time = s.game != nullptr ? s.game->sv.time : 0;
      c.ping_s = 0.010;  // a bot's ping is its skill (`*skill`), 10 until it has one
      s.log.push_back("bot " + std::to_string(slot) + " " + c.name);
      full_client_update(s, slot, -1);
      return true;
    case sv::RulesCommon::BotSeat::leave:
      if (!c.rules_bot) return false;
      c.rules_active = false;  // the rules let it go already
      qw_drop(s, slot, "left the game");
      return true;
    case sv::RulesCommon::BotSeat::info:
      if (!c.rules_bot || !info_set(c.userinfo, key, value)) return false;
      if (key == "name") c.name = value;
      for (int j = 0; j < sh::kMaxClients; j++) {
        if (s.clients[j].state == ConnState::free) continue;
        SvcMsg m;
        m.id = svc::setinfo;
        m.ints = {slot};
        m.strings = {key, value};
        reliable_svc(s, j, m);
      }
      if (key == "*skill") {
        c.ping_s = (value.empty() ? 10 : std::atoi(value.c_str())) / 1000.0;
        full_client_update(s, slot, -1);
      }
      return true;
  }
  return false;
}

bool bind_map(QwServer& s, const sv::RulesRunner& rules, std::string& error) {
  if (!rules || rules->models.empty()) {
    error = "the server has no map running";
    return false;
  }
  // Rules that keep their entities elsewhere (another game's) have none for this wire to send.
  if (rules.common == nullptr || rules->sv.edicts.empty()) {
    error =
        "this server sends Quake's and QuakeWorld's games only: the map's rules are another "
        "game's";
    return false;
  }
  s.rules = &rules;
  s.game = rules.common;
  sv::RulesCommon& qc = *rules.common;
  qc.bot_seat = &rules_bot_seat;
  qc.bot_ctx = &s;
  for (int i = 0; i < sh::kMaxClients; i++) {  // bots the rules made while their map loaded
    const sv::ClientInfo& b = qc.clients[i];
    if (!b.own_bot || s.clients[i].state != ConnState::free) continue;
    std::string info;
    for (const auto& [k, v] : b.userinfo) info_set(info, k, v);
    rules_bot_seat(&s, sv::RulesCommon::BotSeat::take, i, "", info);
  }
  s.player_model = 0;
  s.static_sounds.clear();
  s.signon.clear();
  for (size_t i = 1; i < qc.models.size(); i++)
    if (qc.models[i] == "progs/player.mdl") s.player_model = static_cast<int>(i);
  // What the map's load wrote: its static sounds and signon writes; its statics are qc.statics.
  for (const sv::NetEvent& ev : qc.out.events)
    if (ev.kind == sv::EventKind::ambient) {
      int index = 0;
      for (size_t i = 1; i < qc.sounds.size(); i++)
        if (qc.sounds[i] == ev.text) index = static_cast<int>(i);
      s.static_sounds.push_back(
          {ev.origin, index, static_cast<int>(ev.values[0]), static_cast<int>(ev.values[1])});
    }
  if (!qc.out.init.empty()) {
    if (qc.out.init.size() > kMaxMsgLen / 2) {
      error = "qw_start: the map's signon writes are " + std::to_string(qc.out.init.size()) +
              " bytes, more than one signon buffer carries (" + std::to_string(kMaxMsgLen / 2) +
              ")";
      return false;
    }
    s.signon.push_back(qc.out.init);
  }
  s.statics_known = static_cast<int>(qc.statics.size());
  sv::clear_frame(qc.out);
  s.baselines.assign(static_cast<size_t>(qc.sv.set.max_edicts), EntityState{});
  for (int e = 0; e < qc.sv.num_edicts; e++) {
    s.baselines[static_cast<size_t>(e)].number = e;
    if (!qc.sv.edicts[static_cast<size_t>(e)].free)
      s.baselines[static_cast<size_t>(e)] = entity_state(s, e);
  }
  for (size_t e = static_cast<size_t>(qc.sv.num_edicts); e < s.baselines.size(); e++)
    s.baselines[e].number = static_cast<int>(e);

  s.serverinfo.clear();
  info_set(s.serverinfo, "*version", kProgramVersion, kServerInfoBytes);
  info_set(s.serverinfo, "*z_ext", std::to_string(s.cfg.offered[ExtFamily::z]), kServerInfoBytes);
  if (s.cfg.offered[ExtFamily::ge] != 0)
    info_set(s.serverinfo, "*ge_ext",
             std::to_string(s.cfg.offered[ExtFamily::ge] | (s.pov != nullptr ? kGeClock : 0u)),
             kServerInfoBytes);
  info_set(s.serverinfo, "hostname", s.cfg.hostname, kServerInfoBytes);
  info_set(s.serverinfo, "maxclients", std::to_string(qc.sv.set.maxclients), kServerInfoBytes);
  info_set(s.serverinfo, "maxfps", std::to_string(s.cfg.maxfps), kServerInfoBytes);
  if (!s.cfg.ruleset.empty()) info_set(s.serverinfo, "ruleset", s.cfg.ruleset, kServerInfoBytes);
  info_set(s.serverinfo, "sv_antilag", std::to_string(s.cfg.antilag), kServerInfoBytes);
  if (s.cfg.antilag_projectiles)
    info_set(s.serverinfo, "sv_antilag_projectiles", "1", kServerInfoBytes);
  // What a server browser lists (qw_browse.hpp): the map, the rules' kind and whether
  // joining takes a password.
  info_set(s.serverinfo, "map", qc.map_name, kServerInfoBytes);
  // The skill only where monsters play it (a match's skill is the mod's leftover default).
  bool monsters = true;
  for (const char* rule : {"deathmatch", "teamplay", "coop"}) {
    const ge::console::Cvar* c = qc.cvars.find(rule);
    if (c == nullptr || c->value == "0") continue;
    info_set(s.serverinfo, rule, c->value, kServerInfoBytes);
    if (std::string_view(rule) == "deathmatch") monsters = false;
  }
  // The match's settings every QuakeWorld server publishes, zero or not.
  info_set(s.serverinfo, "maxspectators", std::to_string(s.cfg.max_spectators), kServerInfoBytes);
  for (const char* rule : {"teamplay", "fraglimit", "timelimit", "samelevel", "watervis"})
    if (const ge::console::Cvar* c = qc.cvars.find(rule); c != nullptr && !c->value.empty())
      info_set(s.serverinfo, rule, c->value, kServerInfoBytes);
  if (!s.cfg.progs_crc.empty()) info_set(s.serverinfo, "*progs", s.cfg.progs_crc, kServerInfoBytes);
  // The web address files come from: the operator's own (sv_download_server), else the server's own
  // web files with their certificate's digest. `sv_dlURL` says a real address to clients that read
  // that key instead.
  const std::string web = !s.cfg.download_server.empty() ? s.cfg.download_server : s.cfg.web_url;
  if (!web.empty()) info_set(s.serverinfo, "*dlserver", web, kServerInfoBytes);
  if (s.cfg.download_server.empty() && !s.cfg.web_pin.empty())
    info_set(s.serverinfo, "*dlpin", s.cfg.web_pin, kServerInfoBytes);
  if (const std::string told = ge::classic::content::web_base(web);
      ge::server::web_files_told(told) && told.rfind("http", 0) == 0)
    info_set(s.serverinfo, "sv_dlURL", told, kServerInfoBytes);
  if (const std::string pack =
          s.cfg.map_pack ? s.cfg.map_pack("maps/" + qc.map_name + ".bsp") : std::string();
      !pack.empty())
    info_set(s.serverinfo, "*mappack", pack, kServerInfoBytes);
  if (!s.cfg.map_repo_told.empty())
    info_set(s.serverinfo, "*maprepo", s.cfg.map_repo_told, kServerInfoBytes);
  if (s.cfg.cheats) {  // the rules' sv_cheats with it: god, give, noclip and fly
    info_set(s.serverinfo, "*cheats", "ON", kServerInfoBytes);
    qc.cvars.set("sv_cheats", "1", ge::console::Source::local, true);
  }
  if (const ge::console::Cvar* c = qc.cvars.find("skill"); c != nullptr && monsters)
    info_set(s.serverinfo, "skill", c->value, kServerInfoBytes);
  // A cooperative campaign says `deathmatch 0` outright, as other coop servers do.
  if (const ge::console::Cvar* coop = qc.cvars.find("coop"); coop != nullptr && coop->on())
    info_set(s.serverinfo, "deathmatch", "0", kServerInfoBytes);
  const int needpass =
      (s.cfg.password.empty() ? 0 : 1) | (s.cfg.spectator_password.empty() ? 0 : 2);
  if (needpass != 0) info_set(s.serverinfo, "needpass", std::to_string(needpass), kServerInfoBytes);
  // The move's switches a client predicts with, when not at their defaults (pm_ktjump 0).
  for (const auto& [k, v] : sh::changed_info(qc.sv.set))
    info_set(s.serverinfo, k, v, kServerInfoBytes);
  for (const auto& [k, v] : qc.serverinfo) info_set(s.serverinfo, k, v, kServerInfoBytes);
  for (const auto& [k, v] : s.cfg.info)
    if (!v.empty()) info_set(s.serverinfo, k, v, kServerInfoBytes);
  // The game's words the rules leave (its `stats`): answered before the rules call them bad.
  qc.word_left = s.game_command_after;
  qc.word_left_ctx = s.game_ctx;
  if (s.cfg.antilag > 0) {
    qc.lag_rewind = &lag_rewind;
    qc.lag_ctx = &s;
    qc.lag_level = s.cfg.antilag;
    qc.sv.lag_push = &lag_push;
    qc.sv.lag_push_ctx = &s;
  }
  return true;
}

bool qw_start(QwServer& s, const sv::RulesRunner& rules, gn::Transport& t, const ServerConfig& cfg,
              std::string& error) {
  s.cfg = cfg;
  s.transport = &t;
  s.rng = ge::core::make_rng(cfg.seed);
  if (cfg.voice) s.cfg.offered[ExtFamily::x2] |= kX2Voice;
  if (cfg.float_coords) s.cfg.offered[ExtFamily::x] |= kXFloatCoords;
  s.socket = &t;
  if (cfg.native && cfg.join_key == nullptr) {  // ours through the node, the rest plainly
    bool opened = false;
    if (!native_host(s.tunnel, t, cfg.seed, nullptr, nullptr, 0, opened, error)) return false;
    s.transport = &s.tunnel->inner;
  }  // sealed: opened in qw_frame once the host key is in
  if (!bind_map(s, rules, error)) return false;
  s.packets.reserve(static_cast<size_t>(sh::kMaxClients) * 4);
  return true;
}

bool qw_change(QwServer& s, const sv::RulesRunner& next, std::string& error) {
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].state != ConnState::free) stuff(s, i, "changing\n");
  if (s.game != nullptr) {
    s.game->lag_rewind = nullptr;
    s.game->lag_ctx = nullptr;
    s.game->sv.lag_push = nullptr;
    s.game->bot_seat = nullptr;
    s.game->word_left = nullptr;
  }
  for (int i = 0; i < sh::kMaxClients; i++)  // the old rules' own bots go with their map
    if (s.clients[i].rules_bot) {
      s.clients[i].rules_active = false;
      qw_drop(s, i, "left the game");
    }
  if (!bind_map(s, next, error)) return false;
  s.spawncount++;
  for (int i = 0; i < sh::kMaxClients; i++) {
    QwClient& c = s.clients[i];
    antilag_clear(s.antilag, i);
    if (c.state == ConnState::free || c.local) continue;  // the game seats its own on `next`
    c.state = ConnState::connected;
    c.rules_active = false;
    c.delta_byte = -1;
    for (ServerFrame& f : c.frames) f = ServerFrame{};
    for (bool& known : c.stats_known) known = false;
    c.statics_sent = 0;
    c.dl = ServerDownload{};
    stuff(s, i, "reconnect\n");
  }
  s.log.push_back("change " + next->map_name);
  return true;
}

void qw_unbind(QwServer& s) {
  if (s.game != nullptr) {
    s.game->lag_rewind = nullptr;
    s.game->lag_ctx = nullptr;
    s.game->sv.lag_push = nullptr;
    s.game->bot_seat = nullptr;
    s.game->word_left = nullptr;
  }
  s.game = nullptr;
  s.rules = nullptr;
}

void qw_drop(QwServer& s, int slot, const std::string& why) {
  QwClient& c = s.clients[slot];
  if (c.state == ConnState::free) return;
  uint8_t buf[kMaxPacket];
  const uint8_t bye = svc::disconnect;
  for (int i = 0; i < (c.local ? 0 : 2); i++) {
    const size_t n = channel_transmit(c.ch, &bye, 1, s.now, buf);
    if (i == 0 && s.pov != nullptr) pov_sent(*s.pov, s, slot, buf, n);  // the goodbye he reads
    gn::transport_send(*s.transport, c.address, buf, n, static_cast<int64_t>(s.now * 1e6));
    s.counts.datagrams_out++;
    s.counts.bytes_out += static_cast<int64_t>(n);
  }
  if (c.rules_active && s.unseat != nullptr)
    s.unseat(s.seat_ctx, slot);
  else if (c.rules_active && s.rules != nullptr)
    s.rules->drop(slot);
  antilag_clear(s.antilag, slot);
  std::string line = "drop " + std::to_string(slot);
  line += ' ';
  line += c.name;
  line += ": ";
  line += why;
  s.log.push_back(line);
  s.counts.drops++;
  if (s.pov != nullptr) pov_end(*s.pov, s, slot);
  if (!c.local && why != "timed out" && s.cfg.zombie_s > 0)
    s.zombies.push_back({c.address, c.ch, slot, c.userid, s.now + s.cfg.zombie_s});
  c = QwClient{};
  full_client_update(s, slot, -1);
}

bool qw_add_local(QwServer& s, int slot, const std::string& name, std::string& error, bool bot) {
  if (slot < 0 || slot >= sh::kMaxClients || s.clients[slot].state != ConnState::free) {
    error = "slot " + std::to_string(slot) + " is taken by a player";
    return false;
  }
  QwClient& c = s.clients[slot];
  c = QwClient{};
  c.state = ConnState::spawned;
  c.local = true;
  c.rules_active = true;
  c.name = name;
  c.userid = s.next_userid;
  s.next_userid = s.next_userid % 99 + 1;
  c.connect_time = s.game->sv.time;
  info_set(c.userinfo, "name", name);
  if (bot) info_set(c.userinfo, "*bot", "1");
  if (!bot && s.cfg.voice) c.ext[ExtFamily::x2] |= kX2Voice;  // the window's player talks, hears
  c.talk.to = s.cfg.voice_route == VoiceRoute::all ? VoiceTo::all : VoiceTo::team;
  c.talk.heard = !bot;  // no client to send `unmuteall`: he listens from the start
  s.log.push_back("local " + std::to_string(slot) + " " + name);
  full_client_update(s, slot, -1);
  return true;
}

void qw_local_voice(QwServer& s, int slot, const ClcMsg& m) {
  if (slot < 0 || slot >= sh::kMaxClients || !s.clients[slot].local) return;
  relay_voice(s, slot, m);
}

void qw_set_serverinfo(QwServer& s, const std::string& key, const std::string& value) {
  if (info_get(s.serverinfo, key) == value) return;
  if (!info_set(s.serverinfo, key, value, kServerInfoBytes)) return;
  SvcMsg m;
  m.id = svc::serverinfo;
  m.strings = {key, value};
  for (int slot = 0; slot < sh::kMaxClients; slot++)
    if (s.clients[slot].state != ConnState::free) reliable_svc(s, slot, m);
}

void qw_set_info(QwServer& s, int slot, const std::string& key, const std::string& value) {
  QwClient& c = s.clients[slot];
  if (c.state == ConnState::free || info_get(c.userinfo, key) == value) return;
  if (!info_set(c.userinfo, key, value)) return;
  if (key == "name") c.name = value;
  if (c.rules_active) s.rules->user_info(slot, key, value);
  for (int j = 0; j < sh::kMaxClients; j++) {
    if (s.clients[j].state == ConnState::free) continue;
    SvcMsg m;
    m.id = svc::setinfo;
    m.ints = {slot};
    m.strings = {key, value};
    reliable_svc(s, j, m);
  }
}

void qw_print_all(QwServer& s, const std::string& text) {
  for (int j = 0; j < sh::kMaxClients; j++)
    if (s.clients[j].state == ConnState::spawned) client_print(s, j, 2, text);
}

void qw_shutdown(QwServer& s, const std::string& text) {
  qw_frag_close(s);
  for (int j = 0; j < sh::kMaxClients; j++) {
    // A listen server's own seat is the window itself, which closes with it.
    if (s.clients[j].state != ConnState::spawned || s.clients[j].local) continue;
    client_print(s, j, 2, text);  // goes with the disconnect's first datagram
    qw_drop(s, j, "server shutdown");
  }
  if (s.pov != nullptr)  // the players still joining: their files end here too
    for (int j = 0; j < sh::kMaxClients; j++) pov_end(*s.pov, s, j);
}

int qw_count(const QwServer& s, ConnState at_least) {
  int n = 0;
  for (const QwClient& c : s.clients)
    if (c.state != ConnState::free && static_cast<int>(c.state) >= static_cast<int>(at_least)) n++;
  return n;
}

namespace {

std::string quoted(const std::string& s) {
  std::string q;
  q.reserve(s.size() + 2);
  q += '"';
  q += s;
  q += '"';
  return q;
}

}  // namespace

std::string status_text(const QwServer& s, int opt) {
  std::string info = s.serverinfo;
  if (s.cfg.status.uptime > 0)
    info_set(info, "uptime", gs::uptime_text(s.now - s.started, s.cfg.status.uptime));
  std::string t = info + "\n";
  if (s.cfg.status.show < 2) return t;  // sv_status 1: the info alone
  for (int i = 0; i < sh::kMaxClients; i++) {
    const QwClient& c = s.clients[i];
    if (c.state == ConnState::free) continue;
    int frags = 0;
    if (c.rules_active) frags = static_cast<int>(s.game->world.clients[i].numbers.frags);
    // A seat the server plays itself (a bot, a listen server's own player) has no link: 0 ms.
    const int ping = c.local                         ? 0
                     : c.state != ConnState::spawned ? 999
                     : c.ping_samples == 0           ? 9999
                                                     : static_cast<int>(c.ping_s * 1000);
    const int minutes = static_cast<int>((s.game->sv.time - c.connect_time) / 60);
    auto colour = [&](const char* key) {
      int v = std::atoi(info_get(c.userinfo, key).c_str());
      return v < 0 ? 0 : v > 16 ? 16 : v;
    };
    std::string name = c.name;
    std::string fr = std::to_string(frags);
    if (c.spectator) {
      name.insert(0, "\\s\\");
      fr = (opt & 8) ? "S" : "-9999";
    }
    const std::string fields[] = {std::to_string(c.userid),
                                  fr,
                                  std::to_string(minutes),
                                  std::to_string(c.spectator ? -ping : ping),
                                  quoted(name),
                                  quoted(info_get(c.userinfo, "skin")),
                                  std::to_string(colour("topcolor")),
                                  std::to_string(colour("bottomcolor"))};
    for (size_t k = 0; k < std::size(fields); k++) {
      if (k > 0) t += ' ';
      t += fields[k];
    }
    if (opt & 16) {
      t += ' ';
      t += quoted(info_get(c.userinfo, "team"));
    }
    if (opt & 64) t += " \"\"";
    if (opt & 128) t += " \"h\"";
    t += "\n";
  }
  return t;
}

namespace {

// A look value as a byte: below `lo` it is `lo`, above 255 it is 255, the fraction dropped.
int look_byte(float v, int lo) {
  return v < static_cast<float>(lo) ? lo : v > 255 ? 255 : static_cast<int>(v);
}

}  // namespace

void entity_look(EntityState& st, float alpha, float scale, const float colormod[3]) {
  if (alpha != 1) {
    const int v = static_cast<int>(alpha * 254);
    st.alpha = alpha >= 1 ? 0 : v < 1 ? 1 : v > 254 ? 254 : v;
  }
  st.scale = scale == 1 ? 16 : look_byte(scale * 16, 1);
  for (int c = 0; c < 3; c++) st.colormod[c] = look_byte(colormod[c] * 32, 0);
}

void status_players(const QwServer& s, std::vector<gn::StatusPlayer>& out) {
  out.clear();
  for (int i = 0; i < sh::kMaxClients; i++) {
    const QwClient& c = s.clients[i];
    if (c.state == ConnState::free) continue;
    gn::StatusPlayer p;
    p.name = c.name;
    p.team = info_get(c.userinfo, "team");
    // The colours the player picked (the palette's rows 0 to 13), drawn by a hub on its board.
    auto row = [&](const char* key) {
      const std::string v = info_get(c.userinfo, key);
      const int n = v.empty() ? -1 : std::atoi(v.c_str());
      return n < 0 ? gn::kNoColourRow : static_cast<uint8_t>(n > 13 ? 13 : n);
    };
    p.top = row("topcolor");
    p.bottom = row("bottomcolor");
    p.score = c.rules_active ? static_cast<int32_t>(s.game->world.clients[i].numbers.frags) : 0;
    const int ping = c.state != ConnState::spawned || c.ping_samples == 0
                         ? 0
                         : static_cast<int>(c.ping_s * 1000);
    p.ping_ms = static_cast<uint16_t>(ping < 0 ? 0 : ping > 9999 ? 9999 : ping);
    const double minutes = (s.game->sv.time - c.connect_time) / 60;
    p.minutes = static_cast<uint16_t>(minutes < 0 ? 0 : minutes > 65535 ? 65535 : minutes);
    p.flags = static_cast<uint8_t>((c.local ? gn::kPlayerBot : 0) |
                                   (c.spectator ? gn::kPlayerSpectator : 0));
    out.push_back(std::move(p));
  }
}

EntityState entity_state(const QwServer& s, int e) {
  EntityState st;
  st.number = e;
  const sv::WorldEntity& row = s.game->world.entities[static_cast<size_t>(e)];
  st.modelindex = row.modelindex;
  st.frame = row.frame;
  st.colormap = row.colormap;
  st.skin = row.skin;
  st.effects = row.effects;
  st.origin = row.origin;
  st.angles = row.angles;
  entity_look(st, row.alpha, row.scale, row.colormod);
  return st;
}

namespace {

// A score that moved this frame told to every client, as the scoreboard reads it.
void tell_frags(QwServer& s) {
  for (int i = 0; i < sh::kMaxClients; i++) {
    QwClient& c = s.clients[i];
    if (!c.rules_active) continue;
    const int frags = c.pick_number != 0 ? c.pick_number
                                         : static_cast<int>(s.game->world.clients[i].numbers.frags);
    if (frags == c.frags_told) continue;
    c.frags_told = frags;
    SvcMsg m;
    m.id = svc::updatefrags;
    m.ints = {i, frags};
    for (int j = 0; j < sh::kMaxClients; j++)
      if (s.clients[j].state != ConnState::free) reliable_svc(s, j, m);
  }
}

}  // namespace

namespace {

// A packet from a zombie's address and port (QwServer::zombies): taken on his channel, its
// commands never run, answered with the goodbye alone.
void answer_zombie(QwServer& s, const gn::Address& from, uint16_t qport, const uint8_t* buf,
                   size_t size) {
  for (QwServer::Zombie& z : s.zombies) {
    if (!gn::same_host(z.address, from) || (z.ch.carried ? z.address != from : z.ch.qport != qport))
      continue;
    z.address = from;
    size_t at = 0;
    if (!channel_process(z.ch, buf, size, s.now, at)) return;
    uint8_t out[kMaxPacket];
    const uint8_t bye = svc::disconnect;
    const size_t n = channel_transmit(z.ch, &bye, 1, s.now, out);
    gn::transport_send(*s.transport, z.address, out, n, static_cast<int64_t>(s.now * 1e6));
    s.counts.datagrams_out++;
    s.counts.bytes_out += static_cast<int64_t>(n);
    return;
  }
}

}  // namespace

namespace {

// The frame's parts' timing zones (prof/zones.hpp), named once.
uint32_t zone_receive() {
  static const uint32_t id = ge::prof::zone_id("net.receive");
  return id;
}
uint32_t zone_events() {
  static const uint32_t id = ge::prof::zone_id("net.events");
  return id;
}

void frame_body(QwServer& s, int64_t now_us);

}  // namespace

void qw_frame(QwServer& s, int64_t now_us) {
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
    if (!s.native_ents.on) native_ents_start(s.native_ents, *s.tunnel->node);
    native_ents_receive(s.native_ents, s.native_in);
  }
  frame_body(s, now_us);
  if (s.tunnel) {
    native_ents_frame(s.native_ents, s);
    gn::tunnel_flush(*s.tunnel, now_us);
  }
}

namespace {
void frame_body(QwServer& s, int64_t now_us) {
  s.now = static_cast<double>(now_us) / 1e6;
  std::erase_if(s.zombies, [&s](const QwServer::Zombie& z) { return s.now > z.until; });
  if (s.started < 0) s.started = s.now;
  s.frames++;
  s.packets.clear();
  ge::prof::ZoneParts part;
  part.begin(zone_receive());  // the datagrams read
  gn::transport_pump(*s.transport, now_us);
  uint8_t buf[gn::kMaxDatagram];
  gn::Address from;
  while (true) {
    const int n = gn::transport_receive(*s.transport, buf, sizeof buf, from, now_us);
    if (n <= 0) break;
    const auto size = static_cast<size_t>(n);
    s.counts.datagrams_in++;
    s.counts.bytes_in += n;
    if (!s.blackholes.entries.empty() && gs::blackholed(s.blackholes, from, qw_unix_time(s))) {
      s.counts.blackholed++;
      continue;
    }
    if (is_out_of_band(buf, size)) {
      handle_oob(s, from, buf, size);
      continue;
    }
    // A client through the node is known by its carried address alone: its compact header has
    // no qport (shooters_edge/classic/protocol/channel.hpp § CARRIED).
    const bool carried = s.tunnel && gn::tunnel_carried(*s.tunnel, from);
    uint16_t qport = 0;
    if (!carried && !peek_qport(buf, size, qport)) continue;
    int slot = -1;
    for (int i = 0; i < sh::kMaxClients; i++) {
      QwClient& c = s.clients[i];
      if (c.state == ConnState::free || !gn::same_host(c.address, from) ||
          c.ch.carried != carried || (carried ? c.address != from : c.ch.qport != qport))
        continue;
      c.address = from;  // a NAT may have moved the port
      slot = i;
      break;
    }
    if (slot < 0) {
      answer_zombie(s, from, qport, buf, size);
      continue;
    }
    QwClient& c = s.clients[slot];
    if (c.hold_s > 0 || !c.held.empty()) {  // held back for the minimum ping
      c.held.push_back({s.now + c.hold_s, std::vector<uint8_t>(buf, buf + size)});
      continue;
    }
    handle_packet(s, slot, buf, size);
  }
  for (int i = 0; i < sh::kMaxClients; i++) {  // the held packets whose time has come, in order
    QwClient& c = s.clients[i];
    size_t let = 0;
    while (let < c.held.size() && c.held[let].at <= s.now) let++;
    if (let == 0) continue;
    std::vector<QwClient::Held> due(std::make_move_iterator(c.held.begin()),
                                    std::make_move_iterator(c.held.begin() + let));
    c.held.erase(c.held.begin(), c.held.begin() + static_cast<std::ptrdiff_t>(let));
    for (const QwClient::Held& h : due) {
      if (s.clients[i].state == ConnState::free) break;
      handle_packet(s, i, h.bytes.data(), h.bytes.size());
    }
  }
  // The moves that came through the node, each to its client by the peer's address.
  if (s.tunnel && !s.native_in.empty()) {
    const gn::Node& node = *s.tunnel->node;
    for (const NativeMoveIn& in : s.native_in) {
      if (in.peer < 0 || in.peer >= static_cast<int>(node.peers.size())) continue;
      const gn::Address& peer_at = node.peers[static_cast<size_t>(in.peer)].address;
      for (int i = 0; i < sh::kMaxClients; i++)
        if (s.clients[i].state != ConnState::free && !s.clients[i].local &&
            s.clients[i].address == peer_at) {
          take_native_move(s, i, in.move);
          break;
        }
    }
  }
  s.native_in.clear();
  for (const sh::Packet& p : s.local_moves)  // the game's own seats, after the network's
    if (p.client >= 0 && p.client < sh::kMaxClients && s.clients[p.client].local &&
        s.game->sv.clients[static_cast<size_t>(p.client)].active)
      s.packets.push_back(p);
  s.local_moves.clear();
  part.end();

  s.rules->frame(s.packets.data(), static_cast<int>(s.packets.size()));
  part.begin(zone_events());  // what the frame did, told: frags, events, recordings, drops
  if (s.local_tap != nullptr) s.local_tap(s.local_ctx, *s.game);
  for (int i = 0; i < sh::kMaxClients; i++) {  // the rules' turns, each for his next datagram
    sv::RulesCommon::Turn& t = s.game->turns[i];
    if (!t.on) continue;
    t.on = false;
    QwClient& c = s.clients[i];
    if (c.state != ConnState::spawned || c.local) continue;
    c.turn_pending = true;
    c.turn_teleport = t.teleport;
    c.turn_to = t.angles;
  }
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].rules_active)
      antilag_record(s.antilag, i, s.game->sv.time,
                     s.game->sv.edicts[static_cast<size_t>(i) + 1].origin);
  route_events(s);
  tell_frags(s);
  qw_frag_frame(s);
  if (s.mvd) mvd_frame(s, *s.mvd);
  for (MultiviewRecorder* r : s.streams) mvd_frame(s, *r);

  for (int i = 0; i < sh::kMaxClients; i++) {
    QwClient& c = s.clients[i];
    if (c.state == ConnState::free || c.local) continue;
    if (c.ch.overflow) {
      const std::string name = c.name;
      qw_drop(s, i, "reliable channel overflowed");
      qw_print_all(s, name + " overflowed\n");  // everyone told, as the timeout is
    } else if (s.now - c.ch.last_received > s.cfg.timeout_s) {
      const std::string name = c.name;
      qw_drop(s, i, "timed out");
      qw_print_all(s, name + " timed out\n");
    } else if (c.rules_active && s.game->clients[i].drop) {
      qw_drop(s, i, "dropped by the mod");
    } else if (double ratio = 0;
               c.state == ConnState::spawned &&
               ge::server::skew_check(c.skew, s.now, s.cfg.skew, ratio) != ge::server::Skew::fine) {
      const std::string name = c.name;
      s.log.push_back(name + " [" + gn::to_string(c.address) + "]: time skew " +
                      ge::core::num::to_fixed(ratio, 3));
      if (ratio > s.cfg.skew.kick && s.cfg.skew.kick > 1) {
        qw_drop(s, i, "time skew too high");
        qw_print_all(s, name + " was dropped for a fast clock.\n");
      }
    } else if (c.state == ConnState::spawned &&
               ge::server::idle_over(c.idle, s.now, s.cfg.idle_time)) {
      const std::string name = c.name;
      qw_drop(s, i, "idling");
      qw_print_all(s, name + " was dropped for idling.\n");
    }
  }
  if (s.now - s.last_ping_update >= 2) {
    s.last_ping_update = s.now;
    for (int i = 0; i < sh::kMaxClients; i++) {
      QwClient& c = s.clients[i];
      if (c.state == ConnState::free) continue;
      const uint64_t acc = c.ch.accepted - c.last_accepted, drop = c.ch.dropped - c.last_dropped;
      c.loss_pct = acc + drop ? static_cast<int>(100 * drop / (acc + drop)) : 0;
      c.last_accepted = c.ch.accepted;
      c.last_dropped = c.ch.dropped;
      for (int j = 0; j < sh::kMaxClients; j++) {
        if (s.clients[j].state != ConnState::spawned) continue;
        SvcMsg m;
        m.id = svc::updateping;
        m.ints = {i, static_cast<int>(c.ping_s * 1000)};
        reliable_svc(s, j, m);
        m.id = svc::updatepl;
        m.ints = {i, c.loss_pct};
        reliable_svc(s, j, m);
      }
    }
  }
  part.end();
  send_frames(s);
}
}  // namespace

}  // namespace shooters_edge::net
