// THE RULES RUNNER: what a host holds to run a game's rules, whatever program form they come in
// (docs/shooters-edge.md § The rules runner). A runner is a table of calls (`RunnerCalls`) and the
// runner's own state behind it; the host, the campaign and the dedicated server call through the
// table and read `RulesCommon`, the part every runner keeps alike: the loop the rules step, the
// lists, the clients' info, the message sink the wire sends from, the console, the map change
// asked for and the rules' world (rules_world.hpp). Quake's QC server
// (games/q1/server/qc_server.hpp, `qc_runner`) was the first runner; each program form is a new
// table over the same common part, so nothing that holds a runner names QC.
//
// A call through the table is one indirect call per entry point (a frame, a connect, a console
// line), never per entity: the frame's path inside the runner is unchanged.
//
// C++ MODS ON TOP (`RulesMods`, docs/mods.md § On the server): the host puts loaded mod tables in
// `RulesCommon::mods` before a map starts; `start` then lays each mod's seam (sim/mod_host.hpp)
// over the program the runner made the loop with, the first named lowest, so every hook runs the
// rules' own function first and each mod's after it in the order named, and runs each mod's
// match_start once the map's entities are spawned. A mod's state lives for one map, as the
// rules' own globals do. Its log lines go to the server console after each call. A runner whose
// rules keep their own entities off the loop's program seam lays the mods over them itself
// (`own_mods`: Quake II's, q2_mods.hpp); one with neither refuses a mod at `start`.
//
// ge:summary The rules runner: the table of calls a host runs a game's rules through, and the
// ge:summary common part every runner keeps (the loop, the lists, the sink, the world)
// ge:keywords rules-runner runner runner-calls rules-common qc-runner host start connect drop
// ge:keywords frame console-line client-command user-info pause carry map-change program-form
// ge:keywords rules-mods mod-package mods_start rules_hash program-seam own-screens own-words
// ge:keywords easy-jump speedjump-aid air-law
// ge:skill quakec shooter
// ge:test tests/shooters_edge_rules_runner_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "console/cvar.hpp"
#include "quakec/entity_text.hpp"
#include "shooter/client.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/rjump_assist.hpp"
#include "shooter/speedjump_assist.hpp"
#include "shooters_edge/server/messages.hpp"
#include "shooters_edge/server/rules_world.hpp"
#include "shooters_edge/sim/mod_host.hpp"

namespace ge::quakec {
struct Vm;
}  // namespace ge::quakec

namespace ge::bsp {
class BrushTracer;
struct Map;
}  // namespace ge::bsp

namespace shooters_edge::server {

namespace sh = ge::shooter;
namespace pg = ge::quakec;

constexpr int kLightStyles = 64;

// The change a console line asks for: `map` a new game, `changelevel` the next map with the
// players' parms carried (SetChangeParms), `restart` the same map with the parms it was entered
// with.
enum class MapChange : uint8_t { new_game, change_level, restart };

// What the server keeps of one client (the player is entity slot + 1).
// The blow a player took this frame (client_data.hpp): its blood and armour, each 0..255, and
// where it came from.
struct ClientBlow {
  bool hit = false;
  int armor = 0, blood = 0;
  int by = 0;  // the edict that struck: a missile, a monster, 0 the world
  sh::Vec3f from;
};

struct ClientInfo {
  bool active = false;
  bool spectator = false;
  bool bot = false;
  bool own_bot = false;  // a bot the rules made themselves (a module's add_bot)
  int userid = 0;
  std::vector<std::pair<std::string, std::string>> userinfo;  // in the order set
  float spawn_parms[16] = {};
  std::string stuff;  // stuffcmd text waiting for its newline
  bool drop = false;  // a stuffed "disconnect": dropped after the current call
  std::string address = "loopback";
  int ping_ms = 0;
  int protocol = 0;       // a classic client's protocol (Quake II's 34, 35, 36); 0 ours or a bot
  double entered_at = 0;  // the server's time it connected, s (the scoreboard's minutes)
  uint32_t unseen_deaths = 0;  // WorldClient's: his own kills he stood up from at once
  ClientBlow blow;             // this frame's (client_data.hpp)
};

struct StaticEntity {
  int modelindex = 0;
  float frame = 0, colormap = 0, skin = 0;
  sh::Vec3f origin, angles;
  pg::EntityExtras extras;
  float scale = 1;  // the program's size for it at makestatic (1 as built)
};

// A map as a runner starts it: the shooter plugin's (shooter/map_spec.hpp).
using sh::MapSpec;
// A map by name: `out` filled. The loader owns whatever the spec's models point into, and keeps it
// until its next call (a host drops the old map's server before asking for the next).
using MapLoader = bool (*)(void* ctx, const std::string& name, MapSpec& out, std::string& error);

// The C++ mods on top of the rules: the tables the host loaded (it keeps each library open while
// the runner lives), lowest first, and this map's host of each (made at `start`).
struct RulesMods {
  std::vector<const ge_mod_v1*> tables;
  // The packages the tables came from, when the host loaded them (else empty): a package loaded
  // as its wasm32 module has a null table here and is hosted from its module.
  std::vector<const ge::mod::LoadedMod*> packages;
  std::vector<std::unique_ptr<ge::mod::wasm::WasmMod>> instances;  // the modules' own, by mod
  std::vector<std::string> names;  // each table's name, for the console's lines
  uint32_t seed = 1;               // mod k's stream is seeded with seed + k
  std::vector<std::unique_ptr<sim::ModHost>> hosts;
};

// A user info or server info value; "" when unset.
std::string info_value(const std::vector<std::pair<std::string, std::string>>& info,
                       const std::string& key);
// Sets one; true when the value changed (the old one in `old`).
bool set_info_value(std::vector<std::pair<std::string, std::string>>& info, const std::string& key,
                    const std::string& value, std::string& old);

// The slot a runner's `pause` is given for the server's own pause and unpause (a timeout in the
// match, engine/server/timeout.hpp): every runner pauses and unpauses whoever is left.
constexpr int kPauseByServer = -2;

// A game's episodes: its start map and each episode's first map, in order (episode k's bit is
// 1 << k). An empty start map keeps no order.
struct EpisodeOrder {
  std::string start_map;
  std::vector<std::string> first_maps;
};

// What every runner keeps alike: what the host, the wire and the bots read, and the hooks the
// host sets.
struct RulesCommon {
  sh::Server sv;
  ge::console::Cvars cvars{true};  // the settings the rules register and the console sets

  std::string map_name;
  std::vector<std::string> models;       // the model list; [0] ""
  std::vector<std::string> sounds;       // the sound list; [0] ""
  std::vector<std::string> vwep;         // the visible-weapon list
  std::vector<pg::EntityExtras> extras;  // by entity: alpha and colormod
  std::vector<StaticEntity> statics;
  std::string lightstyles[kLightStyles];
  ClientInfo clients[sh::kMaxClients];
  std::vector<std::pair<std::string, std::string>> serverinfo, localinfo;
  // Counted each time a setting the move reads or a `serverinfo` key may have changed: the
  // protocol's server tells its clients what did (`qw_tell_settings`, Quake II's `tell_info`).
  uint32_t settings_changes = 0;

  MessageSink out;                    // what the network builtins wrote (messages.hpp)
  std::vector<std::string> console;   // the server console's lines, in order
  std::vector<std::string> frag_log;  // the rules' frag lines (logfrag), one a frag

  std::string stop_reason;  // why the map stopped (error / objerror)
  // What of the map did not start as made ("" all of it did), a line for whoever plays or hosts it.
  std::string load_note;
  std::string pending_map;  // a `map`, `changelevel` or `restart` console line: the change made
  MapChange pending_change = MapChange::new_game;  // which of the three `pending_map` is
  // The program's own `changelevel` asked for it (once a map), not someone at the console.
  bool changelevel_queued = false;

  // The flags a game carries from map to map (the program's `serverflags`, written at each map's
  // start; a campaign's runes). The host keeps them across a level change.
  float serverflags = 0;

  // The map's visibility and hearing sets: whether `to` is in the set of `from` (`see` false: the
  // hearing set). Null until the map carries them (M18b): every point is in every set.
  bool (*vis)(void* ctx, sh::Vec3f from, sh::Vec3f to, bool see) = nullptr;
  // Whether an eye at `eye` may see any of the box `lo`..`hi`: what a client is sent goes by this,
  // so a body half round a corner is there before its middle is. Null: every box is seen.
  bool (*vis_box)(void* ctx, sh::Vec3f eye, sh::Vec3f lo, sh::Vec3f hi) = nullptr;
  void* vis_ctx = nullptr;  // both hooks'

  // Lag compensation: called before (`begin`) and after a trace a player shoots (traceline or
  // tracebox whose pass entity, or its owner, is a client) so the protocol's server can move the
  // other players to where the shooter saw them and back. Null: traces see the players as they
  // are (genres/shooter/antilag.hpp). `lag_level` is sv_antilag: 1 rewinds
  // only the traces the rules mark (64 added to the trace's kind), 2 every traceline too.
  void (*lag_rewind)(void* ctx, int shooter, bool begin) = nullptr;
  void* lag_ctx = nullptr;
  int lag_level = 0;
  // sv_antilag_cover: a rewound line that meets a player who has reached cover from it since is
  // traced again with everyone where he is (`lag_trace`).
  bool lag_cover = false;

  // A player's line neither the rules nor the server's own words took, asked of the host before
  // "Bad user command" is printed (the match's `stats`, `teamstats`, `laststats`): true when the
  // host answered it. Null: every such line is a bad command.
  bool (*word_left)(void* ctx, int slot, const std::string& line) = nullptr;
  void* word_left_ctx = nullptr;

  // What the rules show everyone else (rules_world.hpp): filled at the map's start and at the end
  // of each call that changes it.
  RulesWorld world;

  // The rocket jump helper's waiting requests, a seat each (rjump_rules.hpp).
  sh::RjumpSeat rjumps[sh::kMaxClients];

  // THE VIEWS THE RULES TURNED this frame (a program's `fixangle`: a teleport, a spawn), for the
  // protocol's server to send each its `setangle` (games/q1/net/qw_server.cpp), which clears them.
  // A turn of a player alive at the last frame's end and still alive is a TELEPORT (the high-lag
  // teleport's kind 1, shooters_edge/classic/protocol/lag_turn.hpp), any other a RESPAWN (2).
  struct Turn {
    bool on = false;
    bool teleport = false;
    sh::Vec3f angles;
    uint32_t count = 0;  // the turns so far (`tell_turn`), for a client that reads them itself
  };
  // RULES THAT TURN A VIEW BY AN OFFSET added to the view a command names (`turns_by_offset`): each
  // turn is told once, by `tell_turn` with the offset it leaves, and a client that makes the told
  // view its own counts it (`sh::Packet::turns_taken`). A command's view is then what it names less
  // the offset its client had taken (`taken_offset`) plus the rules' own: right for a command made
  // before the turn reached him as for one made after, wherever his mouse has moved since. Nothing
  // is guessed from where a command looks.
  bool turns_by_offset = false;
  float pitch_limit = 0;  // how far up or down the rules let a view look, degrees; 0: they say none
  void tell_turn(int slot, bool teleport, sh::Vec3f angles);
  void tell_turn(int slot, bool teleport, sh::Vec3f angles, const int16_t (&offset)[3]);
  // The offset (65536ths of a turn) as of `slot`'s turn number `taken`: none before his first; one
  // older than those kept reads as the oldest kept.
  void taken_offset(int slot, int64_t taken, int16_t (&offset)[3]) const;
  static constexpr uint32_t kTurnsKept = 64;
  int16_t turn_offsets[sh::kMaxClients][kTurnsKept][3] = {};  // by a turn's number
  Turn turns[sh::kMaxClients];
  bool alive[sh::kMaxClients] = {};  // each player alive at the last frame's end
  // The turns of `edicts` (its players at 1..kMaxClients) whose `fixangle` is set, kept; the flag
  // cleared and the view set to the angles, as the frame ends.
  void take_turns();

  bool map_stopped = false;  // error / objerror: the map is over (`stop_reason` says why)
  bool paused = false;

  RulesMods mods;  // C++ mods on top (none: the rules alone, every hash as before)

  // BOTS THE RULES MAKE THEMSELVES (a compiled module's add_bot): the host that serves the rules
  // is asked before a slot is taken (`take`: true when the slot is free on its side too, which it
  // then shows as a player with `userinfo`), told when one goes (`leave`) and when a key of its
  // user info changes that every client sees (`info`). Null: the rules' own free slots decide and
  // nobody else is told.
  enum class BotSeat : uint8_t { take, leave, info };
  bool (*bot_seat)(void* ctx, BotSeat what, int slot, const std::string& key,
                   const std::string& value) = nullptr;
  void* bot_ctx = nullptr;
};

// One setting every runner of a Quake mod registers beside the move's and the loop's own.
struct ModSetting {
  const char* name = nullptr;  // null: the move's and the loop's own stand here
  const char* fallback = "";
  const char* help = "";
  const char* values = "";
  ge::console::CvarKind kind = ge::console::CvarKind::number;
  bool info = false;              // published in the server info
  bool archive = false;           // kept in the config the window saves
  const char* related = nullptr;  // the related settings, split by spaces (null none)
};

// Those settings in the order they are registered, the move's and the loop's own at the row with
// no name; what the server's check reads for the settings a mod has.
std::span<const ModSetting> mod_settings();

// The settings every runner of a Quake mod registers (the match's rules, the move's and the
// loop's, the server's own), their defaults `loop`'s; and their values written into `set`: every
// one (`live_only` false, a map starting) or the move's alone (between frames).
void add_mod_settings(RulesCommon& s, const sh::ServerSettings& loop);
void settings_from_cvars(const RulesCommon& s, sh::ServerSettings& set, bool live_only);
// A setting changed between frames: the move's own written into the running server and, on a map of
// brushes, the trace's rules set to the collision now played (`tracer`, null on a map of hulls).
void apply_settings(RulesCommon& s, ge::bsp::BrushTracer* tracer);

// A QUAKEWORLD SERVER'S STATE ACROSS A MAP CHANGE: what a mod keeps in the server rather than in
// its own memory survives the change, as a QuakeWorld server keeps it: every setting not at its
// default (a match mod's mode, its own memory settings), the local info and the server info,
// from the rules ending into the next map's (made, not yet started). Only between runners of
// the same program form ("qc", "qvm"); false (nothing carried) otherwise. A setting named in
// `owned` is the server's own (its config's, a vote's put back) and is not carried.
bool carry_server_state(const RulesCommon& from, const char* from_form, RulesCommon& to,
                        const char* to_form,
                        const std::map<std::string, std::string>* owned = nullptr);

enum class CommandResult : uint8_t { mod, server, bad };

// The calls a runner answers. `rules` is the runner's own state (`RulesRunner::rules`).
struct RunnerCalls {
  const char* form;  // the program form it runs ("qc")
  // A map loaded, its spawn functions run; false with `error` when the map cannot start.
  bool (*start)(void* rules, const MapSpec& map, std::string& error);
  // A player or spectator takes a slot, carrying `parms` (16) from the last map or null.
  void (*connect)(void* rules, int slot, const std::string& name, bool spectator, bool bot,
                  const float* parms);
  void (*drop)(void* rules, int slot);
  // One server frame over the frame's packets, in slot order.
  void (*frame)(void* rules, const sh::Packet* packets, int count);
  // A client's command line; a console line (false when nothing took it).
  CommandResult (*client_command)(void* rules, int slot, const std::string& line);
  bool (*console)(void* rules, const std::string& line);
  void (*user_info)(void* rules, int slot, const std::string& key, const std::string& value);
  bool (*pause)(void* rules, int slot, bool pause);  // true when the pause changed
  // The players' state kept across a level change (before the next `start`).
  void (*carry)(void* rules);
  void (*destroy)(void* rules);  // null: the runner does not own its state
  // The rules run on the loop's program seam (sv.program), so C++ mods can stack on them.
  bool program_seam = false;
  // Rules that keep their own entities off the seam lay the mods over them themselves: a host of
  // each of `mods.tables` in `mods.hosts`, each match_start run (null: they take no mods).
  bool (*own_mods)(RulesCommon& common, std::string& error) = nullptr;
  // The rules draw their own screens (a scoreboard, an inventory) through the status layout their
  // world carries, so a window draws none of its own over them.
  bool own_screens = false;
  // The rules answer a line the window's console does not know (their players' commands, `score`,
  // `inven`); a line they refuse too is still unknown.
  bool own_words = false;
  // A player's state as the easy jump reads it (shooter/speedjump_assist.hpp) and the air law his
  // move runs under, for rules that keep their players off the loop's entities (null: the loop's
  // own player and the classic law).
  void (*aid)(const void* rules, int slot, sh::MoveState& state, sh::SpeedJumpRules& air) = nullptr;
  // Rules that save their own single-player game (null: the window's campaign save does it): why
  // a save cannot be made now (empty: it can), the save's bytes, the autosave they wrote at a
  // level's start (taken: emptied), and the last command a player's slot ran, so a loaded game's
  // commands go on from it.
  std::string (*save_problem)(const void* rules) = nullptr;
  bool (*save)(const void* rules, std::vector<uint8_t>& out, std::string& error,
               int64_t saved_unix) = nullptr;
  std::vector<uint8_t> (*take_autosave)(void* rules) = nullptr;
  uint32_t (*last_sequence)(const void* rules, int slot) = nullptr;
  // A cinematic the rules asked to play (taken: emptied; empty: none); the world waits while it
  // plays. Null: the rules play none.
  std::string (*take_cinematic)(void* rules) = nullptr;
  // The rules' own clock as a player's view reads it: their frame, the seconds since it, and how
  // far their movers carried player `slot` in it. Null: the loop's.
  void (*clock)(const void* rules, int slot, int64_t& frame, double& age,
                sh::Vec3f& pushed) = nullptr;
  // The areas seen from `eye` as the map's area bits (a client's frame); null: the rules keep no
  // areas.
  void (*area_bits)(const void* rules, const sh::Vec3f& eye, std::vector<uint8_t>& out) = nullptr;
  // The rules run a progs: its machine, whose entities a window reads by field name, and whether
  // entity `e`'s model is shown (a taken item's is not). Null: the rules keep no program.
  pg::Vm* (*program)(void* rules) = nullptr;
  bool (*shown)(const void* rules, int e) = nullptr;
};

// After a runner's own `start`: each mod's seam laid over the loop's program and its
// match_start run. False with `error` when the runner takes no mods or a mod's hooks are refused.
bool start_mods(RulesCommon& s, const RunnerCalls& calls, std::string& error);
// The mods' new log lines put on the server console ("mod <name>: <line>").
void log_mods(RulesCommon& s);
// The loop's digest (`server_hash`), folded with each mod's run when mods play.
uint64_t rules_hash(const RulesCommon& s);

// A runner the host owns: the table, its state and the common part (inside the state). Moved,
// never copied; destroying it destroys the state.
struct RulesRunner {
  const RunnerCalls* calls = nullptr;
  void* rules = nullptr;
  RulesCommon* common = nullptr;

  RulesRunner() = default;
  RulesRunner(const RunnerCalls* c, void* r, RulesCommon* m) : calls(c), rules(r), common(m) {}
  RulesRunner(RulesRunner&& o) noexcept { *this = std::move(o); }
  RulesRunner& operator=(RulesRunner&& o) noexcept;
  RulesRunner(const RulesRunner&) = delete;
  RulesRunner& operator=(const RulesRunner&) = delete;
  ~RulesRunner();

  explicit operator bool() const { return rules != nullptr; }
  RulesCommon& operator*() const { return *common; }
  RulesCommon* operator->() const { return common; }

  bool start(const MapSpec& map, std::string& error) const {
    if (!calls->start(rules, map, error)) return false;
    return common->mods.tables.empty() || start_mods(*common, *calls, error);
  }
  void connect(int slot, const std::string& name, bool spectator, bool bot,
               const float* parms = nullptr) const {
    calls->connect(rules, slot, name, spectator, bot, parms);
  }
  void drop(int slot) const { calls->drop(rules, slot); }
  void frame(const sh::Packet* packets, int count) const {
    common->sv.ran.clear();  // the commands this frame runs, for a recording (shooter/server.hpp)
    calls->frame(rules, packets, count);
    if (!common->mods.hosts.empty()) log_mods(*common);
  }
  CommandResult client_command(int slot, const std::string& line) const {
    return calls->client_command(rules, slot, line);
  }
  bool console(const std::string& line) const { return calls->console(rules, line); }
  void user_info(int slot, const std::string& key, const std::string& value) const {
    calls->user_info(rules, slot, key, value);
  }
  bool pause(int slot, bool on) const { return calls->pause(rules, slot, on); }
  void carry() const { calls->carry(rules); }
};

}  // namespace shooters_edge::server
