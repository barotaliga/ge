// Quake II's dedicated server game, its levels (q2_game.hpp): bots seated, the game created,
// shows and movies, the next server, autosaves, the level changed and the masters told.
//
// ge:summary Quake II's dedicated server game: creating the game, bots, level changes, masters
// ge:keywords q2-dedicated-server create bots change-level autosave classic-master-announce
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/q2/net/q2_game_internal.hpp"

#include <ctime>
#include <utility>

namespace shooters_edge::net {

using namespace detail::q2_game;

namespace detail::q2_game {

void bot_moves(Game& g, std::vector<sh::Packet>& out) {
  if (bots::bot_seats_count(g.bots) == 0) return;
  const int msec = static_cast<int>(ge::core::num::round(g.rules->sv.set.mintic * 1000));
  bots::bot_seats_packets(g.bots, g.rules, msec, out);
}

// The server's bot seats (`ServerConfig::bots`) filled on the first map with another game's own
// bots as guests (classic remix's `cr_bots`): deathmatch only, on our own rules. Without guests the
// server seats none: the bots are sebot, which joins as a player.
bool seat_bots(Game& g, int count, std::string& error) {
  if (count <= 0) return true;
  if (g.bots.guest_game.empty()) {
    g.said.emplace_back(std::to_string(count) +
                        " bots: bots are a program of their own, sebot, that joins the server as "
                        "a player, so the server seats none");
    return true;
  }
  const ge::console::Cvar* dm = g.rules->cvars.find("deathmatch");
  if (sv::q2_of(g.rules) == nullptr || dm == nullptr || !dm->on()) {
    g.said.emplace_back(
        std::to_string(count) +
        " bots: the bots play deathmatch on the server's own rules, so this game has "
        "none");
    return true;
  }
  for (int i = 0; i < count; i++)
    if (bots::bot_seats_add(g.bots, g.rules, g.map->spec, ge::shooterbots::AimSkill::average, 0,
                            error) < 0) {
      std::string why = std::to_string(count) + " bots: ";
      why.append(error).append(" (keep the bots under sv_maxclients)");
      error = std::move(why);
      return false;
    }
  return true;
}

// The bots on a level just started: connected again.
void bots_enter(Game& g) {
  std::vector<int> gone;
  std::string error;
  bots::bot_seats_enter(g.bots, g.rules, g.map->spec, true, gone, error);
  for (const int slot : gone) g.rules.drop(slot);
  if (!gone.empty() && g.net) g.net->log.push_back("the bots leave: " + error);
}

// `m` mended as it loads (q2/server/q2_mapfix.hpp): the visibility patch, then an entity file.
void mend(Game& g, cl::LoadedMap& m) {
  const auto say = [&g](std::string line) {
    if (g.net)
      g.net->log.push_back(std::move(line));
    else
      g.said.push_back(std::move(line));
  };
  if (g.vis_patch && sv::q2_vis_patch(m.bsp.map, sv::q2_map_checksum(m.file)))
    say("maps/" + m.name + ".bsp: its visibility mended (sv_vispatch)");
  if (g.ent_path.empty()) return;
  const std::string files[] = {
      g.ent_path + "/" + sv::q2_entity_file_name(m.name, m.bsp.map.entity_text),
      g.ent_path + "/" + m.name + ".ent"};
  std::string said;
  cl::use_entity_file(g.files, files, m, said);
  if (!said.empty()) say(std::move(said));
}

namespace {

// A save the window asked to load (ListenHost::load): asked of the rules, so their next start
// reads it back. True when there is none; false with `error` when the rules refuse it.
bool take_host_load(Game& g, std::string& error) {
  if (g.host == nullptr || g.host->load.empty()) return true;
  const std::vector<uint8_t> bytes = std::move(g.host->load);
  g.host->load.clear();
  std::string map;
  if (sv::NativeQ2* nq = sv::native_q2_of(g.rules); nq != nullptr)
    map = sv::native_q2_load_ask(*nq, bytes, g.host->load_name, error);
  else if (sv::Q2Server* sq = sv::q2_of(g.rules); sq != nullptr)
    map = sv::q2_load_ask(*sq, bytes, g.host->load_name, error);
  else
    error = "this game cannot read saves";
  if (map.empty()) error = g.host->load_name + ": " + error;
  return !map.empty();
}

}  // namespace

void* create(const gs::ServerConfig& c, std::string& error) {
  auto g = std::make_unique<Game>();
  g->masters.family =
      ge::classic::protocol::MasterFamily::q2;  // its own heartbeats, `setmaster` before any frame
  const ge::classic::content::Profile* q2 = ge::classic::content::find_profile("q2");
  if (q2 == nullptr) {
    error = "this build has no content row for Quake II, so its game folder is unknown";
    return nullptr;
  }
  const std::string base(q2->base_dir);
  std::string mod = first_mod(c.mod);
  std::string said;  // the game folder's name checked: a bad one is the base folder's
  ge::classic::content::game_folder_check(mod, base, said);
  if (!said.empty()) g->said.push_back(said.substr(0, said.size() - 1));
  g->root = c.root;
  g->folder = mod.empty() ? base : mod;
  // The window's own server plays from the window's files and first map, its player on slot 0;
  // a host with no files (a lab's map made in memory) plays its one map with none of a folder's.
  g->host = static_cast<cl::ListenHost*>(c.host);
  if (g->host != nullptr) {
    if (g->host->files != nullptr) g->files = *g->host->files;
    // The folder the window's files are of: a mission pack's rules play its maps.
    if (const std::string own = std::filesystem::path(g->files.folder).filename().string();
        mod.empty() && !own.empty())
      g->folder = own;
  } else if (!cl::open_game_dir(c.root, g->folder, g->files, error, *q2)) {
    return nullptr;
  }
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> cfg = cl::find_file(g->files, "default.cfg", store);
    const std::string own = ge::classic::content::new_game_map(
        std::string_view(reinterpret_cast<const char*>(cfg.data()), cfg.size()));
    if (!own.empty()) g->first_map = own;
  }
  const std::string name = c.map.empty() ? std::string("q2dm1") : c.map;
  if (const auto v = c.rules.find("sv_vispatch"); v != c.rules.end() && !v->second.empty())
    g->vis_patch = v->second != "0";
  if (const auto v = c.rules.find("sv_cinematics"); v != c.rules.end() && !v->second.empty())
    g->cinematics = v->second != "0";
  if (const auto p = c.rules.find("sv_entpath"); p != c.rules.end()) g->ent_path = p->second;
  while (!g->ent_path.empty() && g->ent_path.back() == '/') g->ent_path.pop_back();
  std::filesystem::path library;
  bool native = !mod.empty() && sv::find_native_library(c.root, mod, base, library);
  if (g->host != nullptr && !g->host->native_library.empty()) {  // a mod's library the window found
    library = g->host->native_library;
    native = true;
  }
  if (std::string line = cl::open_server_remix(g->remix, c.rules, "q2", c.root, g->folder, native);
      !line.empty())
    g->said.push_back(std::move(line));
  std::string remixed;  // classic remix's line for another game's map
  if (g->host != nullptr && g->host->map) {
    g->map = g->host->map;  // read by the window, drawn as it is
  } else {
    g->map = cl::load_remixed_map(g->files, name, &g->remix, error, &remixed);
    if (!g->map) return nullptr;
    mend(*g, *g->map);
  }
  if (!remixed.empty()) g->said.push_back(std::move(remixed));
  if (g->map->spec.brushes == nullptr) {
    error = "maps/" + name + ".bsp is not a map of Quake II's family; name one from " + c.root +
            "/" + base;
    return nullptr;
  }
  if (native) {
    // The mod's own rules: its game library hosted unchanged (q2_native.hpp).
    sv::NativeQ2Options no;
    no.library = library;
    no.max_clients = slots(c);
    no.game = mod;
    no.settings.emplace_back("hostname", c.hostname);
    for (const auto& [rule, value] : c.rules)
      if (!value.empty() && rule != "lrcon_password" && !cl::is_hot_rule(rule))
        no.settings.emplace_back(rule, value);
    std::unique_ptr<sv::NativeQ2> ns = sv::load_native_q2(no, error);
    if (!ns) return nullptr;
    ns->map_checksum = sv::q2_map_checksum(g->map->file);
    g->rules = sv::native_q2_runner(std::move(ns));
  } else {
    sv::Q2ServerOptions so;
    so.seed = c.seed;
    so.pack = gc::q2_pack_of_folder(g->folder);  // a mission pack's folder plays its rules
    std::unique_ptr<sv::Q2Server> sq = sv::make_q2_server(so);
    sq->sv.set.maxclients = slots(c);
    g->rules = sv::q2_runner(std::move(sq));
  }
  g->rules.console("deathmatch 1");
  g->rules.console("sv_speedcheck 1");  // a server's default (the rules' alone: 0); a rule may undo
  for (const std::string& line : cl::server_remix_lines(g->remix)) g->rules.console(line);
  if (!c.maprotation.empty()) {  // the rules' own list: this map, then the rotation's, wrapping
    g->rules->cvars.set("sv_maplist", name + " " + c.maprotation, ge::console::Source::local);
  }
  for (const auto& [rule, value] : c.rules) {
    if (value.empty() || cl::is_remix_rule(rule)) continue;  // unset: the rules' own default
    if (cl::is_hot_rule(rule)) continue;                     // the server's own
    if (rule.rfind("sv_download", 0) == 0 || rule == "sv_banmode" || rule == "sv_maxrate" ||
        rule == "sv_minrate" || rule == "sv_zombietime" || rule == "lrcon_password" ||
        rule == "sv_ghosttime" || rule == "sv_nodelta" || rule == "sv_pingmethod" ||
        rule == "sv_maxents" || rule == "sv_entpriority" || rule == "sv_novis" ||
        rule == "sv_vispatch" || rule == "sv_entpath" || rule == "sv_partialnames" ||
        rule == "sv_packetdup" || rule == "sv_forcereconnect" || rule == "sv_maxmsglen" ||
        rule == "sv_cinematics" || rule == "sv_public" || rule.rfind("sv_mvd_", 0) == 0 ||
        rule.rfind("mvd_", 0) == 0)
      continue;  // the endpoint's
    std::string line = rule;
    line += ' ';
    line += value;
    g->rules.console(line);
  }
  if (g->host != nullptr)  // the window's lines: the items' names, the arsenal, its settings
    for (const std::string& line : g->host->lines) g->rules.console(line);
  // The window's player takes every turn the rules give him as his own view (the window's
  // `forced`), so its delta angles are spent; the companions keep theirs.
  if (sv::Q2Server* sq = sv::q2_of(g->rules); sq != nullptr && g->host != nullptr)
    sq->opt.view_takers |= 1u;
  if (!take_host_load(*g, error) || !g->rules.start(g->map->spec, error)) return nullptr;
  sync_host(*g);  // the window's player first, on slot 0
  g->bots.seed = c.seed;
  // Classic remix's `cr_bots`: another game's own bots play the bots as guests (bot_guest.hpp).
  // In the window the guests and their install are the window's (ListenHost), as in Quake's room.
  const std::string guest = g->host != nullptr ? g->host->guest_bots : std::string(g->remix.bots);
  const std::string guest_dir =
      g->host != nullptr ? g->host->guest_bots_dir : cl::remix_install(c.rules, guest);
  std::string guest_said;
  if (!bots::bot_guest_open(g->bots, guest, guest_dir, &g->files, guest_said))
    g->said.push_back(std::move(guest_said));
  if (!seat_bots(*g, c.bots, error)) return nullptr;
  q2_votes_rules(g->votes, g->rules, gs::vote_settings(c));
  g->match_cfg = c;
  Game* game = g.get();
  g->votes.map = [game] { return game->map ? game->map->name : std::string(); };
  g->votes.has_map = [game](const std::string& wanted) {
    // A plain name with map repositories set may be theirs: found, or refused, on the change.
    if (!game->repo.repos.empty() && ge::shooter::map_repo_name_ok(wanted)) return true;
    std::string why;
    return cl::load_remixed_map(game->files, wanted, &game->remix, why) != nullptr;
  };
  g->cfg.hostname = c.hostname;
  g->cfg.demo_name_pov = c.demo_name_pov;  // sv_demo_pov's files' names
  g->cfg.version = kProgramVersion;
  g->cfg.game_dir = mod;
  g->cfg.admin_info = c.admin_info;
  g->cfg.max_clients = players(c);
  g->cfg.password = c.password;
  g->cfg.spectator_password = c.spectator_password;
  g->cfg.max_spectators = c.max_spectators;
  g->cfg.rcon_password = c.rcon_password;
  if (const auto it = c.rules.find("lrcon_password"); it != c.rules.end())
    g->cfg.lrcon.password = it->second;
  if (const auto it = c.rules.find("sv_redirect"); it != c.rules.end())
    g->cfg.redirect = it->second;
  if (const auto it = c.rules.find("sv_ruleset"); it != c.rules.end()) g->cfg.ruleset = it->second;
  if (const auto v = c.rules.find("sv_vippassword"); v != c.rules.end()) {  // its words
    std::string w;
    for (const char ch : v->second + ' ')
      if (ch != ' ')
        w += ch;
      else if (!w.empty())
        g->cfg.vip_passwords.push_back(std::exchange(w, {}));
  }
  g->cfg.unix_time = [] { return static_cast<int64_t>(std::time(nullptr)); };  // timed bans
  // A public server beats to the classic masters from the start (setmaster also makes it one).
  if (const auto p = c.rules.find("sv_public"); p != c.rules.end())
    g->masters.is_public = p->second == "1";
  if (const auto b = c.rules.find("sv_banmode"); b != c.rules.end() && !b->second.empty()) {
    if (b->second != "0" && b->second != "1") {
      error = "sv_banmode \"" + b->second +
              "\" is not 0 or 1 (--explain=sv_banmode shows where it "
              "was set)";
      return nullptr;
    }
    g->cfg.ban_mode = b->second == "1" ? 1 : 0;
  }
  // sv_protocol (net/native.hpp): hybrid unless set.
  const auto mode = c.rules.find("sv_protocol");
  if (!protocol_mode(mode != c.rules.end() ? mode->second : std::string(), g->cfg.native,
                     g->cfg.native_only, error))
    return nullptr;
  g->cfg.seed = c.seed;
  g->cfg.join_key = c.join_key;  // secure joins: the host key the server's accounts give it
  g->cfg.unix_us = c.unix_us;
  int lan_rate = 0;
  if (!endpoint_number(c, "sv_maxrate", 1000000, g->cfg.max_rate, error) ||
      !endpoint_number(c, "sv_minrate", 100000, g->cfg.min_rate, error) ||
      !endpoint_number(c, "sv_lanrate", 1, lan_rate, error))
    return nullptr;
  int zombie = 2, locked = 0;
  if (!endpoint_number(c, "sv_zombietime", 60, zombie, error) ||
      !endpoint_number(c, "sv_iplimit", 32, g->cfg.ip_limit, error) ||
      !endpoint_number(c, "sv_locked", 1, locked, error) ||
      !endpoint_number(c, "sv_vipslots", 32, g->cfg.vip_slots, error))
    return nullptr;
  int idle = 0, partial = 0;
  if (!endpoint_number(c, "sv_idlekick_time", 86400, idle, error) ||
      !endpoint_number(c, "sv_partialnames", 1, partial, error) ||
      !endpoint_number(c, "sv_packetdup", 8, g->cfg.packetdup_most, error) ||
      !endpoint_number(c, "sv_maxmsglen", 4086, g->cfg.net_maxmsglen, error))
    return nullptr;
  if (g->cfg.net_maxmsglen > 0 && g->cfg.net_maxmsglen < 512) g->cfg.net_maxmsglen = 512;
  {  // the multiview recorder
    Q2MvdConfig& m = g->cfg.mvd;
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
      return nullptr;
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
    m.demos = (std::filesystem::path(c.root) / base / "demos").string();
  }
  {  // the relay
    Q2RelayConfig& rc = g->relay.cfg;
    int timeout = 90;
    if (!endpoint_number(c, "tv_timeout", 2073600, timeout, error) ||
        !endpoint_number(c, "tv_suspendtime", 34560, rc.suspend_min, error) ||
        !endpoint_number(c, "tv_waitdelay", 3600, rc.wait_delay, error) ||
        !endpoint_number(c, "tv_waitpercent", 1000000, rc.wait_percent, error) ||
        !endpoint_number(c, "tv_buffersize", 256, rc.buffer_size, error) ||
        !endpoint_number(c, "tv_snapshots", 1000000, rc.snaps, error))
      return nullptr;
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
    rc.demos = g->cfg.mvd.demos;
    rc.hostname = c.hostname.empty() ? rc.hostname : c.hostname;
  }
  g->cfg.enhanced_setplayer = partial != 0;
  if (const auto it = c.rules.find("sv_forcereconnect"); it != c.rules.end())
    g->cfg.force_reconnect = it->second;
  int ghost = 6, nodelta = 1, ping_method = 2;
  if (!endpoint_number(c, "sv_ghosttime", 60, ghost, error) ||
      !endpoint_number(c, "sv_nodelta", 1, nodelta, error) ||
      !endpoint_number(c, "sv_pingmethod", 2, ping_method, error))
    return nullptr;
  g->cfg.ghost_time = ghost;
  g->cfg.allow_nodelta = nodelta != 0;
  g->cfg.ping_method = ping_method;
  int priority = 0, novis = 0;
  if (!endpoint_number(c, "sv_maxents", 1024, g->cfg.wire.max_entities, error) ||
      !endpoint_number(c, "sv_entpriority", 1, priority, error) ||
      !endpoint_number(c, "sv_novis", 1, novis, error))
    return nullptr;
  g->cfg.wire.prioritize = priority != 0;
  g->cfg.cut_to_view = novis == 0;
  g->cfg.idle_time = idle;
  if (!gs::skew_settings(c, g->cfg.skew, error) || !gs::name_settings(c, g->cfg.names, error) ||
      !gs::limit_settings(c, g->cfg.rcon_rate, g->cfg.password_rate, error) ||
      !gs::status_settings(c, g->cfg.status, error))
    return nullptr;
  // Voice, as on Quake's server: off unless sv_voip is 1.
  int voip = 0, echo = 0;
  if (!endpoint_number(c, "sv_voip", 1, voip, error) ||
      !endpoint_number(c, "sv_voipecho", 1, echo, error) ||
      !endpoint_number(c, "sv_earshot", 65536, g->cfg.earshot, error))
    return nullptr;
  // Lag compensation, as on Quake's server: off unless 1 or 2; at most 250 ms back.
  int antilag = 0, exact = 0, projectiles = 0, interp = 0, most = 250;
  if (!endpoint_number(c, "sv_antilag", 2, antilag, error) ||
      !endpoint_number(c, "sv_antilag_exact", 1, exact, error) ||
      !endpoint_number(c, "sv_antilag_projectiles", 1, projectiles, error) ||
      !endpoint_number(c, "sv_antilag_interp", 1, interp, error) ||
      !endpoint_number(c, "sv_antilag_max", 1000, most, error))
    return nullptr;
  int team_info = 0;
  if (!endpoint_number(c, "sv_teaminfo", 1, team_info, error)) return nullptr;
  g->cfg.team_info = team_info == 1;
  g->cfg.antilag = antilag;
  g->cfg.antilag_exact = exact == 1;
  g->cfg.antilag_projectiles = projectiles == 1;
  g->cfg.antilag_interp = interp == 1;
  g->cfg.antilag_max_ms = most;
  g->cfg.voice = voip == 1;
  g->cfg.voice_echo = echo == 1;
  g->cfg.zombie_time = zombie;
  g->cfg.locked = locked != 0;
  g->cfg.lan_rate = lan_rate != 0;
  // The ban list beside the game's files, where `writeip` keeps it.
  if (!g->files.folder.empty())
    g->cfg.ban_file = (std::filesystem::path(g->files.folder) / "listip.cfg").string();
  // Downloads: a client's missing file read from the game's folders, its archive told to ours.
  g->cfg.allow_download = switch_on(c, "sv_download");
  g->cfg.allow_players = switch_on(c, "sv_download_players");
  g->cfg.allow_models = switch_on(c, "sv_download_models");
  g->cfg.allow_sounds = switch_on(c, "sv_download_sounds");
  g->cfg.allow_maps = switch_on(c, "sv_download_maps");
  g->cfg.allow_textures = switch_on(c, "sv_download_textures");
  g->cfg.allow_pics = switch_on(c, "sv_download_pics");
  g->cfg.allow_others = switch_on(c, "sv_download_others");
  if (const auto it = c.rules.find("sv_download_maxsize"); it != c.rules.end())
    g->cfg.max_download_size = std::atoll(it->second.c_str());
  if (const auto it = c.rules.find("sv_download_server"); it != c.rules.end())
    g->cfg.download_server = it->second;
  if (!gs::web_files_config(c, g->cfg.web, error)) return nullptr;
  MapRepoSettings repo;
  if (!read_map_repo_settings(c, repo, error)) return nullptr;
  g->cfg.map_repo_told = open_map_repo(g->repo, repo, g->files);
  Game* gp = g.get();
  g->cfg.read_file = [gp](const std::string& path, std::vector<uint8_t>* out) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> got = cl::find_file(gp->files, path, store);
    out->assign(got.begin(), got.end());
    return !out->empty();
  };
  // The pack the map is played out of, named to our own clients (`mappack`).
  g->cfg.map_pack = [gp] {
    namespace cc = ge::classic::content;
    return gp->map ? cc::served_map_pack(gp->files, "maps/" + gp->map->name + ".bsp")
                   : std::string();
  };
  g->cfg.file_origin = [gp](const std::string& path, ge::vfs::ArchiveOrigin* out) {
    return ge::classic::content::served_origin(gp->files, path, out);
  };
  g->cfg.read_deflated = [gp](const std::string& path, std::vector<uint8_t>* out) {
    return ge::classic::content::served_deflated(gp->files, path, out);
  };
  g->cfg.wire.map_checksum = sv::q2_map_checksum(g->map->file);
  sv::q2_sky(*g->map->spec.brushes, g->cfg.wire);
  g->login_set = c.login;
  g->accounts = c.accounts;
  g->account_link = c.account_link;
  g->unix_us = c.unix_us;
  g->signer = c.account_signer;
  g->base = base;
  g->logins_wanted = c.login.login > 0 || c.accounts != nullptr || c.account_link != nullptr;
  host_bind(*g);
  return g.release();
}

// A SHOW (a `.cin` or `.pcx` an exit names before its map, or the game's end): on the network the
// level changes to the file (no world: the server data names it, Q2WireOptions::show) and the
// clients play it. Its `nextserver` setting is `gamemap "!<what follows>"`, or `gamemap "!*<first
// map>"` after co-op's victory picture (the game's `newgame` map, `first_map`), or empty. A
// client's `nextserver <count>` is taken once a show, with the level's count, on a movie or (in
// co-op) a picture: the setting run and emptied, an empty one stopping the server (`killserver`).
bool is_movie(const std::string& f) { return f.ends_with(".cin"); }

bool coop_on(const Game& g) {
  const ge::console::Cvar* v = (*g.rules).cvars.find("coop");
  return v != nullptr && std::atoi(v->value.c_str()) != 0;
}

void start_show(Game& g) {
  const std::string show = g.shows.front();
  g.shows.erase(g.shows.begin());
  std::string rest;
  for (const std::string& f : g.shows) rest += (rest.empty() ? "" : "+") + f;
  if (!g.show_map.empty()) rest += (rest.empty() ? "" : "+") + g.show_map;
  const bool coop = coop_on(g);
  g.show_new_game = rest.empty() && coop && show == "victory.pcx";
  g.show_next = g.show_new_game ? "gamemap \"!*" + g.first_map + "\""
                : rest.empty()  ? std::string()
                                : "gamemap \"!" + rest + "\"";
  g.rules->cvars.set("nextserver", g.show_next, ge::console::Source::local, true);
  g.show_taken = false;
  g.cfg.wire.show = show;
  q2_net_level(*g.net, g.cfg.wire);
  g.net->log.push_back("------- Server Initialization -------");
  g.net->log.push_back("SpawnServer: " + show);
  g.net->log.push_back("-------------------------------------");
}

// The shows the rules' exit named taken before its map (true: one is on).
bool take_shows(Game& g) {
  sv::Q2Server* q = sv::q2_of(g.rules);
  if (q == nullptr || q->cinematic.empty() || !g.net) return false;
  std::vector<std::string> files;
  for (size_t from = 0; from <= q->cinematic.size();) {
    const size_t plus = std::min(q->cinematic.find('+', from), q->cinematic.size());
    if (plus > from) files.push_back(q->cinematic.substr(from, plus - from));
    from = plus + 1;
  }
  g.show_map = (*g.rules).pending_map;
  // sv_cinematics 0: a movie with something after it is skipped.
  for (size_t i = 0; i < files.size();)
    if (!g.cinematics && is_movie(files[i]) && (i + 1 < files.size() || !g.show_map.empty()))
      files.erase(files.begin() + static_cast<std::ptrdiff_t>(i));
    else
      i++;
  q->cinematic.clear();
  if (files.empty()) return false;
  g.shows = files;
  (*g.rules).pending_map.clear();
  start_show(g);
  return true;
}

// A client's `nextserver <count>` (above).
void next_server(Game& g, int32_t count) {
  if (g.cfg.wire.show.empty() || g.show_taken || count != g.net->count) return;
  const bool coop = coop_on(g);
  if (!is_movie(g.cfg.wire.show) && !coop) return;  // a picture outside co-op stays up
  g.show_taken = true;
  const ge::console::Cvar* v = (*g.rules).cvars.find("nextserver");
  const std::string text = v != nullptr ? v->value : std::string();
  g.rules->cvars.set("nextserver", "", ge::console::Source::local, true);
  std::string out;
  if (text.empty()) {
    g.cfg.wire.show.clear();
    q2_admin(*g.net, "killserver", out);
  } else if (text != g.show_next) {  // an operator's own: run as he wrote it
    g.cfg.wire.show.clear();
    q2_admin(*g.net, text, out);
  } else if (!g.shows.empty()) {
    start_show(g);
  } else {
    g.cfg.wire.show.clear();
    (*g.rules).pending_map = g.show_new_game ? g.first_map : g.show_map;
    if (g.show_new_game) (*g.rules).pending_change = sv::MapChange::new_game;
  }
}

// The autosave the rules wrote as a level of a unit started (not in deathmatch), kept as `save0`.
// In a window the window takes it (`listen_take_autosave`) and keeps it in the player's folder.
void keep_autosave(Game& g) {
  if (g.host != nullptr) return;
  const sv::RunnerCalls* c = g.rules.calls;
  if (c == nullptr || c->take_autosave == nullptr) return;
  const std::vector<uint8_t> bytes = c->take_autosave(g.rules.rules);
  std::string why;
  if (!bytes.empty() && !cl::write_save(g.files, "save0", bytes, why) && g.net)
    g.net->log.push_back("The autosave was not written: " + why);
}

// THE SAVE WORDS on a dedicated server (`save <dir>`, `autosave` into `save1`, `load <dir>`): the
// game kept as `saves/<dir>.save` in the game's folder, as the window keeps it; a load starts the
// save's map with the game read back. True when `w[0]` was one, its answer in `out`.
bool save_words(Game& g, const std::vector<std::string>& w, std::string& out) {
  const bool autosave = w[0] == "autosave";
  if (w[0] != "save" && w[0] != "load" && !autosave) return false;
  if (!autosave && w.size() != 2) {
    out = "Usage: " + w[0] + " <directory>\n";
    return true;
  }
  const std::string dir = autosave ? "save1" : w[1];
  bool name_ok = !dir.empty() && dir.size() <= 64;
  for (const char ch : dir)
    name_ok = name_ok && ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                          (ch >= '0' && ch <= '9') || ch == '_' || ch == '-');
  if (!name_ok) {
    out = "Bad savedir.\n";
    return true;
  }
  const sv::RunnerCalls* c = g.rules.calls;
  if (w[0] == "load") {
    std::vector<uint8_t> bytes;
    std::string why;
    if (!cl::read_save(g.files, dir, bytes, why)) {
      out = "No such savegame: " + dir + "\n";
      return true;
    }
    std::string map;
    if (sv::NativeQ2* nq = sv::native_q2_of(g.rules); nq != nullptr)
      map = sv::native_q2_load_ask(*nq, bytes, dir, why);
    else if (sv::Q2Server* sq = sv::q2_of(g.rules); sq != nullptr)
      map = sv::q2_load_ask(*sq, bytes, dir, why);
    else
      why = "this game cannot read saves";
    if (map.empty()) {
      out = "Couldn't load " + dir + ": " + why + "\n";
      return true;
    }
    g.rules.console("deathmatch 0");
    (*g.rules).pending_map = map;
    return true;
  }
  if (c == nullptr || c->save == nullptr || c->save_problem == nullptr) {
    out = "Game does not support enhanced savegames.\n";
    return true;
  }
  const std::string problem = c->save_problem(g.rules.rules);
  if (!problem.empty()) {
    out = problem + "\n";
    return true;
  }
  std::vector<uint8_t> bytes;
  std::string why;
  if (!c->save(g.rules.rules, bytes, why, static_cast<int64_t>(std::time(nullptr))) ||
      !cl::write_save(g.files, dir, bytes, why)) {
    out = "Couldn't save " + dir + ": " + why + "\n";
    return true;
  }
  out = "Game saved.\n";
  return true;
}

// The map the rules asked for (an intermission's end, `map`, `changelevel`, `restart`) loaded and
// the rules started on it, the clients told; a map that cannot be read starts this one again (an
// intermission has nowhere else to go), but one typed at the console leaves the level as it is.
// An exit's shows come first (take_shows).
void change_level(Game& g) {
  sv::RulesCommon& s = *g.rules;
  if (take_shows(g)) return;
  if (s.pending_map.empty()) return;
  g.cfg.wire.show.clear();
  const std::string asked = s.pending_map;
  std::string error;
  std::shared_ptr<cl::LoadedMap> next = std::move(g.supplied);
  if (g.host != nullptr && !next && asked != g.map->name) {
    // The window reads another map (as it reads every map it draws) and hands it back.
    if (g.host_asked != asked) g.host->asked = asked;
    g.host_asked = asked;
    return;
  }
  g.host_asked.clear();
  if (!next && g.host == nullptr && !g.repo.repos.empty() && g.repo.map.empty()) {
    next = cl::load_remixed_map(g.files, asked, &g.remix, error);  // held already (or remixed)
    if (next) mend(g, *next);
    if (next)  // one a repository gave renewed in the book of kept maps (sv_map_repo_keep)
      ge::shooter::map_repo_played(g.files.folder, asked, static_cast<int64_t>(std::time(nullptr)));
  }
  if (!next && g.host == nullptr) {  // a map the server lacks: from its map repositories first
    Q2NetServer* to = g.net.get();
    const auto say = [to](const std::string& line) {
      if (to == nullptr) return;
      to->log.push_back(line);  // the server's own console too
      for (int slot = 0; slot < sh::kMaxClients; slot++) q2_net_print(*to, slot, line + "\n");
    };
    g.repo_failed.clear();
    if (repo_holds(g.repo, g.files, asked, g.now_s, say, g.repo_failed)) {
      if (!g.repo_failed.empty()) {
        if (g.net) g.net->log.push_back("the level stays on " + g.map->name + ": " + g.repo_failed);
        s.pending_map.clear();
        g.typed_map.clear();
      }
      return;
    }
  }
  if (!next) {
    next = cl::load_remixed_map(g.files, asked, &g.remix, error);
    if (next) mend(g, *next);
  }
  if (next && next->spec.brushes == nullptr) {
    error = "maps/" + asked + ".bsp is not a map of Quake II's family";
    next.reset();
  }
  const bool typed = std::exchange(g.typed_map, "") == asked;
  if (!next && typed) {  // a name mistyped at the console: the level being played goes on
    if (g.net) g.net->log.push_back("the level stays on " + g.map->name + ": " + error);
    s.pending_map.clear();
    return;
  }
  if (!g.mode.empty()) {  // gamemode: the three modes set together for the map that starts
    g.rules.console(std::string("deathmatch ") + (g.mode == "dm" ? "1" : "0"));
    g.rules.console(std::string("coop ") + (g.mode == "coop" ? "1" : "0"));
    g.mode.clear();
  }
  if (s.pending_change != sv::MapChange::restart)
    q2_votes_map_over(g.votes);  // a vote's restart keeps them
  q2_match_map_change(g.match, s.pending_change == sv::MapChange::restart, g.now_s);
  g.rules.carry();
  if (sv::NativeQ2* ns = sv::native_q2_of(g.rules); ns != nullptr && next)
    ns->map_checksum = sv::q2_map_checksum(next->file);
  if (next && !take_host_load(g, error)) next.reset();  // the save refused: the level stays
  if (!next || !g.rules.start(next->spec, error)) {
    if (g.net) g.net->log.push_back("the level stays on " + g.map->name + ": " + error);
    if (sv::NativeQ2* ns = sv::native_q2_of(g.rules); ns != nullptr)
      ns->map_checksum = sv::q2_map_checksum(g.map->file);
    if (!g.rules.start(g.map->spec, error)) {
      if (g.net) g.net->log.push_back("the level could not start again: " + error);
      s.pending_map.clear();
      return;
    }
  } else {
    g.map = std::move(next);
  }
  g.changes++;
  g.host_seated = false;  // the window's player joins the next map's rules
  sync_host(g);
  host_bind(g);
  bots_enter(g);
  g.cfg.wire.map_checksum = sv::q2_map_checksum(g.map->file);
  sv::q2_sky(*g.map->spec.brushes, g.cfg.wire);
  if (g.net) q2_net_level(*g.net, g.cfg.wire);
  keep_autosave(g);
}

void masters_send(Game& game, const std::vector<cp::MasterSend>& out) {
  if (!game.net || game.net->transport == nullptr) return;
  for (const cp::MasterSend& m : out)
    ge::net::transport_send(*game.net->transport, m.to, m.bytes.data(), m.bytes.size(),
                            static_cast<int64_t>(game.net->now * 1e6));
}

}  // namespace detail::q2_game

}  // namespace shooters_edge::net
