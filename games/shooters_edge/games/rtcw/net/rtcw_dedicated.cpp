// The campaign's server game (rtcw_dedicated.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign as the server core's game
// ge:keywords rtcw campaign server-game levels saves console
// ge:skill net shooter save
// ge:test tests/rtcw_dedicated_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"

#include <algorithm>
#include <atomic>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

#include "gen3/lines.hpp"
#include "gen3/oob.hpp"
#include "gen3/vm_words.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated_parts.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve_level.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"
#include "shooters_edge/net/gen3_file_words.hpp"
#include "shooters_edge/net/live_settings.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace gs = ge::server;
namespace g3 = ge::gen3;
namespace sv = shooters_edge::server;
namespace fs = std::filesystem;

namespace {

constexpr const char* kFirstMap = "escape1";
constexpr int64_t kPassUs = 5000;  // how often the port is read
constexpr int kSkillUsual = 1, kSkillMost = 3;

constexpr gs::GameRule kRules[] = {
    {"sv_protocol", kProtocolHelp, "hybrid", kProtocolValues},
    {"g_gameskill", "How hard the campaign is, from the next level on.", "1",
     "0: easiest; 1: as usual (the default); 2: hard; 3: hardest"},
    {"g_enableBreath", sv::kRtcwBreathHelp, "1", sv::kRtcwBreathValues},
    {"sv_save", "The saved game the server starts from, by its name.", nullptr,
     "empty (the default): the level sv_map names, from its start", false, "loadgame savegame"},
    {"sv_wear", sv::kRtcwWearHelp, nullptr, sv::kRtcwWearValues},
    {"cr_items_look", sv::kRtcwLookHelp, nullptr, sv::kRtcwLookValues},
    {"sv_physics", sv::kRtcwPhysicsHelp, nullptr, sv::kRtcwWearValues},
    {"sv_body", sv::kRtcwBodyHelp, nullptr, sv::kRtcwWearValues},
    {"sv_grapple", sv::kRtcwGrappleHelp, nullptr, sv::kRtcwGrappleValues},
    {"sv_monsters", sv::kRtcwMonstersHelp, nullptr, sv::kRtcwMonstersValues},
    {"cr_monsters_match", sv::kRtcwMonstersMatchHelp, "1", sv::kRtcwMonstersMatchValues},
    {"cheats", "Whether the first level is served with the cheats on, as spdevmap serves one.",
     nullptr, "0: no cheats (the default); 1: cheats, set at start", false, "spdevmap sv_cheats"},
};

constexpr gs::GameWord kWords[] = {
    {"spmap", "spmap <level>: Starts the campaign on that level.", "map", "spdevmap loadgame"},
    {"spdevmap", "spdevmap <level>: Starts the campaign on that level with the cheats on.",
     "devmap", "spmap sv_cheats"},
    {"savegame", "savegame <name>: Saves the game under that name.", nullptr, "loadgame"},
    {"loadgame", "loadgame <name>: Plays on from the game saved under that name.", nullptr,
     "savegame"},
};

std::atomic<int> campaigns_here = 0;
// A campaign counted for as long as it lives, on whatever thread that is.
struct Counted {
  Counted() { ++campaigns_here; }
  ~Counted() { --campaigns_here; }
  Counted(const Counted&) = delete;
  Counted& operator=(const Counted&) = delete;
};

struct Game {
  Counted counted;
  gc::content::SearchPath files;
  std::string root;
  gs::ServerConfig told;
  RtcwServeConfig config;
  RtcwSpServe serve;
  RtcwSpServeTv tv;
  std::unique_ptr<RtcwServeLevel> level;
  std::string first_map, first_save;
  ge::net::Transport idle;  // an offline game's port: nothing comes, nothing leaves
  std::vector<std::string> said;
  std::string fault_told;
  int skill = kSkillUsual;
  bool open = false;
  bool over = false;  // the campaign was finished, and its player told
  int64_t clock_us = 0;
  uint64_t levels_served = 0;
};

Game& of(void* g) { return *static_cast<Game*>(g); }
const Game& of(const void* g) { return *static_cast<const Game*>(g); }

// `level` made the one played, on `start`; the one before it goes only once the match has left it.
template <class Start>
bool play_on(Game& g, std::unique_ptr<RtcwServeLevel> level, Start&& start) {
  sv::RtcwRulesSettings& set = g.serve.rules.set;
  rtcw_campaign_files(g.files, level->name, set);
  set.started_unix = static_cast<int64_t>(std::time(nullptr));
  const bool ok = start(*level);
  g.level = std::move(level);
  g.over = false;
  g.levels_served++;
  if (ok)
    g.said.push_back("Playing " + g.level->name + ".");
  else
    g.said.push_back("The level " + g.level->name + " cannot be played: " + g.serve.fault + ".");
  return ok;
}

bool start_level(Game& g, const std::string& name, bool cheats, sv::RtcwLuggage carried) {
  std::string why;
  std::unique_ptr<RtcwServeLevel> fresh = rtcw_read_serve_level(g.files, name, why);
  if (!fresh) {
    g.said.push_back(why);
    return false;
  }
  sv::RtcwRulesSettings& set = g.serve.rules.set;
  set.skill = g.skill;
  set.cheats = cheats;
  set.carried = std::move(carried);
  return play_on(g, std::move(fresh), [&g](const RtcwServeLevel& l) {
    return rtcw_serve_level(g.serve, l.name, l.map.entity_text, sv::rtcw_brush_collide(*l.tracer),
                            &l.map);
  });
}

// Where the file at `path` under the install is written; a name that is no slot's stays none.
std::string written_at(const std::string& path) {
  return path.empty() ? path : gc::content::kept_path(path);
}

std::vector<uint8_t> whole_file(const std::string& path) {
  if (path.empty()) return {};
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

bool load_save(Game& g, const std::string& slot) {
  const std::string own = rtcw_save_path(g.root, slot), kept = written_at(own);
  std::vector<uint8_t> bytes = whole_file(kept);
  if (bytes.empty() && kept != own) bytes = whole_file(own);  // one the player brought himself
  if (bytes.empty()) {
    g.said.push_back("There is no saved game \"" + slot + "\".");
    return false;
  }
  sv::RtcwSaveHead head;
  std::string why;
  std::unique_ptr<RtcwServeLevel> fresh;
  if (sv::rtcw_save_head(bytes, slot, head, why))
    fresh = rtcw_read_serve_level(g.files, head.map, why);
  if (!fresh) {
    g.said.push_back(why);
    return false;
  }
  g.serve.rules.set.carried = {};
  return play_on(g, std::move(fresh), [&](const RtcwServeLevel& l) {
    return rtcw_serve_saved(g.serve, bytes, slot, l.map.entity_text,
                            sv::rtcw_brush_collide(*l.tracer), &l.map);
  });
}

// Written beside the old one and put in its place whole: a save cut short never replaces a good
// one.
void keep_save(Game& g, const sv::RtcwOwnSave& save) {
  const std::string path = written_at(rtcw_save_path(g.root, save.slot));
  std::error_code ec;
  bool kept = false;
  if (!path.empty()) {
    fs::create_directories(fs::path(path).parent_path(), ec);
    const std::string half = path + ".part";
    std::ofstream out(half, std::ios::binary);
    out.write(reinterpret_cast<const char*>(save.bytes.data()),
              static_cast<std::streamsize>(save.bytes.size()));
    out.close();
    if (out) fs::rename(half, path, ec);
    kept = out && !ec;
  }
  if (!kept) g.said.push_back("The game could not be saved as \"" + save.slot + "\".");
}

// What the last frame left for the server to do: saves to keep, a level to go to, the end.
void look_after(Game& g) {
  for (const sv::RtcwOwnSave& save : std::exchange(g.serve.saves, {})) keep_save(g, save);
  rtcw_take_printed(g.serve, g.said);
  for (const std::string& line : std::exchange(g.serve.asked, {}))
    g.said.push_back("The level asked for \"" + line + "\", which this server does not run.");
  const RtcwServePassage way = rtcw_serve_passage(g.serve);
  if (way.how == sv::RtcwLeaveNow::kNextMap) {
    const sv::RtcwRulesSettings& set = g.serve.rules.set;
    start_level(g, way.map, set.cheats, set.carried);
  } else if (way.how == sv::RtcwLeaveNow::kCredits && !std::exchange(g.over, true)) {
    g3::server_command(g.serve.host.end, -1, "endgame");
  }
}

void pass(Game& g, int64_t now_us) {
  g.serve.serve_frame(now_us);
  look_after(g);
}

bool open_on(Game& g, ge::net::Transport& port, std::string& error) {
  if (!rtcw_serve_open(g.serve, port, g.config, error)) {
    error = "The campaign's server did not open on its port: " + error +
            ". Set sv_protocol to classic, native or hybrid.";
    return false;
  }
  g.open = true;
  const bool ok = g.first_save.empty() ? start_level(g, g.first_map, g.config.rules.cheats, {})
                                       : load_save(g, g.first_save);
  if (!ok) error = g.said.empty() ? "The level cannot be played." : g.said.back();
  return ok;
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
  if (!gc::content::open_game_dir(c.root, c.mod, g->files, error, *content)) return nullptr;
  g->root = c.root;
  g->told = c;
  const auto rule = [&c](const char* name) {
    const auto it = c.rules.find(name);
    return it != c.rules.end() ? it->second : std::string();
  };
  if (const std::string skill = rule("g_gameskill"); !skill.empty())
    g->skill = std::clamp(std::atoi(skill.c_str()), 0, kSkillMost);
  g->first_save = rule("sv_save");
  g->first_map = c.map.empty() ? kFirstMap : c.map;
  g->config.host.protocol = rule("sv_protocol");
  // The characters take the seats after the player's, so the level has every seat there is.
  g->config.host.server.max_clients = kRtcwMaxClients;
  g->config.host.server.seed = c.seed * 2654435761u + 5;
  g->config.host.server.rcon_password = c.rcon_password;
  g->config.host.node_seed = uint64_t(c.seed) + 1;
  g->config.rules.game_type = gc::kRtcwGameSingle;
  g->config.rules.wear = rule("sv_wear");
  g->config.rules.items_look = rule("cr_items_look");
  if (const std::string breath = rule("g_enableBreath"); !breath.empty())
    g->config.rules.breath = breath;
  g->config.rules.physics = rule("sv_physics");
  g->config.rules.body = rule("sv_body");
  g->config.rules.grapple = rule("sv_grapple");
  g->config.rules.monsters = rule("sv_monsters");
  g->config.rules.monsters_match = rule("cr_monsters_match") != "0";
  g->config.rules.cheats = c.cheats != 0 || rule("cheats") == "1";
  g->config.seed = c.seed;
  g->config.host_name = c.hostname;
  g->config.version = kProgramVersion;
  if (c.offline && !open_on(*g, g->idle, error)) return nullptr;
  return g.release();
}

void destroy(void* game) { delete static_cast<Game*>(game); }

bool serve(void* game, ge::net::Transport& port, std::string& error) {
  return of(game).open || open_on(of(game), port, error);
}

double frame_seconds(const void* /*game*/) { return double(kPassUs) / 1e6; }

void net_frame(void* game, int64_t now_us) {
  if (of(game).open) pass(of(game), now_us);
}

void frame(void* game) {
  Game& g = of(game);
  if (g.open) pass(g, g.clock_us += kPassUs);
}

int people(const void* game) { return rtcw_people(of(game).serve); }

uint64_t hash(const void* game) {
  const Game& g = of(game);
  uint64_t h = 1469598103934665603ull;
  const auto fold = [&h](const void* bytes, size_t size) {
    const auto* p = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < size; i++) h = (h ^ p[i]) * 1099511628211ull;
  };
  fold(&g.serve.time, sizeof g.serve.time);
  fold(&g.levels_served, sizeof g.levels_served);
  if (!g.serve.running) return h;
  const gc::RtcwPlayerState& ps = g.serve.rules.game.clients[0];
  fold(ps.origin, sizeof ps.origin);
  fold(ps.velocity, sizeof ps.velocity);
  fold(ps.stats, sizeof ps.stats);
  return h;
}

bool console_line(void* game, const std::string& line) {
  Game& g = of(game);
  if (!g.open) return false;
  std::vector<std::string> words;
  g3::line_words(line, words);
  if (words.empty()) return true;
  const auto is = [&words](std::string_view word) { return g3::same_word(words[0], word); };
  const bool dev = is("spdevmap") || is("devmap");
  if (dev || is("spmap") || is("map")) {
    if (words.size() < 2)
      g.said.push_back("The level is " + g.level->name + ". Name another after the word.");
    else
      start_level(g, words[1], dev || g.told.cheats != 0, {});
    return true;
  }
  if (is("loadgame")) {
    if (words.size() < 2)
      g.said.emplace_back("Name the saved game after the word.");
    else
      load_save(g, words[1]);
    return true;
  }
  if (gen3_file_line(g.files, words, g.said) || g3::vm_line(words, "qagame", nullptr, g.said))
    return true;
  if (!g.serve.running) return false;
  g.serve.serve_console(line);
  const bool taken = g.serve.asked.empty() || g.serve.asked.back() != line;
  if (!taken) g.serve.asked.pop_back();
  look_after(g);
  return taken;
}

void console_lines(void* game, std::vector<std::string>& out) {
  Game& g = of(game);
  for (std::string& line : std::exchange(g.said, {})) out.push_back(std::move(line));
}

std::string drop_error(void* game) {
  Game& g = of(game);
  if (g.serve.fault == g.fault_told) return {};
  return g.fault_told = g.serve.fault;
}

void crash(void* game, const std::string& text) { rtcw_let_all_go(of(game).serve, text); }

void quit(void* game, const std::string& reason, bool restart) {
  Game& g = of(game);
  if (g.open) rtcw_say_goodbye(g.serve, reason, restart);
}

void maps(const void* game, std::vector<std::string>& out) {
  out = gc::content::map_names(of(game).files, *gc::content::find_profile("rtcw"));
}

std::string status(const void* game) {
  const Game& g = of(game);
  return "level=" + (g.level ? g.level->name : std::string("none")) +
         " frames=" + std::to_string(g.serve.frames) +
         " snapshots=" + std::to_string(g.serve.snapshots);
}

void fill_status(const void* game, ge::net::Status& st) {
  const Game& g = of(game);
  st.map = g.level ? g.level->name : g.first_map;
  st.keys.emplace_back("*game", "rtcw");
  st.mode = "campaign";
  st.max_players = 1;
  st.locked = true;  // the player who started it, alone
}

bool configured(void* game, const gs::ServerConfig& c, std::string& /*error*/) {
  Game& g = of(game);
  if (const auto it = c.rules.find("g_gameskill"); it != c.rules.end() && !it->second.empty())
    g.skill = std::clamp(std::atoi(it->second.c_str()), 0, kSkillMost);
  if (const auto it = c.rules.find("g_enableBreath"); it != c.rules.end() && !it->second.empty())
    g.serve.rules.set.breath = it->second;
  const auto physics = c.rules.find("sv_physics");
  g.serve.rules.set.physics = physics != c.rules.end() ? physics->second : std::string();
  if (c.cheats != g.told.cheats) g.serve.rules.set.cheats = c.cheats != 0;
  for (std::string& line : settings_for_the_next_start(g.told, c))
    g.said.push_back(std::move(line));
  g.told = c;
  return true;
}

std::string rule_now(const void* game, const char* name) {
  const Game& g = of(game);
  return std::string_view(name) == "g_gameskill" ? std::to_string(g.serve.rules.set.skill)
                                                 : std::string();
}

// The level for those who watch it. The core hands a game it only reads; what was told last is
// ours to keep.
Game& watched(const void* game) { return of(const_cast<void*>(game)); }

void add_tv(gs::ServerGame& s) {
  rtcw_tv_watch_hooks(s);
  s.tv_frame = [](const void* game, std::vector<uint8_t>& out) {
    g3::serve_tv_frame(watched(game).tv, watched(game).serve, out);
  };
  s.tv_keyframe = [](const void* game, std::vector<uint8_t>& out) {
    g3::serve_tv_keyframe(watched(game).tv, watched(game).serve, out);
  };
  s.player_view = [](const void* game, int player, std::vector<uint8_t>& out) {
    g3::serve_player_view<RtcwSpEndGame>(of(game).serve, player, out);
  };
  s.tv_commands = [](const void* game, std::vector<ge::replay::PlayerCommand>& out) {
    const auto& ran = of(game).serve.commands;
    out.insert(out.end(), ran.begin(), ran.end());
  };
}

gs::ServerGame made() {
  gs::ServerGame s;
  s.binary = "sesv";
  s.title = "Shooter's Edge playing Return to Castle Wolfenstein's campaign";
  s.version_text = kProgramVersion;
  s.protocol = ge::net::protocol_id("shooters_edge", 1);
  s.default_port = kPortRtcw;
  s.max_clients = 1;
  s.default_map = kFirstMap;
  s.base_dir = "main";
  s.scope_names = "rtcw";
  s.rules = kRules;
  s.rule_count = static_cast<int>(std::size(kRules));
  s.words = kWords;
  s.word_count = static_cast<int>(std::size(kWords));
  s.create = create;
  s.destroy = destroy;
  s.frame_seconds = frame_seconds;
  s.frame = frame;
  s.seated = people;
  s.people = people;
  s.hash = hash;
  s.console_lines = console_lines;
  s.console = console_line;
  s.quit = quit;
  s.drop_error = drop_error;
  s.crash = crash;
  s.maps = maps;
  s.status = status;
  s.fill_status = fill_status;
  s.rule_now = rule_now;
  s.configured = configured;
  s.default_timeout_s = 200;
  s.recorded_game = [](const void*) { return std::string(kRtcwRecorded); };
  s.plays_recording_of = [](std::string_view game) { return rtcw_names_recording(game); };
  s.serve = serve;
  s.net_frame = net_frame;
  add_tv(s);
  return s;
}

}  // namespace

const gs::ServerGame& rtcw_campaign_game() {
  static const gs::ServerGame game = made();
  return game;
}

RtcwSpServe& rtcw_campaign_serve(void* game) { return of(game).serve; }

bool rtcw_campaign_served_here() { return campaigns_here > 0; }

std::string rtcw_save_path(const std::string& root, std::string_view slot) {
  constexpr std::string_view kPlain =
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_- /";
  constexpr size_t kLongest = 64;
  if (slot.empty() || slot.size() > kLongest || slot.front() == '/' || slot.back() == '/' ||
      slot.find_first_not_of(kPlain) != std::string_view::npos ||
      std::count(slot.begin(), slot.end(), '/') > 1)
    return {};
  return root + "/main/saves/" + std::string(slot) + ".save";
}

}  // namespace shooters_edge::net
