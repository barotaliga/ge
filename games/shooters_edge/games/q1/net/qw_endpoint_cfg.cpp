// The QuakeWorld endpoint's own settings (qw_endpoint_cfg.hpp states them).
//
// ge:summary The QuakeWorld endpoint's settings table and the reading of each into its config
// ge:keywords endpoint_rules endpoint_settings endpoint_int endpoint_flag info_flood vip_words
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#include "shooters_edge/games/q1/net/qw_endpoint_cfg.hpp"

#include <cstdlib>
#include <iterator>
#include <vector>

#include "server/admission.hpp"
#include "server/idle.hpp"
#include "server/join_ping.hpp"
#include "server/limit.hpp"
#include "server/lrcon.hpp"
#include "server/names.hpp"
#include "server/rate.hpp"
#include "server/skew.hpp"
#include "server/status.hpp"
#include "server/web_files.hpp"
#include "shooters_edge/client/demos/hot_append.hpp"
#include "shooters_edge/client/demos/net_refine.hpp"
#include "shooters_edge/net/map_repo_host.hpp"
#include "shooters_edge/net/native.hpp"

namespace shooters_edge::net {

namespace gs = ge::server;

namespace {

constexpr gs::GameRule kEndpointRules[] = {
    {"sv_antilag", "Whether a shot sees the others where the shooter saw them.", nullptr,
     "0: off (the default); 1: the shots the game marks; 2: every shot's line"},
    {"sv_antilag_projectiles",
     "Whether, with sv_antilag 2, a player's rockets, grenades and nails meet the others where he "
     "saw them.",
     nullptr, "0: off (the default); 1: on"},
    {"sv_teaminfo",
     "Whether each player is told where his teammates are, with their health, armour and weapons "
     "(the team overlay). Spectators, TV and recordings are told of every player either way.",
     nullptr, "0: off (the default); 1: on"},
    {"sv_antilag_max", "How far back a shot may see the others, in milliseconds.", nullptr,
     "0: as far as the history goes (the default); 1..1000: that many"},
    {"sv_antilag_cover",
     "Whether a player who has reached cover from the shooter since he saw him is safe from the "
     "shot.",
     nullptr, "0: he is hit where he was seen (the default); 1: he is safe"},
    {"sv_antilag_exact",
     "Whether the rewind goes to exactly the frame the shooter saw, not a little further.", nullptr,
     "0: a little further (the default); 1: exactly"},
    {"sv_safestrafe", "Commands of no sideways move put between a player's reversed strafes.",
     nullptr, "0: off (the default); 1..N: that many commands", true, "sv_maxspeed"},
    {"sv_voip", "Whether players' voices are relayed to those they talk to.", nullptr,
     "0: off (the default); 1: on", true, "sv_voipecho sv_earshot +voip"},
    {"sv_voipecho", "Whether a speaker hears his own voice back, to test it.", nullptr,
     "0: off (the default); 1: on", true, "sv_voip +voip"},
    {"sv_protocol", kProtocolHelp, "hybrid", kProtocolValues},
    {"sv_earshot", "How near a player must stand to read nearby chat and hear a nearby voice.",
     nullptr, "0: no nearby chat or voice; 1..65536: that many map units (1000 the default)", true,
     "sv_voip"},
    {"sv_rconcrypt", "Whether the remote console takes only a hashed password.", nullptr,
     "0: the password itself or a hashed one (the default); 1: only a hashed one", true,
     "sv_rcontime cl_crypt_rcon rcon_password"},
    {"sv_rcontime", "The seconds a hashed remote console line's time may be off by.", nullptr,
     "0: any time; 1..3600: that many seconds (60 the default)", true, "sv_rconcrypt"},
    {"sv_vipvalues", "The VIP level each password of sv_vippassword gives, spaces between.",
     nullptr, "\"\": 1, 2 and so on, in order (the default); TEXT: these levels"},
    {"sv_maxvipspectators", "The spectator slots only a VIP may take.", nullptr,
     "0: none (the default); 1..32: that many", true, "sv_maxclients"},
    {"sv_banmode", "How the ban list made by addip is read.", nullptr,
     "0: only the addresses on it may join; 1: the addresses on it are refused (the default)"},
    {"maxfps", "The most moves a second a client sends, told in the server info.", nullptr,
     "N: that many (77 the default)", true, "cl_maxfps"},
    {"sv_download", "Whether a client that lacks a file is offered it.", nullptr,
     "0: no file is offered; 1: files are offered (the default)"},
    {"sv_download_skins", "Whether files in skins/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)"},
    {"sv_download_models", "Whether models in progs/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)"},
    {"sv_download_sounds", "Whether files in sound/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)"},
    {"sv_download_maps", "Whether files in maps/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)"},
    {"sv_download_others", "Whether files outside those folders are offered too.", nullptr,
     "0: not offered (the default); 1: offered"},
    {"sv_download_chunks", "The 1 KB chunks a downloading client gets a frame.", nullptr,
     "1..30: that many (30 the default)"},
    {"sv_coords_float",
     "Whether every position goes to players as a float, for maps reaching past 4096 units.",
     nullptr,
     "0: positions in eighths of a unit (the default); 1: floats, and a client that cannot read "
     "them is refused"},
    {"sv_entities_max", "How many entities a map may hold, the players and the world among them.",
     "1024",
     "1024: the default; 512..2048: that many (a client sees those past 512 only with the "
     "entity extensions)",
     false, "map"},
    {"sv_sound_reliable",
     "Whether every sound goes to players on the channel that never loses a message.", nullptr,
     "0: only the sounds the game marks (the default); 1: every sound, to each player whose "
     "client has not set rsnd 0",
     false, "sv_phs"},
    {"sv_snap_maxsize", "The largest screenshot a player's client may send the server, in bytes.",
     nullptr, "4194304: 4 MB (the default); 65536..67108864: that many", false, "snap snapall"},
    {"sv_download_server", "A web address clients may fetch the server's files from instead.",
     nullptr, "\"\": none (the default); TEXT: a URL ending in /, or github:<owner>/<repo>"},
    {"sv_loadentfiles",
     "Whether a map's entities come from an entity file when the server has one for it.", "1",
     "1: maps/<sv_loadentfiles_dir>/<map>.ent, else maps/<map>.ent, else the map's own (the "
     "default); 0: always the map's own",
     false},
    {"sv_loadentfiles_dir", "A folder in maps/ searched first for entity files.", nullptr,
     "\"\": none (the default); TEXT: that folder", false},
    {"sv_watervis", "Whether clients are told they may see through water.", nullptr,
     "0: not told (the default); 1: told", true, "r_wateralpha"},
    {"sv_fullspectate",
     "What happens to a player joining a full server while a spectator slot is free.", nullptr,
     "0: refused; 1: seated as a spectator unless its user info's svf has bit 2; 2: seated as a "
     "spectator only if its svf has bit 1 (the default)",
     true, "sv_maxclients"},
    {"sv_reconnectwait",
     "The seconds a slot must have been connected before its address may connect again.", nullptr,
     "0: no wait (the default); 1..N: that many seconds", true, "sv_maxclients"},
    {"sv_maxping", "The ping above which a player entering plays as a spectator, in ms.", nullptr,
     "0: no limit (the default); 1..10000: that many ms", true, "sv_minping"},
    {"sv_minping", "The ping each player's packets are held to at least, in ms.", nullptr,
     "0: off (the default); 1..N: that many ms", true, "sv_minpingcmd sv_maxping"},
    {"sv_minpingcmd", "Whether players may set the minimum ping with minping before a match.",
     nullptr, "0: not allowed; 1: allowed (the default)", true, "sv_minping"},
    {"sv_defaultname", "The name a client with an empty or unusable name gets.", nullptr,
     "TEXT: that name (player the default)", true, "name"},
    {"sv_unfake",
     "Whether line breaks in a public chat line are shown as #, so none fakes another.", nullptr,
     "0: kept; 1: shown as # (the default)", true, "say"},
    {"sv_colorkick",
     "Whether a client changing its top colour more than 6 times in 8 seconds is kicked.", nullptr,
     "0: never kicked; 1: kicked (the default)", true, "topcolor bottomcolor"},
    {"sv_infoflood", "The user info changes a client may make before it is kicked.", "300 3",
     "N N: more changes than the first in the second's seconds is kicked, 0 in either no limit "
     "(300 3 the default)",
     true, "sv_floodprot"},
    // The stream port for QuakeWorld relays (qw_qtv.hpp).
    {"tv_streamport", "The TCP port QuakeWorld relays take the match from.", nullptr,
     "0: none (the default); 1..65534: that port", true, "tv_maxstreams watch"},
    {"tv_maxstreams", "The relays streamed at once.", nullptr,
     "N: that many, 0 or less no limit (1 the default)", true, "tv_streamport"},
    {"tv_password", "The password a relay must give.", nullptr,
     "\"\": none (the default); TEXT: that password", false, "tv_serverpassword tv_adminpassword"},
    {"tv_pendingtimeout", "The seconds a relay has to finish its request.", nullptr,
     "1..60: that many seconds (5 the default)", true, "tv_timeout"},
    {"tv_streamtimeout", "The seconds a relay may send nothing before it is dropped.", nullptr,
     "5..600: that many seconds (45 the default)", true, "tv_timeout"},
    {"tv_chat", "Whether a relay's viewers' chat reaches the players.", nullptr,
     "0: only the spectators (the default); 1: the players too", true},
    // The admin in the game (qw_referee.hpp): `admin <code>`, then forcestart, forcemap, kick.
    {"k_admins", "Whether a player may become the match's admin in the game with the code.",
     nullptr, "0: nobody; 1: whoever gives k_admincode (the default)"},
    {"k_admincode", "The code a player gives in the game (admin <code>) to become the admin.",
     nullptr, "\"\": nobody can (the default); none: nobody can; TEXT: that code, exactly", false,
     "k_allowvoteadmin"},
    {"k_allowvoteadmin", "Whether the players may elect an admin (elect).", nullptr,
     "0: no; 1: yes (the default)", true, "k_admincode vote"},
    {"k_vp_admin", "The share of the players whose yes elects an admin, in percent.", nullptr,
     "51..100: that share, at least 2 votes (51 the default)"},
    {"k_vp_captain", "The share of the players whose yes elects a captain, in percent.", nullptr,
     "51..100: that share, at least 2 votes (51 the default)"},
    // The coop campaign in place of a match (qw_coop_game.hpp): the endpoint's, never a mod's.
    {"sv_coop", "Whether the server plays the game folder's campaign in coop, not a match.",
     nullptr, "0: a match (the default); 1: the campaign in coop"},
    {"skill", "The monsters' skill for everyone in coop.", nullptr,
     "0: easy; 1: normal (the default); 2: hard; 3: nightmare"},
    {"sv_friendlyfire", "Whether one player's shots harm another in coop.", nullptr,
     "0: spared (the default); 1: harmed"},
    {"sv_friendlyfire_push", "Whether a spared teammate's blow pushes you in coop, harmlessly.",
     nullptr, "0: no push (the default); 1: pushed"},
    {"sv_episodes_in_order", "Whether the start map opens the episodes one at a time.", nullptr,
     "0: all open, as the original (the default); 1: one at a time"},
    {"sv_episodes_done", "The episodes done in coop, a bit each, so the start map opens the next.",
     nullptr, "N: the bits (0 the default)"},
};

}  // namespace

// The rate rules, the per-address limit and the newcomer's ping (the engine's, server/rate.hpp,
// admission.hpp and join_ping.hpp), and the endpoint's own.
std::span<const gs::GameRule> endpoint_rules() {
  static const std::vector<gs::GameRule> rules = [] {
    // One by one: GCC's release build reads a range insert of the one-row table as out of bounds.
    std::vector<gs::GameRule> out;
    for (std::span<const gs::GameRule> t :
         {std::span<const gs::GameRule>(gs::kRateRules),
          std::span<const gs::GameRule>(gs::kDownloadRateRules),
          std::span<const gs::GameRule>(gs::kAdmitRules),
          std::span<const gs::GameRule>(gs::kJoinPingRules),
          std::span<const gs::GameRule>(gs::kIdleRules),
          std::span<const gs::GameRule>(gs::kTalkRules),
          std::span<const gs::GameRule>(gs::kSkewRules),
          std::span<const gs::GameRule>(gs::kNameRules),
          std::span<const gs::GameRule>(gs::kLimitRules),
          std::span<const gs::GameRule>(gs::kStatusRules),
          std::span<const gs::GameRule>(gs::kLrconRules),
          std::span<const gs::GameRule>(gs::kWebFilesRules),
          std::span<const gs::GameRule>(kEndpointRules),
          std::span<const gs::GameRule>(kMapRepoRules),
          std::span<const gs::GameRule>(shooters_edge::client::kHotRules),
          std::span<const gs::GameRule>(shooters_edge::client::kNetRules)})
      for (const gs::GameRule& r : t) out.push_back(r);
    return out;
  }();
  return rules;
}

int endpoint_entities_max(const gs::ServerConfig& c) {
  const auto it = c.rules.find("sv_entities_max");
  const int n = it == c.rules.end() || it->second.empty() ? 1024 : std::atoi(it->second.c_str());
  return n < 512 ? 512 : n > 2048 ? 2048 : n;
}

std::string qw_recorded(void*, const gs::ServerConfig& c, const std::string& path) {
  std::string said = shooters_edge::client::hot_recorded(c, "id1", path);
  const std::string net = shooters_edge::client::net_recorded(c, "id1", path);
  if (!net.empty()) said += (said.empty() ? "" : "\n") + net;
  return said;
}

bool is_endpoint_rule(const std::string& name) {
  for (const gs::GameRule& r : endpoint_rules())
    if (name == r.name) return true;
  return false;
}

namespace {

// An endpoint rule as a whole number in `low..high`; unset leaves `out`. False with `error`.
bool endpoint_int(const gs::ServerConfig& c, const char* name, int low, int high, int& out,
                  std::string& error) {
  const auto it = c.rules.find(name);
  if (it == c.rules.end() || it->second.empty()) return true;
  char* end = nullptr;
  const long v = std::strtol(it->second.c_str(), &end, 10);
  if (end == it->second.c_str() || *end != '\0' || v < low || v > high) {
    error = std::string(name) + " \"" + it->second + "\" is not a whole number in " +
            std::to_string(low) + ".." + std::to_string(high) + " (--explain=" + name +
            " shows where it was set)";
    return false;
  }
  out = static_cast<int>(v);
  return true;
}

}  // namespace

// The stream port's settings from the rules: false with `error` on a value out of range.
bool qtv_settings(const gs::ServerConfig& c, int& port, QtvConfig& q, std::string& error) {
  int pending = static_cast<int>(q.pending_s), timeout = static_cast<int>(q.stream_timeout_s);
  int say = q.say_enabled ? 1 : 0;
  if (!endpoint_int(c, "tv_streamport", 0, 65534, port, error) ||
      !endpoint_int(c, "tv_maxstreams", -1, 1024, q.max_streams, error) ||
      !endpoint_int(c, "tv_pendingtimeout", 1, 60, pending, error) ||
      !endpoint_int(c, "tv_streamtimeout", 5, 600, timeout, error) ||
      !endpoint_int(c, "tv_chat", 0, 1, say, error))
    return false;
  if (const auto it = c.rules.find("tv_password"); it != c.rules.end()) q.password = it->second;
  q.pending_s = pending;
  q.stream_timeout_s = timeout;
  q.say_enabled = say != 0;
  return true;
}

namespace {

// A 0 or 1 endpoint rule into `on` (unset: left as it is).
bool endpoint_flag(const gs::ServerConfig& c, const char* name, bool& on, std::string& error) {
  int v = on ? 1 : 0;
  if (!endpoint_int(c, name, 0, 1, v, error)) return false;
  on = v != 0;
  return true;
}

// sv_infoflood's "N S": the most user info changes in a window of S seconds.
bool info_flood(const gs::ServerConfig& c, ServerConfig& cfg, std::string& error) {
  const auto it = c.rules.find("sv_infoflood");
  if (it == c.rules.end() || it->second.empty()) return true;
  int count = 0;
  double seconds = 0;
  char* end = nullptr;
  const char* p = it->second.c_str();
  count = static_cast<int>(std::strtol(p, &end, 10));
  const bool first = end != p;
  p = end;
  seconds = std::strtod(p, &end);
  while (*end == ' ') end++;
  if (!first || end == p || *end != '\0' || count < 0 || seconds < 0) {
    error = "sv_infoflood \"" + it->second +
            "\" is not two numbers \"N S\" of 0 or more (--explain=sv_infoflood shows where it was "
            "set)";
    return false;
  }
  cfg.info_flood_count = count;
  cfg.info_flood_s = seconds;
  return true;
}

// sv_vippassword's words and sv_vipvalues' numbers.
bool vip_words(const gs::ServerConfig& c, ServerConfig& cfg, std::string& error) {
  auto words = [](const std::string& text) {
    std::vector<std::string> out;
    for (size_t at = 0; at < text.size();) {
      const size_t end = std::min(text.find(' ', at), text.size());
      if (end > at) out.push_back(text.substr(at, end - at));
      at = end + 1;
    }
    return out;
  };
  if (const auto p = c.rules.find("sv_vippassword"); p != c.rules.end())
    cfg.vip_passwords = words(p->second);
  if (const auto p = c.rules.find("sv_redirect"); p != c.rules.end()) cfg.redirect = p->second;
  if (const auto p = c.rules.find("sv_ruleset"); p != c.rules.end()) cfg.ruleset = p->second;
  if (const auto v = c.rules.find("sv_vipvalues"); v != c.rules.end()) {
    cfg.vip_values.clear();
    for (const std::string& n : words(v->second)) {
      char* end = nullptr;
      const long level = std::strtol(n.c_str(), &end, 10);
      if (end == n.c_str() || *end != '\0' || level < 0 || level > 1000000) {
        error = "sv_vipvalues \"" + v->second + "\": \"" + n +
                "\" is not a level; give whole numbers 0 or more, spaces between "
                "(--explain=sv_vipvalues shows where it was set)";
        return false;
      }
      cfg.vip_values.push_back(static_cast<int>(level));
    }
  }
  return true;
}

}  // namespace

bool endpoint_settings(const gs::ServerConfig& c, ServerConfig& cfg, std::string& error) {
  int watervis = 0, reconnect_wait = static_cast<int>(cfg.reconnect_wait_s);
  int antilag = cfg.antilag, voice = cfg.voice ? 1 : 0;
  int safe_strafe = cfg.safe_strafe;
  int locked = cfg.locked ? 1 : 0, lan_rate = cfg.lan_rate ? 1 : 0;
  int entities_max = 1024;  // read again at each map's load (qw_game.cpp), checked here
  int all = cfg.allow_download ? 1 : 0, skins = cfg.allow_skins ? 1 : 0;
  int models = cfg.allow_models ? 1 : 0, sounds = cfg.allow_sounds ? 1 : 0;
  int maps = cfg.allow_maps ? 1 : 0, other = cfg.allow_other ? 1 : 0;
  // sv_protocol (net/native.hpp): hybrid unless set, on a server (a lab's leaves it off).
  const auto mode = c.rules.find("sv_protocol");
  if (!protocol_mode(mode != c.rules.end() ? mode->second : std::string(), cfg.native,
                     cfg.native_only, error))
    return false;
  cfg.join_key = c.join_key;  // secure joins: the host key the server's accounts give it
  cfg.unix_us = c.unix_us;
  cfg.demo_inputs = c.demo_inputs != 0;
  if (!endpoint_int(c, "sv_maxrate", 0, 1000000, cfg.maxrate, error) ||
      !endpoint_int(c, "sv_minrate", 0, 100000, cfg.minrate, error) ||
      !endpoint_int(c, "sv_lanrate", 0, 1, lan_rate, error) ||
      !endpoint_int(c, "sv_download_maxrate", 0, 1000000, cfg.download_maxrate, error) ||
      !endpoint_int(c, "sv_join_minping", 0, 10000, cfg.join_ping.min, error) ||
      !endpoint_int(c, "sv_join_maxping", 0, 10000, cfg.join_ping.max, error) ||
      !endpoint_int(c, "sv_antilag", 0, 2, antilag, error) ||
      !endpoint_flag(c, "sv_antilag_projectiles", cfg.antilag_projectiles, error) ||
      !endpoint_flag(c, "sv_teaminfo", cfg.team_info, error) ||
      !endpoint_int(c, "sv_antilag_max", 0, 1000, cfg.antilag_max_ms, error) ||
      !endpoint_int(c, "sv_voip", 0, 1, voice, error) ||
      !endpoint_flag(c, "sv_voipecho", cfg.voice_echo, error) ||
      !endpoint_int(c, "sv_earshot", 0, 65536, cfg.earshot, error) ||
      !endpoint_flag(c, "sv_antilag_cover", cfg.antilag_cover, error) ||
      !endpoint_flag(c, "sv_antilag_exact", cfg.antilag_exact, error) ||
      !endpoint_int(c, "sv_safestrafe", 0, 100, safe_strafe, error) ||
      !endpoint_flag(c, "sv_rconcrypt", cfg.rcon_crypt, error) ||
      !endpoint_int(c, "sv_rcontime", 0, 3600, cfg.rcon_time_s, error) ||
      !gs::limit_settings(c, cfg.rcon_rate, cfg.password_rate, error) ||
      !gs::status_settings(c, cfg.status, error) ||
      !endpoint_int(c, "sv_banmode", 0, 1, cfg.ban_mode, error) ||
      !endpoint_int(c, "sv_iplimit", 0, 32, cfg.ip_limit, error) ||
      !endpoint_int(c, "sv_locked", 0, 1, locked, error) ||
      !endpoint_int(c, "sv_vipslots", 0, 32, cfg.vip_slots, error) ||
      !gs::idle_settings(c, cfg.idle, error) || !gs::talk_settings(c, cfg.talk_debt, error) ||
      !gs::skew_settings(c, cfg.skew, error) || !gs::name_settings(c, cfg.names, error) ||
      !endpoint_int(c, "sv_maxvipspectators", 0, 32, cfg.max_vip_spectators, error) ||
      !vip_words(c, cfg, error) || !endpoint_int(c, "maxfps", 20, 1000, cfg.maxfps, error) ||
      !endpoint_int(c, "sv_download", 0, 1, all, error) ||
      !endpoint_int(c, "sv_download_skins", 0, 1, skins, error) ||
      !endpoint_int(c, "sv_download_models", 0, 1, models, error) ||
      !endpoint_int(c, "sv_download_sounds", 0, 1, sounds, error) ||
      !endpoint_int(c, "sv_download_maps", 0, 1, maps, error) ||
      !endpoint_int(c, "sv_download_others", 0, 1, other, error) ||
      !endpoint_int(c, "sv_download_chunks", 1, 30, cfg.chunks_per_frame, error) ||
      !endpoint_int(c, "sv_snap_maxsize", 65536, 67108864, cfg.snap_max_bytes, error) ||
      !endpoint_flag(c, "sv_unfake", cfg.unfake, error) ||
      !endpoint_flag(c, "sv_colorkick", cfg.colour_kick, error) ||
      !endpoint_int(c, "sv_watervis", 0, 1, watervis, error) ||
      !endpoint_int(c, "sv_fullspectate", 0, 2, cfg.full_spectate, error) ||
      !endpoint_int(c, "sv_maxping", 0, 10000, cfg.max_ping_ms, error) ||
      !endpoint_int(c, "sv_minping", 0, 1000, cfg.min_ping_ms, error) ||
      !endpoint_flag(c, "sv_minpingcmd", cfg.min_ping_cmd, error) ||
      !endpoint_flag(c, "sv_sound_reliable", cfg.reliable_sound, error) ||
      !endpoint_flag(c, "sv_coords_float", cfg.float_coords, error) ||
      !endpoint_int(c, "sv_entities_max", 512, 2048, entities_max, error) ||
      !endpoint_int(c, "sv_reconnectwait", 0, 3600, reconnect_wait, error) ||
      !info_flood(c, cfg, error))
    return false;
  if (const auto n = c.rules.find("sv_defaultname"); n != c.rules.end() && !n->second.empty()) {
    if (sanitize_name(n->second, "") != n->second) {
      error =
          "sv_defaultname \"" + n->second +
          "\" can't be a name: it holds \\ $ # \" ; or a line break, starts or ends with a space, "
          "or is console (--explain=sv_defaultname shows where it was set)";
      return false;
    }
    cfg.default_name = n->second;
  }
  cfg.reconnect_wait_s = reconnect_wait;
  if (const auto it = c.rules.find("sv_download_server"); it != c.rules.end())
    cfg.download_server = it->second;
  MapRepoSettings repo;
  if (!read_map_repo_settings(c, repo, error)) return false;
  cfg.map_repo = repo.repos;
  cfg.map_repo_folder = repo.folder;
  cfg.map_repo_keep = repo.keep;
  if (!gs::web_files_config(c, cfg.web, error)) return false;
  cfg.locked = locked != 0;
  if (const auto it = c.rules.find("lrcon_password"); it != c.rules.end())
    cfg.lrcon.password = it->second;
  cfg.lan_rate = lan_rate != 0;
  cfg.max_spectators = c.max_spectators;
  cfg.antilag = antilag;
  cfg.safe_strafe = safe_strafe;
  cfg.voice = voice != 0;
  cfg.allow_download = all != 0;
  cfg.allow_skins = skins != 0;
  cfg.allow_models = models != 0;
  cfg.allow_sounds = sounds != 0;
  cfg.allow_maps = maps != 0;
  cfg.allow_other = other != 0;
  return true;
}

namespace {

// One of the server info's own pairs set, or added: "" takes it out of what clients are told.
void info_pair(ServerConfig& cfg, const char* key, const std::string& value) {
  for (auto& [k, v] : cfg.info)
    if (k == key) {
      v = value;
      return;
    }
  if (!value.empty()) cfg.info.emplace_back(key, value);
}

}  // namespace

bool server_settings(const gs::ServerConfig& c, ServerConfig& cfg, std::string& error) {
  const auto rule = [&c](const char* name) {
    const auto it = c.rules.find(name);
    return it == c.rules.end() ? std::string() : it->second;
  };
  cfg.hostname = c.hostname;
  info_pair(cfg, "countrycode", c.country);
  info_pair(cfg, "city", c.city);
  info_pair(cfg, "coords", c.coords);
  info_pair(cfg, "hostport", c.public_addr);
  info_pair(cfg, "motd", ge::classic::protocol::info_words(c.motd));  // shown as a level loads
  info_pair(cfg, "*admin", c.admin);
  info_pair(cfg, "watervis", rule("sv_watervis") == "1" ? "1" : "");
  // A client predicts its own move, so it is told when the server holds its strafes apart.
  const std::string strafe = rule("sv_safestrafe");
  info_pair(cfg, "sv_safestrafe", strafe != "0" ? strafe : "");
  cfg.cheats = rule("cheats") == "1" || c.cheats != 0;  // its own name, or the console's
  cfg.high_chars = rule("sv_highchars") != "0";
  cfg.map_check = rule("sv_mapcheck") != "0";
  if (const std::string z = rule("sv_zombietime"); !z.empty())
    cfg.zombie_s = std::max(0.0, std::atof(z.c_str()));
  cfg.password = c.password;
  cfg.spectator_password = c.spectator_password;
  cfg.rcon_password = c.rcon_password;
  cfg.timeout_s = c.timeout_s;
  cfg.flood_msg = c.floodprot_msg;
  return gs::parse_flood_rule(c.floodprot, cfg.flood, error) && endpoint_settings(c, cfg, error);
}

}  // namespace shooters_edge::net
