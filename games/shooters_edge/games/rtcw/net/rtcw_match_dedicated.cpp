// A multiplayer match's server game (rtcw_match_dedicated.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer match as the server core's game
// ge:keywords rtcw match server-game rotation kick status bot_minplayers
// ge:skill net shooter
// ge:test tests/rtcw_match_dedicated_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/classic/match_log.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>
#include <utility>

#include "gen3/bot_server.hpp"
#include "gen3/lines.hpp"
#include "gen3/match_log.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "gen3/vm_words.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated_parts.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_owner.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_remix.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_report.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_roster.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_words.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_packs.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve_level.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_gate.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_settings.hpp"
#include "shooters_edge/net/gen3_file_words.hpp"
#include "shooters_edge/net/live_settings.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/shared_masters.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace gs = ge::server;
namespace g3 = ge::gen3;
namespace con = ge::console;
namespace sv = shooters_edge::server;

namespace {

constexpr const char* kFirstMatchMap = "mp_beach";
constexpr int64_t kPassUs = 5000;
constexpr int32_t kBotThinkMs = 50;

using Words = std::vector<std::string>;

struct Game {
  gc::content::SearchPath files;
  gs::ServerConfig told;
  con::Cvars cvars;  // outlives the match, whose rules it is bound to
  RtcwServeConfig config;
  RtcwMpServe serve;
  RtcwMatchOwner owner;
  RtcwServeTv tv;
  RtcwRoster roster;
  RtcwOtherMaps others;
  g3::MatchLog log;
  ToldPacks packs;  // what the match's players are told of and sent
  std::unique_ptr<RtcwServeLevel> level;
  ge::net::Transport idle;  // an offline game's port: nothing comes, nothing leaves
  Words said, rotation;
  std::string first_map, fault_told;
  size_t turn = 0;        // of the rotation, the next to play
  int32_t set_aside = 0;  // the kind of match asked for that this map is not laid out for
  bool open = false;
  int64_t clock_us = 0;
  uint64_t levels_served = 0;
};

Game& of(void* g) { return *static_cast<Game*>(g); }
const Game& of(const void* g) { return *static_cast<const Game*>(g); }

// What this game's bots have of the shared settings: they never chat, read no character's files,
// and neither blast jump nor throw a hook; they think each frame of the server.
g3::BotServerDefaults bots_have() {
  return {.think_ms = kBotThinkMs,
          .rocket_jumps = false,
          .without = {"bot_nochat", "bot_fastchat", "bot_rocketjump", "bot_grapple",
                      "bot_reloadcharacters"}};
}

// The bots' settings as they stand, handed to the roster and to the bots.
void set_bots(Game& g) {
  g.roster.set = g3::bot_server_settings(g.cvars, bots_have());
  if (g.serve.bots) g.serve.bots->think_ms = g.roster.set.think_ms;
}

void bind_bot_settings(con::Cvars& v, RtcwRoster& roster) {
  g3::add_bot_server_settings(v, bots_have());
  v.bind({.name = "g_spSkill",
          .fallback = "2",
          .flags = con::kServer,
          .help = "How well bots play that are added with no skill of their own.",
          .kind = con::CvarKind::integer,
          .min = 1,
          .max = 4,
          .values = "1: poorly; 2: fairly (the default); 3: well; 4: best",
          .related = "bot_minplayers addbot"},
         &roster.skill);
}

// Every setting of the server's own, beside the rules': one bound elsewhere is no setting of the
// program (its command line, its server.cfg, its manual), which are made from these.
void bind_own_settings(Game& g) {
  bind_bot_settings(g.cvars, g.roster);
  rtcw_other_maps_bind(g.cvars, g.others);
  rtcw_owner_bind(g.owner, g.cvars);
  bind_gen3_voice(g.cvars, g.serve.voice.set);
  g3::bind_match_log(g.cvars, g.log, "");
}

// What the match logged since the last look, added to the file's end (gen3's `keep_match_log`).
void keep_log(Game& g) {
  std::string& log = g.serve.rules.match.log;
  g3::keep_match_log(g.log, &log, log, g.said);
  log.clear();
  g.log.at = 0;
  g.serve.rules.set.keeps_log = !g.log.name.empty();
}

Words words_apart(const std::string& text) {
  Words out;
  for (const std::string_view w : g3::split_words(text)) out.emplace_back(w);
  return out;
}

bool has_file(const Game& g, const std::string& path) {
  std::vector<uint8_t> store;
  return !gc::content::find_file(g.files, path, store).empty();
}

// Whether `map`, whose world is flagged so, is laid out for that kind of match. A map says which
// kinds it leaves out, and the checkpoints need a script of their own.
bool laid_out(const Game& g, const std::string& map, int32_t flags, int32_t type) {
  constexpr int32_t kNoObjectives = 1, kNoStopwatch = 2, kNoCheckpoints = 4;
  switch (type) {
    case gc::kRtcwGameObjective:
      return (flags & kNoObjectives) == 0;
    case gc::kRtcwGameStopwatch:
      return (flags & kNoStopwatch) == 0;
    default:
      return (flags & kNoCheckpoints) == 0 && has_file(g, sv::rtcw_match_script_file(map, type));
  }
}

// The kind of match asked for, whatever the last map was played as.
int32_t type_asked(Game& g) {
  const con::Cvar* asked = g.cvars.find("g_gametype");
  const std::string& text = asked->has_latched ? asked->latched : asked->value;
  const int32_t number = std::atoi(text.c_str());
  int32_t type = gc::rtcw_multi_game_type(number);
  if (type != number)
    g.said.push_back("There is no kind of match " + text + ", so the objectives are played.");
  if (!asked->has_latched && g.set_aside != 0) type = g.set_aside;
  g.set_aside = 0;
  return type;
}

// That kind, unless the map is not laid out for it: then the objectives, or the checkpoints on a
// map with nothing else.
int32_t type_for(Game& g, const std::string& map, int32_t flags) {
  const int32_t type = type_asked(g);
  if (laid_out(g, map, flags, type)) return type;
  const bool holds = !laid_out(g, map, flags, gc::kRtcwGameObjective) &&
                     laid_out(g, map, flags, gc::kRtcwGameCheckpoint);
  g.said.push_back(map + " is not laid out for that kind of match, so its " +
                   (holds ? "checkpoints" : "objectives") + " are played.");
  g.set_aside = type;
  return holds ? gc::kRtcwGameCheckpoint : gc::kRtcwGameObjective;
}

// The map `name` out of the packs, else (`cr_enabled`) out of another game's; null with why.
std::unique_ptr<RtcwServeLevel> read_map(const Game& g, const std::string& name, std::string& why) {
  std::vector<uint8_t> bytes;
  if (!has_file(g, "maps/" + name + ".bsp") && rtcw_other_map(g.others, name, bytes))
    return rtcw_read_foreign_level(bytes, name, why);
  return rtcw_read_serve_level(g.files, name, why);
}

// Another game's map has nothing to blow up, carry or hold: whatever kind of match is asked for, it
// is fought for kills under the plainest kind's rules.
int32_t type_on(Game& g, const RtcwServeLevel& level) {
  if (level.foreign) {
    if (const int32_t type = type_asked(g); type != gc::kRtcwGameObjective) g.set_aside = type;
    return gc::kRtcwGameObjective;
  }
  const auto& all = level.map.entities;
  const std::string flags = all.empty() ? "" : all[0].get_any_case("spawnflags");
  return type_for(g, level.name, std::atoi(flags.c_str()));
}

// The settings that are cheats follow the map's word on them.
void allow_cheats(Game& g, bool on) { g.cvars.set("sv_cheats", on ? "1" : "0", con::Source::code); }

bool start_map(Game& g, const std::string& name, bool cheats) {
  std::string why;
  if (rtcw_campaign_map(g.files, name)) {
    g.said.push_back("The map \"" + name +
                     "\" is one of the campaign's, which no match is played on.");
    return false;
  }
  std::unique_ptr<RtcwServeLevel> fresh = read_map(g, name, why);
  if (!fresh) {
    g.said.push_back(why);
    return false;
  }
  const int32_t type = type_on(g, *fresh);
  g.cvars.set("g_gametype", std::to_string(type), con::Source::code);
  allow_cheats(g, cheats);
  sv::rtcw_match_settings_start(g.cvars, g.serve.settings_told);
  sv::RtcwRulesSettings& set = g.serve.rules.set;
  set.cheats = cheats;
  rtcw_match_files(g.files, *fresh, type, set);
  g.serve.config.frame_ms = rtcw_owner_frame_ms(g.owner);
  keep_log(g);
  if (g.log.name.empty()) g.said.emplace_back("Not logging to disk.");
  g.serve.rules.rounds = {};
  g.serve.rules.match = {};
  rtcw_tell_packs(g.packs,
                  {.mod = g.told.mod,
                   .map = fresh->name,
                   .script = sv::rtcw_match_script_file(fresh->name, type),
                   .pure = g.owner.set.pure,
                   .sends = g.owner.set.sends},
                  g.files, g.serve.host.end, g.said);
  const bool ok = rtcw_serve_level(g.serve, fresh->name, fresh->map.entity_text,
                                   sv::rtcw_brush_collide(*fresh->tracer), &fresh->map);
  g3::server_state_told(g.cvars, g.serve.running, "");
  g.level = std::move(fresh);  // the one before goes only now that the match has left it
  g.levels_served++;
  g.owner.desk.map = g.level->name;
  g.said.push_back(ok ? "Playing " + g.level->name + "."
                      : g.level->name + " cannot be played: " + g.serve.fault + ".");
  set_bots(g);
  if (ok) rtcw_roster_level(g.roster, g.serve, g.level->name, g.said);
  return ok;
}

bool run_own(Game& g, const std::string& line);

// The match over: what `nextmap` holds, else the rotation's next; with neither, or a map that is
// not there, the level starts again where it is.
void go_on(Game& g) {
  const uint64_t before = g.levels_served;
  if (const std::string next = g.cvars.find("nextmap")->value; !next.empty()) {
    const auto text = [&g](std::string_view name) {
      const con::Cvar* v = g.cvars.find(name);
      return v != nullptr ? v->value : std::string();
    };
    g3::run_line(next, text, [&g](std::string_view one) { run_own(g, std::string(one)); });
    if (g.levels_served != before) return;
  }
  for (size_t tries = 0; tries < g.rotation.size(); ++tries) {
    const std::string map = g.rotation[g.turn++ % g.rotation.size()];
    if (start_map(g, map, g.serve.rules.set.cheats)) return;
  }
  start_map(g, std::string(g.level->name), g.serve.rules.set.cheats);
}

void change_map(Game& g, const Words& words, bool dev) {
  if (words.size() < 2) {
    g.said.push_back("The map is " + g.level->name + ". Name another after the word.");
    return;
  }
  for (size_t i = 2; i + 1 < words.size(); i += 2) {
    if (g3::same_word(words[i], "cheats"))
      dev = dev || words[i + 1] == "1";
    else if (g.cvars.find(words[i]) != nullptr)
      g.cvars.set(words[i], words[i + 1], con::Source::local);
  }
  start_map(g, words[1], dev || g.told.cheats != 0);
}

// A line that is the server's to run, whoever asked: the console, a vote, `nextmap`.
bool run_own(Game& g, const std::string& line) {
  Words words;
  g3::line_words(line, words);
  if (words.empty()) return true;
  const auto is = [&words](std::string_view word) { return g3::same_word(words[0], word); };
  if (is("map") || is("devmap"))
    change_map(g, words, is("devmap"));
  else if (is("addbot"))
    rtcw_roster_add(g.roster, g.serve, words, g.said);
  else
    return gen3_file_line(g.files, words, g.said) ||
           g3::vm_line(words, "qagame", nullptr, g.said) ||
           g3::server_line(g.serve.host.end, g.owner.desk, words, g.said) ||
           g3::setting_line(g.cvars, words, g.said);
  return true;
}

// What the rules asked of their server since the last look: a vote's line, the way on.
void look_after(Game& g) {
  for (const std::string& line : std::exchange(g.serve.asked, {}))
    for (const std::string& one : g3::split_commands(line)) {
      const std::vector<std::string_view> words = g3::split_words(one);
      if (words.size() == 2 && g3::same_word(words[0], "vstr"))
        go_on(g);
      else if (!run_own(g, one))
        g.said.push_back("The match asked for \"" + one + "\", which this server does not run.");
    }
  rtcw_take_printed(g.serve, g.said);
}

bool console_line(void* game, const std::string& line);

void pass(Game& g, int64_t now_us) {
  // The match's end asks for the next map only where there is one, and once.
  if (!g.serve.rules.match.round.over)
    g.serve.goes_on = !g.rotation.empty() || !g.cvars.find("nextmap")->value.empty();
  rtcw_owner_before(g.owner, g.serve, g.cvars, g.said);
  if (g.serve.running && g.serve.time > g3::kServerClockEndMs) {  // before the clock runs out
    g3::server_empty(g.serve.host.end, "Restarting server due to time wrapping", g.said);
    g.serve.time = 0;
    start_map(g, std::string(g.level->name), g.serve.rules.set.cheats);
  }
  g.serve.serve_frame(now_us);
  look_after(g);
  keep_log(g);
  set_bots(g);
  rtcw_roster_frame(g.roster, g.serve, g.said);
  rtcw_owner_after(
      g.owner, g.serve, now_us, g.serve.host.socket == &g.idle,
      [&g](const std::string& line) { return console_line(&g, line); }, g.said);
}

void set_rules(Game& g, const gs::ServerConfig& c) {
  for (const auto& [name, value] : c.rules)
    if (!value.empty() && g.cvars.find(name) != nullptr)
      g.cvars.set(name, value, con::Source::local);
}

bool open_on(Game& g, ge::net::Transport& port, std::string& error) {
  if (!rtcw_serve_open(g.serve, port, g.config, error)) {
    error = "The match's server did not open on its port: " + error +
            ". Set sv_protocol to classic, native or hybrid.";
    return false;
  }
  g.open = true;
  g.serve.host.end.game_folder = g.told.mod;
  g.serve.host.end.make_room = [&g](int slot) { return rtcw_serve_bot_leaves(g.serve, slot); };
  allow_cheats(g, g.config.rules.cheats);
  set_rules(g, g.told);
  if (!start_map(g, g.first_map, g.config.rules.cheats)) {
    error = g.said.empty() ? "The map cannot be played." : g.said.back();
    return false;
  }
  rtcw_roster_fill(g.roster, g.serve, g.told.bots, g.said);
  return true;
}

void* create(const gs::ServerConfig& c, std::string& error) {
  auto g = std::make_unique<Game>();
  const gc::content::Profile* content = gc::content::find_profile("rtcw");
  if (content == nullptr) {
    error =
        "this build has no content row for Return to Castle Wolfenstein; build it with rtcw "
        "among its games";
    return nullptr;
  }
  if (!gc::content::open_game_dir(c.root, c.mod, g->files, error, *content, true)) return nullptr;
  bind_own_settings(*g);
  g->owner.shared_masters = announce_masters("rtcw", c.masters);
  rtcw_owner_serves(g->owner, g->serve);
  g->roster.files = &g->files;
  g->roster.other = [&others = g->others](const std::string& map, std::vector<uint8_t>& bytes) {
    return rtcw_other_map(others, map, bytes);
  };
  g->roster.keep = gc::content::kept_path(c.root + "/" + std::string(content->base_dir));
  g->log.folder = g->roster.keep;
  // A run whose clock is not the wall's but has players (a lab's) asks to wait for it as well.
  g->roster.waits = c.offline || c.rules.contains("bot_map_waits");
  g->told = c;
  g->serve.tell_watched = c.demo_inputs != 0;
  g->first_map = c.map.empty() ? kFirstMatchMap : c.map;
  g->rotation = words_apart(c.maprotation);
  RtcwServeConfig& to = g->config;
  if (const auto mode = c.rules.find("sv_protocol"); mode != c.rules.end())
    to.host.protocol = mode->second;
  if (const auto kept = c.rules.find("sv_ruleset"); kept != c.rules.end())
    to.ruleset = kept->second;
  to.host.server.max_clients = std::clamp(c.maxclients, 1, int(kRtcwMaxClients));
  to.host.server.seed = c.seed * 2654435761u + 7;
  to.host.server.rcon_password = c.rcon_password;
  to.host.node_seed = uint64_t(c.seed) + 1;
  const auto cheats = c.rules.find("cheats");
  to.rules.cheats = c.cheats != 0 || (cheats != c.rules.end() && cheats->second == "1");
  to.rules.keeps_talk = true;
  to.seed = c.seed;
  to.host_name = c.hostname;
  to.version = kProgramVersion;
  to.password = c.password;
  if (!c.motd.empty()) g->cvars.set("g_motd", c.motd, con::Source::code, true);
  to.settings = &g->cvars;
  if (c.offline && !open_on(*g, g->idle, error)) return nullptr;
  return g.release();
}

bool serve(void* game, ge::net::Transport& port, std::string& error) {
  return of(game).open || open_on(of(game), port, error);
}

void net_frame(void* game, int64_t now_us) {
  if (of(game).open) pass(of(game), now_us);
}

void frame(void* game) {
  Game& g = of(game);
  if (g.open) pass(g, g.clock_us += kPassUs);
}

int people(const void* game) { return rtcw_people(of(game).serve); }

// Those of them that are bots: a program that joined from elsewhere and says so in its info.
int bots_from_elsewhere(const void* game) {
  const RtcwMpServe& serve = of(game).serve;
  const auto& slots = serve.host.end.slots;
  int n = 0;
  for (size_t slot = 0; slot < std::min(slots.size(), serve.rules.seats.size()); ++slot)
    if (slots[slot].state >= g3::SlotState::connected && rtcw_is_a_bot(serve, slot)) ++n;
  return n;
}

int seated(const void* game) {
  const Game& g = of(game);
  int n = 0;
  for (size_t slot = 0; slot < g.serve.rules.seats.size(); ++slot)
    n += g.serve.rules_has(int(slot)) ? 1 : 0;
  return n;
}

uint64_t hash(const void* game) {
  const Game& g = of(game);
  uint64_t h = 1469598103934665603ull;
  const auto fold = [&h](const void* bytes, size_t size) {
    const auto* p = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < size; i++) h = (h ^ p[i]) * 1099511628211ull;
  };
  fold(&g.serve.time, sizeof g.serve.time);
  fold(&g.levels_served, sizeof g.levels_served);
  for (size_t n = 0; n < g.serve.rules.seats.size() && g.serve.running; ++n) {
    if (!g.serve.rules_has(int(n))) continue;
    const gc::RtcwPlayerState& ps = g.serve.rules.game.clients[n];
    fold(ps.origin, sizeof ps.origin);
    fold(ps.stats, sizeof ps.stats);
    fold(ps.persistant, sizeof ps.persistant);
  }
  return h;
}

bool console_line(void* game, const std::string& line) {
  Game& g = of(game);
  if (!g.open) return false;
  Words words;
  g3::line_words(line, words);
  const bool on =
      words.size() == 2 && g3::same_word(words[0], "vstr") && g3::same_word(words[1], "nextmap");
  if (on) {
    go_on(g);
    return true;
  }
  if (run_own(g, line)) return true;
  if (!g.serve.running) return false;
  g.serve.serve_console(line);
  const bool taken = g.serve.asked.empty() || g.serve.asked.back() != line;
  if (!taken) g.serve.asked.pop_back();
  look_after(g);
  return taken;
}

void console_lines(void* game, std::vector<std::string>& out) {
  for (std::string& line : std::exchange(of(game).said, {})) out.push_back(std::move(line));
}

std::string drop_error(void* game) {
  Game& g = of(game);
  if (g.serve.fault == g.fault_told) return {};
  return g.fault_told = g.serve.fault;
}

void quit(void* game, const std::string& reason, bool restart) {
  Game& g = of(game);
  if (!g.open) return;
  rtcw_say_goodbye(g.serve, reason, restart);
  rtcw_owner_closes(g.owner, g.serve);
}

void maps(const void* game, std::vector<std::string>& out) {
  const auto& files = of(game).files;
  out = gc::content::map_names(files, *gc::content::find_profile("rtcw"));
  std::erase_if(out, [&files](const std::string& map) { return rtcw_campaign_map(files, map); });
}

std::string status(const void* game) {
  const Game& g = of(game);
  return "map=" + (g.level ? g.level->name : std::string("none")) +
         " frames=" + std::to_string(g.serve.frames) +
         " snapshots=" + std::to_string(g.serve.snapshots);
}

std::string_view type_name(int32_t type) {
  switch (type) {
    case gc::kRtcwGameStopwatch:
      return "stopwatch";
    case gc::kRtcwGameCheckpoint:
      return "checkpoint";
    case gc::kRtcwGameCaptureHold:
      return "capture and hold";
    default:
      return "objective";
  }
}

void fill_status(const void* game, ge::net::Status& st) {
  const Game& g = of(game);
  st.map = g.level ? g.level->name : g.first_map;
  st.keys.emplace_back("*game", "rtcw");
  st.mode = type_name(g.serve.rules.set.game_type);
  st.max_players = g.config.host.server.max_clients;
  st.locked = sv::rtcw_match_asks_password(g.serve.rules.set);
  if (!g.serve.running) return;
  const sv::RtcwGameRules& r = g.serve.rules;
  constexpr size_t kTextSideScores = 6;
  constexpr int32_t kMinuteMs = 60000;
  constexpr const auto& kSides = kRtcwSideWords;
  for (size_t side = 0; side < std::size(kSides); ++side) {
    ge::net::StatusTeam& t = st.teams.emplace_back();
    t.name = kSides[side];
    t.score = std::atoi(r.texts[kTextSideScores + side].c_str());
  }
  // As its scoreboard has them: best first, the watchers last.
  for (const int slot : sv::rtcw_match_ranks(r)) {
    if (!g.serve.rules_has(slot)) continue;
    const auto n = size_t(slot);
    const sv::RtcwSeat& seat = r.seats[n];
    const sv::RtcwMatchPlayer& f = r.match.players[n];
    ge::net::StatusPlayer& p = st.players.emplace_back();
    p.name = seat.name;
    p.score = sv::rtcw_match_points(r, slot);
    p.ping_ms = uint16_t(std::clamp(seat.ping, 0, 999));
    p.minutes = uint16_t(std::clamp((r.game.level_time - f.entered_at) / kMinuteMs, 0, 9999));
    if (seat.team == sv::kRtcwTeamAxis || seat.team == sv::kRtcwTeamAllies)
      p.team = kSides[size_t(seat.team - sv::kRtcwTeamAxis)];
    if (seat.team == sv::kRtcwTeamSpectator) p.flags |= ge::net::kPlayerSpectator;
    if (rtcw_is_a_bot(g.serve, n)) p.flags |= ge::net::kPlayerBot;
  }
}

bool configured(void* game, const gs::ServerConfig& c, std::string& /*error*/) {
  Game& g = of(game);
  if (c.password != g.told.password) rtcw_serve_password(g.serve, c.password);
  g.serve.config.host_name = c.hostname;
  g.serve.tell_watched = c.demo_inputs != 0;
  if (c.motd != g.told.motd) g.cvars.set("g_motd", c.motd, con::Source::code);
  g.serve.host.end.config.rcon_password = c.rcon_password;
  if (c.cheats != g.told.cheats) g.serve.rules.set.cheats = c.cheats != 0;
  if (c.maprotation != g.told.maprotation) {
    g.rotation = words_apart(c.maprotation);
    g.turn = 0;
  }
  for (std::string& line : settings_for_the_next_start(g.told, c))
    g.said.push_back(std::move(line));
  g.told = c;
  if (g.serve.running) g.serve.serve_settings_told();
  return true;
}

std::string rule_now(const void* game, const char* name) {
  const con::Cvar* v = of(game).cvars.find(name);
  return v != nullptr ? v->value : std::string();
}

// The match for those who watch it. The core hands a game it only reads; what was told last is
// ours to keep, and the served match answers for its state through calls that may write.
Game& watched(const void* game) { return of(const_cast<void*>(game)); }

void add_tv(gs::ServerGame& s) {
  rtcw_tv_watch_hooks(s);
  s.tv_frame = [](const void* game, std::vector<uint8_t>& out) {
    ge::gen3::serve_tv_frame(watched(game).tv, watched(game).serve, out);
  };
  s.tv_keyframe = [](const void* game, std::vector<uint8_t>& out) {
    ge::gen3::serve_tv_keyframe(watched(game).tv, watched(game).serve, out);
  };
  s.player_view = [](const void* game, int player, std::vector<uint8_t>& out) {
    ge::gen3::serve_player_view<RtcwMpEndGame>(watched(game).serve, player, out);
  };
  s.tv_commands = [](const void* game, std::vector<ge::replay::PlayerCommand>& out) {
    const auto& ran = of(game).serve.commands;  // the bots' among them
    out.insert(out.end(), ran.begin(), ran.end());
  };
}

gs::ServerGame made() {
  gs::ServerGame s;
  s.binary = "sesv";
  s.title = "Shooter's Edge playing Return to Castle Wolfenstein's multiplayer";
  s.version_text = kProgramVersion;
  s.protocol = ge::net::protocol_id("shooters_edge", 1);
  s.default_port = kPortRtcw;
  s.default_map = kFirstMatchMap;
  s.base_dir = "main";
  s.scope_names = "rtcw";
  s.create = create;
  s.destroy = [](void* game) {
    Game& g = of(game);
    if (g.serve.running) {
      sv::rtcw_match_logs(g.serve.rules, gc::log_ends());
      sv::rtcw_match_logs(g.serve.rules, gc::kLogRule);
      keep_log(g);
    }
    delete &g;
  };
  s.frame_seconds = [](const void*) { return double(kPassUs) / 1e6; };
  s.frame = frame;
  s.seated = seated;
  s.people = people;
  s.joined_bots = bots_from_elsewhere;
  s.rest = [](void* game, bool resting) { of(game).serve.resting = resting; };
  s.hash = hash;
  s.phase = [](const void* game) { return of(game).serve.serve_phase(); };
  s.console_lines = console_lines;
  s.console = console_line;
  s.quit = quit;
  s.drop_error = drop_error;
  s.crash = [](void* game, const std::string& text) { rtcw_let_all_go(of(game).serve, text); };
  s.maps = maps;
  s.status = status;
  s.fill_status = fill_status;
  s.rule_now = rule_now;
  s.configured = configured;
  s.default_timeout_s = 240;
  s.recorded_game = [](const void*) { return std::string(kRtcwRecorded); };
  s.plays_recording_of = [](std::string_view game) { return rtcw_names_recording(game); };
  s.serve = serve;
  s.net_frame = net_frame;
  s.match_report = [](void* game, ge::net::MatchReport& out) {
    Game& g = of(game);
    return g.level && rtcw_match_report(g.serve, g.level->name, out);
  };
  s.demo_match = [](const void* game, const ge::net::MatchReport&, ge::replay::metadata::Demo& demo,
                    ge::replay::metadata::Match& match) {
    const Game& g = of(game);
    rtcw_match_told(g.serve, g.told.mod, demo, match);
  };
  s.demo_game = [](const void* game, ge::replay::metadata::Demo& demo) {
    rtcw_game_told(of(game).told.mod, demo);
  };
  add_tv(s);
  return s;
}

}  // namespace

const gs::ServerGame& rtcw_match_game() {
  static const gs::ServerGame game = made();
  return game;
}

RtcwMpServe& rtcw_match_serve(void* game) { return of(game).serve; }

std::vector<con::ManualEntry> rtcw_match_manual(std::string_view layer) {
  const auto g = std::make_unique<Game>();
  bind_own_settings(*g);
  sv::rtcw_match_settings_add(g->cvars, g->serve.rules.set);
  return con::describe_settings(g->cvars, layer);
}

}  // namespace shooters_edge::net
