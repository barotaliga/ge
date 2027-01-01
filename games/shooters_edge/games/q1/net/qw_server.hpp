// THE QUAKEWORLD PROTOCOL'S SERVER ENDPOINT: a game's rules, held as a runner
// (games/shooters_edge/server/rules_runner.hpp), served to clients that speak the QuakeWorld
// protocol, over engine/net's transport (a UDP socket or the simulated network). It owns no game
// rules: a client's moves become the loop's packets, its string commands the mod's, and what the
// mod writes (messages.hpp) becomes svc messages.
//
// ONE FRAME (`qw_frame`, called once a server frame with the network's time): every datagram
// waiting is read (out of band: ping, status, getchallenge, connect, rcon (qw_admin.hpp), the
// rest answered or ignored as docs/shooters-edge.md § The network says; in band: the channel by
// address and qport, then its clc messages in order, a client that sends an unknown one dropped);
// the spawned clients' moves run as one packet each in the runner's `frame`; what the mod wrote is
// routed (prints, sounds, stuffed text, light styles, effects as temporary entities, static
// entities and sounds, multicasts, the Write buffers, pauses); then every client the server heard
// from since its last reply gets one packet when its rate allows (else its choke count grows): the
// reliable stream's next message, and, once spawned, the choke count, the players it can see, the
// entities as a delta against the frame it acknowledged (or from the baselines), and the frame's
// unreliable messages.
//
// THE SIGNON (qw_signon.cpp): `new` (the `pext` step first when the connect named no
// extension families), `soundlist` and `modellist` in pages, `prespawn` (static entities,
// baselines, the signon buffers), `spawn` (every client's state, the light styles, the stats),
// the client's `skins` step and its downloads, then `begin`, when the mod's connect and spawn
// hooks place the player. A command carrying a spawn count other than the server's is ignored.
//
// THE MOVE CHECKSUM is verified on every move (qw_wire.hpp, over the key table that is the
// protocol's wire constant): a move whose byte is wrong is counted and dropped, the rest of its
// packet read. `verify_move_checksum = false` accepts every move unchecked and counts it.
//
// DOWNLOADS (`ServerConfig::files`): the QuakeWorld transfer (a block a `nextdl`, on the reliable
// stream, the rate's 1/25 within 10..1024 bytes) or, when agreed, chunks of 1024 bytes by number,
// the first inside a frame and the rest out of band as `\chunk` packets.
//
// LOCAL SEATS (`qw_add_local`, a bot): shown to every client as a player, sent nothing, kept
// over a map change, its moves the game's. A bot the rules add themselves (`bot_seat`) is one too,
// run by the rules and let go at a map change. `game_command` sees a client's words first.
//
// VOICE (`ServerConfig::voice`): the x2 family's voice bit offered, and each voice message a
// client sends (clc 83, at most `kMostVoiceBytes`) relayed as svc 84 with the talker's slot to the
// clients that agreed the bit and may hear it: by `voice_route`, everyone, or only the players
// whose `team` is the talker's (in a free-for-all, nobody's: everyone); never his own back. A
// listen server's own player hears through `local_voice` and talks by `qw_local_voice`. A
// multiview recording running (`QwServer::mvd`) gets every relayed message, whoever heard it.
//
// LAG COMPENSATION (`ServerConfig::antilag`, antilag.hpp): each player's origins are kept
// with their server times; a trace the level rewinds (1: the ones the mod marks; 2: every
// traceline, and with `antilag_projectiles` the players' missiles in flight) sees the other
// players where the shooter saw them, unless his userinfo says `cl_antilag 0`.
//
// Nothing reads a wall clock: the network's time is the caller's, the challenges are drawn from
// a stream seeded by `ServerConfig::seed`, so a session over the simulated network replays to
// the bit.
//
// ge:summary The QuakeWorld protocol's server: connections, signon, frames and downloads over a mod
// ge:keywords qw-server endpoint connectionless challenge connect signon serverdata
// ge:keywords prespawn baselines spawn begin skins download chunked packet-entities playerinfo
// ge:keywords stats choke rate ping user-info server-info qw_start qw_frame
// ge:keywords qw_change map-change changing reconnect qw_add_local local-seat bots
// ge:keywords verify_move_checksum antilag status voice voice-relay team-voice voice_route mvd
// ge:keywords sv_timeout timed-out flood-protection sv_floodprot chat-flood most-players
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#pragma once

#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "net/status.hpp"
#include "net/transport.hpp"
#include "net/tunnel.hpp"
#include "replay/watched_wire.hpp"
#include "server/bans.hpp"
#include "server/cmdfilter.hpp"
#include "server/guards.hpp"
#include "server/idle.hpp"
#include "server/join_ping.hpp"
#include "server/limit.hpp"
#include "server/lrcon.hpp"
#include "server/names.hpp"
#include "server/skew.hpp"
#include "server/status.hpp"
#include "server/talk_debt.hpp"
#include "server/web_files.hpp"
#include "shooter/antilag.hpp"
#include "shooters_edge/classic/protocol/challenges.hpp"
#include "shooters_edge/classic/protocol/lag_turn.hpp"
#include "shooters_edge/games/q1/net/qw_native_ents.hpp"
#include "shooters_edge/games/q1/net/qw_svc.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/voice_route.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "vfs/partial.hpp"

namespace shooters_edge::net {

namespace sv = shooters_edge::server;
namespace gs = ge::server;
namespace cp = ge::classic::protocol;

struct MultiviewRecorder;
struct PovRecorder;

enum class VoiceRoute : uint8_t { all, team };

struct ServedFile {
  std::string path;  // lower case, slashes: "skins/blue.pcx"
  std::vector<uint8_t> bytes;
  // The archive it came out of (`file_origin`), told to a client that agreed the ge set's download
  // origin before the file, so it keeps it in a partial of that archive; none for a loose file.
  bool has_origin = false;
  ge::vfs::ArchiveOrigin origin{};
};

// The endpoint's settings, ordered by size so the struct packs; grouped by subject in the notes:
// THE REMOTE CONSOLE: a line may carry a digest of the password with the time instead of the
// password itself (qw_admin.hpp): `rcon_crypt` refuses the plain password; a digest's time
// may be `rcon_time_s` from the server's clock either way (0: not checked); `rcon_rate`
// (sv_rconrate, engine/server/limit.hpp) holds how often a try is answered. `unix_time` is the
// server's clock, seconds since 1970 (null: a digest's time is not checked, timed bans never end).
// THE BAN LIST (engine/server/bans.hpp, `QwServer::bans`): a connect or remote console line
// from an address it refuses under `ban_mode` (sv_banmode: 1 the list bans, 0 only the list joins)
// is refused: "You are banned from this server."; `writeip` saves it to `ban_file` (empty: it only
// answers the lines), which the game reads back at start.
// THE VIPS: a client whose `password` (a spectator's `spectator` value, then `password`) is a
// word of `vip_passwords`, or whose address is on `QwServer::vips`, is a VIP: its level is
// the word's place counted from 1 (or `vip_values`' number at that place; 0 is no VIP) or the
// address's, the higher one; it skips both passwords, may watch from `max_vip_spectators` extra
// spectator slots, and carries `*VIP <level>` in its user info for the mod. `vip_writeip` saves
// the address list to `vip_file`.
// THE GUARDS (never on a local seat): a client unheard for `timeout_s` is dropped and everyone
// told "<name> timed out"; a `say` or `say_team` past the flood rule (engine/server/guards.hpp)
// is dropped and only its sender told why.
// THE NAMES AND THE CHAT: a client whose name is empty or holds a character a line could be faked
// with gets `default_name`; with `unfake` a public `say` has its carriage returns turned into '#'
// so no line can pass for another player's; `colour_kick` drops a client changing its top colour
// more than 6 times in 8 s; a client changing its user info more than `info_flood_count` times in
// `info_flood_s` seconds is dropped (either 0: no limit).
// THE SLOTS AND THE PINGS (never a local seat). With `max_spectators` above 0, spectators have
// their own slots beside the players' `maxclients` (0: they take a player's free slot); a player
// joining a full server while a spectator slot is free is seated as a spectator by
// `full_spectate` (0 never, 1 unless the user info's `svf` has bit 2, 2 only if it has bit 1).
// A reconnect from a slot connected for less than `reconnect_wait_s` gets no answer. A player
// whose ping is above `max_ping_ms` on entering plays as a spectator; each player's packets are
// held back until its ping is at least `min_ping_ms`, which players may set themselves with
// `minping` before a match when `min_ping_cmd` allows (all 0: off).
// THE SAFE STRAFE (`safe_strafe`, sv_safestrafe): a player reversing his sideways move (or
// starting it the other way after a shorter stop) gets his side move zeroed until N commands of
// none lie between (0: off).
struct ServerConfig {
  int64_t (*unix_time)() = nullptr;
  double timeout_s = 65;        // sv_timeout
  double info_flood_s = 3;      // sv_infoflood's second word
  double reconnect_wait_s = 0;  // sv_reconnectwait
  // Keys the server info carries beside the rules' (the place, the public address, the owner):
  // browsers list them; an empty value is left out.
  std::vector<std::pair<std::string, std::string>> info;
  gs::FloodRule flood;  // sv_floodprot
  std::vector<ServedFile> files;
  // The server's game folder, for a file a client asks for that `files` does not hold (read once,
  // then kept in `files`) and for `listskins`: false (or unset) when it has none.
  std::function<bool(const std::string& path, std::vector<uint8_t>* out)> read_file;
  // The archive `read_file`'s file at `path` is in (engine/vfs/partial.hpp); false (or unset) for
  // a loose file.
  std::function<bool(const std::string& path, ge::vfs::ArchiveOrigin* out)> file_origin;
  // The map pack the map's file `map_file` is played out of (engine/vfs/map_pack.hpp), as a path
  // `read_file` reads ("maps/2forts5.pak"); "" (or unset) when the map is no pack's. Said in the
  // server info as `*mappack`, which only our own client reads: it fetches that one file where it
  // lacks the map, while any other client asks for the map and its files one by one as ever.
  std::function<std::string(const std::string& map_file)> map_pack;
  // Every file name in the server's game folder (lower case), for `listskins`; unset: none.
  std::function<std::vector<std::string>()> list_files;
  std::string hostname = "Shooter's Edge";
  // The game folder serverdata names: a mod's own, or the one every QuakeWorld server without a mod
  // names (any other makes a client leave its own folder and look for that one).
  std::string gamedir = "qw";
  std::string password, spectator_password;
  std::string rcon_password;  // the remote console's (qw_admin.hpp; empty: none offered)
  std::string ban_file;
  double zombie_s = 2;   // zombietime: s a dropped player's address is still answered
  std::string frag_dir;  // where `fraglogfile` writes frag_<n>.log ("": nowhere)
  // Where `snap` keeps the screenshots players send, as <userid>-<nn>.<ext> ("": none asked).
  std::string snap_dir;
  std::vector<std::string> vip_passwords;  // sv_vippassword's words
  std::vector<int> vip_values;             // sv_vipvalues' numbers
  std::string vip_file;
  std::string flood_msg;  // sv_floodprot_msg: what a flooder is told ("": the silence)
  std::string default_name = "player";  // sv_defaultname
  int rcon_time_s = 60;                 // sv_rcontime
  int ban_mode = 1;                     // sv_banmode
  int ip_limit = 0;      // sv_iplimit: the most seats one address holds (0: none; server/admission)
  bool locked = false;   // sv_locked: no new clients but one taking back its seat (admission)
  std::string redirect;  // sv_redirect: where a newcomer is sent when full ("!" first: everyone)
  std::string ruleset;   // sv_ruleset: the ruleset a player keeps to ("" any; server/admission)
  int vip_slots = 0;     // sv_vipslots: the players' last slots only a VIP takes (server/admission)
  ge::server::IdleRule idle;  // sv_idlekick_time: no buttons, move or chat, a warning, the drop
  ge::server::TalkRule talk_debt;  // sv_talkdebt: how far ahead of the clock he may talk
  ge::server::SkewRule
      skew;  // sv_speedcheck_window, sv_speedcheck_warn, sv_speedcheck_kick (server/skew.hpp)
  ge::server::NameRule names;                 // sv_namelimit, sv_shownames (server/names.hpp)
  ge::server::TryLimit rcon_rate{10, 1, 10};  // sv_rconrate (server/limit.hpp)
  ge::server::TryLimit password_rate;         // sv_passwordrate: wrong passwords (0: no limit)
  ge::server::StatusRule status;              // sv_status, sv_statusrate, sv_uptime (status.hpp)
  ge::server::LimitedRcon lrcon;              // lrcon_password and its allowed lines (lrcon.hpp)
  int maxrate = 0;                            // sv_maxrate: a client's rate cap, bytes/s (0: none)
  int minrate = 0;           // sv_minrate: a client's rate floor, bytes/s (0: none)
  bool lan_rate = false;     // sv_lanrate: a LAN client held to neither (server/rate.hpp)
  int download_maxrate = 0;  // sv_download_maxrate: the cap while a file goes down (0: maxrate)
  ge::server::JoinPingLimits join_ping;  // sv_join_minping, sv_join_maxping (join_ping.hpp)
  int maxfps = 77;               // maxfps: the moves a second clients are told they may send
  int info_flood_count = 300;    // sv_infoflood's first word
  int chunks_per_frame = 30;     // sv_download_chunks
  int snap_max_bytes = 4 << 20;  // sv_snap_maxsize: a screenshot past it is stopped
  // sv_download_server: the web address (or `github:<owner>/<repo>`) a client may fetch the
  // server's files from instead, said in the server info as `*dlserver` (classic/content/
  // web_downloads.hpp); "": none.
  std::string download_server;
  // sv_map_repo: the map repositories (genres/shooter/map_repo.hpp) a map the server lacks is
  // fetched from before a change to it; `map_repo_told` is what clients read as `*maprepo` (the
  // game folder, then each repository), so ours fetch a map they lack from there themselves.
  // sv_map_repo_folder: the folder inside each repository the maps lie under, in place of the
  // game folder's name ("": that name).
  // sv_map_repo_keep: the room in bytes the fetched maps may take (0: no cap).
  std::string map_repo, map_repo_folder, map_repo_told;
  uint64_t map_repo_keep = 0;
  // The server's own web files (engine/server/web_files.hpp, sv_http_*): their settings, and once
  // they are served the address told (`*dlserver` when sv_download_server is not set; `{server}`
  // for the host the client joined) and their certificate's digest (`*dlpin`, "": none).
  ge::server::WebFilesConfig web;
  std::string web_url, web_pin;
  int safe_strafe = 0;  // sv_safestrafe
  uint32_t seed = 1;    // the challenges' stream
  // Players at most, the game's local seats counted (0: the loop's slots): a coop game's eight.
  int most_players = 0;
  int max_spectators = 0;      // sv_maxspectators
  int max_vip_spectators = 0;  // sv_maxvipspectators
  int full_spectate = 2;       // sv_fullspectate
  int max_ping_ms = 0;         // sv_maxping
  int min_ping_ms = 0;         // sv_minping
  Ext offered = first_tier();
  bool rcon_crypt = false;           // sv_rconcrypt
  bool verify_move_checksum = true;  // false: moves are accepted unchecked (and counted)
  bool unfake = true;                // sv_unfake
  bool colour_kick = true;           // sv_colorkick
  bool allow_download = true, allow_skins = true, allow_models = true, allow_sounds = true;
  bool allow_maps = true, allow_other = false;
  int antilag = 0;                   // sv_antilag: 0 off, 1 the marked traces, 2 every line
  bool antilag_exact = false;        // sv_antilag_exact: rewind to the frame seen, with no lead
  bool antilag_projectiles = false;  // sv_antilag_projectiles: with 2, missiles in flight too
  bool team_info = false;      // sv_teaminfo: players are told of their teammates (qw_frame.cpp)
  bool demo_inputs = true;     // sv_demo_inputs: a spectator's client may ask for commands
  bool antilag_cover = false;  // sv_antilag_cover: nobody is hit behind the cover he has reached
  int antilag_max_ms = 0;      // sv_antilag_max: no further back than this; 0 the history
  bool voice = false;          // offer the voice bit and relay voice
  // sv_protocol hybrid or native: the socket runs the engine's node (net/tunnel.hpp), and the
  // challenge answers our client's `getchallenge native` with the ge family's native bit; our
  // clients then join through the node, everyone else as before on the same port (hybrid).
  bool native = false;
  // sv_protocol native: a client that connects the classic way (a classic client, or ours with
  // its own protocol off or of another version) is refused with what to do.
  bool native_only = false;
  // Secure joins (net/native.hpp): the host key the server's accounts give it (null: none, the
  // node unsealed) and their Unix clock.
  const ge::account::JoinKey* join_key = nullptr;
  int64_t (*unix_us)() = nullptr;
  bool voice_echo = false;                    // sv_voipecho: a speaker is sent his own voice back
  VoiceRoute voice_route = VoiceRoute::team;  // the target a connection starts with
  int earshot =
      1000;  // sv_earshot: how near `say_near` and the near voice reach, map units (0 off)
  bool min_ping_cmd = true;  // sv_minpingcmd
  bool float_coords =
      false;  // sv_coords_float: every position a float, a client without it refused
  bool reliable_sound = false;  // sv_sound_reliable: sounds reliable to clients without rsnd 0
  // Started with cheats (`-cheats`): the server info says `*cheats ON` and the operator's `god`,
  // `give` and `noclip` work on a player; else they refuse.
  bool cheats = false;
  std::string progs_crc;   // `*progs`: a mod program's 16-bit CRC as a decimal ("": native rules)
  bool high_chars = true;  // sv_highchars: 0 strips a joining player's user info to plain ASCII
  bool map_check = true;   // sv_mapcheck: a client whose map's checksum differs is dropped
};

enum class ConnState : uint8_t { free, connected, spawned };

struct ServerFrame {
  uint32_t sequence = 0;   // the packet that carried it (0: never)
  double sent = 0;         // the network's time it was sent, s (negated once its ping counted)
  double server_time = 0;  // the server's time of the frame it showed
  bool entities = false;   // it carried an entity list
  uint32_t turns = 0;      // the rules' turns of him told by it and those before it
  std::vector<EntityState> ents;
};

// A REMOTE SCREENSHOT the server asked a client for (`snap`, qw_admin.hpp): its blocks as they
// come (clc::upload), each next one asked for with "nextul", kept in `ServerConfig::snap_dir`;
// one past `sv_snap_maxsize` bytes is stopped ("stopul").
struct ServerUpload {
  bool wanted = false;
  std::vector<uint8_t> data;
};

struct ServerDownload {
  bool active = false, chunked = false;
  int file = -1;
  size_t offset = 0;
  int number = 0;
  std::vector<int> want;  // chunk numbers asked for, oldest first
  int64_t blocks = 0;
};

// THE SAFE STRAFE (`ServerConfig::safe_strafe`): a player's sideways move kept to one direction
// until N commands of none lie between: a command that turns it the other way is zeroed, with the
// N - 1 after it, less the commands of none it already had. Its own zero commands count.
struct StrafeGuard {
  int force = 0;        // commands still to zero
  int zeros = 0;        // commands of none since the last sideways one
  int8_t dir = 0;       // the last sideways direction: -1, 0 (none yet) or 1
  uint32_t seq = 0;     // the last packet's sequence (0: none yet)
  sh::MoveCmd last[2];  // the last packet's two newest commands, as guarded
};
// The server's clock in Unix seconds (`ServerConfig::unix_time`; 0 without one).
struct QwServer;
int64_t qw_unix_time(const QwServer& s);
// One command's side move through the guard: what the loop gets.
int16_t safe_strafe(StrafeGuard& g, int16_t side, int n);

struct QwClient {  // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
  ConnState state = ConnState::free;
  ge::server::IdleWatch idle;  // sv_idlekick_time: when he last pressed, moved or spoke
  bool idle_asked = false;     // he was asked to watch for idling; still playing next time, he goes
  ge::server::TalkDebt talk_debt;  // sv_talkdebt: what his lines still cost him
  ge::server::SkewWatch skew;  // sv_speedcheck_warn, sv_speedcheck_kick: his move time against ours
  ge::server::NameWatch renames;  // sv_namelimit: his last renames
  gn::Address address;
  Channel ch;
  std::string userinfo, name;
  int userid = 0;
  // The player a spectator tracks (`ptrack <slot>`; -1: none): his stats, his weapon frame and his
  // record wherever he is are sent to it (the camera itself is the spectator's own, by `tmove`).
  int track = -1;
  bool spectator = false;
  bool rules_active = false;  // the mod placed the player (after `begin`)
  bool aids_told = false;     // told the player aids on the server, at his first `begin`
  Ext ext;
  Coords coords = Coords::shorts;
  bool need_pext = false;
  int msg_level = 1;    // the `msg` key: prints below it are not sent
  bool heard = false;   // a packet arrived since the last reply
  int delta_byte = -1;  // the last clc_delta (-1: none)
  ServerFrame frames[64];
  int chokecount = 0;
  int32_t stats[kStats] = {};
  bool stats_known[kStats] = {};
  double connect_time = 0;  // the server's time
  double ping_s = 0;
  int ping_samples = 0;
  int loss_pct = 0;
  uint64_t last_accepted = 0, last_dropped = 0;  // the loss window's start
  ServerDownload dl;
  ServerUpload up;                // a screenshot asked of him (`snap`)
  std::vector<uint8_t> datagram;  // this frame's unreliable messages
  uint64_t moves = 0, moves_unchecked = 0, moves_bad_checksum = 0;
  int statics_sent = 0;  // static entities the client has (signon and later)
  // The server's time each item it was told of comes back (ge `item-back`), by entity; -1 none.
  std::vector<double> back_told;
  ge::replay::WatchedSender watched;  // the commands of the player he follows (`track`)
  double team_told = -1e9;  // the network's time his team's lines were last sent (qw_frame.cpp)
  bool local = false;  // a seat the game plays in its own process (a bot): no address, no packets
  bool rules_bot = false;  // a local seat the rules made and run themselves (a module's add_bot)
  // The spawn parms the last map's rules saved at a map change, handed to the next map's rules
  // when the client begins there.
  bool carried = false;
  float parms[16] = {};
  int frags_told = 0;    // the frags every client was last sent
  int pick_number = 0;   // captain mode's number, shown as his frags while he waits (0: frags)
  gs::FloodGuard flood;  // its chat lines' times and its silence
  // Its voice (qw_talk.hpp): the target its voice goes to (`voicetarg`; the slot for one),
  // whether it hears voice at all (`unmuteall`, `muteall`) and the talkers it ignores, a bit each.
  TalkState talk;
  double colour_since = -1;  // the top colour's window (sv_colorkick): its start, s (-1 none)
  double info_since = -1;    // the user info's window (sv_infoflood): its start, s (-1 none)
  double hold_s = 0;         // the hold, 0..1 s, moved by 1 ms a packet toward the minimum ping
  // Its packets held back for the minimum ping (sv_minping): each with the time it is let in.
  struct Held {
    double at = 0;
    std::vector<uint8_t> bytes;
  };
  std::vector<Held> held;
  StrafeGuard strafe;  // sv_safestrafe
  // THE SERVER'S TURN OF HIM (a teleport, a spawn: the rules' `turns`): a `setangle` waiting for
  // his next datagram (`turn_pending`, to `turn_to`, `turn_teleport` its kind), then, under the
  // high-lag teleport, his moves in flight turned until he acknowledges it (`lag`,
  // shooters_edge/classic/protocol/lag_turn.hpp). `last_yaw`: his last command's yaw, as he sent
  // it. Under rules that turn by an offset (`RulesCommon::turns_by_offset`) his moves are left as
  // he made them, and each packet says how many turns he had read (`turns_taken`): those told by
  // the newest packet he acknowledged (`turns_told` now, `ServerFrame::turns` as each packet left).
  bool turn_pending = false, turn_teleport = false;
  uint32_t turn_count = 0, turns_told = 0, turns_taken = 0;
  sh::Vec3f turn_to;
  cp::LagTurn lag;
  float last_yaw = 0;
  int64_t moves_turned = 0;  // commands turned by `lag`
  // MOVES THROUGH THE NODE (qw_native_ents.hpp): once one came, his classic moves are ignored
  // (`native_moves`); `moved` the newest one's sequence, told back in each datagram; the two before
  // it kept to stand in for a loss as a classic packet's do.
  bool native_moves = false;
  uint32_t moved = 0;
  sh::MoveCmd moved_before[2];
  int64_t classic_moves_ignored = 0;
  int colour_changes = 0;  // top colour changes in its window
  int info_changes = 0;    // user info changes in its window
};

struct ServerCounts {
  int64_t oob_in = 0, oob_out = 0, connects = 0, rejects = 0, drops = 0, chunks_oob = 0;
  int64_t redirects = 0;   // newcomers sent elsewhere (sv_redirect)
  int64_t blackholed = 0;  // datagrams dropped unread from a blackholed address
  int64_t filtered = 0;    // client commands refused by a filter
  int64_t datagrams_in = 0, datagrams_out = 0, bytes_in = 0, bytes_out = 0, choked = 0;
  int64_t effects_dropped = 0, events = 0;
  int64_t mod_bytes_dropped = 0;  // a mod's raw bytes that did not read as whole messages
  int64_t voice_in = 0, voice_out = 0, voice_refused = 0, voice_dropped = 0;
  int64_t chat_flooded = 0;                // say and say_team lines dropped by the flood rule
  int64_t rcon_run = 0, rcon_refused = 0;  // remote console lines run; refused or not answered
};

// The frag log (games/q1/net/qw_fraglog.hpp): the rules' frag lines read so far, the file
// `fraglogfile` opened, the buffer being filled and the last one filled, which the `log` query
// answers with.
struct FragLog {
  std::FILE* file = nullptr;
  std::string path;
  size_t seen = 0;   // the rules' frag lines read
  int sequence = 1;  // the buffer being filled; the one served is sequence - 1
  std::string filling, served;
  double turned_at = 0;  // the network's time of the last turnover, s
  bool started = false;  // `turned_at` set by the first frame
};

struct QwServer {
  ServerConfig cfg;
  gs::BanList bans;
  gs::BanList vips;
  gs::BanList blackholes;                  // addresses never heard (blackhole_addip)
  gs::CmdFilters cmd_filters;              // client commands refused (filtercmd_add)
  const sv::RulesRunner* rules = nullptr;  // the rules served (their map started)
  sv::RulesCommon* game = nullptr;         // what every runner keeps: `*rules`'s
  gn::Transport* transport = nullptr;
  gn::Transport* socket = nullptr;  // the transport the server was started on
  // NATIVE (`ServerConfig::native`): the tunnel the server's socket runs, `transport` its inner
  // side; our clients join through its node, the rest plainly, on the one port.
  std::unique_ptr<gn::Tunnel> tunnel;
  NativeAsks native_asks;        // our clients of another native version, for the connect's words
  NativeEntsServer native_ents;  // the carried clients' entities (qw_native_ents.hpp)
  std::vector<NativeMoveIn> native_in;  // their moves read with the tunnel's update, run next
  QwClient clients[sh::kMaxClients];
  ge::classic::ChallengeBook challenges;  // shooters_edge/classic/protocol/challenges.hpp
  ge::server::JoinPings join_pings;       // the newcomers' handshakes timed (cfg.join_ping)
  ge::core::Rng rng{1};
  int spawncount = 1;
  int next_userid = 1;
  ge::server::TryBucket rcon_tries;      // sv_rconrate's bucket
  ge::server::TryBucket password_tries;  // sv_passwordrate's
  ge::server::TryBucket status_tries;    // sv_statusrate's
  double started = -1;                   // the network's time of the first frame, s
  std::string serverinfo;
  std::vector<EntityState> baselines;  // by entity number
  struct StaticSound {
    sh::Vec3f origin;
    int sound = 0, volume = 255, attenuation = 64;
  };
  std::vector<StaticSound> static_sounds;
  std::vector<std::vector<uint8_t>> signon;  // the signon buffers prespawn sends after baselines
  int player_model = 0;                      // the model list's index of the player model
  int statics_known = 0;                     // static entities routed so far
  double now = 0;                            // the network's time, s
  double last_ping_update = 0;
  bool match_on = false;  // a match counts down or plays (the game's lobby): no `minping` then
  // Only bots on (the core's `sv_bots_rest`): the datagrams are still read, so the next person
  // can connect, but the rules run no frame and the level's clock stands.
  bool resting = false;
  int64_t frames = 0;
  // What the clients were told of the rules' settings (`qw_tell_settings`): the rules' count as
  // last read, the move as the map started and the rules' server info keys as last told.
  uint32_t settings_told = 0;
  sh::MoveSettings map_move;
  std::vector<std::pair<std::string, std::string>> info_told;
  std::vector<sh::Packet> packets;
  std::vector<std::string> log;  // connects, rejects and drops, in order (the lab, the tests)
  ServerCounts counts;
  sh::AntilagHistory antilag;
  sh::AntilagMoved lag_moved;  // whom a lagged trace moved, and where each one is
  int64_t lag_rewinds = 0;
  MultiviewRecorder* mvd = nullptr;         // a multiview recording running (qw_record.hpp)
  std::vector<MultiviewRecorder*> streams;  // the relays' live streams (qw_qtv.hpp)
  // Each player's refire end as the recording's commands track last saw it: a rise is a shot
  // (qw_game_tv.cpp `qw_tv_commands`).
  float tv_refire[sh::kMaxClients] = {};
  PovRecorder* pov = nullptr;  // every player's own recording (sv_demo_pov, qw_pov_record.hpp)
  std::shared_ptr<PovRecorder>
      pov_kept;  // the one `qw_pov_set` made (kept when off: its files still due)
  // A client's string command the game sees before the rules (a lobby's words): true takes it.
  bool (*game_command)(void* ctx, int slot, const std::string& line) = nullptr;
  // One the rules did not know (their answer `bad`) the game may still take (the stats words, which
  // a mod with its own leaves to it): true takes it.
  bool (*game_command_after)(void* ctx, int slot, const std::string& line) = nullptr;
  // Whether a client joining now may play (a match locked to its own players): else he joins as
  // a spectator, told `why`. Null: everyone may.
  bool (*may_play)(void* ctx, const std::string& name, std::string& why) = nullptr;
  // A client's move's buttons as the game lets them through (fire and jump held before a match);
  // null: all of them.
  uint8_t (*buttons)(void* ctx, int slot, uint8_t buttons) = nullptr;
  // A client's move's impulse as the game lets it through (0: the game took it, as captain mode's
  // pick); `fresh` for the newest move, false for the two older ones a packet repeats. Null: all.
  uint8_t (*impulse)(void* ctx, int slot, uint8_t impulse, bool fresh) = nullptr;
  // A client's `setinfo` before it is taken: false refuses it (the game told him why and put his
  // own key back). Null: every key.
  bool (*info_rule)(void* ctx, int slot, const std::string& key,
                    const std::string& value) = nullptr;
  void* move_ctx = nullptr;  // `impulse`'s and `info_rule`'s
  void* game_ctx = nullptr;
  std::vector<sh::Packet> local_moves;  // the local seats' moves for the next frame (the game's)
  // A listen server's own player, a local seat: the rules' frame handed to the game before the
  // endpoint routes its events (what the player sees and hears), and the lines printed to a local
  // seat (the lobby's answers), which no packet carries.
  void (*local_tap)(void* ctx, const sv::RulesCommon& game) = nullptr;
  void (*local_print)(void* ctx, int slot, int level, const std::string& text) = nullptr;
  std::string
      told_part;  // with no such player: a line to everyone, not finished yet (console_told)
  // A voice relayed to a listen server's own player (`slot`, a local seat that is no bot), which
  // no packet carries: `v` the voice message as a client would read it (its talker in ints[0]).
  void (*local_voice)(void* ctx, int slot, const SvcMsg& v) = nullptr;
  void* local_ctx = nullptr;
  // A game that seats its players itself (a campaign, which carries them from map to map): a
  // client's `begin` and its drop go to it in place of the rules' connect and drop.
  void (*seat)(void* ctx, int slot, const std::string& name, bool spectator) = nullptr;
  void (*unseat)(void* ctx, int slot) = nullptr;
  void* seat_ctx = nullptr;
  // The game's say over a seat's name (a login's, qw_login.hpp): the name the client wants,
  // already cleaned and made unique, which the game may change; `connecting`: on the connect, when
  // the client reads nothing yet.
  void (*name_rule)(void* ctx, int slot, std::string& name, bool connecting) = nullptr;
  void* name_ctx = nullptr;
  // ZOMBIES: a player dropped (but not by a time-out) whose packets, for `cfg.zombie_s` seconds,
  // are still taken on his channel and answered with the goodbye alone, so a client that missed
  // it learns it was dropped. His slot is free at once for whoever joins next.
  struct Zombie {
    gn::Address address;
    Channel ch;
    int slot = 0, userid = 0;
    double until = 0;  // the network's time it ends, s
  };
  std::vector<Zombie> zombies;
  FragLog frags;  // the frag log, its file and the buffer the `log` query reads (qw_fraglog.hpp)
};

// The native link's node a server runs (null: none, or no server), which the server core registers
// and lists at sv_rendezvous (ServerGame::native_node).
inline gn::Node* native_node(QwServer* s) {
  return s && s->tunnel ? s->tunnel->node.get() : nullptr;
}

// Serves `rules` (its map already started) over `t`. False with `error` when it cannot.
bool qw_start(QwServer& s, const sv::RulesRunner& rules, gn::Transport& t, const ServerConfig& cfg,
              std::string& error);
// The endpoint moves to `next` (its map loaded; the server before it is no longer read and may
// go): every client is told the map is changing and to sign on again (`reconnect`), and the
// next signon is the new map's. False with `error` when `next` has no map.
bool qw_change(QwServer& s, const sv::RulesRunner& next, std::string& error);
// The endpoint lets go of the rules it serves before the game destroys them in place (a campaign's
// next map is made where the last one was): nothing reads them until `qw_change`.
void qw_unbind(QwServer& s);
// A seat the game plays in its own process at `slot` (a bot it connected to the rules itself):
// shown to every client as a player (`*bot` in its user info), sent nothing, never timed out, kept
// over a map change (the game connects it to the next map's rules), its moves `local_moves`.
// False with `error` when the slot is a client's. `bot` false: a listen server's own player.
bool qw_add_local(QwServer& s, int slot, const std::string& name, std::string& error,
                  bool bot = true);
// A listen server's own player talking (`slot` a local seat that is no bot): his voice message
// relayed as a client's is, by `voice_route`, when the server has voice (`ServerConfig::voice`).
void qw_local_voice(QwServer& s, int slot, const ClcMsg& m);
// One key of a seat's user info set, told to every client and to the rules (a lobby's team); the
// `name` key renames the seat.
void qw_set_info(QwServer& s, int slot, const std::string& key, const std::string& value);
// A line printed to every spawned client.
void qw_print_all(QwServer& s, const std::string& text);
// `sv_demo_pov` (the server core's, ServerGame::demo_pov): on, every player's own recording begun,
// its files going into `dir` named by `name_template` (qw_pov_record.hpp; "": kept in memory);
// off, each open file ended. The files finished stay due to the demo master either way.
bool qw_pov_set(QwServer& s, bool on, const std::string& dir,
                const std::string& name_template = {});
// Every player's own recording (sv_demo_pov): the next file packed as `.ged` for the demo master
// (ServerGame::recording_done; false: none), and the lines of files not written or packed.
bool qw_pov_take(QwServer* s, std::string& path);  // s may be null
void qw_pov_lines(QwServer& s, std::vector<std::string>& out);
// The server going away: every spawned client told `text` (high level, "server shutdown\n"
// when it quits) in the datagram that disconnects it.
void qw_shutdown(QwServer& s, const std::string& text);
// One key of the server info set (empty: removed) and told to every client in the game; nothing
// when it already holds the value.
void qw_set_serverinfo(QwServer& s, const std::string& key, const std::string& value);
// Settings moved while it runs (qw_endpoint_cfg.hpp's `server_settings` onto a copy of `cfg`): in
// force from now, the ones the server info names told to everyone in the game.
void qw_take_settings(QwServer& s, const ServerConfig& next);
// What changed during the map told to everyone in the game (each frame, nothing when nothing did):
// the move's settings, those the server data carried as keys too (`kMoveVars`), and the rules' own
// server info keys (classic remix's `cr_`), so a client predicts and shows the match as it is now.
void qw_tell_settings(QwServer& s);
// One server frame at the network's time `now_us`.
void qw_frame(QwServer& s, int64_t now_us);
// Drops a client with a reason (it is told with a disconnect).
void qw_drop(QwServer& s, int slot, const std::string& why);
int qw_count(const QwServer& s, ConnState at_least);

// The status text (`status <opt>`): the server info, then a line a client.
std::string status_text(const QwServer& s, int opt);
// Every connected client as a hub's status record's players (net/status.hpp): name, team, frags,
// ping, minutes; a local seat as a bot, a spectator as one.
void status_players(const QwServer& s, std::vector<ge::net::StatusPlayer>& out);
// Whether the download switches (sv_download, sv_download_skins ...) let a client have the file at
// `path`; false with the reason. The game's channel and its web files are held to it alike.
bool qw_download_allowed(const QwServer& s, const std::string& path, std::string& why);

// ---- Shared by the endpoint's files (qw_server.cpp, qw_signon.cpp,
//      qw_frame.cpp); not an API for a caller. ----
void send_oob(QwServer& s, const gn::Address& to, const uint8_t* data, size_t size);
void send_oob_print(QwServer& s, const gn::Address& to, const std::string& text);
void reliable_bytes(QwServer& s, int slot, const uint8_t* data, size_t size);
void reliable_svc(QwServer& s, int slot, const SvcMsg& m);
void stuff(QwServer& s, int slot, const std::string& text);
// A client's send rate from its user info: the engine's rate rule (server/rate.hpp) on this
// game's reading (no `rate` the most, 0 as 2500, 500..300000) and sv_minrate, sv_maxrate;
// `fetching`: a file is going down to it, so sv_download_maxrate stands in sv_maxrate's place.
int rate_of(const QwServer& s, const std::string& info, const gn::Address& from, bool fetching);
// A client's channel put at the rate in force: its user info changed, a download began or ended.
void rate_apply(QwServer& s, QwClient& c);
// Whether sv_download_maxrate holds `c`: its chunks out of band are then paced by the rate too.
bool download_held(const QwServer& s, const QwClient& c);
// A spawned client whose `rate` is past sv_maxrate or under sv_minrate is told (the engine's
// line) and its rate stuffed back in range.
void rate_check(QwServer& s, int slot);
void client_print(QwServer& s, int slot, int level, const std::string& text);
void full_client_update(QwServer& s, int about, int to);  // `to` -1: every connected client
void string_command(QwServer& s, int slot, const std::string& line);
void route_events(QwServer& s);
void send_frames(QwServer& s);
void send_download_chunks(QwServer& s, int slot, gn::Writer& dgram);
EntityState entity_state(const QwServer& s, int e);
// Player `about`'s state as client `to` is sent it (`to` -1: as any other player sees it: no
// weapon frame, his command and the time since it).
PlayerState player_state(const QwServer& s, int about, int to);
// Whether the player in `slot` may see any of entity `e`'s box from his eye (the map's sets).
bool entity_seen(const QwServer& s, int slot, int e);
// The entities client `slot` sees now (its sight and its count's limit), by number, on its grid.
void visible_entities(const QwServer& s, int slot, std::vector<EntityState>& out);
// The look bytes of a state: see-through as share x 254 (0 when solid), size x 16 (1..255, 16
// for 1), each tint channel x 32 (0..255), the fraction dropped.
void entity_look(EntityState& st, float alpha, float scale, const float colormod[3]);
// A static entity as the wide message (spawnstatic2) and a recording's carry it.
EntityRecord static_record(const sv::StaticEntity& st);
// A player's stats as the server sends them (`view_height`: the z set's view height in 16).
void player_stats(const QwServer& s, int slot, int32_t out[kStats], bool view_height);
// The items word a client is sent (its stat 15): the program's item bits, with its `items2` from
// bit 23 up when it defines one (a mission pack's new weapons and items), else the runes from bit
// 28.
int32_t items_word(const sv::RulesWorld& w, const sv::PlayerNumbers& n);
// Player `slot`'s team line (shooter/team_overlay.hpp) as text: the first eight fields alone, or
// with ours (`geared`: the weapons' word, the rounds, the armour's class, the powerups).
std::string team_line(const QwServer& s, int slot, bool geared);

}  // namespace shooters_edge::net
