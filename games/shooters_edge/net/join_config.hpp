// What the window's join of a server is told: the player's info, the files it may fetch and keep,
// its voice, the routes it may take and the switches the player's settings set. Every game's row
// reads it (net/net_module.hpp `remote_start`), each the fields its protocol carries; Quake's own
// client takes it as the base of its config (games/q1/net/qw_client.hpp `ClientConfig`).
//
// ge:summary The window's join config every game's network row reads: info, files, voice, routes
// ge:keywords join-config client-config userinfo setinfo fetch keep_file read_file map_versions
// ge:keywords voice reach rendezvous qport rate
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "net/address.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/classic/content/web_downloads.hpp"
#include "shooters_edge/classic/protocol/channel.hpp"
#include "shooters_edge/net/joined_end.hpp"
#include "vfs/partial.hpp"

namespace shooters_edge::net {

namespace sh = ge::shooter;

// The version of a map a server plays, as its refusal told it: the map's path and its checksums
// (either one is taken).
struct MapWanted {
  std::string map;
  std::vector<uint32_t> sums;
};

struct JoinConfig {  // NOLINT(clang-analyzer-optin.performance.Padding): grouped by subject
  // Keys the player set by `fullinfo` that no setting of the window holds, sent as given.
  std::vector<std::pair<std::string, std::string>> extra_info;
  // The competition ruleset in force (shooters_edge/classic/rulesets.hpp), sent as `*rsn` unless
  // "default".
  std::string ruleset;
  std::string name = "player";
  std::string skin = "base";
  std::string model;  // the user info's `model`: the player figure in players/<model>/ ("": none)
  std::string team;   // the user info's team ("": none)
  std::string w_switch, b_switch;  // the switch rules on a pickup ("": not sent)
  std::string gender;              // Quake II's user info `gender` ("": not sent)
  std::string spectator_password;  // sent as the `spectator` key's value ("": 1)
  int topcolor = 0, bottomcolor = 0;
  int rate = 25000;
  int msg = 1;             // the user info's `msg`: the lowest print level wanted
  bool noaim = false;      // the user info's `noaim`: no aim help
  int fov = 90, hand = 0;  // Quake II's user info carries them (q2_client.hpp)
  bool spectator = false;
  bool gender_auto = false;  // Quake II's: `gender` picked from the skin's figure
  bool speedjump = false;    // cl_speedjump: the easy jump asked for (sent only when set)
  // cl_pext_lagteleport: the moves in flight through a teleport turned with the server's
  // (shooters_edge/classic/protocol/lag_turn.hpp); off, the extension is not asked for either.
  bool lag_turn = true;
  std::string password;
  // Through forwarders (qw_forward.hpp): the route after the first one, the server last
  // ("host:port@host:port"); `client_start`'s address is then the first forwarder's. "": direct.
  std::string prx;
  std::vector<std::string> files;  // the files it already has ("skins/base.pcx")
  // THE LOOKS FETCHED: during the signon it asks for each player's skin (`skins/<skin>.pcx`) and
  // named figure (`players/<model>/tris.md2`, else `tris.mdl`, and its `<skin>.pcx`) that it
  // lacks (`files`, `read_file`, what it fetched). Off (`noskins 2`): nothing is asked for.
  bool fetch_looks = true;
  // THE CONTENT FETCHED before `prespawn`: the map and every model and sound of the lists the game
  // lacks (`read_file`, `files`), asked for one at a time; one the server refuses is passed over.
  bool fetch_content = true;
  // Of the content the map alone, whose checksum the server asks for (a spectator that draws
  // nothing).
  bool fetch_map_only = false;
  // Map repositories asked for a map the game lacks when the server names none (a setting's list,
  // each asked at its top; genres/shooter/map_repo.hpp). "": none.
  std::string map_repos;
  // A map the game lacks fetched as its MAP PACK when the server names one (`*mappack` in its
  // server info: only our own server does): that one file instead of the map and each of its
  // sounds and models, from the web address first, then the channel. Off, or a pack that does
  // not come: the files one by one.
  bool fetch_map_pack = true;
  // A map the game lacks fetched from the MAP REPOSITORIES the server names (`*maprepo` in its
  // server info: only our own server does; genres/shooter/map_repo.hpp) before anything is asked
  // of the server: the map's pack, the map, or its package folder, kept as one file. Off
  // (`cl_map_repo 0`), or no repository gives it: the server's own files as above.
  bool fetch_map_repo = true;
  // THE PLAYER'S OWN MAP SITES (`cl_map_sources`; map repositories, addresses apart by spaces,
  // each map asked by its name alone): asked last, for a map the game lacks that the server does
  // not hand out, and for the server's version of one it has. "": none.
  std::string map_sources;
  // Asked instead of `map_sources` for the server's version of a map (its word and the checksum
  // the refusal named), by a page, which reaches no site but its hub: the map's bytes, empty when
  // the hub has none. It may take its time: the caller waits.
  std::function<std::vector<uint8_t>(const std::string& map, uint32_t sum)> version_from;
  // THE MAP'S VERSIONS (shooters_edge/classic/content/map_versions.hpp): the other versions of a
  // map kept from servers before (path in the game, bytes), and the one the first `prespawn` sends:
  // the version this server took last (`remembered`), else the player's own copy, else the next
  // kept one; a version whose checksum is in `refused` (a server that said its map does not match)
  // is passed over, and with none left the server's own is fetched (`keep_version` keeps it hidden
  // beside the player's and returns its path) and sent. `use_map` tells the window which version to
  // draw
  // ("" the player's own copy).
  std::function<std::vector<std::pair<std::string, std::vector<uint8_t>>>(const std::string& map)>
      map_versions;
  std::function<std::string(const std::string& map, uint32_t sum,
                            const std::vector<uint8_t>& bytes)>
      keep_version;
  std::function<void(const std::string& map, const std::string& version)> use_map;
  // The level's map is known and its content is about to be fetched (`maps/<name>.bsp`): what
  // `keep_file` is handed from here on is that map's (the window's map pack keeper).
  std::function<void(const std::string& map_file)> map_begins;
  std::vector<uint32_t> refused;
  MapWanted wanted;  // the version the server's refusal named: only that one is sent
  // The checksum of the version of `map` this server took last (none: never joined it with one),
  // and the version it took this time, remembered once the client is in the game.
  std::function<std::optional<uint32_t>(const std::string& map)> remembered;
  std::function<void(const std::string& server, const std::string& map, uint32_t sum)> keep_choice;
  // THE MAP'S EXTRAS FETCHED, after the looks, only when lacking and only while what they serve is
  // on: its coloured light (`lits/<map>.lit`; none when `maps/<map>.lit` or `maps/lits/<map>.lit`
  // is there; the window's `r_loadlit`) and its place names (`locs/<map>.loc`; `tp_loadlocs`).
  // Off unless asked (the window's join turns them on by those settings).
  bool fetch_lit = false;
  bool fetch_locs = false;
  // A file fetched, handed on to be kept (the window writes it into the game's folder, or into a
  // partial of the archive `origin` names when the server told it: engine/vfs/partial.hpp);
  // `downloaded` holds it either way. `origin` is null for a loose file or a server that did not.
  std::function<void(const std::string& gamedir, const std::string& path,
                     const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin* origin)>
      keep_file;
  // The game's file at `path` ("maps/dm4.bsp") in the server's game folder `gamedir`, empty when
  // it has none. The first `prespawn` carries the map's checksum off it (qw_mapsum.hpp); with
  // no reader or no file it carries 0, and a server that checks its players' maps (most do) drops
  // the client for it: a join always brings a reader (`remote_start` takes the Remote's when it
  // is not set here). Before it, the client reports its player and eyes models' CRC-16 (`setinfo
  // pmodel`, `emodel`) when it has them.
  std::function<std::vector<uint8_t>(const std::string& gamedir, const std::string& path)>
      read_file;
  // A bot at the controls: when set, each move's command is asked of it (the tick) in place of
  // `script`. It may read anything its owner gives it; the client sends what it returns.
  std::function<sh::MoveCmd(int tick)> brain;
  bool voice = false;                          // ask for voice and speak while `talk` says so
  ClientTalk talk = nullptr;                   // null: never speaks
  const std::vector<float>* speech = nullptr;  // 48 kHz mono to speak (null: a voice of its own)
  // A player's own microphone in place of `talk` and `speech`: the samples the window hands in
  // (`QwClientEnd::mic_in`), sent while `mic_talking` (the push-to-talk key held).
  bool live_mic = false;
  // scr_allowsnap: a screenshot the server asks for ("cmd snap") is sent (the window grabs it,
  // `ClientUpload`); false: the server is told no.
  bool allow_snap = true;
  // Who its voice goes to (`voicetarg`: all, team, near or a slot), told to the server at its
  // `begin`; "" leaves the server's own (team). `qw_voice_target` changes it later.
  std::string voice_to;
  ge::classic::content::WebConfig web;  // `cl_http_*`: downloads from a web address
  int seed = 1;
  // Join through the server's node when it offers the native bit (cl_native;
  // games/q1/net/qw_ext.hpp).
  bool native = false;
  // A server behind a home router joined by its session's id at this rendezvous (net/reach.hpp):
  // with `native`, the node is opened through the rendezvous at the start, punched straight or
  // relayed, and the handshake goes through it from the first ask (0: the server is asked as is).
  uint64_t reach_session = 0;
  ge::net::Address rendezvous;
  // A sealed listing's (discovery.hpp's kAdvertSealed): the host the window's account buys the
  // connect token for and its master's tag, asked before the reach (0: an open node).
  uint64_t reach_host = 0, reach_tag = 0;
  uint16_t qport = 1;
  // How long the server may send nothing once connected before the client gives it up, s: a
  // server that quit or crashed, or a link gone, ends the game with a reason (0: never).
  double timeout = 60;
  // The packets shown (`showpackets`, `showdrop`): the channel prints through it (null: none).
  sp::ChannelTrace* trace = nullptr;
  // THE MOVE RATE (`client_move_rate`): `cl_physfps`, moves a second (0: the server's `maxfps`),
  // held to the server's and to at least 10; `cl_physfps_spectator` in its place while watching.
  int physfps = 0;
  int physfps_spectator = 77;
  // THE PACKET RATE (`cl_c2spps`): packets a second (0: one a move; else held to 10..72). A move
  // over the rate is held back, its sequence spent, and rides in the next packet as a backup:
  // never more than two in a row, never one when a move it would carry has an impulse
  // (the new move and the two before it are checked).
  int c2spps = 0;
  int c2s_impulse_backup = 3;  // the moves checked for an impulse; tests set fewer
  // What the join asks the server for, by the player's settings; each game's row reads the ones its
  // protocol has (Quake's: its extension bits).
  bool vweps = true;             // cl_novweps 0: the visible weapons
  bool weapon_state = true;      // cl_pext_weaponprediction: the held weapon's state
  bool predict_teleport = true;  // cl_predict_teleport: the teleport foreseen by the client
};

}  // namespace shooters_edge::net
