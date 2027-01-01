// Quake II's dedicated server game, its settings and its table (q2_game.hpp): the rules'
// cvars a cfg, `+set` or the console may set, the engine's bounds beside them, the counts the
// server reads, and the table of calls the server core is given.
//
// ge:summary Quake II's dedicated server game: the rules' settings, sv_public and the counts
// ge:keywords q2-dedicated-server servergame sv_maxrate sv_minrate sv_public sv_download dmflags
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "replay/metadata.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/games/q2/client/q2_metadata.hpp"
#include "shooters_edge/games/q2/net/q2_game_internal.hpp"
#include "shooters_edge/games/q2/server/q2_stats.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/server/report_metadata.hpp"

namespace shooters_edge::net {

using namespace detail::q2_game;

namespace detail::q2_game {

// The rules' settings a server's cfg, `+set` or the console may set (the rules' own cvars).
constexpr gs::GameRule kRules[] = {
    {"dmflags", "Deathmatch's rule bits.", nullptr,
     "0: none (the default); N: the sum of the bits, such as 8192 for infinite ammunition"},
    {"fraglimit", "The frags that end the level.", nullptr,
     "0: no limit (the default); 1..N: that many frags"},
    {"timelimit", "The minutes that end the level.", nullptr,
     "0: no limit (the default); 1..N: that many minutes"},
    {"sv_gravity", "The pull down on players, in units a second a second.", nullptr,
     "N: that pull (800 the default)", false},
    {"sv_download", "Whether a client that lacks a file is offered it.", nullptr,
     "0: no file is offered; 1: files are offered (the default)", false},
    {"sv_download_players", "Whether files in players/ (skins and figures) are offered.", nullptr,
     "0: not offered; 1: offered (the default)", false},
    {"sv_download_models", "Whether files in models/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)", false},
    {"sv_download_sounds", "Whether files in sound/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)", false},
    {"sv_download_maps", "Whether files in maps/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)", false},
    {"sv_download_textures", "Whether files in textures/ and env/ (the skies) are offered.",
     nullptr, "0: not offered; 1: offered (the default)", false},
    {"sv_download_pics", "Whether files in pics/ are offered.", nullptr,
     "0: not offered; 1: offered (the default)", false},
    {"sv_download_others", "Whether files in any other folder are offered.", "0",
     "0: not offered (the default); 1: offered", false},
    {"sv_download_maxsize", "The largest file offered, in bytes.", "8388608",
     "N: that many bytes (8388608 the default); 0: the most, 128 MiB and 4 KiB", false},
    {"sv_download_server", "A web address clients may fetch the server's files from instead.",
     nullptr, "empty: none (the default); a URL ending in /", false},
    {"sv_speedcheck", "Whether a player whose moves add up to more time than passed is held back.",
     nullptr, "0: not checked; 1: a move past his time budget is not run (the default)"},
    {"sv_fps",
     "The rules' frames a second, from the next map: the doors and lifts, the shots and what "
     "falls step this often; monsters, items and the players' hands keep ten.",
     nullptr,
     "10: the classic beat (the default); 20, 30, 40, 50 or 60: that many (another number is "
     "taken down to its ten, 10 to 60)"},
    {"sv_zombietime",
     "The seconds a dropped player's slot stays held, resending the goodbye, before it is free.",
     nullptr, "0..60: that many seconds after the player's last packet (2 the default)"},
    {"sv_ghosttime",
     "The seconds a slot taken by a connect may wait for the player's first packet before it is "
     "free again.",
     nullptr, "0: it waits for sv_timeout; 1..60: that many seconds (6 the default)"},
    {"sv_nodelta",
     "Whether a player's game may keep asking for whole frames, which cost the most bytes.",
     nullptr,
     "1: whenever it asks (the default); 0: a player who asks for more than 64 is dropped"},
    {"sv_pingmethod", "How the ping shown in the scores and the status is worked out.", nullptr,
     "0: none shown; 1: the average of the last 16 round trips; 2: the least of them (the "
     "default)"},
    {"sv_maxents",
     "The most entities one frame sends a player; the rest wait for a frame with room.", nullptr,
     "0: as many as the packet holds (the default); 1..1024: at most that many"},
    {"sv_entpriority", "Which entities a frame keeps when sv_maxents is reached.", nullptr,
     "0: the lowest numbers (the default); 1: players, doors and lifts and anything alive first, "
     "pieces and effects last, the nearest first"},
    {"sv_novis", "Whether every player is sent every entity, behind walls too.", nullptr,
     "0: only what the player may see or hear (the default); 1: everything"},
    {"sv_vispatch",
     "Whether four stock maps' visibility is mended, so players at a few spots are not hidden "
     "from those who can see them.",
     nullptr, "1: mended (the default); 0: as the maps were made"},
    {"sv_entpath",
     "A folder of entity files that replace a map's own: <map>@<crc>.ent for one build of the "
     "map, else <map>.ent.",
     nullptr, "\"\": none (the default); TEXT: the folder, in the game's files"},
    {"sv_dropquad",
     "Whether a dead player leaves the Quad Damage they held, with the time it had left.", nullptr,
     "0: it is lost unless dmflags has 16384 (the default); 1: left for whoever takes it"},
    {"sv_droppent",
     "Whether a dead player leaves the Invulnerability they held, with the time it had left.",
     nullptr, "0: it is lost (the default); 1: left for whoever takes it first"},
    {"sv_dropsuit",
     "Whether a dead player leaves the Environment Suit they held, with the time it had left.",
     nullptr, "0: it is lost (the default); 1: left for whoever takes it first"},
    {"sv_dropbreather",
     "Whether a dead player leaves the Rebreather they held, with the time it had left.", nullptr,
     "0: it is lost (the default); 1: left for whoever takes it first"},
    {"sv_dropsilencer",
     "Whether a dead player leaves the Silencer they held, with the shots it had left.", nullptr,
     "0: it is lost (the default); 1: left for whoever takes it first"},
    {"sv_landjump", "Whether a player may jump again at once after landing from a fast fall.",
     nullptr,
     "0: a landing faster than 200 units a second holds the next jump for 144 or 200 ms; 1: no "
     "hold for players whose game predicts it (the default); 2: no hold for anyone"},
    {"sv_waterjump", "Whether jump held under water lifts a swimmer at a fixed speed.", nullptr,
     "0: the fixed lift (100 in water, 80 in slime, 50 in lava); 1: only the swim's own up move "
     "for players whose game predicts it (the default); 2: the same for anyone"},
    {"sv_public", "Whether the server announces itself to the classic masters setmaster names.",
     nullptr,
     "0: it does not until setmaster is used (the default); 1: from the map's start; read when "
     "a map starts"},
    {"sv_protocol", kProtocolHelp, "hybrid", kProtocolValues},
    {"sv_banmode", "How the ban list made by addip is read.", nullptr,
     "0: only the addresses on it may join; 1: the addresses on it are refused (the default)"},
    {"sv_antilag", "Whether a shot sees the others where the shooter saw them.", nullptr,
     "0: off (the default); 1: bullets, pellets and slugs; 2: the same"},
    {"sv_antilag_projectiles",
     "Whether, with sv_antilag 2, a player's rockets, grenades and bolts meet the others where he "
     "saw them.",
     nullptr, "0: off (the default); 1: on"},
    {"sv_teaminfo",
     "Whether each player is told where his teammates are, with their health, armour and weapons "
     "(the team overlay). Spectators, TV and recordings are told of every player either way.",
     nullptr, "0: off (the default); 1: on"},
    {"sv_antilag_interp", "Whether a shot sees the others one frame further back, as drawn.",
     nullptr, "0: off (the default); 1: a frame (1 / sv_fps) further back"},
    {"sv_antilag_cover",
     "Whether a player who has reached cover from the shooter since he saw him is safe from the "
     "shot.",
     nullptr, "0: he is hit where he was seen (the default); 1: he is safe"},
    {"sv_antilag_max", "How far back a shot may see the others, in milliseconds.", nullptr,
     "0: as far as the history goes; 1..1000: that many (250 the default)"},
    {"sv_partialnames",
     "Whether the operator's kick, kickban, dumpuser, stuff and stuffcvar also find a player by "
     "his name in any case or a unique part of it.",
     nullptr, "0: a slot number or the exact name (the default); 1: a part of a name too", false},
    {"sv_packetdup", "The most extra copies of each frame a player may ask for with packetdup.",
     nullptr, "0: none (the default); 1..8: that many", false},
    {"sv_forcereconnect",
     "An address every newcomer is first sent to and must come back from, with a setting it must "
     "bring back; from the next map.",
     nullptr, "empty: none (the default); an address: clients reconnect to it first", false},
    {"sv_maxmsglen",
     "The largest packet a player whose game speaks the newer protocols may ask for, in bytes.",
     nullptr, "0: what the player asks; 512..4086: at most that many (1390 the default)", false},
    // The multiview recorder and its relay stream (q2_mvd_server.hpp).
    {"sv_mvd", "Whether the server keeps a multiview recorder, and serves it to relays.", nullptr,
     "0: none (the default); 1: recordings (mvdrecord); 2: relays over TCP too", false},
    {"sv_mvd_maxclients", "How many relays may watch over TCP at once.", nullptr,
     "1..256 (8 the default)", false},
    {"sv_mvd_bufsize", "How much a relay may fall behind before it is dropped, in 32 KiB.", nullptr,
     "1..4 (2 the default)", false},
    // The relay's password under the name every classic game's server shares (QuakeWorld's
    // relays too: games/q1/net/qw_endpoint_cfg.cpp); `sv_mvd_password` its spelling here.
    {"tv_password", "The password a relay must give.", nullptr,
     "\"\": none (the default); TEXT: that password", false, "tv_serverpassword tv_adminpassword"},
    {"sv_mvd_maxsize", "The size a multiview recording stops at, in kilobytes.", nullptr,
     "0: no limit (the default); 1..2000000", false},
    {"sv_mvd_maxtime", "The length a multiview recording stops at, in minutes.", nullptr,
     "0: no limit (the default); a count of minutes", false},
    {"sv_mvd_maxmaps", "The level changes a multiview recording stops at.", nullptr,
     "0: never; 1 the default (it stops at the first change)", false},
    {"sv_mvd_suspend_time",
     "The minutes with no player in the game after which the multiview stream pauses.", nullptr,
     "0: never; 5 the default", false},
    {"sv_mvd_disconnect_time",
     "The minutes with no recording and no relay after which the multiview recorder stops.",
     nullptr, "0: never; 15 the default", false},
    {"sv_cinematics",
     "Whether a movie an exit names before its map is shown, as a level of its own.", nullptr,
     "0: skipped when something follows it; 1: shown (the default)", false},
    {"sv_mvd_begincmd", "The commands the recorder's spectator runs as it enters a level.", nullptr,
     "wait 50; putaway; wait 10; help; the default", false},
    {"sv_mvd_scorecmd",
     "The commands the recorder's spectator runs when its scoreboard has been gone 9 seconds.",
     nullptr, "putaway; wait 10; help; the default; empty: none", false},
    {"sv_mvd_capture_flags", "Which players the multiview stream records, as bits.", nullptr,
     "1: only players with a connection; 2: not the unseen; 4: every seen one (5 the default)",
     false},
    {"sv_mvd_allow_stufftext",
     "Whether the recorder's spectator runs what the game sends it, or what relays send it.",
     nullptr, "-1: the relays' commands; 0: neither (the default); 1: the game's lines", false},
    {"sv_mvd_autorecord",
     "Whether the recorder's spectator is made at every level, so the game can record with it.",
     nullptr, "0: no (the default); 1: yes", false},
    // The relay (q2_mvd_relay.hpp): another server's stream watched, or a recording played.
    {"tv_timeout", "The seconds a relay waits on a silent game server before it drops it.", nullptr,
     "90 the default", false, "tv_streamtimeout"},
    {"tv_suspendtime",
     "The minutes with no viewer doing anything after which a relay stops its streams.", nullptr,
     "0: never; 5 the default", false, "tv_maxstreams"},
    {"tv_waitdelay", "The seconds of the match a relay holds before it plays a channel.", nullptr,
     "0: none; N: that many seconds (20 the default)", false, "tv_waitmap tv_waitpercent"},
    {"tv_waitpercent", "How full a relay's buffer may get before it plays a channel anyway.",
     nullptr, "1..100: that percent full (50 the default)", false, "tv_buffersize tv_waitdelay"},
    {"tv_buffersize", "The size of a relay's buffer for each channel, in 32 KiB.", nullptr,
     "N: that many 32 KiB blocks (8 the default)", false, "tv_waitpercent"},
    {"tv_username", "The name a relay gives the game server.", nullptr,
     "TEXT: that name (unnamed the default)", false, "tv_serverpassword"},
    {"tv_serverpassword", "The password a relay gives the game server.", nullptr,
     "\"\": none (the default); TEXT: that password", false, "tv_password tv_username"},
    {"tv_snapshots", "The seconds between the snapshots a played recording seeks back to.", nullptr,
     "0: none; 10 the default", false, "tv_buffersize"},
    {"tv_adminpassword", "The password a relay's viewer becomes its admin with.", nullptr,
     "empty: nobody (the default)", false, "tv_password"},
    {"tv_statsscore", "What a relay's viewer sees as the frags on the status bar.", nullptr,
     "0: nothing (the default); 1: the channel's number; 2: the followed player's frags", false},
    {"tv_partfilter", "Whose comings and goings a relay's channel is told of.", nullptr,
     "0: everyone's (the default); below 0: nobody's; N: who talked within N s", false, "tv_chat"},
    {"tv_waitmap", "The map of a relay's Waiting Room.", nullptr,
     "TEXT: that map's name (q2dm1 the default)", false, "tv_waitdelay"},
    {"tv_chaseprefix", "Where a relay's chase line is drawn, as a layout's position.", nullptr,
     "xv 0 yb -64 the default", false},
    {"sys_allow_unsafe_savegames",
     "Lets a game library that cannot be saved safely be saved and loaded anyway; set at start.",
     "0", "0: such a game is never saved (the default); 1: it is", false, "save load"},
};

// The rules a server may set: the engine's rate bounds, per-address limit and newcomer's ping
// (server/rate.hpp, admission.hpp, join_ping.hpp), then Quake II's own.
std::span<const gs::GameRule> all_rules() {
  static const std::vector<gs::GameRule> rules = [] {
    std::vector<gs::GameRule> out;  // row by row: GCC's release build misreads a range insert
    for (std::span<const gs::GameRule> t :
         {std::span<const gs::GameRule>(gs::kRateRules),
          std::span<const gs::GameRule>(gs::kDownloadRateRules),
          std::span<const gs::GameRule>(gs::kAdmitRules),
          std::span<const gs::GameRule>(gs::kJoinPingRules),
          std::span<const gs::GameRule>(gs::kIdleRules),
          std::span<const gs::GameRule>(gs::kTalkRules),
          std::span<const gs::GameRule>(ge::classic::kMatchLogRules),
          std::span<const gs::GameRule>(gs::kSkewRules),
          std::span<const gs::GameRule>(gs::kNameRules),
          std::span<const gs::GameRule>(gs::kLimitRules),
          std::span<const gs::GameRule>(gs::kStatusRules),
          std::span<const gs::GameRule>(gs::kLrconRules),
          std::span<const gs::GameRule>(gs::kWebFilesRules), std::span<const gs::GameRule>(kRules),
          std::span<const gs::GameRule>(kMapRepoRules),
          std::span<const gs::GameRule>(cl::kHotRules), cl::remix_rules()})
      for (const gs::GameRule& r : t) out.push_back(r);
    return out;
  }();
  return rules;
}

// A whole-number rule of the endpoint's (unset: `out` kept); false with `error` when not one.
bool endpoint_number(const gs::ServerConfig& c, const char* name, int most, int& out,
                     std::string& error) {
  const auto r = c.rules.find(name);
  if (r == c.rules.end() || r->second.empty()) return true;
  char* end = nullptr;
  const long v = std::strtol(r->second.c_str(), &end, 10);
  if (end == r->second.c_str() || *end != '\0' || v < 0 || v > most) {
    error = std::string(name) + " \"" + r->second + "\" is not a number from 0 to " +
            std::to_string(most) + " (--explain=" + name + " shows where it was set)";
    return false;
  }
  out = static_cast<int>(v);
  return true;
}

// Quake II's own names for the download settings, as its configs and admins write them.
// `sv_modern` (engine/server's GameMeta): what a modern Quake II server is. Every shot and every
// rocket, grenade and bolt meet the others where the shooter saw them, one frame further back as
// the client drew them. The game's feel is never part of it: only how the network judges it. A
// setting any layer names wins over it.
constexpr gs::GameMeta kMetas[] = {
    {"sv_modern", "0", "",
     "Whether the server plays as a modern one: every shot judged where its shooter saw the "
     "others.",
     "0: as each setting says (the default); 1: sv_antilag 2, sv_antilag_projectiles 1 and "
     "sv_antilag_interp 1"},
    {"sv_modern", "1", "sv_antilag 2; sv_antilag_projectiles 1; sv_antilag_interp 1"},
};

constexpr gs::SettingName kSettingNames[] = {
    {"hostname", "sv_hostname"},
    {"maxclients", "sv_maxclients"},
    {"password", "sv_password"},
    {"timeout", "sv_timeout"},
    {"cheats", "sv_cheats"},
    {"allow_download", "sv_download"},
    {"allow_download_players", "sv_download_players"},
    {"allow_download_models", "sv_download_models"},
    {"allow_download_sounds", "sv_download_sounds"},
    {"allow_download_maps", "sv_download_maps"},
    {"allow_download_textures", "sv_download_textures"},
    {"allow_download_pics", "sv_download_pics"},
    {"allow_download_others", "sv_download_others"},
    {"filterban", "sv_banmode"},
    {"public", "sv_public"},
    {"map_override_path", "sv_entpath"},
    {"map_visibility_patch", "sv_vispatch"},
    {"maxspectators", "sv_maxspectators"},
    {"spectator_password", "sv_spectatorpassword"},
    {"sv_allow_nodelta", "sv_nodelta"},
    {"sv_auth_limit", "sv_passwordrate"},
    {"sv_calcpings_method", "sv_pingmethod"},
    {"sv_changemapcmd", "sv_mapcmd"},
    {"sv_enforcetime", "sv_speedcheck"},
    {"sv_ghostime", "sv_ghosttime"},
    {"sv_idlekick", "sv_idlekick_time", -1,
     true},  // the idle drop here, not the lobby's unready kick
    {"sv_lan_force_rate", "sv_lanrate"},
    {"sv_max_packet_entities", "sv_maxents"},
    {"sv_max_rate", "sv_maxrate"},
    {"sv_min_rate", "sv_minrate"},
    {"sv_mvd_password", "tv_password"},
    {"sv_namechange_limit", "sv_namelimit"},
    {"sv_prioritize_entities", "sv_entpriority"},
    {"sv_rcon_limit", "sv_rconrate"},
    {"sv_redirect_address", "sv_redirect"},
    {"sv_reserved_password", "sv_vippassword"},
    {"sv_reserved_slots", "sv_vipslots"},
    {"sv_show_name_changes", "sv_shownames"},
    {"sv_status_limit", "sv_statusrate"},
    {"sv_status_show", "sv_status"},
    {"sv_strafejump_hack", "sv_landjump"},
    {"sv_timescale_kick", "sv_speedcheck_kick"},
    {"sv_timescale_time", "sv_speedcheck_window"},
    {"sv_timescale_warn", "sv_speedcheck_warn"},
    {"sv_waterjump_hack", "sv_waterjump"},
    {"zombietime", "sv_zombietime"},
    // the downloads' family under sv_download, the recorder sv_mvd, the relay's settings tv_
    {"sv_downloadserver", "sv_download_server"},
    {"sv_max_download_size", "sv_download_maxsize"},
    {"sv_mvd_enable", "sv_mvd"},
    {"qtv_password", "tv_password"},
    {"mvd_admin_password", "tv_adminpassword"},
    {"mvd_buffer_size", "tv_buffersize"},
    {"mvd_chase_prefix", "tv_chaseprefix"},
    {"mvd_default_map", "tv_waitmap"},
    {"mvd_part_filter", "tv_partfilter"},
    {"mvd_password", "tv_serverpassword"},
    {"mvd_snaps", "tv_snapshots"},
    {"mvd_stats_score", "tv_statsscore"},
    {"mvd_suspend_time", "tv_suspendtime"},
    {"mvd_timeout", "tv_timeout"},
    {"mvd_username", "tv_username"},
    {"mvd_wait_delay", "tv_waitdelay"},
    {"mvd_wait_percent", "tv_waitpercent"},
    {"sv_enhanced_setplayer", "sv_partialnames"},
    {"sv_packetdup_hack", "sv_packetdup"},
    {"sv_force_reconnect", "sv_forcereconnect"},
    {"net_maxmsglen", "sv_maxmsglen"},
    {"sys_history", "con_history"},
    {"com_completion_mode", "con_completion_mode"},
    {"com_completion_treshold", "con_completion_threshold"},
    {"logfile", "con_logfile"},
    {"logfile_name", "con_logfile_name"},
    {"net_log_enable", "net_log"},
};

// A download switch from the rules (`sv_download...`): "0" off, anything else (or unset) on.
bool switch_on(const gs::ServerConfig& c, const char* name) {
  const auto r = c.rules.find(name);
  return r == c.rules.end() || r->second.empty() || r->second != "0";
}

// The first of `sv_mod`'s comma-separated folders ("" none): Quake II's mod folder.
std::string first_mod(const std::string& mods) {
  std::string m = mods.substr(0, mods.find(','));
  while (!m.empty() && m.back() == ' ') m.pop_back();
  while (!m.empty() && m.front() == ' ') m.erase(0, 1);
  return m;
}

// The players' slots: a deathmatch server (the one a dedicated server starts) of one slot or
// fewer is given 8, as Quake II's server does.
int players(const gs::ServerConfig& c) { return c.maxclients <= 1 ? 8 : c.maxclients; }

// The rules' slots: the players' and the spectators' own (q2_net_server.hpp).
int slots(const gs::ServerConfig& c) {
  return std::min(sh::kMaxClients, players(c) + std::max(0, c.max_spectators));
}

}  // namespace detail::q2_game

namespace detail::q2_game {

// The weapons a command names (`PlayerCommand::weapon`, `fired`: 1 the first), in SqWeapon's order.
constexpr const char* kQ2CommandWeapons =
    "blaster shotgun super_shotgun machinegun chaingun grenade_launcher rocket_launcher "
    "hyperblaster railgun bfg hand_grenade ion_ripper phalanx trap chainfist etf_rifle "
    "prox_launcher plasma_beam disruptor tesla q1_axe q1_shotgun q1_super_shotgun q1_nailgun "
    "q1_super_nailgun q1_grenade_launcher q1_rocket_launcher q1_lightning q3_gauntlet "
    "q3_machinegun q3_shotgun q3_grenade_launcher q3_rocket_launcher q3_lightning q3_railgun "
    "q3_plasma q3_bfg";

}  // namespace detail::q2_game

namespace detail::q2_game {

namespace {

void demo_game(const void* game, ge::replay::metadata::Demo& demo) {
  const std::string& folder = static_cast<const Game*>(game)->folder;
  demo.game = client::kQ2RecordedGame;
  if (!folder.empty() && folder != "baseq2") demo.mod.emplace().id = folder;
}

}  // namespace

const gs::ServerGame& make() {
  static gs::ServerGame g = [] {
    gs::ServerGame s;
    s.binary = "sesv";
    s.title = "Shooter's Edge on Quake II's protocol";
    s.version_text = kProgramVersion;
    // The game's own id on the hub's masters, as a Quake server's: a hub lists both (sv_master).
    s.protocol = ge::net::protocol_id("shooters_edge", 1);
    s.default_port = kPortQ2;
    s.max_clients = 32;
    s.default_map = "q2dm1";
    s.base_dir = "baseq2";
    s.data_folder = shared_data;
    s.shared_game = "q2";
    s.rules = all_rules().data();
    s.rule_count = static_cast<int>(all_rules().size());
    s.names = kSettingNames;
    s.name_count = static_cast<int>(std::size(kSettingNames));
    s.metas = kMetas;
    s.meta_count = static_cast<int>(std::size(kMetas));
    // Then what the rules bind for themselves (sv_airaccelerate), read with the rest in place.
    static const std::vector<gs::GameRule> rules = [&s] {
      std::vector<gs::GameRule> all(all_rules().begin(), all_rules().end());
      for (const gs::GameRule& r : rules_own_settings("q2", s)) all.push_back(r);
      return all;
    }();
    s.rules = rules.data();
    s.rule_count = static_cast<int>(rules.size());
    s.create = create;
    s.destroy = destroy;
    s.frame_seconds = frame_seconds;
    s.frame = frame;
    s.seated = seated;
    s.people = people;
    s.rest = rest;
    s.game_speed = true;  // the core's `timescale` and `fixedtime` pace the frames
    s.hash = hash;
    s.fill_status = fill_status;
    s.rule_now = rule_now;
    s.configured = configured;
    s.recorded_game = [](const void*) { return std::string(client::kQ2RecordedGame); };
    s.plays_recording_of = [](std::string_view word) { return word == client::kQ2RecordedGame; };
    s.serve = serve;
    s.net_frame = net_frame;
    s.native_node = [](void* game) -> ge::net::Node* {  // listed at sv_rendezvous by the core
      const Game& gm = *static_cast<const Game*>(game);
      return gm.net && gm.net->tunnel ? gm.net->tunnel->node.get() : nullptr;
    };
    s.listing = shooters_edge::net::listing_protocol("q2");
    s.reopened = reopened;
    s.tv_frame = tv_frame;
    s.tv_keyframe = tv_keyframe;
    s.tv_commands = tv_commands;
    s.command_weapons = kQ2CommandWeapons;
    s.command_buttons = "attack use bit2 bit3 bit4 bit5 bit6 any";
    s.command_move = "units a second: forward, right, up (up jumps, down crouches)";
    s.player_view = player_view;
    s.demo_pov = [](void* game, bool on, const std::string& folder, std::string&) {
      Game& gm = *static_cast<Game*>(game);
      if (gm.net) q2_pov_set(*gm.net, on, folder);  // sv_demo_pov, the core's
      return true;
    };
    s.recording_done = [](void* game, std::string& path) {  // the game's own recordings, packed
      Game& gm = *static_cast<Game*>(game);
      return gm.net && (shooters_edge::client::demo_done_take(gm.net->mvd.done, path) ||
                        q2_pov_take(*gm.net, path));
    };
    s.phase = phase;
    s.recorded = [](void*, const gs::ServerConfig& c, const std::string& path) {
      return cl::hot_recorded(c, "baseq2", path);  // sv_hotspots
    };
    s.match_report = [](void* game, ge::net::MatchReport& out) {
      return q2_match_report(static_cast<Game*>(game)->match, out);
    };
    s.plain_name = [](std::string_view raw) { return ge::classic::plain_text(raw); };
    s.demo_game = demo_game;
    s.demo_match = [](const void* game, const ge::net::MatchReport& r,
                      ge::replay::metadata::Demo& demo, ge::replay::metadata::Match& match) {
      demo_game(game, demo);
      sv::ReportNames names;
      names.weapons = {"blaster", "sg", "ssg", "mg",  "cg",      "gl",
                       "rl",      "hb", "rg",  "bfg", "grenades"};
      // The power armour's column is the shield and the screen together: neither can be told.
      names.items = {"armor_jacket", "armor_combat",    "armor_body", "health_100",
                     "quad",         "invulnerability", nullptr};
      names.raw_damage = true;
      sv::add_report_stats(sv::q2_stats_game(), names, r, match);
    };
    s.console_lines = console_lines;
    s.console = console_line;
    s.words = kQ2ServerWords;
    s.word_count = static_cast<int>(std::size(kQ2ServerWords));
    s.drop_error = drop_error;
    s.crash = crash;
    s.quit = quit;
    s.sockets = sockets;
    s.maps = maps;
    s.sheet = [](const void* game, int, gs::SettingsSheet& out) {
      q2_votes_sheet(static_cast<const Game*>(game)->votes, out);
    };
    q2_watch_hooks(s);
    return s;
  }();
  return g;
}

}  // namespace detail::q2_game

}  // namespace shooters_edge::net
