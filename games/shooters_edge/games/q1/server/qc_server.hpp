// THE MULTIPLAYER MOD SERVER: a loaded progs running a match on the shooter loop with every
// builtin, hook and extension field the modern multiplayer server gives a mod (catalogue.hpp is the
// table). It owns the loop's server (genres/shooter), the QC adapter (sim/qc_program.hpp), the
// settings (engine/console cvars), the precache lists, the clients' info and spawn parms, the
// message sink the network builtins write into (messages.hpp), the static entities and light
// styles, and the pause state. Everything it does is a function of its map, its settings and what
// it is told in order (packets, client commands, console lines): no wall clock, no platform random.
// The date a mod asks for (calltimeofday, the long frag log) comes from `clock`, a game-supplied
// source that a replay records.
//
// A MAP (`load_map`): the server is made over the map's brush models; the model list starts "",
// the map's own name, then "*1", "*2", ... for its inline brush models, so a brush entity's loop
// model index is its list index; the entity text is read (kits/quakec/entity_text.hpp): the
// first block fills the world, each later one is a newly allocated entity; in deathmatch an
// entity with spawnflag 2048 is freed, otherwise skill 0 frees 256, skill 1 512, skill 2 and up
// 1024 (each counted as inhibited); an entity with no classname, or whose classname names no
// function, is freed with a message; else the function runs with `self` the entity. Precaching
// and the signon are allowed while it loads; then the world is locked (ADDRESS of a world field
// faults) and the match runs.
//
// THE HOOKS (when each is called, with self, time and arguments: commands.hpp for those a client
// or the console starts): StartFrame, PlayerPreThink, PlayerPostThink and SpectatorThink by the
// loop; ClientConnect / SpectatorConnect then PutClientInServer by `connect`; SetNewParms before
// them, its parm1..16 saved as the client's spawn parms (setspawnparms reads them back);
// ClientDisconnect / SpectatorDisconnect by `disconnect`; SetChangeParms by `save_change_parms`;
// GE_PausedTic each frame while paused (p0 the seconds paused so far). Every named hook call is
// counted and kept in order in `hook_log` (the lab's timeline).
//
// ge:summary The multiplayer mod server: a progs running a match with the full builtin catalogue
// ge:keywords qc progs mod server builtins hooks extensions cvars precache signon clients
// ge:keywords spawn-parms setnewparms map entity-text inhibit deathmatch skill spawnflags
// ge:keywords classname worldspawn load_map connect disconnect qc_frame hook_log clock-source
// ge:keywords timeofday static-entities lightstyle pause
// ge:skill quakec shooter
// ge:test tests/shooters_edge_qc_server_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bsp/trace.hpp"
#include "console/cvar.hpp"
#include "quakec/entity_text.hpp"
#include "quakec/extensions.hpp"
#include "quakec/localized.hpp"
#include "quakec/native.hpp"
#include "shooter/client.hpp"
#include "shooters_edge/games/q1/server/hits_dealt.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "shooters_edge/sim/qc_program.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;
namespace pg = ge::quakec;

// The model list (the precache): the map's own brush models first, then what its program names. The
// largest campaign maps alone pass 256, a list a client without model-double sees the first 256 of.
constexpr int kMaxModels = 2048;
constexpr int kMaxSounds = 256;     // the sound list
constexpr int kMaxVwep = 32;        // the visible-weapon list
constexpr int kMaxStatics = 2048;   // static entities
constexpr int kStuffBytes = 256;    // a client's pending stuffcmd text
constexpr int kMaxHookLog = 20000;  // hook calls kept in order (more are counted only)

// A date and time of day, as the clock source gives it.
struct DateTime {
  int year = 2026, month = 1, day = 1;  // month 1..12
  int hour = 0, minute = 0, second = 0;
};
// The game's clock source: the date at a server time. The default is a fixed date plus the
// server's time, so a run is reproducible; a live server passes the local time and records it.
using ClockSource = DateTime (*)(void* ctx, double server_time);
DateTime fixed_clock(void* ctx, double server_time);
// "Mon Jan 02, 15:04:05 2006": the weekday, the month, the day of the month, the time, the year.
std::string date_text(const DateTime& d);

// The engine's hooks a progs may have, by name (-1 when absent; the loop's own are in
// `QcProgram::hooks`).
struct NamedHooks {
  int32_t user_cmd = 0, client_command = 0, chat_message = 0, user_info_changed = 0;
  int32_t localinfo_changed = 0, console_cmd = 0, paused_tic = 0, should_pause = 0;
  int32_t timeofday = 0;
};

enum class HookId : uint8_t {
  start_frame,
  player_pre_think,
  player_post_think,
  spectator_think,
  client_connect,
  spectator_connect,
  put_client_in_server,
  client_disconnect,
  spectator_disconnect,
  set_new_parms,
  set_change_parms,
  client_kill,
  user_cmd,
  client_command,
  chat_message,
  user_info_changed,
  localinfo_changed,
  console_cmd,
  should_pause,
  paused_tic,
  timeofday,
  spawn_function,  // a map entity's classname function
  count,
};
const char* hook_name(HookId h);

struct HookCall {
  double time = 0;  // the server's time
  HookId hook = HookId::start_frame;
  int self = 0;
};

inline constexpr size_t kMaxEffectNames = 1024;  // particleeffectnum's names a server keeps

// A model file's bounds by its name ("maps/b_explob.bsp"): a brush model file's first model's
// mins and maxs as the file stores them; a sprite's half its widest frame across and half its
// tallest up and down. False when the file is missing or unreadable.
using ModelBounds = bool (*)(void* ctx, const std::string& name, sh::Vec3f& mins, sh::Vec3f& maxs);

struct QcServerOptions {
  sh::ServerSettings loop;  // the loop's settings (first_dynamic, max_edicts set by the server)
  uint32_t seed = 1;        // the generator random, randomvec and movetogoal draw from
  ClockSource clock = &fixed_clock;
  void* clock_ctx = nullptr;
  // Where a single-player program's setmodel of a brush model in its own file (not "*N") or a
  // sprite finds the size it gives the entity (bi_world.cpp's setmodel); null: such an entity
  // keeps its size.
  ModelBounds model_bounds = nullptr;
  void* model_ctx = nullptr;
  // The release's words by key (quakec/localized.hpp): a program's `$key` prints, centre prints and
  // written strings leave the server as their words. Null: they leave as the program wrote them.
  std::shared_ptr<const pg::LocalizedText> localized;
};

struct QcServer : RulesCommon {
  QcServerOptions opt;
  const pg::Progs* progs = nullptr;
  sim::QcProgram q;
  pg::ExtensionRegistry extensions;
  NamedHooks named;

  std::string command_buffer;             // localcmd's text, run at the next frame
  std::vector<std::string> map_messages;  // the entity text's messages ("x is not a field")
  // Each entity's class name as the map's entity text spawned it, by entity number ("" one the
  // program made, or a slot the text left free): a program that renames its things (a pack's
  // exploder) still answers by the map's name.
  std::vector<std::string> spawned_as;
  // particleeffectnum's names, number n the name at n - 1, kept for the server's life.
  std::vector<std::string> effect_names;

  // Statement tracing (traceon / traceoff) into the console, at most `trace_lines` lines.
  pg::TraceHooks trace_hooks;

  // The program's fields the player's numbers in `world` come from, found by name at the map's
  // start (-1: the program has none).
  struct {
    int currentammo = -1, armorvalue = -1, ammo[4] = {-1, -1, -1, -1}, weapon = -1;
    int weaponframe = -1;
    int alpha = -1;            // a mod's see-through field (DP_ENT_ALPHA): 0 unset, else 0..1
    int scale = -1;            // its size (DP_ENT_SCALE): 0 unset
    int colormod = -1;         // its tint, a vector (DP_ENT_COLORMOD): '0 0 0' unset
    int attack_finished = -1;  // the refire's end (the rocket jump helper waits for it)
    int hit_dealt = -1;        // what a player's blows took this frame (hits_dealt.hpp)
  } world_fields;
  HitsDealt hits;                      // the same, read off a program that keeps no such field
  std::vector<sh::Packet> rj_packets;  // a frame's packets as the rocket jump helper left them

  // A version 38 map's brushes, which its models are traced through on these rules (classic
  // remix, M18u2: `sh::Server::model_solids`); null on a map of clip hulls.
  std::unique_ptr<ge::bsp::BrushTracer> tracer;

  std::vector<HookCall> hook_log;
  int64_t hook_counts[static_cast<int>(HookId::count)] = {};

  double paused_seconds = 0;
  double check_time = -1;  // checkclient: when the candidate last moved on
  int64_t trace_lines = 0;
  int check_client = 0;   // checkclient: the candidate
  sh::Vec3f check_eye{};  // checkclient on the single-player clock: the eye its set is from
  int inhibited = 0;
  int next_userid = 1;

  bool loading = false;  // spawn functions running: precache and the signon allowed
  bool changelevel_queued = false;
  bool tracing = false;
};

// A server for `progs` (which must outlive it). False with `error` when the progs cannot drive
// the loop. The settings registered, the catalogue installed, the hooks found.
bool create_qc_server(QcServer& s, const pg::Progs& progs, const QcServerOptions& opt,
                      std::string& error);
// A new server on the heap (it is not movable: cvars and the loop point into it).
std::unique_ptr<QcServer> make_qc_server(const pg::Progs& progs, const QcServerOptions& opt,
                                         std::string& error);

// Loads a map: the server made over its models, the precache seeded, the entities spawned.
// False with `error` when the entity text does not parse or a key stops the map.
bool load_map(QcServer& s, const MapSpec& map, std::string& error);
// A map's models for the loop: `map.models` (a Quake map's hulls), or for a version 38 map
// (classic remix: `map.brushes`, no hulls) each model's bounds, `tracer` made over its brushes;
// `brush_solids` then traces every model of the server through those brushes. Both rule kinds
// (the bytecode's and a compiled module's) load a map so.
const std::vector<sh::BrushModel>& map_models(const MapSpec& map,
                                              std::unique_ptr<ge::bsp::BrushTracer>& tracer,
                                              std::vector<sh::BrushModel>& brush_models);
void brush_solids(sh::Server& sv, ge::bsp::BrushTracer* tracer,
                  const std::vector<sh::BrushModel>& models);

// A client takes slot `slot`: its user info (`name`), its entity cleared in the VM with that name
// as its netname, SetNewParms (or the carried `parms`), then ClientConnect and PutClientInServer (a
// spectator's SpectatorConnect). `parms` (16) are the spawn parms the client carries from the last
// map: written where the program reads them in place of SetNewParms.
void connect(QcServer& s, int slot, const std::string& name, bool spectator, bool bot,
             const float* parms = nullptr);
void disconnect(QcServer& s, int slot);
// SetChangeParms for every client (before a map change), saving their parms.
void save_change_parms(QcServer& s);

// One server frame: while paused, GE_PausedTic and nothing moves; otherwise the loop's frame (the
// packets in order, then physics). Then the extension fields' per-frame work (visclients), the
// clients a stuffed "disconnect" dropped, and the command buffer.
void qc_frame(QcServer& s, const sh::Packet* packets, int count);

// The console's line (prints, a mod's error messages, coredump, traces).
void console_print(QcServer& s, const std::string& line);
// A player entity's netname (its user info's name): at connect, and when the name changes.
void set_netname(QcServer& s, int e, const std::string& name);

// The server-side half of a builtin that reaches the world: the server a builtin runs under.
QcServer& server_of(pg::Vm& vm);
// The number of a client entity (1..32 in use), or -1.
int client_slot_of(const QcServer& s, int entity);
// Records a named hook's call (time, self) for the timeline and the counts.
void note_hook(QcServer& s, HookId h, int self);
// The cvars' values the loop reads (sv_gravity, sv_maxspeed, ...) copied into its settings.
void apply_settings(QcServer& s);
// The game's kind the single-player form reads (`deathmatch`, `coop`, `teamplay`) written into the
// program's globals from the cvars now, `serverflags` left as the program keeps it: what a game
// that turns cooperative mid-map does (a companion seated in single player).
void write_game_kind(QcServer& s);

// The QC server as a runner, owning it.
RulesRunner qc_runner(std::unique_ptr<QcServer> s);
// The QC server as a runner over a server the caller owns and keeps alive (a test's, a lab's).
RulesRunner qc_runner_over(QcServer& s);
// The QC server behind a runner, or null when the runner runs another form (the QC-only tools:
// the hook log, the cvars, the profile).
QcServer* qc_of(const RulesRunner& r);

}  // namespace shooters_edge::server
