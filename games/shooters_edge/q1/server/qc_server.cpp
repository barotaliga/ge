// The multiplayer mod server (qc_server.hpp): its settings, a map's loading and spawning, clients
// connecting and leaving, the frame, the hook log, and the clock source.
//
// ge:summary The mod server's settings, map loading and spawning, clients, frame and hook log
// ge:keywords create_qc_server make_qc_server load_map connect disconnect qc_frame
// ge:keywords save_change_parms apply_settings note_hook fixed_clock date_text inhibit
// ge:skill progs shooter
// ge:test tests/shooters_edge_qc_server_test.cpp
#include "shooters_edge/q1/server/qc_server.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_framemove.hpp"
#endif

#include <algorithm>
#include <cstdio>

#include "prof/zones.hpp"
#include "server/overtime.hpp"
#include "shooter/body_boxes.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/frame.hpp"
#include "shooter/settings.hpp"
#include "shooters_edge/classic/coop.hpp"
#include "shooters_edge/q1/server/builtins.hpp"
#include "shooters_edge/q1/server/catalogue.hpp"
#include "shooters_edge/q1/server/client_data.hpp"
#include "shooters_edge/q1/server/commands.hpp"
#include "shooters_edge/q1/server/qc_world.hpp"
#include "shooters_edge/server/chat_rules.hpp"
#include "shooters_edge/server/rjump_rules.hpp"
#include "shooters_edge/server/shot_help.hpp"

namespace shooters_edge::server {

namespace {

namespace con = ge::console;

// Our own rules' `pm_teleporthold`, s: as long as Quake's own move ignored walking back after a
// teleport, which QuakeWorld's never did.
constexpr float kOwnTeleportHoldS = 0.7f;
constexpr int kFirstDynamic = 33;  // entities after the world and the 32 client slots
constexpr int kNotInDeathmatch = 2048, kNotEasy = 256, kNotMedium = 512, kNotHard = 1024;

// The settings every runner of a Quake mod registers, in order; the row with no name stands for
// the move's and the loop's own (genres/shooter/settings.hpp), whose defaults are the options'.
constexpr ModSetting kModSettings[] = {
    {"deathmatch", "1", "The match's rules as the mod reads them.",
     "0: cooperative; 1: deathmatch (the default); 2..N: another deathmatch mode of the mod's",
     con::CvarKind::number, true, false, "coop teamplay fraglimit timelimit map"},
    {"skill", "1", "The monsters' skill.",
     "0: easy; 1: normal (the default); 2: hard; 3: nightmare", con::CvarKind::number, false},
    {"teamplay", "0", "The team rules as the mod reads them.",
     "0: no teams, everyone plays alone (the default); 1..N: that team mode, as the mod numbers "
     "them",
     con::CvarKind::number, true, false, "deathmatch team"},
    {"coop", "0", "Whether a single-player program plays its cooperative game.",
     "0: not cooperative (the default); 1: cooperative, with deathmatch 0", con::CvarKind::number,
     false, false, "deathmatch skill map"},
    {"sv_friendlyfire", "0", "Whether one player's shots harm another in coop.",
     "0: teammates are spared (the default); 1: harmed", con::CvarKind::number, true},
    {"sv_friendlyfire_push", "0",
     "Whether a spared teammate's blow pushes you in coop, such as a rocket boost off a friend.",
     "0: no push (the default); 1: pushed, harmlessly", con::CvarKind::number, true},
    // Both classic games' coop settings (shooters_edge/classic/coop.hpp), played by our campaign's
    // rules.
    {ge::classic::kCoopSettings[0].name, ge::classic::kCoopSettings[0].fallback,
     ge::classic::kCoopSettings[0].help, ge::classic::kCoopSettings[0].values,
     con::CvarKind::number, false},
    {ge::classic::kCoopSettings[1].name, ge::classic::kCoopSettings[1].fallback,
     ge::classic::kCoopSettings[1].help, ge::classic::kCoopSettings[1].values,
     con::CvarKind::number, false},
    {"sv_droppack", "1",
     "Whether a dead player leaves a backpack with their ammunition and weapon.",
     "0: nothing is left; 1: the backpack (the default)", con::CvarKind::number, true, false,
     "sv_dropring deathmatch"},
    {"sv_dropquad", "0",
     "Whether a dead player leaves the Quad Damage they held, with the time it had left.",
     "0: it is lost (the default); 1: left for whoever takes it first", con::CvarKind::number,
     true},
    {"sv_dropring", "0",
     "Whether a dead player leaves the ring of invisibility they held, with the time it had left.",
     "0: it is lost (the default); 1: left for whoever takes it first", con::CvarKind::number, true,
     false, "sv_droppack"},
    {"sv_dropsuit", "0",
     "Whether a dead player leaves the hazard suit they wore, with the time it had left.",
     "0: it is lost (the default); 1: left for whoever takes it first", con::CvarKind::number,
     true},
    {"sv_episodes_in_order", "0",
     "Whether the start map opens the episodes one at a time, each once the one before is done.",
     "0: every episode open from the start, as the original game (the default); 1: one at a "
     "time, by sv_episodes_done",
     con::CvarKind::number, false},
    {"sv_episodes_done", "0",
     "The episodes done in coop, a bit each, which the host keeps from game to game.",
     "N: the sum of 1, 2, 4 and 8 for each episode done, the start map opening the next (0 the "
     "default)",
     con::CvarKind::number, false},
    {"registered", "0", "Whether the packs carry the full game, which the host sets.",
     "0: the shareware game (the default); 1: the full game, every episode open",
     con::CvarKind::number, false, false, "fs_basegame"},
    {"timelimit", "0", "The match's length in minutes.",
     "0: no limit (the default); 1..N: that many minutes", con::CvarKind::number, true},
    {"fraglimit", "0", "The frags a player needs to end the match.",
     "0: no limit (the default); 1..N: that many frags", con::CvarKind::number, true},
    {"samelevel", "0", "Whether the map stays the same when the match ends.",
     "0: the next map follows (the default); 1: the same map again", con::CvarKind::number, true},
    {"sv_playermove", "auto", "Which player move runs, read when a map starts.",
     "arena: the predicted move; original: the server's own step; auto: original for a "
     "single-player program, else arena (the default)",
     con::CvarKind::text, true, false, "sv_physics"},
    {"sv_grapple", "",
     "Whose grapple the players have, a hook on a cable that draws them to what it bites, from the "
     "next map (classic remix). The key of +hook throws it.",
     "\"\": none, as Quake has none (the default); q2: Quake II's", con::CvarKind::text, false, false,
     "sv_techs"},
    {"sv_techs", "",
     "Whose techs lie on the map in deathmatch, four lasting powers of which a player carries one, "
     "from the next map (classic remix).",
     "\"\": none, as Quake has none (the default); q2: Quake II's", con::CvarKind::text, false, false,
     "sv_grapple deathmatch"},
    {"sv_idealpitchscale", "0.8",
     "How far a single-player program tilts the view on a slope, in degrees a unit of step.",
     "0: no tilt; N: that many degrees (0.8 the default)", con::CvarKind::number, false, false,
     "sv_maxpitch sv_minpitch"},
    {nullptr},  // the move's and the loop's own (genres/shooter/settings.hpp) here
    {"pausable", "1", "Whether a player may pause the game.",
     "0: only unpausing; 1: players may pause (the default)", con::CvarKind::boolean, false},
    {"sv_phs", "1", "Whether sounds go only to the clients that can hear them.",
     "0: to every client; 1: only to those that can hear them (the default)", con::CvarKind::number,
     false, false, "sv_sound_reliable"},
    {"sv_specprint", "0", "Which of a tracked player's prints a spectator gets a copy of, as bits.",
     "0: none (the default); 1: centre prints; 2: printed lines; 3: both", con::CvarKind::number,
     false, false, "sv_spectalk"},
    {"sv_longfraglog", "0", "Whether the frag log writes long lines, with teams and the date.",
     "0: short lines (the default); 1: long lines", con::CvarKind::number, false},
    {"sv_aim", "1",
     "How near a single-player program's autoaim must be to a target, as the least cosine.",
     "1: no autoaim (the default); 0..1: that cosine, lower aims from further off (0.93 as "
     "Quake first shipped)",
     con::CvarKind::number, false, false, "skill"},
    {"sv_progs", "", "The path of the progs to run.",
     "\"\": the built-in test mod (the default); TEXT: that file", con::CvarKind::text, false,
     false, "map"},
    {"hostname", "unnamed", "The server's name.", "TEXT: that name (unnamed the default)",
     con::CvarKind::text, true},
    // Quake's settings for programs to read (and the spare ones they keep their own state in).
    {"noexit", "0",
     "Whether a Quake program's level exits kill whoever touches them in deathmatch.",
     "0: exits work (the default); 1: an exit kills; N: as the program reads it",
     con::CvarKind::number, false, false, "deathmatch samelevel"},
    {"developer", "0",
     "Whether a Quake single-player program's developer lines (dprint) reach the console.",
     "0: they are left out (the default); 1: printed", con::CvarKind::number, false},
    {"nomonsters", "0", "A setting a Quake program may read to leave its monsters out.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, false,
     "skill map"},
    {"gamecfg", "0", "A setting a Quake program may read.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, false,
     "savedgamecfg"},
    {"temp1", "0", "A spare setting a Quake program may read.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, false, "gamecfg"},
    {"scratch1", "0", "A spare setting a Quake program may read and set.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false},
    {"scratch2", "0", "A spare setting a Quake program may read and set.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false},
    {"scratch3", "0", "A spare setting a Quake program may read and set.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false},
    {"scratch4", "0", "A spare setting a Quake program may read and set.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false},
    {"savedgamecfg", "0", "A Quake program's setting kept in the config.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, true, "gamecfg"},
    {"saved1", "0", "A Quake program's setting kept in the config.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, true},
    {"saved2", "0", "A Quake program's setting kept in the config.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, true},
    {"saved3", "0", "A Quake program's setting kept in the config.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, true},
    {"saved4", "0", "A Quake program's setting kept in the config.",
     "0: the default; N: as the program reads it", con::CvarKind::number, false, true},
    // Midair (games/shooters_edge/q1/server/rules_common_midair.cpp; a loaded mod may read its
    // own).
    {"k_midair", "0", "Whether rockets count only on a player in the air, in deathmatch.",
     "0: every hit counts (the default); 1: midair only", con::CvarKind::number, false},
    {"k_midair_minheight", "1", "The least height a midair hit counts at.",
     "0: 64 units; 1: 128 units (the default); 2: 256 units; 3: 512 units; 4: 1024 units",
     con::CvarKind::number, false},
};

}  // namespace

std::span<const ModSetting> mod_settings() { return kModSettings; }

void add_mod_settings(RulesCommon& s, const sh::ServerSettings& loop) {
  const uint32_t srv = con::kServer, info = con::kServer | con::kServerInfo;
  for (const ModSetting& m : kModSettings) {
    if (m.name != nullptr) {
      s.cvars.add(
          {.name = m.name,
           .fallback = m.fallback,
           .flags = (m.info ? info : srv) | (m.archive ? static_cast<uint32_t>(con::kArchive) : 0u),
           .help = m.help,
           .kind = m.kind,
           .values = m.values,
           .related = m.related != nullptr ? m.related : ""});
      continue;
    }
    int count = 0;
    const sh::Setting* table = sh::settings_table(count);
    for (int i = 0; i < count; i++) {
      const sh::Setting& t = table[i];
      const std::string fallback = sh::setting_text(t, loop);
      s.cvars.add({.name = t.name,
                   .fallback = fallback,
                   .flags = info,
                   .help = t.help,
                   .kind = t.flag ? con::CvarKind::boolean : con::CvarKind::number,
                   .min = t.low,
                   .max = t.high,
                   .values = t.values,
                   .related = t.related != nullptr ? t.related : ""});
    }
  }
}

namespace {

// Records the loop's own hook calls (StartFrame, the thinks, connect, ...) as they start.
void before_call(sim::QcProgram& q, sh::Func fn) {
  auto& s = *static_cast<QcServer*>(q.owner);
  const sh::Program& h = q.hooks;
  const int self = s.sv.g.self;
  const struct {
    sh::Func fn;
    HookId id;
  } loop_hooks[] = {{h.start_frame, HookId::start_frame},
                    {h.player_pre_think, HookId::player_pre_think},
                    {h.player_post_think, HookId::player_post_think},
                    {h.spectator_think, HookId::spectator_think},
                    {h.client_connect, HookId::client_connect},
                    {h.spectator_connect, HookId::spectator_connect},
                    {h.put_client_in_server, HookId::put_client_in_server},
                    {h.client_disconnect, HookId::client_disconnect},
                    {h.spectator_disconnect, HookId::spectator_disconnect},
                    {h.set_new_parms, HookId::set_new_parms},
                    {h.set_change_parms, HookId::set_change_parms}};
  for (const auto& lh : loop_hooks) {
    if (lh.fn == sh::kNoFunc || lh.fn != fn) continue;
    note_hook(s, lh.id, self);
    break;
  }
}

// Saves the spawn parms after SetNewParms and SetChangeParms.
void after_call(sim::QcProgram& q, sh::Func fn) {
  auto& s = *static_cast<QcServer*>(q.owner);
  const sh::Program& h = q.hooks;
  const int self = s.sv.g.self;
  const int slot = client_slot_of(s, self);
  if ((fn == h.set_new_parms || fn == h.set_change_parms) && slot >= 0) {
    for (int i = 0; i < 16; i++)
      s.clients[slot].spawn_parms[i] = pg::global_float(q.vm, s.q.layout->g.parm1 + i);
  }
}

// The rules a map starts under, in the globals the program's form has: `serverflags`, and in the
// single-player form `deathmatch`, `coop` and `teamplay` (`coop` on forces `deathmatch` 0).
void write_rules(QcServer& s) {
  pg::Vm& vm = s.q.vm;
  const pg::LayoutGlobals& g = s.q.layout->g;
  auto number = [&](const char* name) { return static_cast<float>(s.cvars.find(name)->number); };
  const bool coop = s.cvars.find("coop")->on();
  if (g.serverflags >= 0) pg::set_global_float(vm, g.serverflags, s.serverflags);
  if (g.deathmatch >= 0) pg::set_global_float(vm, g.deathmatch, coop ? 0.0f : number("deathmatch"));
  if (g.coop >= 0) pg::set_global_float(vm, g.coop, coop ? number("coop") : 0.0f);
  if (g.teamplay >= 0) pg::set_global_float(vm, g.teamplay, number("teamplay"));
}

int32_t named(const pg::Progs& p, const char* name) {
  const int fn = pg::find_function(p, name);
  return fn < 0 ? 0 : fn;
}

void update_visclients(QcServer& s) {
  const int f = s.q.fields.visclients;
  if (f < 0) return;
  pg::Vm& vm = s.q.vm;
  for (int e = 0; e < s.sv.num_edicts; e++) {
    if (e != 0 && s.sv.edicts[static_cast<size_t>(e)].free) continue;
    const sh::Vec3f at = s.sv.edicts[static_cast<size_t>(e)].origin;
    uint32_t bits = 0;
    for (int i = 0; i < sh::kMaxClients; i++) {
      if (!s.clients[i].active || i + 1 == e) continue;
      if (sees(s, eye_of(s, i + 1), at)) bits |= 1u << i;
    }
    *pg::entity_field(vm, e, f) = pg::as_word(static_cast<float>(bits));
  }
}

// A forced view (`fixangle`, set by a program that turns a player: a spawn, a teleport) is sent
// to the client once, at the end of the frame: the view becomes `angles` and the flag clears, so
// the client's next command turns the view again. Left set, every command's angles would be
// ignored and the player would aim along his spawn's angles forever. The turn is kept for the
// protocol's server to send (RulesCommon::turns).
void send_forced_views(QcServer& s) { s.take_turns(); }

void run_command_buffer(QcServer& s) {
  while (!s.command_buffer.empty()) {
    const size_t nl = s.command_buffer.find('\n');
    const std::string line = s.command_buffer.substr(0, nl);
    s.command_buffer.erase(0, nl == std::string::npos ? std::string::npos : nl + 1);
    server_command(s, line);
  }
}

}  // namespace

DateTime fixed_clock(void* /*ctx*/, double server_time) {
  DateTime d;
  d.year = 2026;
  d.month = 1;
  d.day = 2;
  const auto t = static_cast<int64_t>(server_time);
  d.hour = 12 + static_cast<int>(t / 3600 % 12);
  d.minute = static_cast<int>(t / 60 % 60);
  d.second = static_cast<int>(t % 60);
  return d;
}

std::string date_text(const DateTime& d) {
  static constexpr const char* kDays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static constexpr const char* kMonths[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                              "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  // The weekday by Zeller's congruence (January and February counted in the year before).
  int y = d.year, m = d.month;
  if (m < 3) {
    m += 12;
    y -= 1;
  }
  const int h = (d.day + 13 * (m + 1) / 5 + y + y / 4 - y / 100 + y / 400) % 7;  // 0 Saturday
  const int weekday = (h + 6) % 7;
  const int month = d.month >= 1 && d.month <= 12 ? d.month - 1 : 0;
  char buf[64];
  std::snprintf(buf, sizeof buf, "%s %s %02d, %02d:%02d:%02d %04d", kDays[weekday], kMonths[month],
                d.day, d.hour, d.minute, d.second, d.year);
  return buf;
}

const char* hook_name(HookId h) {
  static constexpr const char* kNames[] = {
      "StartFrame",        "PlayerPreThink",   "PlayerPostThink",
      "SpectatorThink",    "ClientConnect",    "SpectatorConnect",
      "PutClientInServer", "ClientDisconnect", "SpectatorDisconnect",
      "SetNewParms",       "SetChangeParms",   "ClientKill",
      "UserCmd",           "GE_ClientCommand", "ChatMessage",
      "UserInfo_Changed",  "localinfoChanged", "ConsoleCmd",
      "GE_ShouldPause",    "GE_PausedTic",     "timeofday",
      "spawn function"};
  static_assert(sizeof kNames / sizeof kNames[0] == static_cast<size_t>(HookId::count));
  return kNames[static_cast<int>(h)];
}

void note_hook(QcServer& s, HookId h, int self) {
  s.hook_counts[static_cast<int>(h)]++;
  if (static_cast<int>(s.hook_log.size()) < kMaxHookLog) s.hook_log.push_back({s.sv.time, h, self});
}

QcServer& server_of(pg::Vm& vm) { return *static_cast<QcServer*>(sim::qc_of(vm).owner); }

int client_slot_of(const QcServer& s, int entity) {
  if (entity < 1 || entity > sh::kMaxClients) return -1;
  return s.clients[entity - 1].active ? entity - 1 : -1;
}

void console_print(QcServer& s, const std::string& line) { s.console.push_back(line); }

void set_netname(QcServer& s, int e, const std::string& name) {
  *pg::entity_field(s.q.vm, e, s.q.layout->f.netname) =
      static_cast<uint32_t>(pg::engine_string(s.q.vm, name.c_str()));
}

// The settings' cvars written into `set`: every one (`live_only` false, a map starting) or the
// move's alone (between frames).
void settings_from_cvars(const RulesCommon& s, sh::ServerSettings& set, bool live_only) {
  int count = 0;
  const sh::Setting* table = sh::settings_table(count);
  for (int i = 0; i < count; i++)
    if (!live_only || table[i].live) table[i].put(set, s.cvars.find(table[i].name)->number);
}

static void trace_as_played(ge::brush::BrushTracer& tracer, const sh::MoveSettings& move) {
  // The trace's rules go with the collision the match plays (Quake's own unless `pm_collision`
  // names another game's), whatever family the map is.
  const sh::CollisionSet* played = move.collision;
  tracer.set_rules((played != nullptr ? *played : sh::q1_collision()).trace_rules);
}

void apply_settings(RulesCommon& s, ge::brush::BrushTracer* tracer) {
  settings_from_cvars(s, s.sv.set, true);
  if (tracer != nullptr) trace_as_played(*tracer, s.sv.set.move);
  s.settings_changes++;
}

void apply_settings(QcServer& s) { apply_settings(s, s.tracer.get()); }

void write_game_kind(QcServer& s) {
  const float serverflags = s.serverflags;
  if (s.q.layout->g.serverflags >= 0)
    s.serverflags = pg::global_float(s.q.vm, s.q.layout->g.serverflags);
  write_rules(s);
  s.serverflags = serverflags;
}

bool create_qc_server(QcServer& s, const pg::Progs& progs, const QcServerOptions& opt,
                      std::string& error) {
  s.opt = opt;
  // Our own rules hold the way out of a teleporter open; a mod's program keeps its own ways
  // unless the server asks (`pm_teleporthold`).
  if (progs.natives != nullptr) s.opt.loop.move.teleport_hold = kOwnTeleportHoldS;
  s.progs = &progs;
  if (s.cvars.find("deathmatch") == nullptr) add_mod_settings(s, s.opt.loop);
  // The rocket jump helper (rjump_rules.hpp): the engine's for a QC program; a compiled module
  // answers its own impulses.
  if (s.cvars.find("sv_rjump") == nullptr) add_rjump_settings(s.cvars);
  ge::server::add_overtime_settings(s.cvars);  // sv_overtime (engine/server/overtime.hpp)
  if (pg::find_global(progs, "self") == nullptr) {
    error = "mod server: the progs has no engine-side globals; load a multiplayer progs";
    return false;
  }
  return true;
}

std::unique_ptr<QcServer> make_qc_server(const pg::Progs& progs, const QcServerOptions& opt,
                                         std::string& error) {
  auto s = std::make_unique<QcServer>();
  if (!create_qc_server(*s, progs, opt, error)) return nullptr;
  add_aim_help(*s);
  add_chat_settings(s->cvars);  // sv_spectalk (chat_rules.hpp)
  return s;
}

const std::vector<sh::BrushModel>& map_models(const MapSpec& map,
                                              std::unique_ptr<ge::brush::BrushTracer>& tracer,
                                              std::vector<sh::BrushModel>& brush_models) {
  brush_models.clear();
  tracer.reset();
  if (map.brushes == nullptr || !map.models.empty()) return map.models;
  for (const ge::brush::Model& m : map.brushes->models) {
    sh::BrushModel b;
    b.mins = {m.mins[0], m.mins[1], m.mins[2]};
    b.maxs = {m.maxs[0], m.maxs[1], m.maxs[2]};
    brush_models.push_back(b);
  }
  tracer = std::make_unique<ge::brush::BrushTracer>(*map.brushes);
  return brush_models;
}

void brush_solids(sh::Server& sv, ge::brush::BrushTracer* tracer,
                  const std::vector<sh::BrushModel>& models) {
  if (tracer == nullptr) return;
  trace_as_played(*tracer, sv.set.move);
  sv.model_solids.assign(models.size() + 1, sh::Solid{});
  for (size_t k = 0; k < models.size(); k++)
    sv.model_solids[k + 1] =
        sh::brushes_solid(*tracer, static_cast<uint32_t>(k), {}, models[k].mins, models[k].maxs);
}

bool load_map(QcServer& s, const MapSpec& map, std::string& error) {
  const pg::Progs& progs = *s.progs;
  sh::ServerSettings set = s.opt.loop;
  set.first_dynamic = kFirstDynamic;
  set.full_reuses_last = true;
  if (set.max_edicts > pg::kMaxEntitiesDefault) set.max_edicts = pg::kMaxEntitiesDefault;

  // The adapter and its VM afresh: the progs' globals as the file has them, every string gone.
  if (!sim::create_qc_program(s.q, progs, set.max_edicts, error)) return false;
  s.q.owner = &s;
  s.q.before_call = &before_call;
  s.q.after_call = &after_call;
  s.q.rng = ge::core::make_rng(s.opt.seed);
  if (!install_catalogue(s, error)) return false;
  {
    auto offset = [&progs](const char* name) {
      const pg::Def* d = pg::find_field(progs, name);
      return d != nullptr ? d->offset : -1;
    };
    auto& w = s.world_fields;
    w.currentammo = offset("currentammo");
    w.armorvalue = offset("armorvalue");
    w.ammo[0] = offset("ammo_shells");
    w.ammo[1] = offset("ammo_nails");
    w.ammo[2] = offset("ammo_rockets");
    w.ammo[3] = offset("ammo_cells");
    w.weapon = offset("weapon");
    w.weaponframe = offset("weaponframe");
    w.alpha = offset("alpha");
    w.attack_finished = offset("attack_finished");
    w.scale = offset("scale");
    w.colormod = offset("colormod");
  }
  NamedHooks& n = s.named;
  n.user_cmd = named(progs, "UserCmd");
  n.client_command = named(progs, "GE_ClientCommand");
  n.chat_message = named(progs, "ChatMessage");
  n.user_info_changed = named(progs, "UserInfo_Changed");
  n.localinfo_changed = named(progs, "localinfoChanged");
  n.console_cmd = named(progs, "ConsoleCmd");
  n.paused_tic = named(progs, "GE_PausedTic");
  n.should_pause = named(progs, "GE_ShouldPause");
  n.timeofday = named(progs, "timeofday");

  // The player move, read at map start: auto follows the program's form.
  set.program_jumps = s.q.layout->single_player;
  const std::string& move = s.cvars.find("sv_playermove")->value;
  set.playermove = move == "original" || (move != "arena" && set.program_jumps)
                       ? sh::PlayerMove::original
                       : sh::PlayerMove::arena;
  settings_from_cvars(s, set, false);
  // The players' body (classic remix's `cr_player_collision` writes `sv_body`): another game's
  // box and crouch for the move, read at map start.
  if (const con::Cvar* body = s.cvars.find("sv_body")) {
    set.move.body = sh::body_boxes(body->value);
  }
  // A program of Quake's or QuakeWorld's form moves its players by the games' own move (a build
  // without Quake has no program of its form).
#if SE_BUILT_Q1
  ge::classic::q1_plays(set);
#endif
  std::vector<sh::BrushModel> brush_models;
  const std::vector<sh::BrushModel>& models = map_models(map, s.tracer, brush_models);
  if (models.empty()) {
    error = "the map " + map.name + " has no models to play on";
    return false;
  }
  if (models.size() >= kMaxModels) {
    error = "the map " + map.name + " has " + std::to_string(models.size()) +
            " models, more than the " + std::to_string(kMaxModels - 1) + " a game has room for";
    return false;
  }
  sh::create_server(s.sv, set, models, sim::qc_program(s.q));
  brush_solids(s.sv, s.tracer.get(), models);
  apply_settings(s);
  s.map_name = map.name;
  s.models.assign(1, "");
  s.models.push_back("maps/" + map.name + ".bsp");
  for (size_t i = 1; i < models.size(); i++) s.models.push_back("*" + std::to_string(i));
  s.models.reserve(kMaxModels);
  s.sounds.assign(1, "");
  s.sounds.reserve(kMaxSounds);  // never reallocated: the loop's sounds point into it
  s.vwep.clear();
  s.extras.assign(static_cast<size_t>(set.max_edicts), pg::EntityExtras{});
  s.statics.clear();
  for (std::string& l : s.lightstyles) l.clear();
  s.out = MessageSink{};
  s.map_messages.clear();
  s.load_note.clear();
  s.spawned_as.clear();
  s.loading = true;
  s.map_stopped = false;
  s.stop_reason.clear();
  s.changelevel_queued = false;
  s.pending_map.clear();
  s.pending_change = MapChange::new_game;
  s.paused = false;
  s.inhibited = 0;
  s.check_client = 0;
  s.check_time = -1;
  s.hook_log.clear();
  for (int64_t& c : s.hook_counts) c = 0;

  std::vector<pg::EntityBlock> blocks;
  if (!pg::parse_entity_text(map.entities.c_str(), blocks, error)) return false;
  const bool deathmatch = s.cvars.find("deathmatch")->on();
  const int skill = s.cvars.find("skill")->integer();
  pg::Vm& vm = s.q.vm;
  // The spawn functions the program could not finish, said once on the console when the map is up:
  // such a thing stands half made (a full list, a call the program got wrong).
  int failed = 0;
  std::string first_failed;
  const auto why = [](const std::string& fault) {
    return " (" + fault.substr(0, fault.find('\n')) + ")";
  };

  for (size_t i = 0; i < blocks.size(); i++) {
    const pg::EntityBlock& b = blocks[i];
    s.sv.g.self = 0;
    s.sv.g.other = 0;
    s.sv.g.time = static_cast<float>(s.sv.time);
    sim::enter_qc(s.q, s.sv);
    if (i == 0) {
      pg::set_global_int(vm, s.q.layout->g.mapname, pg::engine_string(vm, map.name.c_str()));
      write_rules(s);
      *pg::entity_field(vm, 0, s.q.layout->f.model) =
          static_cast<uint32_t>(pg::engine_string(vm, s.models[1].c_str()));
      // The multiplayer form runs StartFrame once before any entity spawns, so a program that
      // copies its settings (deathmatch, teamplay) into globals there has them while its spawn
      // functions decide what stays: a capture-the-flag mod's flags remove themselves otherwise.
      // The single-player form has `deathmatch` as an engine global and no such call.
      if (!s.q.layout->single_player && s.q.hooks.start_frame != sh::kNoFunc) {
        note_hook(s, HookId::start_frame, 0);
        sim::run_qc(s.q, s.q.hooks.start_frame);
        if (s.map_stopped) {
          sim::leave_qc(s.q);
          error = "load_map: " + s.stop_reason;
          return false;
        }
      }
    }
    int e = 0;
    if (i > 0) {
      e = sim::qc_spawn_entity(s.q);
      if (e < 0) {
        sim::leave_qc(s.q);
        error = "load_map: no free entity for block " + std::to_string(i);
        return false;
      }
    }
    if (b.pairs.empty()) {
      if (e > 0) sim::qc_free_entity(s.q, e);
      sim::leave_qc(s.q);
      continue;
    }
    if (!pg::apply_entity_block(vm, e, b, s.extras[static_cast<size_t>(e)], s.map_messages,
                                error)) {
      sim::leave_qc(s.q);
      return false;
    }
    bool keep = true;
    if (e > 0) {
      const int flags =
          static_cast<int>(pg::as_float(*pg::entity_field(vm, e, s.q.layout->f.spawnflags)));
      const int skip = deathmatch   ? kNotInDeathmatch
                       : skill <= 0 ? kNotEasy
                       : skill == 1 ? kNotMedium
                                    : kNotHard;
      if ((flags & skip) != 0) {
        s.inhibited++;
        keep = false;
      }
    }
    int32_t fn = -1;
    const char* classname =
        pg::vm_string(vm, static_cast<int32_t>(*pg::entity_field(vm, e, s.q.layout->f.classname)));
    if (keep && (classname == nullptr || classname[0] == 0)) {
      s.map_messages.push_back("no classname for entity " + std::to_string(e));
      keep = false;
    }
    if (keep) {
      fn = pg::find_function(progs, classname);
      if (fn < 0) {
        s.map_messages.push_back(std::string("no spawn function for ") + classname);
        keep = false;
      }
    }
    if (!keep) {
      if (e > 0) sim::qc_free_entity(s.q, e);
      sim::leave_qc(s.q);
      continue;
    }
    if (s.spawned_as.size() <= static_cast<size_t>(e))
      s.spawned_as.resize(static_cast<size_t>(e) + 1);
    s.spawned_as[static_cast<size_t>(e)] = classname;
    pg::set_global_int(vm, s.q.layout->g.self, pg::entity_value(vm, e));
    pg::set_global_int(vm, s.q.layout->g.other, 0);
    pg::set_global_float(vm, s.q.layout->g.time, static_cast<float>(s.sv.time));
    note_hook(s, HookId::spawn_function, e);
    if (!sim::run_qc(s.q, fn) && ++failed == 1)
      first_failed = s.spawned_as[static_cast<size_t>(e)] + why(s.q.last_fault);
    sim::leave_qc(s.q);
    if (s.map_stopped) {
      error = "load_map: " + s.stop_reason;
      return false;
    }
  }
  s.loading = false;
  if (failed > 0) {
    s.load_note = map.name + ": " + std::to_string(failed) + (failed == 1 ? " thing" : " things") +
                  " on the map did not start as made. The first: " + first_failed;
    console_print(s, s.load_note);
  }
  vm.world_locked = true;
  fill_world(s, s.world, true);
  return true;
}

void connect(QcServer& s, int slot, const std::string& name, bool spectator, bool bot,
             const float* parms) {
  ClientInfo& c = s.clients[slot];
  c = ClientInfo{};
  c.active = true;
  c.spectator = spectator;
  c.bot = bot;
  c.userid = s.next_userid++;
  c.entered_at = s.sv.time;
  c.userinfo.emplace_back("name", name);
  if (bot) c.address = "bot";
  // The player's entity starts clean in the VM with its name, so every hook from SetNewParms on
  // reads its netname.
  const int e = slot + 1;
  pg::clear_entity(s.q.vm, e);
  s.q.live[static_cast<size_t>(e)] = 1;
  set_netname(s, e, name);
  if (parms != nullptr) {
    for (int k = 0; k < 16; k++) {
      c.spawn_parms[k] = parms[k];
      pg::set_global_float(s.q.vm, s.q.layout->g.parm1 + k, parms[k]);
    }
  }
  sh::connect_client(s.sv, slot, spectator, bot, parms == nullptr);
  if (!bot) tell_paused(s, slot);
  fill_world(s, s.world, false);
}

void disconnect(QcServer& s, int slot) {
  if (!s.clients[slot].active) return;
  sh::disconnect_client(s.sv, slot);
  s.clients[slot] = ClientInfo{};
  if (s.paused) request_pause(s, -1, false);
  fill_world(s, s.world, false);
}

void save_change_parms(QcServer& s) {
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!s.clients[i].active) continue;
    call_hook(s, HookId::set_change_parms, s.q.hooks.set_change_parms, i + 1, {});
    for (int k = 0; k < 16; k++)
      s.clients[i].spawn_parms[k] = pg::global_float(s.q.vm, s.q.layout->g.parm1 + k);
  }
}

namespace {

// The rocket jump helper's question of a Quake program (rjump_rules.hpp): the launcher is the
// item bit 32, chosen by impulse 7 in the same command it fires on; it waits out the refire
// (`attack_finished`, when the program has one).
constexpr float kRocketLauncherItem = 32;
constexpr uint8_t kRocketLauncherImpulse = 7;

sh::RjumpReady qc_rocket_ready(void* rules, int slot, sh::MoveCmd& cmd, std::string& why) {
  const QcServer& s = *static_cast<const QcServer*>(rules);
  const int e = slot + 1;
  const auto& f = s.q.layout->f;
  auto value = [&s, e](int offset) {
    return offset < 0 ? 0.0f : pg::as_float(*pg::entity_field(s.q.vm, e, offset));
  };
  if (value(f.deadflag) != 0 || value(f.health) <= 0) return sh::RjumpReady::never;
  const auto items = static_cast<int32_t>(value(f.items));
  if ((items & static_cast<int32_t>(kRocketLauncherItem)) == 0) {
    why = "You have no rocket launcher.\n";
    return sh::RjumpReady::never;
  }
  if (value(f.ammo_rockets) < 1) {
    why = "You have no rockets.\n";
    return sh::RjumpReady::never;
  }
  if (s.world_fields.attack_finished >= 0 &&
      value(s.world_fields.attack_finished) > static_cast<float>(s.sv.time))
    return sh::RjumpReady::soon;
  if (value(f.weapon) != kRocketLauncherItem) cmd.impulse = kRocketLauncherImpulse;
  return sh::RjumpReady::now;
}

}  // namespace

void qc_frame(QcServer& s, const sh::Packet* packets, int count) {
  GE_ZONE("rules.frame");
  // The rocket jump helper rewrites the commands it acts on (rjump_rules.hpp).
  // The view a shot turned is put back after the frame, so no one sees it a frame longer and the
  // player's own view is never moved (his client keeps his angles).
  s.rj_packets.assign(packets, packets + count);
  uint32_t shots = 0;
  sh::Vec3f own[sh::kMaxClients];
  for (sh::Packet& p : s.rj_packets) {
    const sh::Vec3f angles = p.cmds[2].angles;
    if (!rjump_packet(s, p, &s, &qc_rocket_ready, s.sv.time)) continue;
    shots |= 1u << p.client;
    own[p.client] = angles;
  }
  packets = s.rj_packets.data();
  if (s.paused) {
    s.paused_seconds += s.sv.set.mintic;
    if (s.named.paused_tic > 0)
      call_hook(s, HookId::paused_tic, s.named.paused_tic, 0,
                {static_cast<float>(s.paused_seconds)});
  } else {
    sh::server_frame(s.sv, packets, count);
    // The single-player engine's own sounds reach the players (a multiplayer program's host
    // leaves them to its program).
    if (s.sv.set.single_player_clock) send_engine_sounds(s);
  }
  for (int i = 0; shots != 0 && i < sh::kMaxClients; i++) {
    if ((shots & (1u << i)) == 0) continue;
    sh::Vec3f v = own[i];
    v.x = std::clamp(v.x, s.sv.set.minpitch, s.sv.set.maxpitch);
    s.sv.edicts[static_cast<size_t>(i) + 1].v_angle = v;
  }
  update_visclients(s);
  take_client_data(s);
  send_forced_views(s);
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && s.clients[i].drop) disconnect(s, i);
  run_command_buffer(s);
  fill_world(s, s.world, false);
}

}  // namespace shooters_edge::server
