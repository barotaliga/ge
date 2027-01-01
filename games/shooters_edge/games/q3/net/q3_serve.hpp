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
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/pick.hpp"
#include "gen3/serve.hpp"
#include "replay/commands.hpp"
#include "server/match.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_sight.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/net/gen3_voice.hpp"

namespace shooters_edge::net {

// What a player's command names (`PlayerCommand`), for recordings, broadcasts and spectators: its
// buttons from bit 0 up, its weapons from number 1 up, as the game's own.
inline constexpr const char* kQ3CommandButtons =
    "attack talk use_holdable gesture walking affirmative negative get_flag guard_base patrol "
    "follow_me any";
inline constexpr const char* kQ3CommandWeapons =
    "gauntlet machinegun shotgun grenade_launcher rocket_launcher lightning railgun plasma bfg "
    "grappling_hook";

struct Q3ServeConfig {
  Q3HostConfig host;
  server::Q3Settings rules;  // max_clients is taken from host.server
  int32_t frame_ms = 50;     // the rules' step
  uint32_t seed = 1;         // the rules' random numbers, moved on at each start
  std::string host_name = "Shooter's Edge";
  std::string ruleset;  // sv_ruleset: the ruleset everyone keeps to ("" any; server/admission)
  // Told in the server info when not empty: free words a browser may filter on, and the
  // program's name and version.
  std::string keywords, version;
};

// What one client sees now.
using Q3View = ge::gen3::ServeView<Q3Records>;

// The kit's served match (gen3/serve.hpp) with Quake III Arena's rules in it: the generic state
// (levels, clock, sight, asks, counters) is the base's; the rules, the transport and the calls
// the base makes on them are here, defined in q3_serve.cpp.
struct Q3Serve : ge::gen3::Serve<Q3Serve, Q3EndGame, server::Q3ClientText> {
  Q3ServeConfig config;
  Q3Host host;
  std::unique_ptr<server::Q3Game> game;
  server::Q3Collide collide;
  std::vector<int32_t> command_time;  // each slot's last command's server time (-1: none yet)
  // The seated bots hear what the rules told the players, just before it goes to the clients and is
  // let go of. Unset: no bots listen.
  std::function<void()> bots_hear;
  Gen3VoiceDesk voice;  // the players' voice chat (net/gen3_voice.hpp)
  std::span<const ge::replay::PlayerCommand> bot_commands;  // the seated bots', of this frame

  // Who an entity is sent to: the game's flag bits, a portal's range, the snapshot's cap.
  static constexpr ge::gen3::PickRules kPick = {
      .flags = {.to_nobody = server::kQ3SvNoClient,
                .to_one = server::kQ3SvSingleClient,
                .to_all_but_one = server::kQ3SvNotSingleClient,
                .client_mask = server::kQ3SvClientMask,
                .to_everyone = server::kQ3SvBroadcast,
                .portal = server::kQ3SvPortal,
                .stand_in = 0,
                .stand_in_many = 0},
      .portal_range = true,
      .unseen = false,
      .cap = kQ3SnapshotEntities};

  // The rules' table of calls the kit's served match makes (gen3/serve.hpp names each).
  void rules_start(bool restart, uint32_t seed, std::string server_info);
  void rules_end();
  void rules_frame(int32_t level_ms);
  int rules_seats() const;
  bool rules_has(int slot) const;
  void rules_forget(int slot);
  std::string rules_connect(int slot, std::string info, bool first);
  void rules_begin(int slot, ge::gen3::ServeBegin how);
  void rules_move(int slot, const ge::classic::Q3Command& cmd,
                  std::vector<ge::replay::PlayerCommand>& kept);
  void rules_words(int slot, const std::vector<std::string_view>& words);
  void rules_tail(int slot, std::string_view parts);
  void rules_info(int slot, std::string info);
  void rules_gone(int slot);
  bool rules_console(const std::vector<std::string_view>& words);
  ge::server::LobbyPhase rules_phase() const;
  std::vector<int32_t>& rules_changed();
  const std::string& rules_text(int32_t n) const;
  std::vector<server::Q3ClientText>& rules_out();
  std::vector<server::Q3ClientText>& rules_drops();
  void rules_out_read();
  std::vector<server::Q3Game::PortalChange>& rules_doors();
  std::string& rules_printed();
  std::vector<std::string>& rules_console_lines();
  std::string& rules_fault();
  int rules_entity_max() const;
  int rules_entity_count() const;
  bool rules_linked(int n) const;
  int32_t rules_link_count(int n) const;
  void rules_bounds(int n, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) const;
  Q3EntityState& rules_state(int n);
  const Q3EntityState& rules_state(int n) const;
  ge::gen3::PickEnt rules_pick(int n) const;
  ge::classic::Q3PlayerState rules_player(int slot) const;
  ge::gen3::PickEye rules_eye(const ge::classic::Q3PlayerState& player) const;
  void rules_info_pairs(std::string& info) const;
  void rules_system_pairs(std::string& info) const;
  bool rules_no_info(int slot) const;
  bool rules_warmup_opens() const;
  void rules_warmup_until(int32_t level_ms);
  bool rules_console_line(const std::string& line, const std::vector<std::string>& words);
  int32_t rules_score(int slot) const;
  const std::string& rules_name(int slot) const;
  void rules_set_ping(int slot, int32_t ms);
  // The player `slot` follows watching; -1: he plays, flies free or reads the scores.
  int rules_watches(int slot) const;
  std::span<const ge::replay::PlayerCommand> rules_more_commands() const { return bot_commands; }
  Q3ServerEnd& serve_end() { return host.end; }
  const Q3ServerEnd& serve_end() const { return host.end; }
  std::function<std::string(int, const std::string&)>& serve_admit() { return host.admit; }
  void pump_in(int64_t now_us);
  void pump_out(int64_t now_us);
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
                    const server::Q3Collide& collide, const ge::bsp::Map* map);
void q3_serve_restart(Q3Serve& serve);
// The match's phase as the rules hold it: warm-up until they start the match, the countdown, the
// match, the scores once they end it. The server info carries it as `status` in the words every
// game's server says it (server/match_rules.hpp's phase_status), so a client records the match on
// its own (client/demos/match_auto.hpp); the server core reads it too (sv_autorecord).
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
