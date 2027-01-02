// Quake II's net server out of band (q2_net_server_parts.hpp): the challenge, a connect taken or
// refused, the info and status answers, the names a server keeps.
//
// ge:summary Quake II's net server out of band: challenges, connects, refusals, info and status
// ge:keywords q2-server out-of-band getchallenge connect refusal status-text info-text
// ge:keywords native-ask version-mismatch shown-name cut-name
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "server/admission.hpp"
#include "server/join_ping.hpp"
#include "server/operator.hpp"
#include "server/rate.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/q2/net/q2_admin.hpp"
#include "shooters_edge/games/q2/net/q2_net_server_parts.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/net/ge_ext.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace q2sv {

// A name a player can be shown: something but spaces and control characters in its first 15.
bool shown_name(const std::string& name) {
  for (size_t i = 0; i < name.size() && i < 15; i++)
    if (name[i] > 32 && name[i] < 127) return true;
  return false;
}

// The name a server keeps: its first 15 characters, each one's high bit cleared.
std::string cut_name(const std::string& name) {
  std::string out = name.substr(0, 15);
  for (char& ch : out) ch = static_cast<char>(static_cast<unsigned char>(ch) & 0x7f);
  return out;
}

namespace {

// The wider limits the hosted game asked for (Q2Raw::ext): 0 for our own rules.
int ext_of(const Q2NetServer& s) { return s.native != nullptr ? s.native->raw.ext : 0; }

// A password setting that asks for one: neither empty nor `none`.
bool set(const std::string& password) { return !password.empty() && password != "none"; }

std::string info_text(const Q2NetServer& s) {
  char line[96];
  std::snprintf(line, sizeof line, "%16s %8s %2d/%2d\n", s.cfg.hostname.c_str(),
                (*s.rules)->map_name.c_str(), q2_net_clients(s), q2_public_slots(s));
  return line;
}

std::string status_text(const Q2NetServer& s) {
  std::string info;
  info_set(info, "hostname", s.cfg.hostname);
  info_set(info, "mapname", (*s.rules)->map_name);
  info_set(info, "maxclients", std::to_string(q2_public_slots(s)));
  info_set(info, "maxspectators", std::to_string(s.cfg.max_spectators));
  if (!s.cfg.ruleset.empty()) info_set(info, "ruleset", s.cfg.ruleset);
  // `needpass`: 1 a player's password asked, 2 a spectator's.
  info_set(info, "needpass",
           std::to_string((set(s.cfg.password) ? 1 : 0) | (set(s.cfg.spectator_password) ? 2 : 0)));
  q2_status_keys(s, info);
  info_set(info, "protocol", std::to_string(q2_status_protocol(ext_of(s))));
  if (s.cfg.status.uptime > 0)
    info_set(info, "uptime", ge::server::uptime_text(s.now - s.started, s.cfg.status.uptime));
  std::string t = info + "\n";
  if (s.cfg.status.show < 2) return t;  // sv_status 1: the info alone
  for (int i = 0; i < q2_net_slots(s); i++) {
    const Q2NetClient& c = s.clients[i];
    if (!q2_held(c)) continue;
    const int frags = static_cast<int>((*s.rules)->world.clients[i].numbers.frags);
    t += std::to_string(frags) + " " + std::to_string(c.ping_ms) + " \"" + c.name + "\"\n";
  }
  return t;
}

void connect(Q2NetServer& s, const gn::Address& from, const std::vector<std::string>& w) {
  if (w.size() < 2) return;
  const ge::server::PingSpan ping =
      ge::server::join_ping_heard(s.join_pings, from, static_cast<int64_t>(s.now * 1e6));
  Q2ConnectAsk ask;
  std::string unsupported;
  if (!q2_connect_ask(w, ask, unsupported)) return refuse(s, from, unsupported);
  if (w.size() < 5) return;
  if (const std::string old = q2_extended_refusal(ext_of(s), ask); !old.empty())
    return refuse(s, from, old);
  const auto qport = static_cast<uint16_t>(std::atoi(w[2].c_str()));
  // A repeat from a held slot's address and port while it waits for its first `new`: told again
  // that it is connected. Its challenge was used by the first, so this comes before the check:
  // under loss the answer to a connect is lost as often as the connect.
  for (const Q2NetClient& c : s.clients)
    if (c.stage == Q2Slot::signon && !c.newed && gn::same_host(c.address, from) &&
        c.address.port == from.port)
      return send_oob(s, from, "client_connect");
  // By the host and the number (shooters_edge/classic/protocol/challenges.hpp): a port that moved
  // still finds it.
  const int32_t challenge = std::atoi(w[3].c_str());
  if (native_front_vouches(s.tunnel.get(), from) &&
      std::none_of(std::begin(s.clients), std::end(s.clients),
                   [&](const Q2NetClient& c) { return q2_held(c) && c.address == from; }))
    ge::classic::challenge_learn(s.challenges, from, challenge);
  switch (ge::classic::challenge_check(s.challenges, from, challenge)) {
    case ge::classic::ChallengeCheck::none:
      return refuse(s, from, "No challenge for address.");
    case ge::classic::ChallengeCheck::bad:
      return refuse(s, from, "Bad challenge.");
    case ge::classic::ChallengeCheck::ok:
      break;
  }
  if (ge::server::ban_refuses(s.bans, s.cfg.ban_mode, from,
                              s.cfg.unix_time ? s.cfg.unix_time() : 0))
    return refuse(s, from, "Banned.");
  if (s.cfg.native_only && (!s.tunnel || !gn::tunnel_carried(*s.tunnel, from)))
    return refuse(s, from, native_refusal(s.native_asks, from));  // sv_protocol native
  std::string userinfo = w[4];
  // A connect from a held slot's address and port (not a repeat, above): the client starting over,
  // the old one dropped ("reconnected") and the slot taken again. A zombie's settings for the
  // forced reconnect carry.
  std::string carried_var, carried_value;
  bool returning = false;  // the slot its address held taken back: held to no ping limit
  for (int i = 0; i < sh::kMaxClients; i++) {
    Q2NetClient& c = s.clients[i];
    if (c.stage == Q2Slot::free || c.stage == Q2Slot::dummy || !gn::same_host(c.address, from) ||
        c.address.port != from.port)
      continue;
    returning = true;
    if (c.stage == Q2Slot::zombie) {
      carried_var = c.reconnect_var;
      carried_value = c.reconnect_value;
      c = Q2NetClient{};
      continue;
    }
    drop_told(s, i, "reconnected", Told::dropped);
    c = Q2NetClient{};
  }
  bool back = false;  // a zombie of its host with its qport
  for (const Q2NetClient& c : s.clients)
    back = back || (c.stage == Q2Slot::zombie && gn::same_host(c.address, from) &&
                    (c.qport == qport || c.address.port == from.port));
  returning = returning || back;
  // sv_locked: only a client taking back the slot its address still holds
  if (s.cfg.locked && !back) return refuse(s, from, "Server is locked.");
  if (s.cfg.ip_limit > 0) {  // one address's slots held to sv_iplimit, a zombie's a half
    std::vector<ge::server::HeldSeat> held;
    for (const Q2NetClient& o : s.clients)
      if (o.stage != Q2Slot::free && o.stage != Q2Slot::dummy)
        held.push_back({o.address, o.stage == Q2Slot::zombie});
    const std::string refusal = ge::server::admit_refusal(s.cfg.ip_limit, from, held);
    if (!refusal.empty()) return refuse(s, from, refusal);
  }
  // THE USER INFO (the strict rule, shooters_edge/classic/protocol/info.hpp), then a name with
  // something to show in its first 15 characters.
  if (userinfo.empty()) return refuse(s, from, "Empty userinfo string.");
  if (!info_strict(userinfo)) return refuse(s, from, "Malformed userinfo string.");
  if (!shown_name(info_get(userinfo, "name")))
    return refuse(s, from, "Please set your name before connecting.");
  const std::string asked = info_get(userinfo, "spectator");
  const bool spectator = !asked.empty() && asked != "0";
  // A wrong password past sv_passwordrate gets no answer (server/limit.hpp).
  auto wrong = [&](const char* why) {
    if (ge::server::limit_take(s.password_tries, s.now, s.cfg.password_rate)) refuse(s, from, why);
  };
  if (spectator && set(s.cfg.spectator_password) && asked != s.cfg.spectator_password)
    return wrong("Spectator password required or incorrect.\nConnection refused.");
  const std::string given = info_get(userinfo, "password");
  bool vip = false;
  for (const std::string& word : s.cfg.vip_passwords) vip = vip || (set(word) && given == word);
  if (!vip && !spectator && set(s.cfg.password) && given != s.cfg.password)
    return wrong("Password required or incorrect.\nConnection refused.");
  const bool named_vip = vip;  // by a VIP password, not the one every player here gives
  vip = vip || (set(s.cfg.password) && given == s.cfg.password);
  // A competition server's ruleset (sv_ruleset, server/admission.hpp): a player keeps to it.
  if (const std::string why = ge::server::ruleset_refusal(
          s.cfg.ruleset, info_get(userinfo, std::string(ge::classic::ruleset_info_key(true))),
          spectator);
      !why.empty())
    return refuse(s, from, why);
  // What the rules never see: the recorder's mark and the password (when one is asked); the
  // address the server saw, always.
  info_remove(userinfo, "mvdspec");
  if (set(s.cfg.password) || !s.cfg.vip_passwords.empty()) info_remove(userinfo, "password");
  if (!info_set(userinfo, "ip", gn::to_string(from)) || userinfo.size() >= 512)
    return refuse(s, from, "Oversize userinfo string.");
  {  // A user info ban that kicks refuses the connect (server/settingban.hpp).
    std::vector<std::pair<std::string, std::string>> pairs;
    ge::classic::protocol::info_pairs(userinfo, pairs);
    for (const auto& [k, v] : pairs)
      for (const ge::server::SettingBan* b : ge::server::setting_ban_hits(s.userinfo_bans, k, v))
        if (b->action == ge::server::FilterDo::kick)
          return refuse(s, from,
                        (b->text.empty() ? "Userinfo banned." : b->text) + "\nConnection refused.");
  }
  if (const std::string_view to = ge::server::redirect_to(s.cfg.redirect, false, vip); !to.empty())
    return redirect(s, from, qport, to, false);  // sv_redirect "!": everyone but a VIP
  // Too near or too far to play here (sv_join_minping, sv_join_maxping, server/join_ping.hpp).
  if (!returning && !named_vip && !spectator)
    if (const std::string why = ge::server::join_ping_refusal(s.cfg.join_ping, ping, from);
        !why.empty())
      return refuse(s, from, why);
  // A newcomer for whom no seat is free: sent on (sv_redirect), else refused.
  auto full = [&](const char* why) {
    if (const std::string_view to = ge::server::redirect_to(s.cfg.redirect, true, vip); !to.empty())
      return redirect(s, from, qport, to, true);
    refuse(s, from, why);
  };
  int players = 0, watching = 0, slot = -1;
  for (int i = 0; i < q2_net_slots(s); i++) {
    const Q2NetClient& o = s.clients[i];
    const sv::ClientInfo& seat = (**s.rules).clients[i];
    if (o.stage == Q2Slot::free && ((seat.active && seat.bot) || i == s.local_seat)) {
      players++;  // a bot the server seated (`ServerConfig::bots`), or the window's own player: no
                  // connection
    } else if (o.stage == Q2Slot::free) {
      if (slot < 0 && !seat.active) slot = i;
    } else if (o.stage != Q2Slot::dummy) {
      (o.spectator ? watching : players)++;
    }
  }
  // Spectators have their own slots when `max_spectators` gives them some, else take players'.
  const bool own = s.cfg.max_spectators > 0;
  if (spectator && own && watching >= s.cfg.max_spectators)
    return full("Server spectator limit is full.\nConnection refused.");
  const int taken = players + (own ? 0 : watching);
  if ((!spectator || !own) && taken >= s.cfg.max_clients) slot = -1;
  if (slot < 0) return full("Server is full.");
  if ((!spectator || !own) &&
      ge::server::vip_slots_refuse(s.cfg.max_clients, taken, s.cfg.vip_slots, vip))
    return full("Server and reserved slots are full.");
  ge::classic::challenge_used(s.challenges, from, challenge);  // used once
  Q2NetClient& c = s.clients[slot];
  c = Q2NetClient{};
  c.stage = Q2Slot::signon;
  c.address = from;
  c.qport = qport;
  c.userinfo = userinfo;
  c.name = cut_name(info_get(userinfo, "name"));
  c.reconnect_var = carried_var;
  c.reconnect_value = carried_value;
  const int ext = std::atoi(info_get(userinfo, "*ge_ext").c_str());
  c.told_origins = (ext & kGeDownloadOrigin) != 0;
  c.told_moves = (ext & kGeOtherMoves) != 0;
  c.told_share = (ext & kGeSpeedJumpShare) != 0;
  c.told_tag = (ext & kGeAccountKey) != 0;
  c.told_feel = (ext & kGeMoveFeel) != 0;
  c.told_back = (ext & kGeItemBack) != 0;
  c.told_arsenal = (ext & kGeArsenal) != 0;
  c.told_map_pack = (ext & kGeMapPack) != 0;
  c.told_voice = s.cfg.voice && (ext & kGeVoice) != 0;
  c.told_frames = (ext & kGeEveryFrame) != 0;
  c.told_hits = (ext & kGeHitReports) != 0;
  c.told_match = (ext & kGeMatchPhase) != 0;
  c.told_scores = (ext & kGeScores) != 0;
  c.told_watched = (ext & kGeWatchedCommands) != 0;
  c.told_looks = (ext & kGeNamedEffects) != 0;
  c.userid = s.next_userid++;
  c.spectator = spectator;
  c.rate = q2_rate_of(s, c);
  if (s.name_rule != nullptr) s.name_rule(s.hook_ctx, slot, c.name, true);
  c.heard = s.now;
  channel_setup(c.ch, false, qport, s.now);
  c.ch.payload_most = size_t(sv::kQ2MaxBlock);  // what a Quake II client reads
  channel_set_rate(c.ch, 0);
  c.protocol = ask.protocol;
  c.minor = ask.minor;
  c.zlib = ask.zlib;
  const bool local = from.family == gn::Family::ipv4 && from.bytes[0] == 127;
  c.msglen = q2_msglen(ask, s.cfg.net_maxmsglen, local);
  if (c.protocol != kQ2NetProtocol) {  // a byte of qport, none when it is 0
    c.ch.qport_bytes = qport != 0 ? 1 : 0;
    c.ch.fragments = ask.chan == 1;
    c.ch.packet_len = static_cast<size_t>(c.msglen);
  }
  c.ch.carried = s.tunnel && gn::tunnel_carried(*s.tunnel, from);  // the compact header
  // The answer: the channel kind a 36 client asked for, the web address files come from, the map.
  std::string answer = "client_connect";
  if (c.protocol == kQ2Protocol36) answer += " nc=" + std::to_string(ask.chan);
  // A GitHub repository named as its raw files' address, which a stock client fetches as it is.
  if (!s.cfg.download_server.empty()) {
    answer += " dlserver=" + ge::classic::content::web_base(s.cfg.download_server);
  } else if (!s.cfg.web_url.empty()) {  // the server's own web files, and how to trust them
    answer += " dlserver=" + s.cfg.web_url;
    if (!s.cfg.web_pin.empty()) answer += " dlpin=" + s.cfg.web_pin;
  }
  answer += " map=" + (*s.rules)->map_name;
  send_oob(s, from, answer);
  note(s, c.name + " joins from " + gn::to_string(from));  // the rules say "connected" at its begin
}

}  // namespace

void read_oob(Q2NetServer& s, const gn::Address& from, const uint8_t* data, size_t size) {
  const std::string text = q2_oob_text(data, size);
  const std::vector<std::string> w = q2_words(text);
  if (w.empty()) return;
  if (s.killed && w[0] != "rcon") return;  // `killserver`: only the operator answered
  if (w[0] == "getchallenge") {
    // 31 bits, never 0; one an address and port, the same one asked again, the oldest of 1024
    // replaced (shooters_edge/classic/protocol/challenges.hpp).
    const int32_t number = ge::classic::challenge_issue(s.challenges, from, [&s] {
      s.next_challenge = s.next_challenge * 1103515245u + 12345u;
      const uint32_t high = s.next_challenge >> 16;
      s.next_challenge = s.next_challenge * 1103515245u + 12345u;
      return static_cast<int32_t>(((high << 16) | (s.next_challenge >> 16)) & 0x7FFFFFFFu) | 1;
    });
    ge::server::join_ping_asked(s.join_pings, from, static_cast<int64_t>(s.now * 1e6));
    // Our client asked for the native link and is not on it yet: the word says the server has
    // it (a classic client never asks, so never sees the word).
    const auto native_word = std::find(w.begin() + 1, w.end(), "native");
    bool ask_native = native_word != w.end();
    if (ask_native && s.tunnel) {  // another version's client: no node, the classic way told
      const uint32_t theirs =
          native_asked_version(native_word + 1 != w.end() ? *(native_word + 1) : std::string());
      native_ask_keep(s.native_asks, from, theirs == kNativeVersion ? 0 : theirs);
      if (theirs != kNativeVersion) {
        ask_native = false;
        if (!s.cfg.native_only) send_oob(s, from, "print\n" + native_version_note(theirs) + "\n");
      }
    }
    const bool offer = ask_native && s.tunnel && !gn::tunnel_carried(*s.tunnel, from);
    std::string word = offer ? " native" : "";
    if (offer && s.cfg.join_key != nullptr)  // sealed: the host to ask for, and which master
      word += "=" + tag_text(s.cfg.join_key->host_id) + ":" + s.cfg.join_key->tag;
    send_oob(s, from, "challenge " + std::to_string(number) + " p=34,35,36" + word);
  } else if (w[0] == "connect") {
    connect(s, from, w);
  } else if (w[0] == "info") {
    const int asked = w.size() > 1 ? std::atoi(w[1].c_str()) : kQ2NetProtocol;
    if (asked < kQ2NetProtocol || asked > kQ2Protocol36)
      send_oob(s, from, "info\n" + s.cfg.hostname + ": wrong version\n");
    else
      send_oob(s, from, "info\n" + info_text(s));
  } else if (w[0] == "status") {  // sv_status 0 or past sv_statusrate: no answer
    if (s.cfg.status.show > 0 && ge::server::limit_take(s.status_tries, s.now, s.cfg.status.rate))
      send_oob(s, from, "print\n" + status_text(s));
  } else if (w[0] == "ping") {
    send_oob(s, from, "ack");
  } else if (w[0] == "ack") {  // a master heard the heartbeat (`listmasters`)
    s.acks.push_back(from);
  } else if (w[0] == "rcon") {
    q2_rcon(s, from, text);
  }
}

}  // namespace q2sv

std::string q2_status_text(const Q2NetServer& s) { return q2sv::status_text(s); }

}  // namespace shooters_edge::net
