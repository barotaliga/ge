// The QuakeWorld server's connectionless packets (qw_server.hpp): the challenge table, refusals,
// the protocol extensions asked, the rates a client is held to, and the connect with its checks
// (passwords, VIPs, bans, the seat taken), ping and status.
//
// ge:summary The QuakeWorld server: challenges, rates, the connect and its checks, connectionless
// ge:summary answers
// ge:keywords getchallenge connect reject status ping challenge-table qport reconnect vip rate
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/games/q1/net/qw_server_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_server;

namespace detail::qw_server {

// One an address, the same one asked again (shooters_edge/classic/protocol/challenges.hpp).
int32_t new_challenge(QwServer& s, const gn::Address& from) {
  return ge::classic::challenge_issue(s.challenges, from, [&s] {
    return static_cast<int32_t>(ge::core::next(s.rng) * 2147483647.0);
  });
}

void reply_challenge(QwServer& s, const gn::Address& from, bool ask_native) {
  const int32_t value = new_challenge(s, from);
  gs::join_ping_asked(s.join_pings, from, static_cast<int64_t>(s.now * 1e6));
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

}  // namespace detail::qw_server

// The rate bounds a client from `from` is held to (sv_lanrate frees the LAN's).
gs::RateLimits rate_limits_of(const QwServer& s, const gn::Address& from) {
  return gs::rate_limits_for({s.cfg.minrate, s.cfg.maxrate}, s.cfg.lan_rate, from);
}

int rate_of(const QwServer& s, const std::string& info, const gn::Address& from, bool fetching) {
  const gs::RateLimits l =
      gs::download_limits({s.cfg.minrate, s.cfg.maxrate}, s.cfg.download_maxrate, fetching);
  return gs::rate_in_force(info_get(info, "rate"), gs::rate_limits_for(l, s.cfg.lan_rate, from));
}

void rate_apply(QwServer& s, QwClient& c) {
  channel_set_rate(c.ch, rate_of(s, c.userinfo, c.address, c.dl.active),
                   std::atoi(info_get(c.userinfo, "dupe").c_str()));
}

bool download_held(const QwServer& s, const QwClient& c) {
  return s.cfg.download_maxrate > 0 && !(s.cfg.lan_rate && gs::rate_on_lan(c.address));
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

namespace detail::qw_server {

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
  const gs::PingSpan ping =
      gs::join_ping_heard(s.join_pings, from, static_cast<int64_t>(s.now * 1e6));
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
  if (native_front_vouches(s.tunnel.get(), from) &&
      std::none_of(std::begin(s.clients), std::end(s.clients), [&](const QwClient& c) {
        return c.state != ConnState::free && c.address == from;
      }))
    ge::classic::challenge_learn(s.challenges, from, challenge);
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
  // A newcomer too near or too far to play here (sv_join_minping, sv_join_maxping): never one
  // taking back a seat, a VIP or a spectator.
  if (!back && vip == 0 && !spectator) {
    const std::string refusal = gs::join_ping_refusal(s.cfg.join_ping, ping, from);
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
  rate_apply(s, c);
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

}  // namespace detail::qw_server

}  // namespace shooters_edge::net
