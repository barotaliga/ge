// The QuakeWorld server (qw_server.hpp): the map bound over a loaded mod, a map change, drops,
// local seats, info and prints, the status, entity looks and the frame's order.
//
// ge:summary The QuakeWorld server: the map bound, drops, the status and the frame
// ge:keywords qw_start qw_frame qw_drop timeout status bind-map
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/games/q1/net/qw_server.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/games/q1/net/qw_server_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_server;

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

// Each shot met where its shooter saw the others (`sv_antilag`), on the rules now playing.
void bind_antilag(QwServer& s) {
  sv::RulesCommon& qc = *s.game;
  const bool on = s.cfg.antilag > 0;
  qc.lag_rewind = on ? &lag_rewind : nullptr;
  qc.lag_ctx = on ? &s : nullptr;
  qc.lag_level = s.cfg.antilag;
  qc.lag_cover = s.cfg.antilag_cover;
  qc.sv.lag_push = on ? &lag_push : nullptr;
  qc.sv.lag_push_ctx = on ? &s : nullptr;
}

// `needpass`: 1 a player's password asked, 2 a spectator's.
int needpass(const ServerConfig& cfg) {
  return (cfg.password.empty() ? 0 : 1) | (cfg.spectator_password.empty() ? 0 : 2);
}

// The extensions the settings switch, offered to whoever connects from now on.
void offer_extensions(ServerConfig& cfg) {
  uint32_t& voice = cfg.offered[ExtFamily::x2];
  uint32_t& coords = cfg.offered[ExtFamily::x];
  voice = cfg.voice ? voice | kX2Voice : voice & ~kX2Voice;
  coords = cfg.float_coords ? coords | kXFloatCoords : coords & ~kXFloatCoords;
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
  if (qc.sv.num_edicts > qc.sv.set.max_edicts) {
    error = "qw_start: the map holds " + std::to_string(qc.sv.num_edicts) +
            " entities, more than the " + std::to_string(qc.sv.set.max_edicts) +
            " this server keeps; a game whose maps need more plays through its own rules";
    return false;
  }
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
  // The seats to play: the watchers' are told beside them (maxspectators).
  const int seats =
      qc.sv.set.maxclients - s.cfg.max_spectators - std::max(0, s.cfg.max_vip_spectators);
  info_set(s.serverinfo, "maxclients", std::to_string(std::max(1, seats)), kServerInfoBytes);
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
  if (const int asks = needpass(s.cfg); asks != 0)
    info_set(s.serverinfo, "needpass", std::to_string(asks), kServerInfoBytes);
  // The move's switches a client predicts with, when not at their defaults (pm_ktjump 0).
  for (const auto& [k, v] : sh::changed_info(qc.sv.set))
    info_set(s.serverinfo, k, v, kServerInfoBytes);
  for (const auto& [k, v] : qc.serverinfo) info_set(s.serverinfo, k, v, kServerInfoBytes);
  s.settings_told = qc.settings_changes;
  s.map_move = qc.sv.set.move;
  s.info_told = qc.serverinfo;
  for (const auto& [k, v] : s.cfg.info)
    if (!v.empty()) info_set(s.serverinfo, k, v, kServerInfoBytes);
  // The game's words the rules leave (its `stats`): answered before the rules call them bad.
  qc.word_left = s.game_command_after;
  qc.word_left_ctx = s.game_ctx;
  bind_antilag(s);
  return true;
}

bool qw_start(QwServer& s, const sv::RulesRunner& rules, gn::Transport& t, const ServerConfig& cfg,
              std::string& error) {
  s.cfg = cfg;
  s.transport = &t;
  s.rng = ge::core::make_rng(cfg.seed);
  offer_extensions(s.cfg);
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
    sh::antilag_clear(s.antilag, i);
    if (c.state == ConnState::free || c.local) continue;  // the game seats its own on `next`
    c.state = ConnState::connected;
    c.rules_active = false;
    c.delta_byte = -1;
    for (ServerFrame& f : c.frames) f = ServerFrame{};
    c.turn_pending = false;  // the new level's rules count their turns from none
    c.turn_count = c.turns_told = c.turns_taken = 0;
    for (bool& known : c.stats_known) known = false;
    c.statics_sent = 0;
    c.dl = ServerDownload{};
    rate_apply(s, c);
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
  sh::antilag_clear(s.antilag, slot);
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

void qw_take_settings(QwServer& s, const ServerConfig& next) {
  const bool cheats_moved = next.cheats != s.cfg.cheats;
  s.cfg = next;
  offer_extensions(s.cfg);
  if (s.game == nullptr) return;
  bind_antilag(s);
  if (cheats_moved) {
    s.game->cvars.set("sv_cheats", s.cfg.cheats ? "1" : "0", ge::console::Source::local, true);
    qw_set_serverinfo(s, "*cheats", s.cfg.cheats ? "ON" : "");
  }
  qw_set_serverinfo(s, "hostname", s.cfg.hostname);
  qw_set_serverinfo(s, "maxfps", std::to_string(s.cfg.maxfps));
  qw_set_serverinfo(s, "ruleset", s.cfg.ruleset);
  qw_set_serverinfo(s, "sv_antilag", std::to_string(s.cfg.antilag));
  qw_set_serverinfo(s, "sv_antilag_projectiles", s.cfg.antilag_projectiles ? "1" : "");
  qw_set_serverinfo(s, "maxspectators", std::to_string(s.cfg.max_spectators));
  const int asks = needpass(s.cfg);
  qw_set_serverinfo(s, "needpass", asks != 0 ? std::to_string(asks) : std::string());
  for (const auto& [k, v] : s.cfg.info) qw_set_serverinfo(s, k, v);
}

void qw_tell_settings(QwServer& s) {
  const sv::RulesCommon& qc = *s.game;
  if (s.settings_told == qc.settings_changes) return;
  s.settings_told = qc.settings_changes;
  const sh::ServerSettings defaults;
  sh::ServerSettings at_start;
  at_start.move = s.map_move;
  int count = 0;
  const sh::Setting* table = sh::settings_table(count);
  for (int i = 0; i < count; i++) {
    const sh::Setting& set = table[i];
    if (!set.live) continue;
    const double now = set.get(qc.sv.set);
    if (set.info) {
      const bool told = set.always_info || now != set.get(defaults);
      qw_set_serverinfo(s, set.name, told ? sh::setting_text(set, qc.sv.set) : std::string());
    } else if (std::ranges::find(kMoveVars, std::string_view(set.name)) != kMoveVars.end() &&
               (now != set.get(at_start) || !info_get(s.serverinfo, set.name).empty())) {
      // Told from here on, back at its first value too: a client may have joined in between.
      qw_set_serverinfo(s, set.name, sh::setting_text(set, qc.sv.set));
    }
  }
  if (s.info_told == qc.serverinfo) return;
  for (const auto& pair : qc.serverinfo)
    if (std::ranges::find(s.info_told, pair) == s.info_told.end())
      qw_set_serverinfo(s, pair.first, pair.second);
  s.info_told = qc.serverinfo;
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
  if (s.game != nullptr && s.local_print == nullptr)
    sv::console_told(s.told_part, text, s.game->console);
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
  if (s.tunnel) gn::tunnel_flush(*s.tunnel, static_cast<int64_t>(s.now * 1e6));  // no frame follows
}

int qw_count(const QwServer& s, ConnState at_least) {
  int n = 0;
  for (const QwClient& c : s.clients)
    if (c.state != ConnState::free && static_cast<int>(c.state) >= static_cast<int>(at_least)) n++;
  return n;
}

namespace {

std::string in_quotes(const std::string& s) {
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
                                  in_quotes(name),
                                  in_quotes(info_get(c.userinfo, "skin")),
                                  std::to_string(colour("topcolor")),
                                  std::to_string(colour("bottomcolor"))};
    for (size_t k = 0; k < std::size(fields); k++) {
      if (k > 0) t += ' ';
      t += fields[k];
    }
    if (opt & 16) {
      t += ' ';
      t += in_quotes(info_get(c.userinfo, "team"));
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

EntityRecord static_record(const sv::StaticEntity& st) {
  EntityRecord r;
  r.state.modelindex = st.modelindex;
  r.state.frame = static_cast<int>(st.frame);
  r.state.colormap = static_cast<int>(st.colormap);
  r.state.skin = static_cast<int>(st.skin);
  r.state.origin = st.origin;
  r.state.angles = st.angles;
  const sv::WorldStatic look = sv::world_static(st);
  entity_look(r.state, look.alpha, look.scale, look.colormod);
  return r;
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
    p.flags = static_cast<uint8_t>(
        (c.local || !info_get(c.userinfo, sp::kInfoBotKey).empty() ? gn::kPlayerBot : 0) |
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

// A player who does nothing (sv_idlekick_time): warned, then dropped. Told to watch instead, he
// is asked to come back as a spectator, which is how a client changes sides here; still playing
// when his time is up again, he is dropped after all.
void idle_turn(QwServer& s, int slot) {
  QwClient& c = s.clients[slot];
  ge::server::IdleRule rule = s.cfg.idle;
  const ge::server::IdleVerdict v = ge::server::idle_check(c.idle, s.now, rule, c.spectator);
  if (v == ge::server::IdleVerdict::none) return;
  if (v == ge::server::IdleVerdict::warn)
    return client_print(s, slot, 2, ge::server::idle_words(v, rule));
  if (rule.watch && !std::exchange(c.idle_asked, true)) {
    client_print(s, slot, 2, ge::server::idle_words(v, rule));
    qw_print_all(s, ge::server::idle_notice(c.name, rule));
    stuff(s, slot, "spectator 1\nreconnect\n");
    return ge::server::idle_start(c.idle, s.now);
  }
  rule.watch = false;
  const std::string name = c.name;
  qw_drop(s, slot, "idling");
  qw_print_all(s, ge::server::idle_notice(name, rule));
}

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
  if (s.resting) return;  // only bots on: the match stands (qw_server.hpp's `resting`)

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
    c.turn_count = t.count;
  }
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].rules_active)
      sh::antilag_record(s.antilag, i, s.game->sv.time,
                         s.game->sv.edicts[static_cast<size_t>(i) + 1].origin);
  qw_tell_settings(s);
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
    } else if (c.state == ConnState::spawned) {
      idle_turn(s, i);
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
