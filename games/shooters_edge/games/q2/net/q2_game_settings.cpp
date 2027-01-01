// What Quake II's dedicated server's endpoint reads of the server's settings (q2_game.hpp): its
// name, passwords, limits, recorder, relay and downloads, read once as the server is made and
// again whenever the console changes a setting while it runs.
//
// ge:summary Quake II's endpoint settings read off the server's, at the start and while it runs
// ge:keywords q2-endpoint-settings net_settings live-settings sv_password sv_maxrate sv_banmode
// ge:skill net shooter
// ge:test tests/shooters_edge_live_settings_test.cpp
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/games/q2/net/q2_game_internal.hpp"
#include "shooters_edge/net/live_settings.hpp"

namespace shooters_edge::net {

using namespace detail::q2_game;

namespace detail::q2_game {

// The endpoint's settings and its relay's from `c`: false with `error` on a value out of range.
bool net_settings(const gs::ServerConfig& c, const std::string& base, Q2NetConfig& cfg,
                  Q2RelayConfig& rc, std::string& error) {
  cfg.hostname = c.hostname;
  cfg.demo_name_pov = c.demo_name_pov;  // sv_demo_pov's files' names
  cfg.version = kProgramVersion;
  cfg.admin_info = c.admin_info;
  cfg.max_clients = players(c);
  cfg.password = c.password;
  cfg.spectator_password = c.spectator_password;
  cfg.max_spectators = c.max_spectators;
  cfg.rcon_password = c.rcon_password;
  if (const auto it = c.rules.find("lrcon_password"); it != c.rules.end())
    cfg.lrcon.password = it->second;
  if (const auto it = c.rules.find("sv_redirect"); it != c.rules.end()) cfg.redirect = it->second;
  if (const auto it = c.rules.find("sv_ruleset"); it != c.rules.end()) cfg.ruleset = it->second;
  if (const auto v = c.rules.find("sv_vippassword"); v != c.rules.end()) {  // its words
    cfg.vip_passwords.clear();
    std::string w;
    for (const char ch : v->second + ' ')
      if (ch != ' ')
        w += ch;
      else if (!w.empty())
        cfg.vip_passwords.push_back(std::exchange(w, {}));
  }
  if (const auto b = c.rules.find("sv_banmode"); b != c.rules.end() && !b->second.empty()) {
    if (b->second != "0" && b->second != "1") {
      error = "sv_banmode \"" + b->second +
              "\" is not 0 or 1 (--explain=sv_banmode shows where it "
              "was set)";
      return false;
    }
    cfg.ban_mode = b->second == "1" ? 1 : 0;
  }
  // sv_protocol (net/native.hpp): hybrid unless set.
  const auto mode = c.rules.find("sv_protocol");
  if (!protocol_mode(mode != c.rules.end() ? mode->second : std::string(), cfg.native,
                     cfg.native_only, error))
    return false;
  cfg.seed = c.seed;
  cfg.join_key = c.join_key;  // secure joins: the host key the server's accounts give it
  cfg.unix_us = c.unix_us;
  int lan_rate = 0;
  if (!endpoint_number(c, "sv_maxrate", 1000000, cfg.max_rate, error) ||
      !endpoint_number(c, "sv_minrate", 100000, cfg.min_rate, error) ||
      !endpoint_number(c, "sv_lanrate", 1, lan_rate, error) ||
      !endpoint_number(c, "sv_download_maxrate", 1000000, cfg.download_max_rate, error) ||
      !endpoint_number(c, "sv_join_minping", 10000, cfg.join_ping.min, error) ||
      !endpoint_number(c, "sv_join_maxping", 10000, cfg.join_ping.max, error))
    return false;
  int zombie = 2, locked = 0;
  if (!endpoint_number(c, "sv_zombietime", 60, zombie, error) ||
      !endpoint_number(c, "sv_iplimit", 32, cfg.ip_limit, error) ||
      !endpoint_number(c, "sv_locked", 1, locked, error) ||
      !endpoint_number(c, "sv_vipslots", 32, cfg.vip_slots, error))
    return false;
  int partial = 0;
  if (!gs::idle_settings(c, cfg.idle, error) || !gs::talk_settings(c, cfg.talk_debt, error) ||
      !endpoint_number(c, "sv_partialnames", 1, partial, error) ||
      !endpoint_number(c, "sv_packetdup", 8, cfg.packetdup_most, error) ||
      !endpoint_number(c, "sv_maxmsglen", 4086, cfg.net_maxmsglen, error))
    return false;
  if (cfg.net_maxmsglen > 0 && cfg.net_maxmsglen < 512) cfg.net_maxmsglen = 512;
  {  // the multiview recorder
    Q2MvdConfig& m = cfg.mvd;
    int maxsize = 0, maxtime = 0, autorecord = 0;
    if (!endpoint_number(c, "sv_mvd", 2, m.enable, error) ||
        !endpoint_number(c, "sv_mvd_maxclients", 256, m.maxclients, error) ||
        !endpoint_number(c, "sv_mvd_bufsize", 4, m.bufsize, error) ||
        !endpoint_number(c, "sv_mvd_maxsize", 2000000, maxsize, error) ||
        !endpoint_number(c, "sv_mvd_maxtime", 3456000, maxtime, error) ||
        !endpoint_number(c, "sv_mvd_maxmaps", 1000000, m.maxmaps, error) ||
        !endpoint_number(c, "sv_mvd_suspend_time", 34560, m.suspend_min, error) ||
        !endpoint_number(c, "sv_mvd_disconnect_time", 34560, m.disconnect_min, error) ||
        !endpoint_number(c, "sv_mvd_capture_flags", 7, m.capture_flags, error) ||
        !endpoint_number(c, "sv_mvd_autorecord", 1, autorecord, error))
      return false;
    m.autorecord = autorecord != 0;
    if (const auto it = c.rules.find("sv_mvd_allow_stufftext"); it != c.rules.end())
      m.allow_stufftext = std::clamp(std::atoi(it->second.c_str()), -1, 1);
    if (const auto it = c.rules.find("sv_mvd_begincmd"); it != c.rules.end())
      m.begincmd = it->second;
    if (const auto it = c.rules.find("sv_mvd_scorecmd"); it != c.rules.end())
      m.scorecmd = it->second;
    m.maxclients = std::max(m.maxclients, 1);
    m.bufsize = std::max(m.bufsize, 1);
    m.maxsize_kb = maxsize;
    m.maxtime_min = maxtime;
    if (const auto it = c.rules.find("tv_password"); it != c.rules.end()) m.password = it->second;
    m.demos = (std::filesystem::path(ge::classic::content::kept_path(
                   (std::filesystem::path(c.root) / base).string())) /
               "demos")
                  .string();
  }
  {  // the relay
    int timeout = 90;
    if (!endpoint_number(c, "tv_timeout", 2073600, timeout, error) ||
        !endpoint_number(c, "tv_suspendtime", 34560, rc.suspend_min, error) ||
        !endpoint_number(c, "tv_waitdelay", 3600, rc.wait_delay, error) ||
        !endpoint_number(c, "tv_waitpercent", 1000000, rc.wait_percent, error) ||
        !endpoint_number(c, "tv_buffersize", 256, rc.buffer_size, error) ||
        !endpoint_number(c, "tv_snapshots", 1000000, rc.snaps, error))
      return false;
    rc.timeout = timeout;
    const auto text = [&c](const char* rule, std::string& out) {
      if (const auto it = c.rules.find(rule); it != c.rules.end() && !it->second.empty())
        out = it->second;
    };
    text("tv_username", rc.username);
    text("tv_serverpassword", rc.upstream_password);
    text("tv_adminpassword", rc.admin_password);
    text("tv_waitmap", rc.default_map);
    text("tv_chaseprefix", rc.chase_prefix);
    if (const auto it = c.rules.find("tv_partfilter"); it != c.rules.end() && !it->second.empty())
      rc.part_filter = std::atoi(it->second.c_str());
    if (const auto it = c.rules.find("tv_statsscore"); it != c.rules.end() && !it->second.empty())
      rc.stats_score = std::atoi(it->second.c_str());
    // The chat flood rule's settings, the rules' own names, read by the relay's chat too.
    if (const auto it = c.rules.find("flood_msgs"); it != c.rules.end() && !it->second.empty())
      rc.flood_msgs = std::atoi(it->second.c_str());
    if (const auto it = c.rules.find("flood_persecond"); it != c.rules.end() && !it->second.empty())
      rc.flood_persecond = std::atof(it->second.c_str());
    if (const auto it = c.rules.find("flood_waitdelay"); it != c.rules.end() && !it->second.empty())
      rc.flood_waitdelay = std::atof(it->second.c_str());
    if (const auto it = c.rules.find("flood_mute"); it != c.rules.end() && !it->second.empty())
      rc.flood_mute = std::atoi(it->second.c_str()) != 0;
    rc.demos = cfg.mvd.demos;
    rc.hostname = c.hostname.empty() ? rc.hostname : c.hostname;
  }
  cfg.enhanced_setplayer = partial != 0;
  if (const auto it = c.rules.find("sv_forcereconnect"); it != c.rules.end())
    cfg.force_reconnect = it->second;
  int ghost = 6, nodelta = 1, ping_method = 2;
  if (!endpoint_number(c, "sv_ghosttime", 60, ghost, error) ||
      !endpoint_number(c, "sv_nodelta", 1, nodelta, error) ||
      !endpoint_number(c, "sv_pingmethod", 2, ping_method, error))
    return false;
  cfg.ghost_time = ghost;
  cfg.allow_nodelta = nodelta != 0;
  cfg.ping_method = ping_method;
  int priority = 0, novis = 0;
  if (!endpoint_number(c, "sv_maxents", 1024, cfg.wire.max_entities, error) ||
      !endpoint_number(c, "sv_entpriority", 1, priority, error) ||
      !endpoint_number(c, "sv_novis", 1, novis, error))
    return false;
  cfg.wire.prioritize = priority != 0;
  cfg.cut_to_view = novis == 0;
  if (!gs::skew_settings(c, cfg.skew, error) || !gs::name_settings(c, cfg.names, error) ||
      !gs::limit_settings(c, cfg.rcon_rate, cfg.password_rate, error) ||
      !gs::status_settings(c, cfg.status, error))
    return false;
  // Voice, as on Quake's server: off unless sv_voip is 1.
  int voip = 0, echo = 0;
  if (!endpoint_number(c, "sv_voip", 1, voip, error) ||
      !endpoint_number(c, "sv_voipecho", 1, echo, error) ||
      !endpoint_number(c, "sv_earshot", 65536, cfg.earshot, error))
    return false;
  // Lag compensation, as on Quake's server: off unless 1 or 2; at most 250 ms back.
  int antilag = 0, exact = 0, projectiles = 0, interp = 0, cover = 0, most = 250;
  if (!endpoint_number(c, "sv_antilag", 2, antilag, error) ||
      !endpoint_number(c, "sv_antilag_exact", 1, exact, error) ||
      !endpoint_number(c, "sv_antilag_projectiles", 1, projectiles, error) ||
      !endpoint_number(c, "sv_antilag_interp", 1, interp, error) ||
      !endpoint_number(c, "sv_antilag_cover", 1, cover, error) ||
      !endpoint_number(c, "sv_antilag_max", 1000, most, error))
    return false;
  int team_info = 0;
  if (!endpoint_number(c, "sv_teaminfo", 1, team_info, error)) return false;
  cfg.team_info = team_info == 1;
  cfg.demo_inputs = c.demo_inputs != 0;
  cfg.antilag = antilag;
  cfg.antilag_exact = exact == 1;
  cfg.antilag_projectiles = projectiles == 1;
  cfg.antilag_interp = interp == 1;
  cfg.antilag_cover = cover == 1;
  cfg.antilag_max_ms = most;
  cfg.voice = voip == 1;
  cfg.voice_echo = echo == 1;
  cfg.zombie_time = zombie;
  cfg.locked = locked != 0;
  cfg.lan_rate = lan_rate != 0;
  // Downloads: a client's missing file read from the game's folders, its archive told to ours.
  cfg.allow_download = switch_on(c, "sv_download");
  cfg.allow_players = switch_on(c, "sv_download_players");
  cfg.allow_models = switch_on(c, "sv_download_models");
  cfg.allow_sounds = switch_on(c, "sv_download_sounds");
  cfg.allow_maps = switch_on(c, "sv_download_maps");
  cfg.allow_textures = switch_on(c, "sv_download_textures");
  cfg.allow_pics = switch_on(c, "sv_download_pics");
  cfg.allow_others = switch_on(c, "sv_download_others");
  if (const auto it = c.rules.find("sv_download_maxsize"); it != c.rules.end())
    cfg.max_download_size = std::atoll(it->second.c_str());
  if (const auto it = c.rules.find("sv_download_server"); it != c.rules.end())
    cfg.download_server = it->second;
  if (!gs::web_files_config(c, cfg.web, error)) return false;
  return true;
}

// The endpoint's own limits on its multiview viewers, as the relays' too.
void mvd_limits(const Q2NetConfig& cfg, Q2MvdConfig& mvd) {
  mvd.iplimit = cfg.ip_limit;
  mvd.timeout = cfg.timeout;
  mvd.zombie = cfg.zombie_time;
  mvd.ghost = cfg.ghost_time > 0 ? cfg.ghost_time : 6;
}

// `sv_matchlog` and `sv_matchlog_sync` taken: the file named, and the rules told to keep the lines.
bool match_log_take(Game& g, const gs::ServerConfig& c, std::string& error) {
  if (!ge::classic::match_log_settings(c, g.match_log, error)) return false;
  g.match_log.folder = ge::classic::content::kept_path(g.files.folder);
  if (sv::Q2Server* sq = sv::q2_of(g.rules); sq != nullptr)
    sq->match_log.on = !g.match_log.name.empty();
  return true;
}

// Once a frame: what the rules told goes to the file.
void match_log_frame(Game& g) {
  sv::Q2Server* sq = sv::q2_of(g.rules);
  if (sq == nullptr) return;
  std::vector<std::string>& said = g.net ? g.net->log : g.said;
  ge::gen3::keep_match_log(g.match_log, sq, sq->match_log.text, said);
  sq->match_log.text.clear();  // the rules outlive a map: what is written is let go
  g.match_log.at = 0;
}

// The settings moved while the server runs. What the start alone can take (how it listens, who
// tells whom of it) stays, and a changed one is said.
bool configured(void* g, const gs::ServerConfig& c, std::string& error) {
  Game& game = *static_cast<Game*>(g);
  Q2NetConfig next = game.net ? game.net->cfg : game.cfg;
  Q2RelayConfig relay = game.relay.cfg;
  if (!net_settings(c, game.base, next, relay, error)) return false;
  if (!match_log_take(game, c, error)) return false;
  const Q2NetConfig& now = game.net ? game.net->cfg : game.cfg;
  next.native = now.native;
  next.native_only = now.native_only;
  next.web = now.web;
  std::vector<std::string>& said = game.net ? game.net->log : game.said;
  for (std::string& line : settings_for_the_next_start(game.match_cfg, c))
    said.push_back(std::move(line));
  if (const auto p = c.rules.find("sv_public"); p != c.rules.end())
    if (const auto was = game.match_cfg.rules.find("sv_public");
        was == game.match_cfg.rules.end() || was->second != p->second)
      game.masters.is_public = p->second == "1";
  q2_votes_rules(game.votes, game.rules, gs::vote_settings(c));
  if (c.cheats != game.match_cfg.cheats)  // held for the next map, as the game's own setting is
    game.rules.console(c.cheats != 0 ? "cheats 1" : "cheats 0");
  if (game.host == nullptr)
    for (const std::string& line :
         cl::remix_rules_moved(game.remix, game.remix_run, c.rules, game.rules->cvars, said))
      game.rules.console(line);
  game.relay.cfg = std::move(relay);
  game.match_cfg = c;
  if (!game.net) {
    game.cfg = std::move(next);
    return true;
  }
  Q2NetServer& s = *game.net;
  s.cfg = std::move(next);
  Q2MvdConfig& mvd = s.mvd.cfg;
  const Q2MvdConfig was = mvd;
  mvd = s.cfg.mvd;
  mvd.enable = was.enable;  // the recorder is up or not since the start
  mvd.maxclients = was.maxclients;
  mvd.bufsize = was.bufsize;
  mvd_limits(s.cfg, mvd);
  q2_net_antilag(s);
  return true;
}

}  // namespace detail::q2_game

}  // namespace shooters_edge::net
