// QUAKE III ARENA SERVED: one match's rules (`server::Q3Game`) behind the server end on a
// transport (`Q3Host`). The rules know no client's connection and the end knows no game; this
// is the server between them, and all of it: what the original program's server does around its
// game module, in our own shape.
//
// - **A level** (`q3_serve_level`): the rules start on the map's entity text and collision, run
//   three frames of 100 ms to let things settle, every entity then linked becomes its number's
//   BASELINE, clients already in are connected to the new match again (one the rules now refuse
//   is dropped), one more frame runs, and the numbered texts go to the end with the two the
//   server writes itself (0: what a browser is told; 1: the level's id and what a client must
//   hold). The clock never restarts: a second level goes on from the first's time.
// - **A frame** (`q3_serve_frame`): datagrams in, then what clients did, in order: a connect
//   was already put to the rules when it came (their refusal is the answer), a first move begins
//   the player and runs, a move runs, a typed command is cut into words for the rules, new info is
//   told, a client gone is told. Then the rules' frames, one each `frame_ms` (50: twenty a
//   second) of the clock that passed, and what they asked: changed texts, commands to clients,
//   clients to drop, doors that opened or shut, console lines. Then a snapshot for each client
//   due one, and the node's flush.
// - **What a client is sent** (`q3_serve_view`): its own player's state, and every linked entity
//   but its own that is not kept from it by a flag (nobody's, one client's alone, everyone's but
//   one's) and that it is always sent (the broadcast flag) or sees from its eye (q3_sight.hpp).
//   A portal's surface seen adds what is seen from the portal's far point, unless the surface
//   names a range and the eye is beyond it. In rising number order, each once.
// - **A restart** (a `map_restart [seconds]` line once its wait is over, 5 s unless named or the
//   server's matches open with a warm-up; or `q3_serve_restart`, at once): the match is put
//   by and started again in place under a new id; clients stay in, are told `map_restart`, and
//   begin again. Other console lines the rules ask for (the next map, a kick, a vote's setting)
//   are the program's that owns this: they wait in `asked`. The single-player report
//   (`postgame ...`) is sent to the player it names, as a command, when they play on this machine
//   (the window that started the server shows it); nobody else is told.
// - **A player's ping** is the mean time his acknowledged snapshots took, 999 with none.
// - **The menu's pause** (`menupause 1|0`, a command only a client on this machine is heard
//   say, and only our window sends it): while that client's menu is up and nobody else but the
//   server's own bots is in, the match stands as a game of one's own does under its menu: no
//   rules' frame, no bot's thought, no snapshot, the clock held, nobody timed out. Another person
//   coming in, the menu shut, or the one who asked leaving lets it run again (`Q3Serve::paused`).
//
// ge:summary Quake III Arena served: the rules behind the server end, levels, frames, what each
// ge:summary client is sent, restarts, the rules' texts, commands and drops carried
// ge:keywords q3 serve q3serve host server match rules q3game baseline snapshot visibility portal
// ge:keywords broadcast single-client map-restart config-strings serverinfo systeminfo ping
// ge:keywords q3_serve_open q3_serve_level q3_serve_frame q3_serve_view q3_serve_restart sv_fps
// ge:keywords postgame single-player-report this-machine menupause menu-pause sv_paused
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/pick.hpp"
#include "replay/commands.hpp"
#include "server/match.hpp"
#include "shooters_edge/q3/net/q3_host.hpp"
#include "shooters_edge/q3/net/q3_sight.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"

namespace shooters_edge::net {

struct Q3ServeConfig {
  Q3HostConfig host;
  server::Q3Settings rules;  // max_clients is taken from host.server
  int32_t frame_ms = 50;     // the rules' step
  uint32_t seed = 1;         // the rules' random numbers, moved on at each start
  std::string host_name = "Shooter's Edge";
  // Told in the server info when not empty: free words a browser may filter on, and the
  // program's name and version.
  std::string keywords, version;
};

// What one client sees now.
struct Q3View {
  ge::classic::Q3PlayerState player = {};
  std::vector<Q3EntityState> entities;
  uint8_t areas[ge::gen3::kAreaBytes] = {};
  int area_bytes = 0;
  int eyes = 0;  // 1, and one more for each portal looked through
};

struct Q3Serve {
  Q3ServeConfig config;
  Q3Host host;
  std::unique_ptr<server::Q3Game> game;
  server::Q3Collide collide;
  Q3Sight sight;
  bool running = false;
  // ONLY BOTS LEFT (the core's `sv_bots_rest`): the level's clock stands and no frame of the
  // rules runs; the port is still read, so the next person's connection is taken.
  bool resting = false;
  // THE MENU'S PAUSE: the slot whose window asked it (`menupause 1`; -1: none), and whether the
  // match stands for it now (only that one person in). Standing, the clock is held as resting.
  int held_by = -1;
  bool paused = false;
  // The game's speed (the core's `timescale`), told in the system info: a client's clock follows.
  double timescale = 1;
  std::string map_name;
  std::string entities;     // the level's entity text, for a restart
  int32_t time = 0;         // the level clock, ms
  int64_t residual_us = 0;  // clock passed that no frame has run yet
  int64_t last_us = -1;
  int32_t next_id = 1;
  int32_t restart_at = 0;  // the level time a restart asked with a wait runs at (0: none waits)
  uint32_t starts = 0;
  // Each entity's reach, worked out again when its link count moved.
  std::vector<Q3Reach> reach;
  std::vector<int32_t> reach_link;
  ge::gen3::Picked picked;           // the last view's pick, kept so it does not allocate again
  std::vector<uint8_t> forget_drop;  // a slot whose old client the rules already heard leave
  // What the rules asked of the program that owns the server, a console line each, and what they
  // printed.
  std::vector<std::string> asked;
  std::string printed;
  // With `keep_told`: every line the rules told a client (or everyone, -1) since whoever reads
  // them last cleared them (the broadcast, q3_serve_tv.hpp).
  bool keep_told = false;
  std::vector<server::Q3ClientText> told;
  // Every player's command the rules were handed in the last `q3_serve_frame`, in order, for a
  // recording's commands track (`ServerGame::tv_commands`): its length the time since that
  // player's command before (0 for a player's first), the angles in degrees as the client sent
  // them, the moves as sent (127 full), the weapon wanted as the choice. Started over each frame.
  std::vector<ge::replay::PlayerCommand> commands;
  std::vector<int32_t> command_time;  // each slot's last command's server time (-1: none yet)
  std::string fault;                  // the rules could not go on: the match is stopped
  // Players the server seats itself (its bots, q3_serve_bots.hpp), let in again once a level or a
  // restart has let the clients in: true at a restart. Unset: none.
  std::function<void(bool restart)> rejoin;
  int phase_told = -1;  // the match's phase last put in the server info (`status`)
  uint64_t frames = 0, snapshots = 0, entities_sent = 0, entities_kept_back = 0, restarts = 0;
};

// The server end opened on `socket` with no level yet: clients may connect and are sent nothing
// but empty snapshots until one starts. A `serve.game` made before the call is kept with its
// settings (an owner binds them to its console); else the rules are made with `config.rules`.
bool q3_serve_open(Q3Serve& serve, ge::net::Transport& socket, const Q3ServeConfig& config,
                   std::string& error);
// Starts `map_name`: `entities` its entity text, `collide` the collision it is played through,
// `map` its visibility (null: everything is seen). Both must outlive the level. False with
// `serve.fault` when the rules cannot start on it.
bool q3_serve_level(Q3Serve& serve, std::string_view map_name, std::string_view entities,
                    const server::Q3Collide& collide, const ge::brush::Map* map);
void q3_serve_restart(Q3Serve& serve);
// The match's phase as the rules hold it: warm-up until they start the match, the countdown, the
// match, the scores once they end it. The server info carries it as `status` in the words every
// game's server says it (server/match_rules.hpp's phase_status), so a client records the match on
// its own (client/match_auto.hpp); the server core reads it too (sv_autorecord).
ge::server::LobbyPhase q3_serve_phase(const Q3Serve& serve);
// One pass at the caller's clock.
void q3_serve_frame(Q3Serve& serve, int64_t now_us);
// Player `n`'s command `cmd` run by the match now, and kept on `out` as a recording's commands
// track holds it (as `Q3Serve::commands` keeps the clients'): the server's own bots hand theirs
// in through it.
void q3_serve_command(Q3Serve& serve, int n, const ge::classic::Q3Command& cmd,
                      std::vector<ge::replay::PlayerCommand>& out);
// What `slot`'s client sees now; false for a slot with no player in the match.
bool q3_serve_view(Q3Serve& serve, int slot, Q3View& view);
// The rules' settings were changed by their owner: the two texts the server writes itself are
// written again and, when one moved, told to the clients.
void q3_serve_settings_told(Q3Serve& serve);
// A line typed at the server's own console, put to the rules.
void q3_serve_console(Q3Serve& serve, std::string_view line);
// A line the hosted rules asked for that the server does not run itself (a mod's `addbot` from its
// bot_minplayers), put back to the rules' own console as the server's console runs a command it
// does not know. False when no mod's rules run or they do not know it either.
bool q3_serve_rules_take(Q3Serve& serve, std::string_view line);

}  // namespace shooters_edge::net
