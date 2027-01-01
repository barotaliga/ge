// A MATCH SERVED: a game's rules behind the server end (server_end.hpp) on a transport. The rules
// know no client's connection and the end knows no game; this is the server between them, the same
// for every game on this technology. The game hands in its rules as a table of calls on the
// derived type `D` (below) and keeps its own settings, its collision and its transport.
//
// - **A level** (`serve_level`): the rules start on the map's entity text, run three frames of
//   100 ms to let things settle, every entity then linked becomes its number's BASELINE, clients
//   already in are connected to the new match again (one the rules now refuse is dropped), the
//   seated players (`rejoin`) come back in, one more frame runs, and the numbered texts go to the
//   end with the two the server writes itself (0: what a browser is told; 1: the level's id and
//   what a client must hold). The clock never restarts: a second level goes on from the first's.
// - **A frame** (`serve_frame`): datagrams in, then what clients did, in order: a connect was
//   already put to the rules when it came (their refusal is the answer), a first move begins the
//   player and runs, a move runs, a typed command is cut into words for the rules, new info is
//   told, a client gone is told. Then the rules' frames, one each `config.frame_ms` of the clock
//   that passed (kept whole across passes), and what they asked: changed texts, commands to
//   clients, clients to drop, doors that opened or shut, console lines. Then a snapshot for each
//   client due one, and the transport's flush.
// - **What a client is sent** (`serve_view`): its own player's state, and every linked entity but
//   its own that the flags and its eye let through (sight.hpp, pick.hpp), by the game's pick rules.
// - **A restart** (a `map_restart [seconds]` line once its wait is over, 5 s unless named or the
//   server's matches open with a warm-up; or `serve_restart`, at once): the match is put by and
//   started again in place under a new id; clients stay in, are told `map_restart`, and begin
//   again. Other console lines wait in `asked` for the program that owns the server, unless the
//   game takes one itself (`rules_console_line`).
// - **SEATED PLAYERS** (a server's bots, a single-player game's characters): connected and begun by
//   the game itself, with no handshake; `rejoin` lets them in again after a level or a restart,
//   and each command of theirs goes through `serve_command` as a client's does. Their slots are
//   the end's `bots` bits: a browser is told them by name, at a ping of 0.
// - **A player's ping** is the mean time his acknowledged snapshots took, 999 with none.
// - **The menu's pause** (`menupause 1|0`, heard only from a client on this machine): while that
//   client's menu is up and nobody else but seated players is in, the match stands: no rules'
//   frame, no snapshot, the clock held. **Resting** (`resting`, only seated players left) holds
//   it the same way.
//
// ge:summary A match served for any game on the technology: levels, frames, the rules' asks
// ge:summary carried, each client's view, restarts, seated players, the menu's pause
// ge:keywords serve served-match serve_level serve_frame serve_view serve_restart rules-contract
// ge:keywords baseline snapshot map-restart menupause seated-players rejoin ping config-strings
// ge:keywords serverinfo systeminfo frame_ms resting
// ge:skill gen3 net
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/pick.hpp"
#include "gen3/server_end.hpp"
#include "gen3/sight.hpp"
#include "replay/commands.hpp"
#include "replay/watched_wire.hpp"
#include "server/match.hpp"

namespace ge::gen3 {

// The two numbered texts the server writes itself.
inline constexpr int kServeServerInfo = 0, kServeSystemInfo = 1;

// How a player is begun: by his first move (`first`), again by a restart (`again`), or by his
// first move in a level resumed from a save (`resumed`: the save says where and how he is).
enum class ServeBegin : uint8_t { first, again, resumed };

// One `\\key\\value` pair added to an info text.
inline void serve_pair(std::string& info, std::string_view key, std::string_view value) {
  info += '\\';
  info += key;
  info += '\\';
  info += value;
}

// What one client sees now.
template <class Records>
struct ServeView {
  typename Records::Player player = {};
  std::vector<typename Records::Entity> entities;
  uint8_t areas[kAreaBytes] = {};
  int area_bytes = 0;
  int eyes = 0;  // 1, and one more for each portal looked through
};

// THE RULES' TABLE OF CALLS, on `D` (each returns or takes the game's own types):
//   rules_start(restart, seed, server_info)  rules_end()  rules_frame(level_ms)
//   rules_seats() -> int   rules_has(slot) -> bool   rules_forget(slot)
//   rules_connect(slot, info, first) -> refusal ("" lets in)
//   rules_begin(slot, how) (ServeBegin: a first move, begun again by a restart, or the first move
//   of a level resumed from a save, where the game places him from its restored state)
//   rules_move(slot, command, kept)   rules_words(slot, words)   rules_info(slot, info)
//   rules_gone(slot)   rules_console(words) -> bool (known)   rules_phase() -> LobbyPhase
//   What they asked, read and emptied here: rules_changed() (text numbers), rules_text(n),
//   rules_out() and rules_drops() (Text: client, text), rules_out_read(), rules_doors()
//   (entity, open), rules_printed(), rules_console_lines(), rules_fault().
//   The world: rules_entity_max(), rules_entity_count(), rules_linked(n), rules_link_count(n),
//   rules_bounds(n, lo, hi), rules_state(n) (an entity's record, writable: its number is set),
//   rules_pick(n) (PickEnt), rules_player(slot) (a player's record, as the client is sent it),
//   rules_eye(player) (PickEye). Its words: rules_info_pairs(info) and rules_system_pairs(info)
//   (each adds its pairs with serve_pair; the info's last is the match's phase as the game's shell
//   words it, `status`), rules_tail(slot, parts) (what a client of ours said behind a message's
//   end, tail.hpp; a game without one passes it over), rules_no_info(slot), rules_warmup_opens(),
//   rules_warmup_until(level_ms), rules_console_line(line, words) -> bool. A slot's lines for
//   browsers: rules_score(slot), rules_name(slot), rules_set_ping(slot, ms). The transport:
//   serve_end() -> ServerEnd<G>& (and const), serve_admit() (the transport's say on a client asking
//   in, a function the served match sets), pump_in(now_us), pump_out(now_us). Its settings:
//   `config.frame_ms` (the rules' step), `config.seed`, `config.host_name`, `config.keywords`,
//   `config.version`. Optional: `rules_restore(level_ms) -> bool` for a game that keeps saves
//   (`serve_level_resumed`); `rules_unseen(copy)` marks a snapshot's copy of an entity its pick
//   rules send unseen. And `D::kPick`, the game's PickRules. The templates are defined in
//   serve_impl.hpp: a game includes it in the one file that holds its calls.
//
// `D` the game's served match (it derives from this), `G` its end's game (server_end.hpp),
// `Text` a line the rules send a client (its `client` and `text`).
template <class D, class G, class Text>
struct Serve {
  using View = ServeView<typename G::Records>;

  bool running = false;
  bool resting = false;  // only seated players left: the clock stands, the port is still read
  // THE MENU'S PAUSE: the slot whose window asked it (-1: none), and whether the match stands for
  // it now (only that one person in).
  int held_by = -1;
  bool paused = false;
  double timescale = 1;  // the game's speed, told in the system info: a client's clock follows
  std::string map_name;
  std::string entities;     // the level's entity text, for a restart
  int32_t time = 0;         // the level clock, ms
  int64_t residual_us = 0;  // clock passed that no frame has run yet
  int64_t last_us = -1;
  int32_t next_id = 1;
  int32_t restart_at = 0;  // the level time a restart asked with a wait runs at (0: none waits)
  uint32_t starts = 0;
  Sight sight;
  // Each entity's reach, worked out again when its link count or its box moved. The count alone
  // is not enough: a slot freed and used again counts from nothing, so one event after another in
  // one slot would all be judged by where the first one was.
  std::vector<SightReach> reach;
  std::vector<std::array<ge::shooter::Vec3f, 2>> reach_box;
  std::vector<int32_t> reach_link;
  Picked picked;                     // the last view's pick, kept so it does not allocate again
  std::vector<uint8_t> forget_drop;  // a slot whose old client the rules already heard leave
  // A level resumed from a save: the slots whose next begin is the one the save describes.
  uint64_t resume_left = 0;
  // What the rules asked of the program that owns the server, a console line each, and what they
  // printed.
  std::vector<std::string> asked;
  std::string printed;
  // With `keep_told`: every line the rules told a client (or everyone, -1) since whoever reads
  // them last cleared them.
  bool keep_told = false;
  bool tell_watched = true;  // sv_demo_inputs
  std::vector<Text> told;
  // Every player's command the rules were handed in the last `serve_frame`, in order, for a
  // recording's commands track; started over each frame.
  std::vector<ge::replay::PlayerCommand> commands;
  // THE COMMANDS OF THE PLAYER A SPECTATOR FOLLOWS (replay/watched_wire.hpp), to a client that
  // asked for them: a game whose rules say whom a slot follows has `rules_watches(slot)` (-1:
  // nobody) and `rules_more_commands()`, the frame's commands of players no client plays.
  std::vector<ge::replay::WatchedSender> watched;  // a client's each
  std::string fault;  // the rules could not go on: the match is stopped
  // The seated players let in again once a level or a restart has let the clients in (true: a
  // restart). Unset: none.
  std::function<void(bool restart)> rejoin;
  int phase_told = -1;  // the match's phase last put in the server info (`status`)
  uint64_t frames = 0, snapshots = 0, entities_sent = 0, entities_kept_back = 0, restarts = 0;

  // The served match's state sized for `max_entities` and `max_clients`, and the end's `admit`
  // put to the rules. Called once the transport is open.
  void serve_open(int max_entities, int max_clients);
  // Starts `name`: its entity text `text` and visibility `map` (null: everything is seen); the
  // game's collision is set before. False with `fault` when the rules cannot start on it.
  bool serve_level(std::string_view name, std::string_view text, const ge::bsp::Map* map);
  // The same level started, then a save laid over it: once the settle frames have run the game's
  // `rules_restore(level_ms)` replaces its state (entities, players, its seated players, the
  // campaign's) and names the saved level time. The clock jumps to it, this once; baselines are
  // taken after; each player's first begin is `ServeBegin::resumed`. False with `fault` when the
  // restore fails or the game keeps no saves (it has no `rules_restore`).
  bool serve_level_resumed(std::string_view name, std::string_view text, const ge::bsp::Map* map);
  void serve_restart();
  ge::server::LobbyPhase serve_phase() const;
  // The rules' settings were changed by their owner: the two texts written again, told if moved.
  void serve_settings_told();
  // A line typed at the server's own console, put to the rules.
  void serve_console(std::string_view line);
  // What the rules asked since the last look carried, and their console lines run.
  void serve_carry();
  void serve_run_console();
  // What `slot`'s client sees now; false for a slot with no player in the match.
  bool serve_view(int slot, View& view);
  // One pass at the caller's clock.
  void serve_frame(int64_t now_us);
  // What the server tells of itself to whoever asks.
  std::string serve_server_info() const;

 private:
  D& d() { return static_cast<D&>(*this); }
  const D& d() const { return static_cast<const D&>(*this); }
  void run_frame(int32_t step_ms);
  void write_own_strings(bool tell);
  void ask_restart(const std::vector<std::string>& words);
  std::string ask_in(int slot, const std::string& info, bool first_time);
  void take_events();
  void hold_for_menu();
  void hear_watched(bool stepped);
  const SightReach& reach_of(int number);
  void fill_game_state();
  bool start_rules(bool restart);
  bool level_from(std::string_view name, std::string_view text, const ge::bsp::Map* map,
                  bool resumed);
};

// A slot's ping: the mean time its acknowledged snapshots took, 999 with none.
template <class G>
int32_t serve_ping(const ServerSlot<G>& slot);

}  // namespace ge::gen3
