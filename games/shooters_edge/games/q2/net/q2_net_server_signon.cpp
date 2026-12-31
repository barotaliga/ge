// Quake II's net server, a client's signon and commands (q2_net_server.hpp): its acts judged,
// the signon queued and fed, voices relayed, talk, filters, queries and the string commands.
//
// ge:summary Quake II's net server: the signon, voice relay, talk and the client's string commands
// ge:keywords q2-server signon configstrings baselines begin voice-relay say string-command
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/games/q2/net/q2_net_server_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_net_server;

namespace detail::q2_net_server {

// An entry's action on client `slot` (server/cmdfilter.hpp, settingban.hpp): `said` the log's line
// (log and kick), `text` what print shows, stuff runs and kick tells (print and stuff do nothing
// without one). True when the client was kicked.
bool act(Q2NetServer& s, int slot, ge::server::FilterDo action, const std::string& text,
         const std::string& said) {
  Q2NetClient& c = s.clients[slot];
  switch (action) {
    case ge::server::FilterDo::ignore:
      return false;
    case ge::server::FilterDo::log:
      note(s, said);
      return false;
    case ge::server::FilterDo::print:
      if (!text.empty()) q2_net_print(s, slot, text + "\n");
      return false;
    case ge::server::FilterDo::stuff:
      if (!text.empty()) stuff(c, text + "\n");
      return false;
    case ge::server::FilterDo::kick:
      note(s, said);
      if (!text.empty()) q2_net_print(s, slot, text + "\n");
      drop_told(s, slot, "was kicked", Told::plain);
      return true;
  }
  return false;
}

// A client's setting `name` = `value` judged by `bans` (server/settingban.hpp): every entry that
// matches acts; true when one kicked it.
bool judge(Q2NetServer& s, int slot, const ge::server::SettingBans& bans, const std::string& name,
           const std::string& value) {
  for (const ge::server::SettingBan* b : ge::server::setting_ban_hits(bans, name, value)) {
    s.setting_banned++;
    const Q2NetClient& c = s.clients[slot];
    const std::string said =
        ge::server::setting_ban_log_line(c.name, gn::to_string(c.address), b->name, value);
    if (act(s, slot, b->action, b->text, said)) return true;
  }
  return false;
}

// Every key of the client's user info judged by the user info bans; true when it was kicked.
bool judge_userinfo(Q2NetServer& s, int slot) {
  if (s.userinfo_bans.entries.empty()) return false;
  std::vector<std::pair<std::string, std::string>> pairs;
  ge::classic::protocol::info_pairs(s.clients[slot].userinfo, pairs);
  for (const auto& [k, v] : pairs)
    if (judge(s, slot, s.userinfo_bans, k, v)) return true;
  return false;
}

// The client asked for each setting a setting ban names (its console answers, settingban.hpp).
void ask_settings(Q2NetServer& s, Q2NetClient& c) {
  for (const ge::server::SettingBan& b : s.cvar_bans.entries)
    stuff(c, ge::server::setting_ban_query(b.name));
}

void start_signon(Q2NetServer& s, int slot) {
  Q2NetClient& c = s.clients[slot];
  if (c.stage == Q2Slot::active) {
    s.rules->drop(slot);
    c.stage = Q2Slot::signon;
  }
  sv::Q2WireOptions opt = s.cfg.wire;
  opt.attract_loop = 0;
  opt.protocol = c.protocol;
  opt.minor = c.minor;
  opt.game_dir = s.cfg.game_dir;
  opt.hit_reports = c.told_hits;   // our own client draws the hit marker from it
  opt.quake_looks = c.told_looks;  // and Quake's looks of Quake's weapons under classic remix
  if (s.native != nullptr) {       // an extended game's level (sv::Q2Raw::ext) goes on the wire
    opt.ext = s.native->raw.ext;
    sv::q2_signon_raw(c.wire, s.native->raw, slot, opt, c.signon);
  } else
    sv::q2_signon_parts(c.wire, **s.rules, slot, opt, c.signon);
  ask_settings(s, c);  // setting bans and user info bans at every `new` (server/settingban.hpp)
  if (judge_userinfo(s, slot)) return;
  reliable(c, c.signon.server_data);
  for (const std::vector<uint8_t>& one : c.signon.info) reliable(c, one);  // remix's keys
  c.info_sent = (*s.rules)->serverinfo;
  c.info_seen = (*s.rules)->settings_changes;
  c.signon_queue.clear();
  if (c.protocol == kQ2NetProtocol && s.cfg.wire.show.empty())  // a show: the server data alone
    stuff(c, "cmd configstrings " + std::to_string(s.count) + " 0\n");
}

// A message compressed for a client that takes it (zpacket: its id, the compressed and the plain
// length as words, a raw deflate stream), when that is smaller; else the message as it is.
std::vector<uint8_t> packed(const Q2NetClient& c, std::vector<uint8_t> msg) {
  if (!c.zlib || msg.size() > sv::kQ2BigMessage) return msg;
  const std::vector<uint8_t> z = ge::core::deflate_raw(msg);
  if (z.size() + 5 >= msg.size()) return msg;
  std::vector<uint8_t> out = {
      kSvcZPacket, static_cast<uint8_t>(z.size() & 0xFF), static_cast<uint8_t>(z.size() >> 8),
      static_cast<uint8_t>(msg.size() & 0xFF), static_cast<uint8_t>(msg.size() >> 8)};
  out.insert(out.end(), z.begin(), z.end());
  return out;
}

// `precache <count>` as the signon's last stuffed text; before it `mappack <path>` for a client
// that agreed the map's pack named, when the map is played out of one.
std::string precache_text(const Q2NetServer& s, const Q2NetClient& c, const std::string& count) {
  std::string pack = c.told_map_pack && s.cfg.allow_download && s.cfg.allow_maps && s.cfg.map_pack
                         ? s.cfg.map_pack()
                         : std::string();
  if (pack.find_first_of(" \"\n;") != std::string::npos) pack.clear();
  const std::string repo = c.told_map_pack && !s.cfg.map_repo_told.empty()
                               ? "maprepo " + s.cfg.map_repo_told + "\n"
                               : std::string();
  return repo + (pack.empty() ? std::string() : "mappack " + pack + "\n") + "precache " + count +
         "\n";
}

// A later protocol's signon after the server data, all at once and in order: on the newer
// channel the game state (minor below 1024) or the configstring then baseline streams; on the old
// channel the configstrings then the baselines in reliable messages that fit a packet; each
// compressed when the client takes it, then `precache`. Queued, and fed to the channel as it has
// room (`feed_signon`).
void queue_signon(Q2NetServer& s, Q2NetClient& c) {
  if (c.ch.fragments) {
    std::vector<std::vector<uint8_t>> streams;
    sv::q2_signon_streams(c.signon, c.minor, streams);
    for (std::vector<uint8_t>& m : streams) c.signon_queue.push_back(packed(c, std::move(m)));
  } else {
    const size_t budget = std::min<size_t>(static_cast<size_t>(c.msglen), kMaxMsgLen - 16) - 64;
    std::vector<uint8_t> batch;
    const auto add = [&](const std::vector<uint8_t>& one) {
      if (!batch.empty() && batch.size() + one.size() > budget) {
        c.signon_queue.push_back(packed(c, std::move(batch)));
        batch.clear();
      }
      batch.insert(batch.end(), one.begin(), one.end());
    };
    for (const auto& [i, one] : c.signon.config_strings) add(one);
    for (const auto& [n, one] : c.signon.baselines) add(one);
    if (!batch.empty()) c.signon_queue.push_back(packed(c, std::move(batch)));
  }
  const std::string line = precache_text(s, c, std::to_string(s.count));
  std::vector<uint8_t> pre = {kSvcStuffText};
  pre.insert(pre.end(), line.begin(), line.end());
  pre.push_back(0);
  c.signon_queue.push_back(std::move(pre));
}

// The queued signon into the channel while it has room: the newer channel's one buffer, or the
// old channel's waiting messages less one.
void feed_signon(Q2NetClient& c) {
  size_t taken = 0;
  for (; taken < c.signon_queue.size(); taken++) {
    const std::vector<uint8_t>& m = c.signon_queue[taken];
    const bool room = c.ch.fragments ? c.ch.big_pending.size() + m.size() <= sp::kBigMessage
                                     : c.ch.pending_count < sp::kBackBuffers - 1;
    if (!room) break;
    reliable(c, m);
  }
  c.signon_queue.erase(c.signon_queue.begin(), c.signon_queue.begin() + static_cast<long>(taken));
}

// The signon's parts from `from` on, about 700 bytes of them, and the next prompt.
template <typename Parts>
void signon_share(Q2NetClient& c, const Parts& parts, int from, const std::string& more,
                  const std::string& done) {
  std::vector<uint8_t> b;
  size_t i = 0;
  while (i < parts.size() && parts[i].first < from) i++;
  for (; i < parts.size() && b.size() < kSignonShare; i++)
    b.insert(b.end(), parts[i].second.begin(), parts[i].second.end());
  reliable(c, b);
  stuff(c, i < parts.size() ? more + std::to_string(parts[i].first) + "\n" : done);
}

// Whether the players in `a` and `b` are on one team: the rules' own teams (Quake II's by skin
// or model), else the same `team` key.
bool same_team(const Q2NetServer& s, int a, int b) {
  if (s.game != nullptr) return sv::fight_teammates(*s.game, a, b);
  return info_get(s.clients[a].userinfo, "team") == info_get(s.clients[b].userinfo, "team");
}

bool hears(const Q2NetServer& s, int talker, int listener, VoiceTo to, int one) {
  TalkPair p;
  p.talker_spectator = s.clients[talker].spectator;
  p.listener_spectator = s.clients[listener].spectator;
  p.same_team = same_team(s, talker, listener);
  return talk_route(s.rules != nullptr ? &**s.rules : nullptr, s.cfg.earshot, talker, listener, to,
                    one, p);
}

// A client's voice to those who hear it (THE VOICE, q2_net_server.hpp), sent on the next tick.
void relay_voice(Q2NetServer& s, int slot, int gen, int seq, const std::vector<uint8_t>& frames) {
  Q2NetClient& c = s.clients[slot];
  if (!c.told_voice || c.stage != Q2Slot::active || frames.empty()) return;
  c.voice_in++;
  for (int j = 0; j < sh::kMaxClients; j++) {
    Q2NetClient& d = s.clients[j];
    if (d.stage != Q2Slot::active || !d.told_voice || talk_mutes(d.talk, slot)) continue;
    if (j == slot ? !s.cfg.voice_echo : !hears(s, slot, j, c.talk.to, c.talk.one)) continue;
    if (d.voice_out.size() + frames.size() + 6 > kVoiceTickBytes) continue;  // a tick's room
    d.voice_out.push_back(kSvcGeVoice);
    write_voice_down(d.voice_out, slot, gen, seq, frames);
    d.voice_heard++;
  }
}

// A client's talk word (voicetarg, unmuteall, muteall, vignore, say_near): true when it was one.
bool talk_command(Q2NetServer& s, int slot, const std::string& line) {
  Q2NetClient& c = s.clients[slot];
  pg::Words w;
  pg::tokenize_words(line.c_str(), w);
  if (talk_word(c.talk, w, sh::kMaxClients)) return true;
  if (std::string(pg::word(w, 0)) != "say_near") return false;
  const std::string text = talk_said(w);
  if (text.empty()) return true;
  if (s.cfg.earshot <= 0) {
    q2_net_print(s, slot, "This server has no nearby chat.\n");
    return true;
  }
  const std::string said = talk_near_line(c.name, text);
  for (int j = 0; j < sh::kMaxClients; j++)
    if (s.clients[j].stage == Q2Slot::active && hears(s, slot, j, VoiceTo::near, -1)) {
      std::vector<uint8_t> b = {kSvcPrint, 3};  // the chat level
      b.insert(b.end(), said.begin(), said.end());
      b.push_back(0);
      reliable(s.clients[j], b);
    }
  return true;
}

// A client's line a command filter refuses: its entry's action done, true.
bool filtered(Q2NetServer& s, int slot, const std::string& line) {
  const ge::server::CmdFilter* f = ge::server::cmdfilter_match(s.cmd_filters, line);
  if (f == nullptr) return false;
  s.filtered++;
  const Q2NetClient& c = s.clients[slot];
  act(s, slot, f->action, f->text,
      ge::server::cmdfilter_log_line(c.name, gn::to_string(c.address), line));
  return true;
}

// A client's chunked answer: high-level prints of at most 1384 bytes each.
void answer(Q2NetServer& s, int slot, const std::string& text) {
  for (size_t at = 0; at < text.size(); at += 1384) q2_net_print(s, slot, text.substr(at, 1384));
}

// THE PLAYER'S QUERIES the server answers itself, in any stage (q2_admin.hpp): `info`, `sinfo`,
// `lag [player]`, `packetdup [n]`, `stopdl`, `nogamedata`, `download http`. True when it was one.
bool player_query(Q2NetServer& s, int slot, const std::vector<std::string>& w,
                  const std::string& line) {
  Q2NetClient& c = s.clients[slot];
  const std::string& cmd = w[0];
  if (cmd == "info") {
    answer(s, slot, q2_info_lines(s));
  } else if (cmd == "sinfo") {
    answer(s, slot, q2_misc_lines(s, slot));
  } else if (cmd == "lag") {
    int who = slot;
    if (w.size() > 1) {
      std::vector<ge::server::PickSlot> slots;
      slots.reserve(static_cast<size_t>(q2_net_slots(s)));
      for (int i = 0; i < q2_net_slots(s); i++)
        slots.push_back({s.clients[i].name, q2_held(s.clients[i])});
      std::string error;
      who = ge::server::pick_player(slots, ge::server::line_rest(line, 1), true, error);
      if (who < 0) {
        answer(s, slot, error);
        return true;
      }
    }
    q2_net_print(s, slot, q2_lag_lines(s, who));
  } else if (cmd == "packetdup") {
    if (w.size() > 1) {
      const int n = std::atoi(w[1].c_str());
      if (n < 0 || n > s.cfg.packetdup_most) {
        q2_net_print(s, slot,
                     "Packetdup of " + std::to_string(n) + " is not allowed on this server.\n");
        return true;
      }
      c.packet_dup = n;
    }
    q2_net_print(s, slot,
                 "Server is sending " + std::to_string(c.packet_dup) + " duplicate packet" +
                     (c.packet_dup == 1 ? "" : "s") + " to you.\n");
  } else if (cmd == "stopdl") {
    if (!c.downloading) return true;
    const int percent =
        c.download.empty() ? 0 : static_cast<int>(c.download_at * 100 / c.download.size());
    const uint8_t stop[4] = {kSvcDownload, 0xff, 0xff, static_cast<uint8_t>(percent)};
    reliable(c, std::vector<uint8_t>(stop, stop + 4));
    c.downloading = false;
    c.rate = q2_rate_of(s, c);
    c.download.clear();
    note(s, c.name + " stopped a download");
  } else if (cmd == "nogamedata") {
    c.no_game_data = !c.no_game_data;
    if (!c.no_game_data) c.acked = -1;  // the frames start whole again
  } else if (cmd == "download" && w.size() > 1 && w[1] == "http") {
    c.http_download = true;
  } else {
    return false;
  }
  return true;
}

// THE FIRST `new` of a connection: the version probe, the `connect` stuff list, then the forced
// reconnect: a newcomer is sent its random settings and the address and dropped silently (true);
// one that came back is asked for its setting.
bool first_new(Q2NetServer& s, int slot) {
  Q2NetClient& c = s.clients[slot];
  c.newed = true;
  c.new_at = s.now;
  const bool local = c.address.family == gn::Family::ipv4 && c.address.bytes[0] == 127;
  if (!s.force_reconnect.empty() && c.reconnect_var.empty() && !local) {
    // Eight random strings A..H of 15: A a setting `set` is put in, B one `connect` is, C the
    // setting brought back and D its value, E the address, F a decoy and G its value.
    static constexpr char kAbc[] =
        "!#%&()*+,-./:<=>?@[]^_{}0123456789abcdefghijklmnopqrstuvwxyz"
        "\x60\x60\x60\x60\x60\x60\x60\x60\x60\x60~~~~~~~~~~";  // ten grave accents, ten tildes
    std::string r[8];
    for (std::string& x : r)
      for (int k = 0; k < 15; k++) {
        s.junk = s.junk * 1103515245u + 12345u;
        x += kAbc[(s.junk >> 16) % (sizeof kAbc - 1)];
      }
    c.reconnect_var = r[2];
    c.reconnect_value = r[3];
    const std::string a = "$" + r[0] + " ";
    stuff(c, "set " + r[0] + " set\n");
    stuff(c, a + r[1] + " connect\n");
    const std::string mine = a + r[2] + " " + r[3] + "\n";
    const std::string to = a + r[4] + " " + s.force_reconnect + "\n" + a + r[5] + " " + r[6] + "\n";
    s.junk = s.junk * 1103515245u + 12345u;
    if (((s.junk >> 16) & 1) != 0) {
      stuff(c, mine);
      stuff(c, to);
    } else {
      stuff(c, to);
      stuff(c, mine);
    }
    stuff(c, a + r[0] + " \"\"\n");
    stuff(c, "$" + r[1] + " $" + r[4] + "\n");
    // Dropped with no word to anyone; its zombie keeps the setting for the connect that follows.
    drop(s, slot, "", true);
    return true;
  }
  return false;
}

// After the first `new`'s server data (so a recording still opens with it): the version probe,
// the `connect` stuff list, and a client back from the forced reconnect asked for its setting.
void probe(Q2NetServer& s, int slot) {
  Q2NetClient& c = s.clients[slot];
  stuff(c, "cmd " + std::string(ge::server::kSettingAnswer) + " version $version\n");
  for (const std::string& text : s.stuff_lists.connect) stuff(c, text + "\n");
  const bool local = c.address.family == gn::Family::ipv4 && c.address.bytes[0] == 127;
  if (!c.reconnect_var.empty() && !local)
    stuff(c,
          "cmd " + std::string(ge::server::kSettingAnswer) + " connect $" + c.reconnect_var + "\n");
}

void string_command(Q2NetServer& s, int slot, const std::string& line) {
  Q2NetClient& c = s.clients[slot];
  const std::vector<std::string> w = q2_words(line);
  if (w.empty()) return;
  const std::string& cmd = w[0];
  if (cmd == ge::server::kSettingAnswer) {  // an answer the server asked for: `<DEL>c <what> ...`
    if (w.size() < 2) return;
    const size_t at = line.find(w[1], line.find(cmd) + cmd.size()) + w[1].size();
    std::string value = at < line.size() ? line.substr(at + 1) : std::string();
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r')) value.pop_back();
    if (w[1] == "version") {  // the version probe's answer: the first one kept
      if (c.version_heard) return;
      c.version_heard = true;
      c.version = value;
      note(s, c.name + "[" + gn::to_string(c.address) + "]: " + value);
      return;
    }
    if (w[1] == "console") {  // a `stuffcvar` answer: `console <name> <value>`
      if (c.cvars_asked <= 0 || w.size() < 3) return;
      c.cvars_asked--;
      const size_t vat = line.find(w[2], at) + w[2].size();
      std::string v = vat < line.size() ? line.substr(vat + 1) : std::string();
      while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back();
      note(s, c.name + "[" + gn::to_string(c.address) + "]: \"" + w[2] + "\" is \"" + v + "\"");
      return;
    }
    if (w[1] == "connect") {  // the forced reconnect's setting brought back
      if (!c.reconnect_var.empty() && value == c.reconnect_value) c.reconnected = true;
      return;
    }
    judge(s, slot, s.cvar_bans, w[1], value);
    return;
  }
  if (player_query(s, slot, w, line)) return;
  const bool signon = cmd == "configstrings" || cmd == "baselines" || cmd == "begin";
  const bool protocol = signon || cmd == "new" || cmd == "disconnect" || cmd == "download" ||
                        cmd == "nextdl" || cmd == "nextserver";
  if (!protocol && filtered(s, slot, line)) return;
  if (!protocol && s.line_hook != nullptr && s.line_hook(s.hook_ctx, slot, line)) return;
  if (!protocol && c.stage == Q2Slot::active && talk_command(s, slot, line)) return;
  if (signon && (w.size() < 2 || std::atoi(w[1].c_str()) != s.count)) {
    note(s, c.name + " from a different level: the signon starts again");
    return start_signon(s, slot);
  }
  const int at = w.size() > 2 ? std::atoi(w[2].c_str()) : 0;
  const std::string count = std::to_string(s.count);
  if (cmd == "new") {
    const bool first = c.stage == Q2Slot::signon && !c.newed;
    if (first && first_new(s, slot)) return;
    if (c.stage == Q2Slot::signon) start_signon(s, slot);
    if (first) probe(s, slot);
    if (c.stage == Q2Slot::signon && c.protocol != kQ2NetProtocol && s.cfg.wire.show.empty()) {
      queue_signon(s, c);
      feed_signon(c);
    }
  } else if (cmd == "configstrings") {
    if (c.stage == Q2Slot::signon && c.protocol == kQ2NetProtocol)
      signon_share(c, c.signon.config_strings, at, "cmd configstrings " + count + " ",
                   "cmd baselines " + count + " 0\n");
  } else if (cmd == "baselines") {
    if (c.stage == Q2Slot::signon && c.protocol == kQ2NetProtocol)
      signon_share(c, c.signon.baselines, at, "cmd baselines " + count + " ",
                   precache_text(s, c, count));
  } else if (cmd == "nextserver") {  // a show watched to its end (q2_net_server.hpp)
    if (s.nextserver) s.nextserver(w.size() > 1 ? std::atoi(w[1].c_str()) : -1);
  } else if (cmd == "begin") {
    if (c.stage != Q2Slot::signon || !s.cfg.wire.show.empty()) return;
    if (!c.version_heard) return drop_told(s, slot, "failed version probe", Told::silent);
    if (!c.reconnect_var.empty() && !c.reconnected)
      return drop_told(s, slot, "failed to reconnect", Told::silent);
    if (s.native != nullptr) {  // a game library reads the client's whole user info
      auto& info = (**s.rules).clients[slot].userinfo;
      info.clear();
      ge::classic::protocol::info_pairs(c.userinfo, info);
    }
    s.rules->connect(slot, c.name, c.spectator, false);
    // A stock client's protocol, for the moves it predicts (a spectator's flight); ours is told.
    (**s.rules).clients[slot].protocol = c.told_feel ? 0 : c.protocol;
    if (s.native == nullptr) {  // the rest of its user info (its skin: the teams by skin)
      std::vector<std::pair<std::string, std::string>> pairs;
      ge::classic::protocol::info_pairs(c.userinfo, pairs);
      for (const auto& [k, v] : pairs)
        if (k != "name" && k != "*ge_ext") s.rules->user_info(slot, k, v);
    }
    if (s.native == nullptr && c.told_feel)  // our rules run his move on the feel he is told
      s.rules->user_info(slot, "*ge_ext", info_get(c.userinfo, "*ge_ext"));
    c.stage = Q2Slot::active;
    ge::server::idle_start(c.idle, s.now);
    c.idle_asked = false;
    c.acked = -1;
    sv::q2_resync(c.wire);
    if (c.told_voice) {  // voice taken here: the empty message the client waits for
      std::vector<uint8_t> on = {kSvcGeVoice};
      write_voice_down(on, 255, 0, 0, {});
      reliable(c, on);
    }
    // "<name> entered the game" is the rules' own line, printed to everyone and the log.
    c.http_download = false;
    for (const std::string& text : s.stuff_lists.begin) stuff(c, text + "\n");
    rate_check(s, slot);
  } else if (cmd == "download") {
    const std::string refused = q2_start_download(s, c, w.size() > 1 ? w[1] : std::string(), at);
    if (!refused.empty()) note(s, refused);
    q2_download_piece(s, c);
  } else if (cmd == "nextdl") {
    c.download_owed = c.downloading;
    q2_download_piece(s, c);
  } else if (cmd == "disconnect") {
    drop(s, slot, "left");
  } else if (c.stage == Q2Slot::active) {
    if (cmd == "say" || cmd == "say_team") {
      ge::server::idle_chat(c.idle, s.now);
      const auto kind = cmd == "say_team" ? ge::server::TalkKind::side : ge::server::TalkKind::all;
      if (!ge::server::talk_say(c.talk_debt, s.cfg.talk_debt, kind, s.now)) {
        q2_net_print(s, slot, ge::server::talk_refusal(c.talk_debt, s.cfg.talk_debt, kind, s.now));
        return;
      }
    }
    s.rules->client_command(slot, line);
  }
}

// A move's round trip `trip` (s) kept, and the ping it makes by sv_pingmethod told to the rules.

}  // namespace detail::q2_net_server

}  // namespace shooters_edge::net
