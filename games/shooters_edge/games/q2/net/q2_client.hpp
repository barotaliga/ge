// A SCRIPTED QUAKE II CLIENT (protocol 34, q2_net.hpp): the client half Quake II's net server's
// tests and the `se-q2-net` lab drive, and the one a watcher or a bridge joins a live server
// with. It asks for a challenge, connects, follows the signon as the server stuffs it
// (`cmd configstrings ...`, `cmd baselines ...`, `precache <n>` answered with `begin <n>`), then
// sends a move every tick: the newest frame it read whole (so the server deltas from it) and its
// three newest commands from a script or a brain.
// With `fetch` on it asks, before `begin`, for the files it lacks (the map, a list) and keeps
// each with the archive our server says it came out of (`keep_file`).
//
// WHAT IT READS: every in-band payload is one block of Quake II's own recording format, appended
// to `demo.bytes` with its length and read by the recording's reader (client/demos/demo.hpp,
// `next_q2`), so the client's state is `demo.state` and its recording is `demo.bytes` (end it
// with `q2_client_stop`; a length of -1 closes it). A level change (`changing`, then
// `reconnect`) sends `new` again on the same connection; the server's reconnect message starts a
// fresh connect. Through forwarders (`cfg.via`) the route is dialled before the challenge.
//
// Nothing reads a wall clock: `q2_client_tick` takes the network's time, so a session replays.
//
// ge:summary A scripted q2-protocol client: challenge, connect, signon, frames and moves
// ge:keywords q2-client protocol-34 scripted-client signon getchallenge connect configstrings
// ge:keywords baselines precache begin move ack-frame spectator recording dm2 reconnect
// ge:keywords q2_client_start q2_client_tick q2_client_stop q2_client_command q2_client_userinfo
// ge:keywords q2_download download-command
// ge:keywords download nextdl download-origin fetch
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "hops/forward/forward.hpp"
#include "net/server_list.hpp"
#include "net/transport.hpp"
#include "net/tunnel.hpp"
#include "shooter/map_repo.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/classic/protocol/stuff_filter.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/games/q2/net/q2_downloads.hpp"
#include "shooters_edge/games/q2/net/q2_native_ents.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_net_ext.hpp"
#include "shooters_edge/games/q2/net/q2_proto_in.hpp"
#include "shooters_edge/net/joined_end.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/voice_out.hpp"
#include "vfs/partial.hpp"

namespace shooters_edge::net {

struct Q2ClientConfig {
  std::string ruleset;  // the competition ruleset (shooters_edge/classic/rulesets.hpp): `rsn`
                        // unless "default"
  std::string name = "player";
  std::string skin = "male/grunt";
  int rate = 15000;
  bool spectator = false;
  bool bot = false;  // plays by itself, and says so (`*bot`)
  std::string password;
  std::string spectator_password;  // a spectator's: sent as the `spectator` key's value ("": 1)
  uint16_t qport = 1;
  int seed = 1;
  int send_every = 1;  // ticks between packets in the game (a slower client sends fewer)
  // The kinds of file it may fetch on joining (q2_downloads.hpp; the window's `allow_download`
  // switches); a scripted client's fetches every kind.
  Q2Downloads allow{.others = true};
  // Seconds between spells of 150 ms in which the moves acknowledge no frame (0: never), so the
  // server sends its next frame whole: a relay of this recording starts a late viewer there.
  double whole_every = 0;
  // Seconds between asks of the server's `status` while in the game (0: never), its answer kept in
  // `Q2ClientEnd::told_status`: the one place a server says everyone's frags and ping unasked-for
  // by its scoreboard. For a watcher whose viewers are shown the scores.
  double status_every = 0;
  // Through forwarders (engine/hops/forward): the hops in order, the server after them. The route
  // is dialled first (`ge::forward::Dial`), then the game's own handshake goes to the first hop.
  std::vector<gn::Address> via;
  // NATIVE (cl_native, M18x): ask our server for its native link, and join through its node when
  // it offers one (net/native.hpp); never through forwarders.
  bool native = false;
  // A MATCH BEHIND A ROUTER (`cl_reach`, set by JOIN A GAME for a listed match that never
  // answered): with `reach_session`, the node joins that session through the rendezvous at
  // `rendezvous` (punched straight or relayed) before the handshake; a sealed host
  // (`reach_host`, its master's `reach_tag`) wants the account's token first.
  gn::Address rendezvous;
  uint64_t reach_session = 0, reach_host = 0, reach_tag = 0;
  // The command at a tick (msec set by the client); null: stands still.
  std::function<sh::MoveCmd(int tick)> brain;
  // How long the server may send nothing once connected before the client gives it up, s: a
  // server that quit or crashed, or a link gone, ends the game with a reason (0: never).
  double timeout = 60;
  // What the server's stuffed lines may run (`cl_ignore_stufftext`, classic/protocol/
  // stuff_filter.hpp); null: every one. A line dropped is said in `ignored`.
  const ge::classic::StuffFilter* stuff = nullptr;
  // The packets shown (`showpackets`, `showdrop`): the channel prints through it (null: none).
  sp::ChannelTrace* trace = nullptr;
  // DOWNLOADS: with `fetch` on, at `precache` and before `begin` it asks the server, one file at a
  // time, for the level's map when `read_file` lacks it and for each of `want` it lacks. A file
  // fetched is kept in `downloaded` and handed to `keep_file` with the archive the server said it
  // came out of (null: none said), as the window keeps it
  // (shooters_edge/classic/content/downloads.hpp); a refused one is skipped. `ask_origins` puts the
  // download origin (`*ge_ext` bit 4) in its user info, so our server tells each file's archive.
  bool fetch = false;
  bool ask_origins = true;
  // `cl_footsteps` 0: on the later protocol (36) the server is told (client setting 11) and sends
  // no footstep, at each `begin` and whenever it changes (q2_client_settings).
  bool no_footsteps = false;
  // HTTP (shooters_edge/classic/content/web_downloads.hpp): with a web address from the server
  // (`dlserver=`) or the player's own, the files lacked are fetched from it first, the channel
  // taking those HTTP gives back.
  ge::classic::content::WebConfig http;
  // With `fetch_level` on (the window's), every model, sound and player figure the level names
  // that `read_file` lacks is fetched too, as a player's client fetches them.
  bool fetch_level = false;
  bool vweps = true;  // `cl_vwep`: the figures' view weapons fetched too
  // `ask_moves` asks our server for the other players' moves after each frame (`*ge_ext` bit 8),
  // which the window runs them forward by (q2_predict.hpp); a stock server ignores it.
  bool ask_moves = false;
  // The view's width in degrees and the hand the weapon is held in (0 right, 1 left, 2 centred),
  // as the user info carries them (`fov`, `hand`): the window fills them from its settings.
  int fov = 90, hand = 0;
  int msg = 1;  // the least important messages it is sent (0..3)
  // THE MAP'S VERSION, with `keep_version` set (the window's): a server states its map's checksum,
  // and a player whose copy is another version joins with the server's (q2_client_maps.cpp): one
  // kept from before (`map_versions`), else the server's own file or its repositories', else one
  // from his map sites (`cl_map_sources`; map_sites.hpp), kept beside his copy and drawn while he
  // is there (`use_map`). When none has it the join ends in words that say what he can do. The
  // hooks are JoinConfig's.
  std::string map_sources;
  std::function<std::vector<std::pair<std::string, std::vector<uint8_t>>>(const std::string& map)>
      map_versions;
  std::function<std::string(const std::string& map, uint32_t sum,
                            const std::vector<uint8_t>& bytes)>
      keep_version;
  std::function<void(const std::string& map, const std::string& version)> use_map;
  // The user info's `gender` (male, female or none: how the server words his own deaths; "": not
  // sent).
  std::string gender;
  // `cl_speedjump 1`: the easy jump asked for, said in the user info (as Quake's join
  // does); the client asks our server for its share (`*ge_ext` bit 16, games/q2/net/q2_remote.hpp).
  bool speedjump = false;
  // `ask_login`: asks our server for the tag of its logins' key (`*ge_ext` bit 32), so the window
  // logs itself in by its account file (net/remote.hpp).
  bool ask_login = false;
  // `ask_feel`: asks our server for the feel it runs every move on (`*ge_ext` bit 64), so the
  // prediction runs the same move (games/q2/net/q2_predict.hpp).
  bool ask_feel = false;
  // `ask_frames`: asks our server for every frame its rules run (`*ge_ext` bit 256), when
  // `sv_fps` is past 10, rather than the tenths a stock client gets.
  bool ask_frames = false;
  // `ask_back`: asks our server for the items taken and when each comes back (`*ge_ext` bit 512),
  // so the window draws one coming back ahead of time (shooters_edge/classic/enhance/hologram.hpp).
  bool ask_back = false;
  // `ask_hits`: asks our server for the damage the player dealt (`*ge_ext` bit 1024), the hit
  // marker's (`cl_hit_markers`); a stock client is sent none of it.
  bool ask_hits = false;
  // `ask_looks`: asks our server for Quake's own looks of Quake's weapons fired by Quake II's
  // rules under classic remix (`*ge_ext` bit 1, temporary entities 129 to 134); a stock client is
  // sent none of them.
  bool ask_looks = false;
  // `ask_sheet`: asks our server for its settings sheet (`*ge_ext` bit 2048,
  // games/q2/net/q2_votes.hpp), the server settings page's; a stock client is offered none.
  bool ask_sheet = false;
  // `ask_arsenal`: asks our server for the weapons the player holds and his ammunition (`*ge_ext`
  // bit 4096), the weapon prediction's knowledge of a change (games/q2/net/q2_weapon.hpp).
  bool ask_arsenal = false;
  // `ask_match`: asks our server for its match's phase (`*ge_ext` bit 65536, svc 114), so a match
  // there is recorded on its own as on QuakeWorld's (client/demos/match_auto.hpp).
  bool ask_match = false;
  // `ask_scores`: asks our server for every player's frags (`*ge_ext` bit 131072, svc 115), so the
  // announcer tells the lead (client/remix/remix_voice.hpp).
  bool ask_scores = false;
  // `ask_watched`: asks our server for the commands of the player followed while watching
  // (`*ge_ext` bit 1048576, svc 112), so `controls_record` keeps what he truly did.
  bool ask_watched = false;
  // `ask_map_pack`: asks our server to name the map pack its map is played out of (`*ge_ext` bit
  // 32768, the stuffed `mappack <path>`): a map the game lacks is then fetched as that one file,
  // over HTTP first, in place of the map and each of its files. A pack that does not come or does
  // not read: the files one by one, as from any server.
  bool ask_map_pack = false;
  // `fetch_map_repo` (cl_map_repo): a map the game lacks whose server names its map repositories
  // (the stuffed `maprepo <told>`, sent with the map pack's bit) is asked of them before the
  // server, and kept as the one file they give (genres/shooter/map_repo.hpp).
  bool fetch_map_repo = false;
  // `cl_nodelta`: no frame is ever acknowledged, so the server sends each one whole (more bytes,
  // nothing lost to a dropped packet's delta); a server that forbids it (`sv_allow_nodelta 0`)
  // may refuse.
  bool nodelta = false;
  // QUAKE II'S LATER PROTOCOLS (q2_proto_in.hpp; porting/shooters-edge/q2-client-proto36.md):
  // `protocol` (`cl_protocol`) the one asked: 0 the best the server's challenge offers (36), 36 or
  // 35 taken when offered and falling to the next one down when not, anything else 34. A scripted
  // client asks 34. `msglen` (`net_maxmsglen`) the largest packet the server may send it (0: the
  // most, 4086; 512..4086), `chantype` (`net_chantype`) 1 the newer channel on 36; on 36 the moves
  // go batched (`batch`, `cl_batchcmds`), `packetdup` (`cl_packetdup`, 0..3) earlier packets'
  // moves again in each, at most `maxpackets` packets a second (`cl_maxpackets`, 0: no cap, else
  // 10 or more).
  bool batch = true;
  bool instantpacket =
      true;  // `cl_instantpacket`: attack or use pressed sent at once, past the cap
  int protocol = 34;
  int msglen = 1390;
  int chantype = 1;
  int packetdup = 1;
  int maxpackets = 30;
  // `cl_shownet` 1 or more: each message the server sends printed as its size in bytes (through
  // `trace`'s print).
  int shownet = 0;
  // VOICE, as Quake's client speaks (games/q1/net/qw_client.hpp): `voice` asks our server for
  // it (`*ge_ext` bit 128); once the server says it takes it, the client sends `unmuteall` and its
  // target (`voice_to`, `voicetarg`), and each tick the frames it said as one voice message
  // (clc 83): the window's microphone (`live_mic`: `mic_in` while `mic_talking`), else `speech`
  // (null: a voice of its own off the seed) while `talk` says so. What it hears goes into the
  // recording's voices (`DemoState::voice`) and the window's news.
  bool voice = false;
  ClientTalk talk = nullptr;
  const std::vector<float>* speech = nullptr;
  bool live_mic = false;
  std::string voice_to;
  std::vector<std::string> want;
  std::function<std::vector<uint8_t>(const std::string& path)> read_file;
  // A console setting's value for `$<name>` in a stuffed `cmd` line, as a console expands it (a
  // server's setting bans ask so, server/settingban.hpp); null or unknown: empty.
  std::function<std::string(const std::string& name)> setting;
  std::function<void(const std::string& path, const std::vector<uint8_t>& bytes,
                     const ge::vfs::ArchiveOrigin* origin)>
      keep_file;
  // The level's map is known and its files are about to be fetched (`maps/<name>.bsp`): what
  // `keep_file` is handed from here on is that map's (the window's map pack keeper).
  std::function<void(const std::string& map_file)> map_begins;
  // A download cut short is held (shooters_edge/classic/content/downloads.hpp), each piece added as
  // it comes, and the next time the file is asked for, the rest asked from the held length; dropped
  // once whole.
  ge::classic::content::HeldDownloads held;
  // THE WINDOW'S JOIN (remote.hpp): what the server sends is read into `into` (the
  // window's drawn recording) in place of the client's own `demo`, the read bytes dropped as they
  // are read, and each payload's prints, effects and sounds kept in `news` until the window takes
  // them, however many payloads come between its frames.
  client::Demo* into = nullptr;
};

// What the payloads read since the window last took it carried (`Q2ClientConfig::into`).
struct Q2News {
  std::vector<client::DemoPrint> prints;
  std::vector<client::DemoEffect> effects;
  std::vector<client::DemoSound> started;
  std::vector<std::pair<int, int>> stopped;
  std::vector<client::DemoVoice> voice;
  std::string centre;
};

// The shared remote reads its JoinedEnd (net/joined_end.hpp): the stage, the channel, the voice.
struct Q2ClientEnd : JoinedEnd {  // NOLINT(clang-analyzer-optin.performance.Padding): one a client
  Q2ClientConfig cfg;
  gn::Transport* transport = nullptr;  // the game's: `outer`, or the native tunnel's inner side
  gn::Transport* outer = nullptr;      // the socket it was started on
  // The native link's tunnel, started when our server's challenge offered it (`native`).
  std::unique_ptr<gn::Tunnel> tunnel;
  // Through the node, the entities as snapshots (q2_native_ents.hpp), written back into each
  // block's frame before it is read and recorded; `native_wire` the viewer's options for it.
  Q2NativeEntsClient native_ents;
  server::Q2Wire native_wire;
  std::vector<uint8_t> native_block;
  gn::Address server;
  std::string refused;  // the server's reason when refused or dropped
  // A server that sent it elsewhere (a stuffed `connect <address>`, the server's `sv_redirect`):
  // the address it connects to next tick, and how many times it was sent on (at most 3).
  std::string sent_on;
  // Settings the server stuffed with `set` (a forced reconnect's), read before the client's own.
  std::map<std::string, std::string> stuffed_set;
  int redirects = 0;
  int32_t challenge = 0;
  double now = 0, last_ask = -1, last_tick = -1, last_whole = -1;
  ge::forward::Dial dial;  // the route through `cfg.via`, when it has hops
  bool dialing = false;

  client::Demo demo;  // what the server sent, as Quake II's recording, read as it comes
  bool recording = true;
  std::vector<uint8_t> own_said;     // the player's own voice, for the recording's next block
  std::vector<std::string> stuffed;  // every line stuffed, in order (the first 256)
  std::vector<std::string> ignored;  // the lines said for stuffed commands dropped
  // The stuffed lines the client does not answer itself (`cmd`, `precache`, `changing`,
  // `reconnect`, `connect`), let through by the filter, for the player's console to run as if
  // typed, in order: a setting put back (`set name`, `spectator 0`), a mod's binds and aliases.
  std::vector<std::string> to_run;
  std::vector<std::string> prints;           // every print's text, in order (the first 256)
  ge::net::ServerInfo told_status;           // the newest answer (`status_every`), and
  int told_statuses = 0;                     // how many came
  double status_asked = -1e9;                // when it was last asked, s
  int signon_steps = 0;                      // signon commands answered
  int no_footsteps_told = -1;                // what the server was last told (-1: not yet)
  int levels = 0;                            // server data read
  double connected_at = -1, active_at = -1;  // the network's times, s

  // The downloads (Q2ClientConfig::fetch): the files still to ask for, the one coming, its
  // bytes and archive, the `begin` held back until the last, and every file fetched.
  std::vector<std::string> fetch_queue;
  std::string fetching;
  std::vector<uint8_t> fetched_bytes;
  int fetched_percent = 0;  // the server's share of it sent so far
  size_t fetched_from = 0;  // the bytes held from before when it was resumed (Q2ClientConfig::held)
  bool fetched_origin = false;
  ge::vfs::ArchiveOrigin fetching_origin;
  std::string held_begin;
  // The map pack the server named for this level ("": none), and the one being fetched before
  // anything else of the level.
  std::string map_pack, map_pack_fetch;
  // The server's map repositories as it told them this level (`maprepo`; "": none), and the map
  // being fetched from them while `begin` waits; `map_repo_named` the same text kept whether this
  // end fetches from them or not (the settings page's map row offers their maps).
  std::string map_repo, map_repo_named;
  ge::shooter::MapRepoFetch repo;
  // The map's version (q2_client_maps.cpp): the player's copy is another than the server's and its
  // version is being fetched; his map sites asked for this level, and `repo` theirs; and why the
  // level's map is nowhere to be had ("": it is, or nobody looked).
  bool version_wanted = false, sites_asked = false, from_sites = false;
  std::string map_nowhere;
  std::set<std::string> versions_drawn;  // maps `use_map` was given a version of, till it leaves
  // The stage the level's fetch is at (games/q2/net/q2_fetch.hpp: 1 the map and models, 2 what they
  // and the level name, 3 the map's textures; 0 none begun) and every path asked for this
  // connection, each asked once.
  int fetch_stage = 0;
  std::set<std::string> asked;
  std::map<std::string, std::vector<uint8_t>> downloaded;
  int downloads_refused = 0;
  // The HTTP downloads (shooters_edge/classic/content/web_downloads.hpp). `http.said` holds every
  // download's line for the player, over HTTP and over the channel ("[UDP] maps/q2dm1.bsp [DONE] [2
  // remaining files]"; [FAIL] a file refused, [STOP] one cut off part way).
  ge::classic::content::WebDownloads http;

  // The protocol chosen (34, 35, 36) and the later protocols' reading (q2_proto_in.hpp).
  int protocol = 34;
  Q2ProtoIn in;
  Q2Cmd cmds[3];  // the three newest, oldest first
  // Every move made, by its count (its low 6 bits), as the player's hands made it, and for each
  // packet (by its outgoing sequence's low 6 bits) the count of moves made when it was sent: what a
  // prediction runs again past the packet the server acknowledged (q2_predict.hpp).
  sh::MoveCmd sent[64] = {};
  uint32_t made = 0;
  uint32_t made_at[64] = {};
  double sent_at[64] = {};  // the network's time each packet was sent, s
  // Through the node (q2_native_ents.hpp) each move is an input of its own and the classic packet
  // carries none; with nothing else to carry it goes at most every kQ2QuietClassicS (`classic_at`
  // the last), its sequence spent on each move between, so every move still has one.
  double classic_at = -1;
  // The weapon changes asked for (`use <weapon>`, `weapnext`, `weapprev`, `weaplast`), the newest
  // 8 by their count: each the move count when it was sent (the server runs it before the moves of
  // the packet that carries it) and what it asks, for the weapon prediction (q2_weapon.hpp).
  struct WeaponAsk {
    uint32_t move = 0;
    int8_t kind = 0;     // 0 use, 1 next, 2 previous, 3 the last
    int16_t weapon = 0;  // `use`'s: the weapon's row
  };
  WeaponAsk weapon_asks[8] = {};
  uint32_t weapon_asked = 0;
  // 36's batched moves: the moves of the last packets sent (oldest first) and those made since.
  std::vector<std::vector<Q2Cmd>> batch_sent;
  std::vector<Q2Cmd> batch_now;
  double last_packet = -1;
  double latency = 0;      // the newest acknowledged move's round trip, s
  double moves_at = -1;    // the network's time the newest other players' moves came (-1: none)
  int64_t moves_read = 0;  // the other players' moves read so far
  int64_t moves = 0;
  std::string error;  // a payload it could not read
  Q2News news;        // with `cfg.into`: what the window has not yet taken

  // Voice (Q2ClientConfig::voice).
  VoiceOut voice;             // the frames cut and coded (net/voice_out.hpp)
  std::vector<float> speech;  // the voice it speaks, looped
  size_t speech_at = 0;
  bool mic_talking = false;      // live_mic: the talk key held
  std::string voice_to;          // the target the server was last told ("" none)
  int64_t voice_sent = 0;        // frames sent
  int64_t voice_heard[32] = {};  // voice messages received, by talker
};

// The recording the client reads into: the window's (`cfg.into`) or its own.
inline client::Demo& q2_demo(Q2ClientEnd& c) {
  return c.cfg.into != nullptr ? *c.cfg.into : c.demo;
}

// The newest of its moves the server has run, by the sequence of the classic packet it rode:
// through the node, the one the last frame named (svc 117); else the packet the frame acknowledged.
inline uint32_t q2_moves_applied(const Q2ClientEnd& c) {
  const client::Demo& d = c.cfg.into != nullptr ? *c.cfg.into : c.demo;
  return d.moved_told ? d.moved : c.ch.incoming_acknowledged;
}

void q2_client_start(Q2ClientEnd& c, gn::Transport& t, const gn::Address& server,
                     const Q2ClientConfig& cfg, double now);
// One client frame at the network's time: every datagram read, then one packet sent.
void q2_client_tick(Q2ClientEnd& c, int64_t now_us);
// Queues a string command on the reliable channel (`say hello`).
void q2_client_command(Q2ClientEnd& c, const std::string& line);
// The command a weapon key's number asks a Quake II server for: a server picks a weapon by its
// name, never by an impulse, so 1..9 are `use <name>` by Quake II's number keys (1 the blaster, 7
// the rocket launcher, 9 the railgun), 10 and 12 the next and the last; "" for any other.
std::string q2_weapon_command(int impulse);
// `download <file>` asked while playing: the path checked and queued behind any fetch under way,
// "" when queued, else the reason it is not ("Invalid quake path", "File exists", "Operation not
// permitted"): a path of at most 63 characters with a folder, no `..`, starting and ending in a
// name's character, of a kind a server sends (bsp, dm2, ent, jpg, loc, md2, md3, ogg, pcx, png,
// sp2, tga, txt, wal, wav), lowered; not one the files hold or already queued; never under
// `save/`, `music/` or `video/`.
std::string q2_download(Q2ClientEnd& c, const std::string& file);
// The user info sent again as it stands in `c.cfg` (a setting in it changed while joined).
void q2_client_userinfo(Q2ClientEnd& c);
// The client settings `c.cfg` holds told to a server of the later protocol (36) where they moved
// since it was last told (`no_footsteps`); nothing on another protocol.
void q2_client_settings(Q2ClientEnd& c);
// Its voice's target (`voicetarg <word>`: all, team, near, a slot), told to the server when it
// changes once the server takes its voice.
void q2_voice_target(Q2ClientEnd& c, const std::string& word);
// Says goodbye (`disconnect`, three times) and closes the recording.
void q2_client_stop(Q2ClientEnd& c);

}  // namespace shooters_edge::net
