// THE SERVER CORE: one multiplayer game's server, the same for every game on the engine and for
// both ways to run it (docs/servers.md). A game plugs its rules in through `ServerGame`, a table of
// functions; `Server` runs them on a fixed frame and, when it has a socket, owns the network round
// them: the node on the game's port, the session host (seats, chat, kick), and the hosting
// (net/hosting.hpp: the LAN's answers and pings, by the server's name).
//
// - A DEDICATED server is a `Server` stepped by `server_main` (main.hpp), the game's own
//   `<game>_server` binary (`ge_add_server`, cmake/Server.cmake).
// - A game with its own protocol (`ServerGame::serve`) gets the port itself and answers its own
//   clients on it; the frame clock and the settings are still the core's.
// - A LISTEN server is the same `Server` stepped by the game's client loop between its frames.
// Nothing in a game branches on which one it is in.
//
// THE FRAME (`server_frame`): the game's frame, then the network at the frame's time: the node's
// datagrams in, the session host, the hosting, the node's datagrams out. The clock is the frame
// count times the game's frame length, never a wall clock, so a server over the simulated network
// replays to the bit (the `server-core` lab); a dedicated server only waits between frames.
//
// THE SETTINGS are `ServerConfig`, every field a cvar on the server's tier (`add_server_cvars`):
// `sv_hostname`, `sv_description`, `net_ip`, `net_port` (and `net_ip6` with `net_ipv6` 2:
// an IPv6 socket on the same port beside the IPv4 one), `sv_maxclients`, `sv_map`,
// `sv_lobby` (the engine's lobby, match.hpp, before every match) and its timers `sv_countdown`
// and `sv_intermission`, `sv_seed`, `sv_password`,
// `sv_visibility`; and those kept for what reads them as it lands:
// `sv_motd`, `sv_admin`, `sv_maprotation`, `sv_mapcmd` (a console line run after each map loads,
// `server_map_loaded`), `sv_maxspectators`, `sv_spectatorpassword`,
// `sv_rendezvous`, `sv_master` (the masters a server beats to, docs/hub.md), `sv_mod` (read-only:
// the mods the server was started with), `rcon_password` (the remote console's password; empty, a
// game offers none). The guards a game's endpoint holds its clients to: `sv_timeout` (a client
// nothing was heard from for that long is dropped: a dead link, not an idle player, who still sends
// moves) and `sv_floodprot`, `sv_floodprot_msg` (the chat flood rule, guards.hpp). Players' votes
// on the settings for a map (vote.hpp): `sv_vote`, `sv_vote_time`, `sv_vote_wait`, `sv_vote_allow`,
// `sv_vote_deny`, read by the game that runs them (`vote_settings`); timeouts in its match
// (timeout.hpp): `sv_pauses`, `sv_pauses_length`, `sv_pauses_resume` (`timeout_settings`). A
// dedicated server reads them
// from the game directories' `server.cfg` in layers and its command line (config.hpp, main.hpp).
//
// ge:summary The server core: ServerGame's table, the frame, the node, session and hosting round it
// ge:keywords server dedicated-server listen-server server-core servergame server_frame
// ge:keywords server_open hostname description port listen-address maxclients bots seed
// ge:keywords recorded match-recording-hook demo_name_pov demo_name_multiview
// ge:keywords sv_hostname sv_description net_ip net_port sv_maxclients sv_map sv_seed
// ge:keywords sv_lobby sv_timeout sv_floodprot sv_floodprot_msg client-timeout sv_countdown
// ge:keywords sv_prewar sv_idlekick sv_teamsize_min sv_lockjoin sv_homemap sv_timelimit_max
// ge:keywords sv_intermission intermission sv_vote sv_vote_time sv_vote_wait sv_vote_allow
// ge:keywords sv_vote_deny vote_settings sv_pauses sv_pauses_length sv_pauses_resume
// ge:keywords sv_password sv_visibility sv_motd sv_admin sv_maprotation sv_maxspectators
// ge:keywords sv_spectatorpassword sv_rendezvous sv_mod lan-advert multiplayer hosting
// ge:keywords sv_mapcmd map-command server_map_loaded server_map current-map
// ge:keywords rcon_password remote-console sv_login sv_accountmaster sv_accountport
// ge:skill net
// ge:test tests/server_core_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "account/join_service.hpp"
#include "console/cvar.hpp"
#include "loop/game_speed_value.hpp"
#include "net/hosting.hpp"
#include "net/master.hpp"
#include "net/node.hpp"
#include "net/report.hpp"
#include "net/session.hpp"
#include "net/transport.hpp"
#include "replay/commands.hpp"
#include "replay/demo_name_defaults.hpp"
#include "server/login.hpp"
#include "server/match.hpp"
#include "server/sheet.hpp"
#include "server/timeout.hpp"
#include "server/vote.hpp"

namespace ge::replay::metadata {
struct Demo;
struct Match;
}  // namespace ge::replay::metadata

namespace ge::server {

constexpr int kMaxClients = 32;

struct Features;  // feature.hpp

// Everything a server is started with. The first block are cvars (`add_server_cvars`); the second
// only how a dedicated process runs (main.hpp's flags).
struct ServerConfig {  // NOLINT(clang-analyzer-optin.performance.Padding): one, by name
  std::string hostname = "server";  // sv_hostname: the name in the browser and the lobby
  std::string description;          // sv_description: a line under the name
  std::string ip;                   // net_ip: the address to listen on (empty: every interface)
  int32_t port = 0;                 // net_port: the game's port (0: the game's default)
  std::string ip6;                  // net_ip6: the IPv6 address to listen on (empty: every one)
  int32_t ipv6 = 1;                 // net_ipv6: 2 opens an IPv6 socket too
  int32_t maxclients = 8;           // sv_maxclients: 1..32
  std::string map;                  // sv_map (empty: the game's default)
  // The slots the game's own bots fill at the start: no cvar or flag sets it (a player's bots join
  // as clients from the game's bot program); labs and tests set it in code.
  int32_t bots = 0;
  int32_t lobby = 0;        // sv_lobby: 1 warms up every map until the lobby's match
  uint32_t seed = 1;        // sv_seed: the run's seed
  int32_t autorecord = 0;   // sv_autorecord: 1 records every match (autorecord.hpp)
  int32_t demo_pov = 0;     // sv_demo_pov: 1 keeps each player's own recording (pov_record.hpp)
  int32_t demo_inputs = 1;  // sv_demo_inputs: recordings keep the players' input
  // Where the server's recordings go and how much they may take (demo_folder.hpp).
  std::string demo_dir = "demos";  // sv_demo_dir: the folder in the game's folder
  std::string demo_prefix;         // sv_demo_prefix: put in front of every recording's name
  std::string demo_suffix;         // sv_demo_suffix: put after it, before the extension
  // The recordings' names from a template of {words} (replay/demo_name.hpp): one player's view, and
  // every player's (each match's under sv_autorecord).
  std::string demo_name_pov{replay::kDemoNamePov};              // demo_name_pov
  std::string demo_name_multiview{replay::kDemoNameMultiview};  // demo_name_multiview
  // `timescale`, `fixedtime` (loop/game_speed.hpp), for a game whose ServerGame::game_speed is set:
  // a dedicated server's frames waited for at the game's speed.
  loop::GameSpeed speed;
  int32_t cheats = 0;              // sv_cheats: 1 lets the game take its cheats
  int32_t demo_max_kib = 0;        // sv_demo_maxsize: a recording past it is ended (0: none)
  int32_t demo_max_dir_kib = 0;    // sv_demo_maxdirsize: the folder's most (0: no limit)
  int32_t demo_clear_old = 0;      // sv_demo_clearold: the oldest removed when the folder is full
  std::string demo_master;         // sv_demo_master: the hub each finished recording is sent to
  std::string password;            // sv_password: joining takes it (the advert says locked)
  std::string visibility = "lan";  // sv_visibility: lan, invite or listed (net/hosting.hpp)
  std::string motd;                // sv_motd: the message a player sees on joining
  std::string admin;               // sv_admin: how to reach the server's owner
  std::string country;             // sv_country: where the server is, a two-letter code ("se")
  std::string city;                // sv_city: its city, for browsers and the hub
  std::string coords;              // sv_coords: "latitude,longitude", for maps of servers
  std::string public_addr;         // sv_publicaddr: the "host:port" a browser should show
  std::string maprotation;         // sv_maprotation: the maps after the first, space-separated
  std::string mapcmd;              // sv_mapcmd: a console line run after each map loads
  int32_t con_history = 128;       // con_history: typed lines kept and saved (terminal.hpp)
  int32_t con_tab_mode = 1;        // con_completion_mode: how Tab lists matches (tab_list.hpp)
  int32_t con_tab_threshold = 50;  // con_completion_threshold: matches listed before asking
  int32_t con_logfile = 0;         // con_logfile: the console log (console_log.hpp) 0 off, 1, 2
  std::string con_logfile_name = "console";  // con_logfile_name: logs/<name>.log
  int32_t fs_autoexec = 1;                   // fs_autoexec: a mod switch runs the configs again
  int32_t fatal_errors = 0;  // sv_fatalerror: a game's recoverable error ends the process
  int32_t bots_rest = 1;     // sv_bots_rest: the match rests while only bots are on
  int32_t net_log = 0;       // net_log: the packet log (net/packet_log.hpp) 0 off, 1, 2
  std::string net_log_name = "network";  // net_log_name: logs/<name>.log
  int32_t max_spectators = 0;            // sv_maxspectators: spectators beside the players
  int32_t vote = 1;                // sv_vote: 1 lets players vote on settings for a map (vote.hpp)
  int32_t timeouts = 1;            // sv_pauses: each side's timeouts a map (timeout.hpp)
  std::string spectator_password;  // sv_spectatorpassword: watching takes it
  int32_t tv_port = 0;          // sv_tvport: the server's own TV's port (0: none; spectators.hpp)
  int32_t tv_max_viewers = 32;  // sv_tvmaxviewers: the TV's viewers at most (0: no cap)
  double tv_delay_s = 45;       // sv_tvdelay: what the TV's spectators see is this old, s
  std::string rcon_password;    // rcon_password: the remote console's (empty: none offered)
  std::string rendezvous;       // sv_rendezvous: the rendezvous to list with (M17r)
  // sv_master: the masters to beat to, space-separated; `shared` those of the servers folder every
  // program shares that ask to be announced to (net/shared_servers.hpp).
  std::string masters = "shared";
  // A game on its own protocol answers a hub's status asks on its port even with no master to
  // beat to (a hub named it by hand: engine/hub/config.hpp's `hub_servers`). Set by a host whose
  // socket outlives the server (the dedicated process, a window that closes its server first).
  bool answer_status = false;
  int32_t open_port = 0;         // sv_open_port: 1 asks the home router to forward the port
  std::string gateway;           // sv_gateway: the router to ask ("": the default route's)
  std::string mod;               // sv_mod: the mods' directories, lowest first (read-only)
  double timeout_s = 65;         // sv_timeout: a client silent this long is dropped
  double countdown_s = 5;        // sv_countdown: everyone ready to the match, s (sv_lobby)
  double intermission_s = 0;     // sv_intermission: a match's end to the next map, s
  int32_t prewar = 1;            // sv_prewar: who fires before the match (match.hpp)
  double idle_kick_s = 0;        // sv_idlekick: the unready's time once half are ready, s
  int32_t team_size_min = 0;     // sv_teamsize_min: the fewest seats a team starts with
  int32_t lock_join = 0;         // sv_lockjoin: who joins a match as a player (match.hpp)
  std::string homemap;           // sv_homemap: the map an empty server goes back to (homemap.hpp)
  double timelimit_max = 0;      // sv_timelimit_max: the longest time limit a vote sets, min
  double timeout_length_s = 60;  // sv_pauses_length: how long a timeout stops the game, s
  double timeout_resume_s = 5;   // sv_pauses_resume: a timeout's end back to play, s
  std::string floodprot = "10 1 1";  // sv_floodprot: "N S T" chat lines (guards.hpp)
  std::string floodprot_msg;         // sv_floodprot_msg: what a flooder is told ("": the silence)
  double vote_time_s = 30;           // sv_vote_time: how long a vote stays open, s
  double vote_wait_s = 30;           // sv_vote_wait: a failed vote's caller waits this long, s
  std::string vote_allow;            // sv_vote_allow: settings that may be voted on (empty: all)
  std::string vote_deny = kVoteDenyDefault;  // sv_vote_deny: settings that never may
  // The logins (login.hpp): sv_login, sv_login_time, sv_login_name, sv_login_welcome,
  // sv_accountmaster, sv_accountkey, sv_reservednames.
  LoginSettings login;
  std::string root = ".";  // where the game directories are (`--root`): maps, cfgs
  // Where what the server writes goes, when not beside the game (`--keep`; "": `root`).
  std::string keep;
  // The game's own rules (ServerGame::rules: `fraglimit`, `timelimit`) by name, as set; empty is
  // unset, the game's own default.
  std::map<std::string, std::string> rules;
  // `rules` as the running game last had them: what `create` read, then each one told since
  // (main.hpp's sync_created).
  std::map<std::string, std::string> rules_told;
  // The settings the config made with `set` that nothing registered (a mod's own, such as a
  // match mod's switches), by name, as set: handed to a game whose rules read their own.
  std::map<std::string, std::string> created;
  // The game's meta-cvars (ServerGame::metas: `sv_modern`) by name, as set: what they set is in
  // `rules` and the core's own fields already.
  std::map<std::string, std::string> metas;

  double seconds = 60;      // server time to run (0: until stopped); see server_configure
  double status_every = 5;  // a status line every this many seconds of server time (0: none)
  bool realtime = false;    // pace the frames to the wall clock
  bool offline = false;     // no socket: the game alone (a test, a lab, a run of bots)
  bool explain = false;     // print every server value with its source instead of running
  std::string log;          // write the run's input log here
  std::string record;       // record the match here (record.hpp: a replay stream, .ged)
  std::string replay;       // replay this input log instead of running
  // A file of console lines the server runs as they are added (`--commands`; spawn.hpp writes
  // one beside each server it starts): `mod arena` switches the mods. "" none.
  std::string commands;
  std::string manual;          // --manual: the reference manual's source written here, then quit
  std::string explain_prefix;  // only the cvars starting with this
  // A LISTEN server's content, prepared by the game's own client in its process (the program, the
  // map it already read, its player): the game's own type, read by its `create`; null for a
  // dedicated server, which makes everything from the settings above.
  void* host = nullptr;
  // The accounts a game's logins ask (login.hpp), made by the dedicated process (main.cpp) or a
  // lab: the server's own service when sv_accountmaster is empty, else the socket the master is
  // asked on; and the clock codes and tickets are read by (Unix microseconds). Null: no logins.
  account::Service* accounts = nullptr;
  net::Transport* account_link = nullptr;
  int64_t (*unix_us)() = nullptr;
  // The server's own key (its reports' and its ranked offers' signer, sv_ranked): set by the
  // dedicated process once a master elsewhere's key is known; null: no offers to a master
  // elsewhere.
  const net::SignKeys* account_signer = nullptr;
  // The native protocol's host key (server/accounts.hpp, account/join_service.hpp): what a game's
  // secure node opens its players' connect tokens with. Null: no accounts, so the game's native
  // link takes anyone; `ready` false: wait, the master has not answered yet.
  const account::JoinKey* join_key = nullptr;
  // The server-info keys an administrator added with `sets` (or `set <key> <value> s`), as
  // `\key\value` pairs, now: for a game that answers its own status queries. Set by the dedicated
  // process; null: none.
  std::function<std::string()> admin_info;
};

// What a replay found.
struct ServerReplay {
  int frames = 0;
  int first_diverged = -1;  // -1: every frame agrees
  uint64_t digest = 0;      // the last frame's hash
};

// A setting the game's own rules read (`fraglimit`, `timelimit`): a server cvar beside the core's,
// set like them (every server.cfg layer, `+set`, the console; `--explain` shows where), and handed
// to `create` in `ServerConfig::rules`. Its fallback is empty (unset leaves the game's own default)
// unless the rule names one: a setting of several words wants one, so that a synonym for one word
// (console/cvar.hpp) changes that word and keeps the others.
struct GameRule {
  const char* name;
  const char* help;                // what it does: one sentence (console/words.hpp)
  const char* fallback = nullptr;  // its default, when not empty
  const char* values = nullptr;    // what each value does (console/words.hpp)
  bool info = true;                // published in the server info a browser reads
  const char* related = nullptr;   // the related settings and words, split by spaces (null none)
};

// A GAME'S OWN NAME for one of the core's settings (`ServerGame::names`): the name its configs,
// its admins and its mods use, such as a classic game's `maxclients` for `sv_maxclients`. It is a
// synonym on the server's console (console/cvar.hpp): a server.cfg line, `+set`, rcon or a vote by
// either name sets the one setting. `part` >= 0 names one word of a setting that holds several
// (`sv_floodprot`'s "N S T"). `own`: the core has a setting of that name with another meaning
// (Quake II's `sv_idlekick` is the idle drop, the core's the lobby's unready kick); the core's
// is set aside while this game is the server's, and the name means the game's setting alone.
struct SettingName {
  const char* name;
  const char* setting;
  int part = -1;
  bool own = false;
};

// One level of a META-CVAR a game declares (`ServerGame::metas`; console/cvar.hpp § META-CVARS):
// `name` at `value` sets each of `sets`' "<setting> <value>" pairs (`;` between them) that nothing
// else set, and turning it off puts them back. Rows of one name make one meta, its help the first
// row's. A game names its own members, so `sv_modern 1` means "a modern server" in every game and
// each game says what that is for it (Shooter's Edge's QuakeWorld: every shot's line rewound).
struct GameMeta {
  const char* name;
  const char* value;
  const char* sets;
  const char* help = nullptr;    // what the meta does: one sentence
  const char* values = nullptr;  // what each value does
};

// A console word the GAME takes through `ServerGame::console` (its rules' `map`, its admin's
// `kick`), declared so the server's console registers it: Tab completes it, `cmdlist` and the
// reference manual list it, and running it hands the whole line to `console`. `also` is the game's
// other spelling of the same word (a synonym; null none). A word the core has already is the
// core's and is skipped. A word the game takes but does not declare still runs (the console's
// unknown-word hook); it is only missing from the lists. `related` names the settings and words a
// player reads next, separated by spaces (the help's Related line; null none).
// A game's own spelling of one of the CORE's console commands (`ServerGame::command_names`): typing
// `name` runs `command` (Quake III's `cvar_restart` is the core's `resetall`). A synonym in the
// game's layer, so the manual and Tab list it under the game; a name the console has already
// (another command, one of the game's words) stays as it is, and a `command` the core lacks is
// skipped. Settings' spellings are `SettingName`s; the game's own words are `GameWord`s.
struct CommandName {
  const char* name;
  const char* command;
};

struct GameWord {
  const char* name;
  const char* help;  // "<word> <args>: what it does", in a player's words
  const char* also = nullptr;
  const char* related = nullptr;
};

// What strangers say to a game's server, for a port that answers with no server running
// (scale_sleep.hpp): whole datagrams, as they go over the wire.
struct SleepAsk {
  std::string_view words;  // what is asked
  bool echo = false;       // a word of the asker's follows it and comes back in the answer
  bool any = false;        // whatever follows it, the answer is the same
};
struct SleepTalk {
  // What browsers and masters ask; the first that fits is answered, so `any` and `echo` go last.
  std::span<const SleepAsk> asks{};
  // What asks for the number a join must bring (none: the game has none). The first form is the
  // plainest, which the servers are asked with too.
  std::span<const SleepAsk> challenges{};
  std::string_view join{};  // how a join begins ("": only the engine's own protocol joins)
  // A player turned away: the datagram before and after the sentence he reads.
  std::string_view refuse_head{}, refuse_tail{};
  // A game with its own way with a join, because it is packed or the server has to know the number
  // his game was given: made readable (`pack` false; false when it is none of those) and, its
  // number now the server's, made what goes to the server. Null: a join goes as it came.
  bool (*recode)(bool pack, const std::string& in, std::string& out) = nullptr;
  uint32_t protocol = 0;  // the engine's own session protocol, when the servers speak it (0: not)
};

// One of the games a program serves when it starts servers as they are needed (`--scale`,
// scale_config.hpp): its id in scaling.cfg, its name for a person, the first of its ports
// and the words that make the program serve it ("+set fs_basegame q2"), split by spaces. None: the
// program serves its one game, under its base folder's name on its default port.
struct ScaleEntry {
  const char* id;
  const char* title;
  uint16_t port;
  const char* args;
  // How a port answers while no server of the game runs (scale_sleep.hpp). Null: it cannot, so
  // the empty server it shows always runs.
  const SleepTalk* sleep = nullptr;
  // The programs that stand beside its servers when scaling.cfg gives them ports: a name next to
  // this program's and its words, `{server}` the address they serve, `{port}` their own, `{web}`
  // a TV's page, `{public}` the port the players join, for a TV to name as what it shows, so a hub
  // puts its Watch on that server (a word whose braces come to nothing is left out). Null: none.
  const char* tv = nullptr;  // "setv --watch={server} --port={port} --web={web}"
  // A game whose TV reads its own port instead of a spectator's place: the server's words for
  // it, "+set sv_tvport {feed}", and {server} above is then that port.
  const char* tv_feed = nullptr;
  // A game whose servers can be read by TV RELAYS over TCP (a QuakeWorld QTV): the server's words
  // for it, `{port}` the TCP port, the same number as the one its players join.
  const char* stream = nullptr;   // "+set tv_streamport {port}"
  const char* forward = nullptr;  // "sefwd --server={server} --port={port}"
  const char* proxy = nullptr;    // "seproxy far --server={server} --port={port}"
};

// A game's server, as functions over its own state (`void*`, made by `create`). Called once a
// frame, so the indirection costs nothing that matters; nothing is registered at run time.
struct ServerGame {
  const char* binary = "server";  // the executable's name, at the head of every line it prints
  const char* title = "a game";   // the game's name, for the banner and `--help`
  const char* version_text = "";  // the build's version as words, printed by `version`
  uint32_t protocol = 0;          // the LAN advert's protocol (net/packet.hpp's protocol_id)
  uint16_t default_port = 27500;
  uint16_t discovery_port = 0;    // the game's fixed LAN discovery port (0: no LAN answers)
  int max_clients = kMaxClients;  // the most `sv_maxclients` may be (at most kMaxClients)
  // The core's `timescale` and `fixedtime` (loop/game_speed.hpp, cheats): a dedicated server waits
  // its frames at the game's speed. Off: the game has none, or names them itself.
  bool game_speed = false;
  const char* default_map = "";
  // The name in the browser and the lobby while nothing sets `sv_hostname` (null: "server").
  const char* default_hostname = nullptr;
  // How long a silent client keeps its slot while nothing sets `sv_timeout`, s.
  double default_timeout_s = ServerConfig{}.timeout_s;
  const char* base_dir = "base";  // the base game directory, whose server.cfg is read first
  // More names this game goes by in a file's `scope` (console/scope.hpp), a space between ("q2"):
  // its folder's name and the mods' are always its own.
  const char* scope_names = "";
  // The player's data folder, where the shared servers folder is (`shared` in sv_master). Null:
  // none.
  std::string (*data_folder)() = nullptr;
  const char* shared_game = "";     // the game its files call this one ("": every game's are read)
  const GameRule* rules = nullptr;  // the game's own rules, `rule_count` of them
  int rule_count = 0;
  const SettingName* names = nullptr;  // the game's names for the core's settings, `name_count`
  int name_count = 0;
  const GameWord* words = nullptr;  // the game's own console words (GameWord), `word_count`
  int word_count = 0;
  // The game's spellings of the core's commands (CommandName), `command_name_count` of them.
  const CommandName* command_names = nullptr;
  int command_name_count = 0;
  const GameMeta* metas = nullptr;  // the game's meta-cvars' levels (GameMeta), `meta_count`
  int meta_count = 0;
  int scale_count = 0;
  // The hub `--scale` runs beside them, a page of every server and recording: its program and its
  // words (ScaleEntry::tv), `{port}` its web port, `{servers}` every port served and its TVs',
  // `{cfg}` the hub.cfg beside scaling.cfg, and `{careful}` 0 when there is none: it then
  // sends none of the games' files, and a visitor uses his own (hub_download). Null: none.
  const char* scale_hub = nullptr;  // "sehub --http={port} --server={servers} --cfg={cfg} ..."
  // The TV that plays recordings with nobody on a server: `{port}`, `{web}`, and `{hub}` the hub's
  // address, whose recordings of every game it then offers ("": no hub). Null: none.
  const char* scale_demo_tv = nullptr;      // "setv --port={port} --web={web} --source=hub:{hub}"
  const ScaleEntry* scale_games = nullptr;  // the games `--scale` can serve, `scale_count`

  // The game on `config`'s map with its bots; null with `error` (what and the next action).
  void* (*create)(const ServerConfig& config, std::string& error) = nullptr;
  void (*destroy)(void* game) = nullptr;
  // One frame's length, s (fixed for a run).
  double (*frame_seconds)(const void* game) = nullptr;
  void (*frame)(void* game) = nullptr;
  // Players and bots in the game's slots (what the LAN advert counts beside the session's seats).
  int (*seated)(const void* game) = nullptr;
  // The people in the game (players and spectators, never a bot). Null: the core cannot tell, and
  // the match never rests for want of them.
  int (*people)(const void* game) = nullptr;
  // The bots among `people`: those that joined over the network as a person does and say what they
  // are. They neither start nor hold a server of `--scale`; nothing else leaves them out. Null:
  // none.
  int (*joined_bots)(const void* game) = nullptr;
  // ONLY BOTS LEFT (`sv_bots_rest`, `server_bots_alone`): told when the match starts and stops
  // resting. While it rests the core runs no `frame` of the game; a game of its own protocol keeps
  // its `net_frame` (it takes the next person's connection there) and stops its own match. May be
  // null.
  void (*rest)(void* game, bool resting) = nullptr;
  // EACH PLAYER'S OWN RECORDING (`sv_demo_pov`, pov_record.hpp): the game's writer turned on, its
  // files to go in `folder` (made), or off (each open file ended). False with `error` leaves it as
  // it was. Null: the game keeps no such recordings and the core has no `sv_demo_pov`.
  bool (*demo_pov)(void* game, bool on, const std::string& folder, std::string& error) = nullptr;
  // THE GAME SPEED IN FORCE (`timescale`, `fixedtime`, for a game with `game_speed` set): told once
  // right after `create` and again at the frame after either setting changes, so the game can say
  // it to its own clients (its server info) without holding a reference into the config. A host
  // other than the dedicated one (main.cpp) copies the settings into `Server::config.speed` each
  // frame for the change to be seen. Null: the game need not know.
  void (*speed)(void* game, const loop::GameSpeed& speed) = nullptr;
  // THE CORE'S SETTINGS CHANGED while the game runs (`server_configured`): `config` as it stands
  // now (the password, the name, the timeout, the rates, the flood rule), for a game that copied
  // any of them at `create`. Called after any setting is set, so it may find nothing new; `config`
  // is only good for the call. False with `error` (what is wrong with the value, for the operator)
  // changes nothing: the game keeps all it had. Null: a change waits for the next `create`.
  bool (*configured)(void* game, const ServerConfig& config, std::string& error) = nullptr;
  // The game's slots changed to `seats` while it runs (`server_set_seats`: a dedicated server's
  // `sv_maxclients` taken at a map change). False with `error` keeps the count it has (a player in
  // a slot past it). Null: the core's seats alone change.
  bool (*set_seats)(void* game, int seats, std::string& error) = nullptr;
  // The state's hash after the last frame (the digest).
  uint64_t (*hash)(const void* game) = nullptr;
  // The lines the game's console printed since the last call (a mod's own prints: what it says
  // about its bots, its votes, its errors), which the dedicated server prints as they come; may
  // be null.
  void (*console_lines)(void* game, std::vector<std::string>& out) = nullptr;
  // A console line the server's own console does not know (the game's or its mod's own words:
  // `map`, `changelevel`, a mod's commands); false when the game does not take it either. May be
  // null.
  bool (*console)(void* game, const std::string& line) = nullptr;
  // The game's farewell as `quit [reason]` or `recycle [reason]` ends the server (`reason` the
  // words after it; `restart`: recycle's, the players told to reconnect), before `destroy`. It may
  // drop its players: the recordings are closed by then. Null: `destroy` alone says goodbye.
  void (*quit)(void* game, const std::string& reason, bool restart) = nullptr;
  // A RECOVERABLE ERROR the game raised since the last call (a hosted library's own error call):
  // its text, once ("" none), read after each frame. The core prints it between two lines of
  // stars ("ERROR: <text>") and calls `crash` with "Server crashed: <text>", the game left idle
  // until the next map; with `sv_fatalerror` it calls `crash` with "Server fatal crashed:
  // <text>", prints the stars on the error stream ("FATAL: <text>") and the process ends with 1.
  // Both may be null: the game raises none.
  std::string (*drop_error)(void* game) = nullptr;
  void (*crash)(void* game, const std::string& text) = nullptr;
  // The maps the game can load, by name (`$com_maplist`); may be null.
  void (*maps)(const void* game, std::vector<std::string>& out) = nullptr;
  // The game's own listening sockets for `showip` ("Server TCP" and where it is bound), appended
  // to `out`; may be null.
  void (*sockets)(const void* game,
                  std::vector<std::pair<std::string, net::Address>>& out) = nullptr;
  // The game's part of a status line (`players=8 commands=…`); may be null.
  std::string (*status)(const void* game) = nullptr;
  // The game's part of the public status record (net/status.hpp) a hub or a browser asks for: its
  // mode, phase, players, teams and keys over what the core fills (name, map, slots, the lock);
  // may be null.
  void (*fill_status)(const void* game, net::Status& status) = nullptr;
  // The game a recording's header names (`quake2`, a word any program knows it by), for a program
  // that serves several, so that a hub files the recording under that game; null: `binary`, the
  // program's own name.
  std::string (*recorded_game)(const void* game) = nullptr;
  // Whether a recording whose header names `game` is one of this program's, asked before it is
  // played back; null: only one that names `binary`. Set with `recorded_game`.
  bool (*plays_recording_of)(std::string_view game) = nullptr;
  uint32_t version = 0;  // the game's build in the status record and the master's list
  // The run's input log as bytes; false with `error` when there is none (may be null: no logs).
  bool (*save_log)(const void* game, std::vector<uint8_t>& bytes, std::string& error) = nullptr;
  // A log's frames run again; false with `error` when it cannot be read (may be null).
  bool (*replay)(const std::vector<uint8_t>& bytes, ServerReplay& out,
                 std::string& error) = nullptr;

  // A game that SPEAKS ITS OWN PROTOCOL on its port (a classic endpoint): `serve` is handed the
  // game's socket when the server opens with one, and the core opens no node, session or LAN
  // hosting on it; each frame is then `net_frame` at the frame's start time (the endpoint reads its
  // datagrams, runs the game's frame with the players' moves and answers), and `frame` only when
  // offline. Both null: the core's own node, session and hosting round `frame`.
  bool (*serve)(void* game, net::Transport& port, std::string& error) = nullptr;
  void (*net_frame)(void* game, int64_t now_us) = nullptr;
  // The engine's node such a game runs on its port for its own clients (a tunnel carrying its
  // protocol, net/tunnel.hpp), or null: with `sv_rendezvous` and `sv_visibility` invite or
  // listed, the core registers the game there and lists it on that node (net/hosting.hpp, with
  // no session: the slots `sv_maxclients`, the count `seated`), so a player behind another home
  // router finds it and crosses both. Read once, after `serve`. May be null.
  net::Node* (*native_node)(void* game) = nullptr;
  // The protocol its game is listed under at the rendezvous (0: its node's), so one game's browser
  // lists that game's servers alone where several games share one node protocol.
  uint32_t listing = 0;
  // The game's socket opened again (`net_restart`, perhaps on another port): the game's own
  // listeners beside it (a TCP port at the same address) opened again too. May be null.
  void (*reopened)(void* game, net::Transport& port) = nullptr;

  // A game a TV node can broadcast (engine/server/record.hpp): the last frame as the game's
  // viewers need it (what changed: its moves, its events), appended to `out`, and the whole state
  // a viewer who joins starts from. Both null: no broadcast. A keyframe of no bytes: none for what
  // the game plays now, so a recording of it is refused.
  void (*tv_frame)(const void* game, std::vector<uint8_t>& out) = nullptr;
  void (*tv_keyframe)(const void* game, std::vector<uint8_t>& out) = nullptr;

  // PLAYERS' INPUT IN A RECORDING (replay/commands.hpp, docs/tv.md § Players' input): the commands
  // the game ran for its players in the last frame (each player's buttons, view angles and move,
  // in the order run), appended to `out`. The game keeps one frame's worth: it starts its list
  // over at each frame, so nothing piles up while no recording runs. With `sv_demo_inputs` 1 a
  // recording keeps them on a commands track whose header names `command_buttons`' bits (from
  // bit 0 up, spaces between: "attack jump use") and the angles' and moves' units (null: the
  // engine's words). Null: the game's recordings hold no input. A game that fills each command's
  // `weapon` (in hand as it ran) and `fired` (the weapon that shot during it) names its weapons in
  // `command_weapons`, from number 1 up ("axe shotgun"); null: the header names none.
  void (*tv_commands)(const void* game, std::vector<replay::PlayerCommand>& out) = nullptr;
  const char* command_buttons = "";
  const char* command_view = nullptr;
  const char* command_move = nullptr;
  const char* command_weapons = nullptr;

  // WATCHING A RECORDING (record.hpp, playback.hpp): the game's viewer, started from a keyframe's
  // bytes and stepped by each frame's; how many players it holds; and what one player sees in it,
  // as the game's own bytes. `player_view` is the same view off the live game, so a recording
  // played back can be held to the match it was made from. Null: a recording plays back whole only.
  void* (*watch_open)() = nullptr;
  void (*watch_close)(void* watch) = nullptr;
  bool (*watch_keyframe)(void* watch, std::span<const uint8_t> bytes, std::string& error) = nullptr;
  bool (*watch_frame)(void* watch, std::span<const uint8_t> bytes, std::string& error) = nullptr;
  int (*watch_players)(const void* watch) = nullptr;
  void (*watch_view)(const void* watch, int player, std::vector<uint8_t>& out) = nullptr;
  void (*player_view)(const void* game, int player, std::vector<uint8_t>& out) = nullptr;

  // A match that just ended (net/report.hpp): true once per match with its report, the game's
  // part filled (the mode, the map, the duration, how it ended, the teams, the players and the
  // game's columns); the server adds its own (the id, the game, the server's name and address,
  // the start). Null: the game reports no matches.
  bool (*match_report)(void* game, net::MatchReport& out) = nullptr;
  // A player's or a team's name in plain letters, as a person would type it: colour codes gone, the
  // game's own coloured or drawn letters as the plain ones they look like, in UTF-8. A recording
  // keeps both (docs/demo-metadata § 6.1). Null: the game's names are plain already.
  std::string (*plain_name)(std::string_view raw) = nullptr;
  // That match as a recording keeps it (docs/demo-metadata, record.hpp), asked in the frame it was
  // reported in: `match` has what the report says, its players in the report's order; the game
  // adds what its columns count under the standard's names, and to `demo` the standard's name of
  // the game (`game`) and the mod. The recorder itself keeps when each player came and left (off
  // `fill_status`), the mode and the winner. Null: the report's part is all.
  void (*demo_match)(const void* game, const net::MatchReport& report, replay::metadata::Demo& demo,
                     replay::metadata::Match& match) = nullptr;
  // The standard's name of the game (`demo.game`) and the mod, for a recording that closes with no
  // match reported; `demo_match` never ran for it. Null: the recording's header names the game.
  void (*demo_game)(const void* game, replay::metadata::Demo& demo) = nullptr;
  // A match's recording that is whole on disk at `path` (`sv_autorecord`: the file just closed,
  // before it joins a series), for a game that keeps something of its own from each match; the
  // line the server prints ("": none). May be null.
  std::string (*recorded)(void* game, const ServerConfig& config,
                          const std::string& path) = nullptr;
  // A recording the game wrote and closed itself (a player's own demo, a match in a classic
  // format), packed as a version 2 replay file (.ged) at `path`: true once per file, polled after
  // every frame until false. The core sends each to `sv_demo_master` like its own recordings
  // (demo_master.hpp) and leaves the file where it is. Null: the game writes none of its own.
  bool (*recording_done)(void* game, std::string& path) = nullptr;

  // THE MATCH'S PHASE now (match.hpp: warmup, countdown, match, intermission), read after every
  // frame: the core keeps it and each change (`Server::phase`, `phase_changes`), the status record
  // says it, and the server's features act on it (`sv_autorecord` records each match). Null: the
  // game is always in its match.
  LobbyPhase (*phase)(const void* game) = nullptr;

  // What the running match plays by for the declared rule `name` (`rules`): its own value as text,
  // "" when it has none to say. A rule nobody set is empty on the console, and a vote or the map
  // may move the match's value past it, so the rule's name typed alone says this one too where it
  // differs (main.hpp's rule_note). Null: the console's value is the whole answer.
  std::string (*rule_now)(const void* game, const char* name) = nullptr;

  // THE SETTINGS SHEET (sheet.hpp): what the player in `slot` may read and change of the server
  // now (its map, mode, limits, rules and aids, each with how it changes), for a client's server
  // settings page. The game sends it to its clients in its own protocol; a listen server's window
  // reads it here. Null: the game shows none.
  void (*sheet)(const void* game, int slot, SettingsSheet& out) = nullptr;
};

// A change of the match's phase, at the server's frame and clock after which it was read.
struct PhaseChange {
  int64_t frame = 0;
  int64_t now_us = 0;
  LobbyPhase from = LobbyPhase::match, to = LobbyPhase::match;
};
constexpr size_t kPhaseChangesKept = 16;  // the last changes a server keeps, newest last

constexpr size_t kReportsKept = 16;  // a server's last match reports, newest last

struct Server {  // NOLINT(clang-analyzer-optin.performance.Padding): one a process
  Server() = default;
  Server(const Server&) = delete;
  Server& operator=(const Server&) = delete;
  ~Server();

  const ServerGame* game = nullptr;
  ServerConfig config;
  void* state = nullptr;  // the game's
  double frame_s = 0;     // the game's frame length
  int64_t frame = 0;      // frames run
  int64_t now_us = 0;     // the server's clock: `frame` frames of `frame_s`
  bool networked = false;
  bool own_protocol = false;       // the game answers its own clients on `port` (ServerGame::serve)
  bool public_hooked = false;      // the port offers its foreign datagrams to the core (own_public)
  bool resting = false;            // only bots are on and the match rests (sv_bots_rest)
  bool demo_pov_on = false;        // the game's own-recording writer is on (pov_record.hpp)
  int demo_pov_tried = 0;          // the sv_demo_pov value last tried (pov_record.hpp)
  loop::GameSpeed speed_told;      // the game speed the game was last told (ServerGame::speed)
  net::Transport* port = nullptr;  // the game's socket (null offline)
  net::Node node;
  net::SessionHost session;
  net::Hosting hosting;  // the core's node's, or a game's own node's (ServerGame::native_node)
  bool listing = false;  // a game of its own protocol registered at the rendezvous on its node
  net::Address list_at;  // where it is to be listed once its node is open (none: not listed)
  net::Visibility list_visibility = net::Visibility::lan;
  net::MasterBeat beat;  // sv_master's masters (none: no beat)
  uint64_t status_answers = 0;
  uint64_t public_secret = 0;  // an own-protocol game's status cookies (the node's otherwise)
  // The matches the game reported (ServerGame::match_report), the last kReportsKept, newest last.
  std::vector<net::MatchReport> reports;
  uint64_t matches_reported = 0;
  // The match's phase (ServerGame::phase) after the last frame, since when, and its changes.
  LobbyPhase phase = LobbyPhase::match;
  int64_t phase_since_us = 0;
  std::vector<PhaseChange> phase_changes;  // the last kPhaseChangesKept, newest last
  uint64_t phase_changed = 0;              // every change so far
  // The game's broadcast frame for the last frame (ServerGame::tv_frame), made once and shared by
  // every recording the server runs (record.hpp: the --record file, the TV, each match's): a
  // game's frame may hand its bytes out only once.
  mutable std::vector<uint8_t> tv_frame_bytes;
  mutable int64_t tv_frame_at = -1;  // the frame they are of (-1: none yet)
  // The same for the players' commands of the last frame (ServerGame::tv_commands).
  mutable std::vector<replay::PlayerCommand> tv_command_list;
  mutable int64_t tv_commands_at = -1;
  // The server's features (feature.hpp), set before server_open; null: none. Their hooks run in
  // each frame and the session asks them before it seats a player or relays a chat line.
  Features* features = nullptr;
};

// The settings' cvars bound to `config` (which must outlive `cvars`), its values the fallbacks;
// the game's limits on them (the most clients, the default port and map) from `game`.
void add_server_cvars(console::Cvars& cvars, ServerConfig& config, const ServerGame& game);
// The game's names (`ServerGame::names`) `add_server_cvars` left because their setting was not
// registered yet (a feature's, such as the log's `sv_log_dir`), once `features_attach` has run
// (a server with no features takes none of them); a name whose setting is still missing is an
// error on stderr.
void add_feature_names(console::Cvars& cvars, const ServerGame& game);

// The vote's settings from the server's (`sv_vote`, `sv_vote_time`, `sv_vote_wait`,
// `sv_vote_allow`, `sv_vote_deny`).
VoteSettings vote_settings(const ServerConfig& config);
// The timeouts' settings from the server's (`sv_pauses`, `sv_pauses_length`, `sv_pauses_resume`).
TimeoutSettings timeout_settings(const ServerConfig& config);

// The game created on `config`; with `transport` (the game's port) the node, the session host and
// the hosting round it, answering the LAN on `lan` (null: pings only). False with `error`.
bool server_open(Server& s, const ServerGame& game, const ServerConfig& config,
                 net::Transport* transport, net::Transport* lan, std::string& error);
// Whether only bots are on a server that people can join: `sv_bots_rest` on, a port open, the
// game's `people` 0 with someone seated, and no one connecting on the core's node.
bool server_bots_alone(const Server& s);
// One frame: the game's, then the network at the frame's time.
void server_frame(Server& s);
// `config` taken by the running server and told to its game (ServerGame::configured): the status,
// the listing, the remote console, the recordings and the game itself go by the new values from
// here. What a server is opened with stays as it was until the next `server_open`: the map, the
// seats
// (`server_set_seats`), the bots, the seed and `sv_visibility`. False with `error` when the core or
// the game refuses a value; the server then keeps every value it had.
bool server_configured(Server& s, const ServerConfig& config, std::string& error);
// The server's settings as it last took them, by name (`server_take_settings`).
using TakenSettings = std::map<std::string, std::string>;
// `config`, which `cvars` writes, taken by the running server (`server_configured`). A value it
// refuses is put back in `cvars` to the last one it took, so the console says what is in force and
// a later change is not refused for it. `taken` empty: the settings as they stand are only noted.
// Returns the line for the operator, "" when all was taken.
std::string server_take_settings(Server& s, const ServerConfig& config, console::Cvars& cvars,
                                 TakenSettings& taken);
// The seats changed to `seats` while the server runs: the game's (ServerGame::set_seats), the
// core node's slots, the session's seats and the count its listing shows, and `config.maxclients`.
// False with `error` (the game's, a count outside 1..its most, fewer than its bots, a seat past
// it taken), everything as it was.
bool server_set_seats(Server& s, int seats, std::string& error);
// A dedicated server's map change: an `sv_maxclients` waiting (latched) becomes the seats
// (`server_set_seats`) and the setting's value. Returns the line the server prints: "" when none
// waited, "Seats: 12." when taken, else why they stay (the value keeps waiting for the next map).
std::string server_seats_at_map(Server& s, console::Cvars& cvars);
// The game stopped and its listing taken down; the server may be opened again.
void server_close(Server& s);

// The game's hash after the last frame.
uint64_t server_digest(const Server& s);
// The server time run, s.
double server_time(const Server& s);
// The clock at the end of the next frame, us (a simulated network is advanced to it first).
int64_t server_next_us(const Server& s);
// The public status record as the server answers it (net/status.hpp): the core's half, then the
// game's `fill_status`.
net::Status server_public_status(const Server& s);
// True once after each map loads: the map the game's status names (`server_public_status`) is not
// `seen`, which becomes it. A dedicated server runs `sv_mapcmd` then (main.cpp); `seen` starts
// empty, so the first map counts.
bool server_map_loaded(const Server& s, std::string& seen);
// The map being played now: the one the game's status names, or the configured one while the game
// names none. A recording's name and its header's `map` read this, so a match after a map change
// carries the map it was played on.
std::string server_map(const Server& s);
// `t=12.0 s frame=924 seated=8 clients=0 <the game's>`.
std::string server_status(const Server& s);
// What the server is: name, map, slots, address; the banner a dedicated server prints.
std::string server_banner(const Server& s);

}  // namespace ge::server
