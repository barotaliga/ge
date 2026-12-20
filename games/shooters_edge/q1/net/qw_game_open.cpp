// The QuakeWorld dedicated server, opened (qw_game.hpp): the listen seat's hooks, the rules a
// server registers, the mod's program and packages loaded, the room opened, and the game created
// from the core's config.
//
// ge:summary The QuakeWorld dedicated server: hooks, rules, the mod's program and packages, create
// ge:keywords qw_game create open-room load-packages open-program all-rules host-tap
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_game_test.cpp
#include "shooters_edge/q1/net/qw_game_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_game;

namespace detail::qw_game {

void host_print(void* ctx, int slot, int level, const std::string& text) {
  const cl::ListenHost& h = *static_cast<const cl::ListenHost*>(ctx);
  if (slot == 0 && h.print != nullptr) h.print(h.ctx, level, text);
}

// A voice the endpoint relayed to a listen server's own player (slot 0), to the window.
void host_voice(void* ctx, int slot, const SvcMsg& v) {
  const cl::ListenHost& h = *static_cast<const cl::ListenHost*>(ctx);
  if (slot == 0 && h.heard != nullptr && v.ints.size() >= 3)
    h.heard(h.ctx, v.ints[0], v.ints[1], v.ints[2], v.data);
}

// The rules' frame handed to a listen server's window (its player's prints, effects, blows).
void host_tap(void* ctx, const sv::RulesCommon& game) {
  const cl::ListenHost& h = *static_cast<const cl::ListenHost*>(ctx);
  if (h.tap != nullptr) h.tap(h.ctx, game);
}

// The mod's own rules a server owner sets (server.cfg, `+set fraglimit 20`); the mod server keeps
// each one's default (q1/server/qc_server.cpp), so an unset rule is left to it. The move's and the
// loop's settings (genres/shooter/settings.hpp: `sv_gravity`, `sv_mintic`, `pm_ktjump`) follow,
// then the endpoint's own, which the mod never sees.
constexpr gs::GameRule kModRules[] = {
    {"deathmatch", "The match's rules as the mod reads them.", nullptr,
     "0: no deathmatch, the mod's own game; 1..N: that deathmatch mode, as the mod numbers them"},
    {"teamplay", "The team rules as the mod reads them.", nullptr,
     "0: every player for himself; 1..N: that team mode, as the mod numbers them"},
    {"fraglimit", "The frags a player needs to end the match.", nullptr,
     "0: no limit; 1..N: that many frags"},
    {"timelimit", "The match's length in minutes.", nullptr,
     "0: no limit; 1..N: that many minutes"},
    {"samelevel", "Whether the map stays the same when the match ends.", nullptr,
     "0: the next map follows; 1: the same map again", true, "timelimit"},
    {"pausable", "Whether a player may pause the game.", nullptr,
     "0: only unpausing; 1: players may pause", true, "sv_pauses cl_autopause"},
    // The aim help's weapons (server/shot_help.hpp): names, spaces between, `*` any characters.
    {"sv_aimhelp_allow", "The weapons the aim help may bend, by name with spaces between.", nullptr,
     "\"\": every weapon but the denied (the default); TEXT: only these, * matching any "
     "characters"},
    {"sv_aimhelp_deny", "The weapons the aim help never bends, by name with spaces between.",
     nullptr, "\"\": none (the default); TEXT: these, such as rl lg"},
    // Quake II's rules only; a map without brushes plays by the mod's own and leaves it alone.
    {"dmflags", "Quake II's deathmatch rule bits, which Quake's maps ignore.", nullptr,
     "0: none; N: the sum of the bits, such as 8192 for infinite ammunition"},
    // The rocket jump helpers (server/rjump_rules.hpp): a mod's rule, live and voted per map.
    {"sv_rjump", "Whether players may use the rocket jump helper, +rjump.", nullptr,
     "0: not allowed (the default); 1: allowed", true, "sv_rrjump +rjump rjump"},
    {"sv_rrjump", "Whether players may use the reverse rocket jump helper, +rrjump.", nullptr,
     "0: not allowed (the default); 1: allowed", true, "sv_rjump +rrjump"},
    {"k_midair", "Whether rockets count only on a player in the air.", nullptr,
     "0: every hit counts (the default); 1: midair only, the map restarts"},
    {"k_midair_minheight", "The least height a midair hit counts at.", nullptr,
     "0: 64 units; 1: 128 units (the default); 2: 256 units; 3: 512 units; 4: 1024 units"},
    // The server's own chat when the mod leaves it to the server (server/chat_rules.hpp).
    {"sv_spectalk", "Whether a spectator's public chat reaches the players during a match.",
     nullptr,
     "0: during a match only the other spectators hear it; 1: everyone hears it (the default)"},
    {"sv_sayteam_to_spec",
     "When spectators read the team messages of the team they follow (never a line typed by hand).",
     nullptr, "0: never; 1: during a match (the default); 2: outside a match; 3: always"},
    {"cheats", "Whether the server runs with cheats, which its info then says as *cheats ON.",
     nullptr, "0: no cheats (the default); 1: cheats, set at start", true, "sv_cheats"},
    {"sv_mapcheck", "Whether a player whose map file differs from the server's is turned away.",
     nullptr, "0: anyone joins; 1: only the server's map (the default)", true, "map"},
    {"sv_highchars", "Whether a joining player's name and info may hold coloured characters.",
     nullptr, "0: only plain letters, digits and signs are kept; 1: any (the default)"},
    {"sv_zombietime",
     "Seconds a dropped player's packets are still answered with the goodbye, so his game learns "
     "it was dropped.",
     nullptr, "0: none; 2: two seconds (the default)"},
};

// Every rule, in the order `--explain` lists them: built once.
const std::vector<gs::GameRule>& all_rules() {
  static const std::vector<gs::GameRule> rules = [] {
    std::vector<gs::GameRule> out(std::begin(kModRules), std::end(kModRules));
    int count = 0;
    const sh::Setting* t = sh::settings_table(count);
    for (int i = 0; i < count; i++)
      out.push_back({t[i].name, t[i].help, nullptr, t[i].values, true, t[i].related});
    for (const gs::GameRule& r : endpoint_rules()) out.push_back(r);
    out.insert(out.end(), std::begin(gs::kOvertimeRules), std::end(gs::kOvertimeRules));
    for (const gs::GameRule& r : cl::remix_rules()) out.push_back(r);  // the server's remix
    // The rest of what every classic mod's runner registers (server/rules_runner.hpp), so a
    // server.cfg may set them and the check knows them. Not `hostname`, which is the core's
    // sv_hostname by another name, nor `sv_progs`, which only a test match reads.
    for (const srv::ModSetting& m : srv::mod_settings()) {
      if (m.name == nullptr || std::string_view(m.name) == "hostname" ||
          std::string_view(m.name) == "sv_progs")
        continue;
      const auto same = [&m](const gs::GameRule& r) { return std::string_view(r.name) == m.name; };
      if (std::none_of(out.begin(), out.end(), same))
        out.push_back({m.name, m.help, nullptr, m.values, m.info, m.related});
    }
    return out;
  }();
  return rules;
}

// A file of the game's search path, for a compiled module's reads.
bool read_game_file(void* ctx, const std::string& name, std::vector<uint8_t>& bytes) {
  const auto& files = *static_cast<const cl::SearchPath*>(ctx);
  std::vector<uint8_t> store;
  const std::span<const uint8_t> found = cl::find_file(files, name, store);
  if (found.empty()) return false;
  bytes.assign(found.begin(), found.end());
  return true;
}

// A save of a game module's game the window asked to load (ListenHost::load): asked of `rules`
// (the module's), the next start loads it. False with `error` when the save is refused.
bool ask_load(const Game& g, const sv::RulesRunner& rules, std::string& error) {
  if (g.host == nullptr || g.host->load.empty()) return true;
  const std::vector<uint8_t> bytes = std::move(g.host->load);
  g.host->load.clear();
  const sv::GameModule* m = sv::rules_module(rules);
  if (m == nullptr || m->ask_load == nullptr) {
    error = g.host->load_name + ": this map's rules load no saves";
    return false;
  }
  return m->ask_load(rules, bytes, g.host->load_name, error);
}

// A map's entities from an entity file when `sv_loadentfiles` is on (the default): the first of
// maps/<sv_loadentfiles_dir>/<map>.ent and maps/<map>.ent the files hold replaces the map's own.
void entity_file(const gs::ServerConfig& c, const cl::SearchPath& files, cl::LoadedMap& m,
                 std::string& said) {
  if (const auto on = c.rules.find("sv_loadentfiles");
      !m.from_file || (on != c.rules.end() && on->second == "0"))
    return;
  const auto dir = c.rules.find("sv_loadentfiles_dir");
  std::vector<std::string> candidates;
  if (dir != c.rules.end() && !dir->second.empty())
    candidates.push_back("maps/" + dir->second + "/" + m.name + ".ent");
  candidates.push_back("maps/" + m.name + ".ent");
  cl::use_entity_file(files, candidates, m, said);
}

// The mod's rules on the map `name`, set from the settings: into `map` and `rules`.
// A listen server's map is the one the window read (`supplied`), or the one playing again.
// A dedicated server's next map keeps what the mod kept (`carry_from`), not the server's settings.
bool open_map(const Game& g, const std::string& name, std::shared_ptr<cl::LoadedMap>& map,
              sv::RulesRunner& rules, std::string& error, std::shared_ptr<cl::LoadedMap> supplied,
              const sv::RulesRunner* carry_from) {
  const gs::ServerConfig& c = g.settings;
  std::string said;      // classic remix's line for another game's map
  std::string ent_said;  // the entity file's line (sv_loadentfiles)
  if (supplied)
    map = std::move(supplied);
  else if (g.host != nullptr && g.map && g.map->name == name)
    map = g.map;
  else {
    map =
        cl::load_remixed_map(g.files(), name, &g.remix, error, &said);  // remix off: the game's own
    if (map) entity_file(c, g.files(), *map, ent_said);
  }
  if (!map) return false;
  const float speedjump = g.host != nullptr ? g.host->speedjump : 0.0f;  // pm_speedjump
  // A map of the family that carries brushes runs on the rules of the game module that takes it
  // (Quake II's), whatever the program: the programs' rules trace clip hulls (docs/goals/M18v.md,
  // M18v2). Classic remix (client/remix.hpp) plays such a map on the program's rules instead, its
  // models traced through their brushes (`program_rules`).
  const sv::GameModule* module = map->program_rules ? nullptr : sv::module_for_map(map->spec);
  const bool brushes = module != nullptr;
  if (!g.native_library.empty()) {
    // The mod's own rules: its game library hosted unchanged by the module whose interface it
    // has, on the map's brushes or its clip hulls.
    const std::filesystem::path lib(g.native_library);
    std::filesystem::path found;
    const sv::GameModule* lm = sv::folder_library(lib.parent_path().string(), found);
    if (lm == nullptr || lm->library_rules == nullptr) {
      error = "no game in this build plays the game library " + lib.filename().string();
      return false;
    }
    sv::LibraryRules no;
    no.library = lib;
    no.max_clients = qw_slots(c);
    no.game = lib.parent_path().filename().string();
    no.settings.emplace_back("deathmatch", "1");
    no.settings.emplace_back("hostname", c.hostname);
    for (const auto& [rule, value] : c.rules)  // a password stays the server's own
      if (!value.empty() && rule != "lrcon_password") no.settings.emplace_back(rule, value);
    no.map_file = map->file;
    rules = lm->library_rules(no, error);
    if (!rules) return false;
  } else if (brushes) {
    sv::ModuleRules mo;
    mo.seed = c.seed;
    mo.max_clients = qw_slots(c);
    mo.speedjump = speedjump;
    mo.folder = g.files().folder;  // a mission pack's folder plays its rules
    mo.module = g.module;          // a mod folder's own compiled rules, when its game hosts them
    mo.read = cl::file_reader(g.files());
    rules = module->make_rules(mo);
  } else if (!g.module.empty()) {
    sv::QvmServerOptions so;
    so.seed = c.seed;
    so.loop.maxclients = qw_slots(c);
    so.loop.max_edicts = endpoint_entities_max(c);
    so.loop.move.speedjump = speedjump;
    so.read_file = &read_game_file;
    so.files_ctx = const_cast<cl::SearchPath*>(&g.files());
    so.list_dirs = {g.files().folder};
    if (!c.root.empty()) so.list_dirs.push_back(c.root + "/" + kGameFolder);
    so.write_dir = g.files().folder;
    std::unique_ptr<sv::QvmServer> qvm = sv::make_qvm_server(g.module, so, error);
    if (!qvm) return false;
    rules = sv::qvm_runner(std::move(qvm));
  } else {
    sv::QcServerOptions so;
    so.seed = c.seed;
    so.loop.maxclients = qw_slots(c);
    so.loop.max_edicts = endpoint_entities_max(c);
    so.loop.move.speedjump = speedjump;
    std::unique_ptr<sv::QcServer> qc = sv::make_qc_server(*g.program, so, error);
    if (!qc) return false;
    rules = sv::qc_runner(std::move(qc));
  }
  if (carry_from != nullptr && *carry_from && g.host == nullptr)
    sv::carry_server_state(**carry_from, carry_from->calls->form, *rules, rules.calls->form,
                           &c.rules);
  if (g.host != nullptr) {  // the window's own lines: the items' names, the arsenal, its settings
    for (const std::string& line : g.host->lines) rules.console(line);
  } else {
    rules.console("deathmatch 1");
    // A mod checks it runs from its own folder by the server's `*gamedir`.
    if (g.cfg.gamedir != decltype(g.cfg){}.gamedir)
      rules.console("serverinfo *gamedir \"" + g.cfg.gamedir + "\"");
    for (const std::string& line : g.info_lines) rules.console(line);
    for (const std::string& line : cl::server_remix_lines(g.remix)) rules.console(line);
  }
  // The C++ mods it runs, for a browser and a hub to show (docs/mods.md § Distribution).
  if (const std::string mods = qw_mods_info(g.packages); !mods.empty())
    rules.console("serverinfo *mods \"" + mods + "\"");
  qw_game_names(*rules, c);
  // The settings a config made with `set` (a match mod's switches), before the map starts.
  if (!brushes && g.native_library.empty())
    for (const auto& [setting, value] : c.created)
      rules.console(std::string("set ").append(setting).append(" \"").append(value).append("\""));
  for (const auto& [rule, value] : c.rules) {
    // A module checks a client's rate against the endpoint's cap, so it is told the cap.
    if (rule == "sv_maxrate" && !g.module.empty() && !value.empty() && value != "0")
      rules.console("sv_maxrate \"" + value + "\"");
    if (value.empty() || is_endpoint_rule(rule) || cl::is_remix_rule(rule)) continue;
    if (rule == "dmflags" && !brushes) continue;  // Quake II's alone
    sh::ServerSettings check;
    if (sh::find_setting(rule) && !sh::set_setting(check, rule, value, error)) {
      error.append(" (--explain=").append(rule).append(" shows where it was set)");
      return false;
    }
    char* end = nullptr;
    std::strtod(value.c_str(), &end);  // every rule is a number but the aim help's lists
    std::string line = rule;
    line.append(" \"").append(value).append("\"");
    // Quake II's rules keep their own few settings and leave the rest of a mod's alone.
    const bool taken = rules.console(line) || brushes;
    const bool text =
        rule == "sv_aimhelp_allow" || rule == "sv_aimhelp_deny" || rule == "sv_playermove";
    if ((!text && (end == value.c_str() || *end != '\0')) || !taken) {
      error = line;
      error.append(" is not a number (--explain=");
      error.append(rule).append(" shows where it was set)");
      return false;
    }
  }
  for (const auto& p : g.packages) {  // the C++ mods, laid over the rules as the map starts
    rules->mods.tables.push_back(p->table);
    rules->mods.packages.push_back(p.get());
    rules->mods.names.push_back(p->manifest.name);
  }
  rules->mods.seed = c.seed;
  if (!ask_load(g, rules, error) || !rules.start(map->spec, error)) {
    error = "the map " + name + " did not load: " + error;
    return false;
  }
  if (map->from_file) sv::use_map_sets(*rules, map->bsp);
  if (!said.empty()) rules->console.push_back(said);
  if (!ent_said.empty()) rules->console.push_back(ent_said);
  return true;
}

// Warmup's hold on the mod's limits: nothing ends a warmup but the lobby.
void hold_limits(const sv::RulesRunner& rules) {
  rules.console("fraglimit 0");
  rules.console("timelimit 0");
}

// The room: the lobby, the seated fighters (`ServerConfig::bots`), the bots the rules want
// (`bot_minplayers`). With none of them none is opened until `asked` (a deathmatch's first
// `addbot`).
bool open_room(Game& g, std::string& error, bool asked) {
  const gs::ServerConfig& c = g.settings;
  if (c.bots == 0 && c.lobby == 0 && !asked && !bots::bot_seats_wanted(g.rules)) return true;
  g.room = std::make_unique<cl::Room>();
  cl::Room& r = *g.room;
  r.map = &g.map->spec;
  cl::room_seats_open(r, c, "id1", g.host, g.remix, g.files(), g.rules->console);  // net, cr_bots
  // The window's own server builds the bots' nav on a thread of its own, so adding one (or a map
  // change with bots in) never holds the picture for seconds; elsewhere it is built at once and a
  // run stays the same frame by frame.
  r.seats.background = g.host != nullptr && g.host->bots_background;
  r.lobby.settings.humans = 1;  // bots alone warm up until a player joins
  r.lobby.settings.countdown_s = c.countdown_s;
  r.lobby.settings.intermission_s = c.intermission_s;
  const ge::console::Cvar* teamplay = g.rules->cvars.find("teamplay");
  lobby_rules(r.lobby.settings, c, teamplay != nullptr && teamplay->on());
  if (g.host != nullptr) {  // the window's own player has seat 0, the bots the ones after
    r.lobby.settings = g.host->lobby_settings;
    gs::lobby_join(r.lobby, 0, g.host->player, false, g.rules->sv.time);
  }
  if (c.lobby == 0) r.lobby.phase = gs::LobbyPhase::match;
  // The bots walk clip hulls, and a map of brushes only under its own game module's rules (Quake
  // II's, Quake III Arena's); a remix's map of brushes plays without them.
  const int bots = bots::bot_seats_walk(g.rules, g.map->spec) ? c.bots : 0;
  if (bots < c.bots)
    g.rules->console.push_back("The bots do not play this kind of map yet, so the match has none.");
  for (int i = 0; i < bots; i++)
    if (cl::room_add_bot(r, g.rules, g.map->spec, sb::AimSkill::average, error) < 0) {
      std::string why = std::to_string(c.bots) + " bots: ";
      why.append(error).append(" (keep the bots under sv_maxclients)");
      error = std::move(why);
      return false;
    }
  if (r.lobby.phase != gs::LobbyPhase::match) hold_limits(g.rules);
  return true;
}

// The mod on top: the last of `sv_mod`'s comma-separated folders ("" when none is named).
std::string top_mod(const std::string& mods) {
  const size_t comma = mods.find_last_of(',');
  std::string top = comma == std::string::npos ? mods : mods.substr(comma + 1);
  while (!top.empty() && top.back() == ' ') top.pop_back();
  while (!top.empty() && top.front() == ' ') top.erase(0, 1);
  return top;
}

// The C++ mod packages among `sv_mod`'s comma-separated folders (a folder holding a
// `mod.manifest`, under `--root` or as given), loaded in order into `g.packages`; the other folders
// are left in `folders` for the game folder. False with `error` when a package is refused.
bool load_packages(Game& g, const gs::ServerConfig& c, std::string& folders, std::string& error) {
  std::string rest;
  size_t at = 0;
  while (at <= c.mod.size()) {
    size_t comma = c.mod.find(',', at);
    if (comma == std::string::npos) comma = c.mod.size();
    std::string folder = c.mod.substr(at, comma - at);
    at = comma + 1;
    while (!folder.empty() && folder.back() == ' ') folder.pop_back();
    while (!folder.empty() && folder.front() == ' ') folder.erase(0, 1);
    if (folder.empty()) continue;
    std::filesystem::path dir = std::filesystem::path(c.root) / folder;
    std::error_code ec;
    if (!std::filesystem::exists(dir / "mod.manifest", ec)) dir = folder;
    if (!std::filesystem::exists(dir / "mod.manifest", ec)) {
      if (!rest.empty()) rest += ',';
      rest += folder;
      continue;
    }
    auto loaded = std::make_unique<ge::mod::LoadedMod>();
    const ge::mod::LoadResult r = ge::mod::load_mod(dir, {SE_MOD_GAME, SE_MOD_API}, *loaded);
    if (!r.ok()) {
      error = "the mod package " + folder + " was refused: " + r.errors.front();
      return false;
    }
    g.packages.push_back(std::move(loaded));
  }
  folders = std::move(rest);
  return true;
}

// The program: a named mod's own (its compiled module `qwprogs.qvm` when it has one, else its
// folder's program files through the game's adapter, the base game's under it), else the
// baseline mod: none named, or a folder whose only program is a single-player one.
bool open_program(Game& g, const std::string& mod, std::string& error) {
  if (mod.empty() || mod == kGameFolder) return cl::baseline_progs(g.progs, error);
  if (read_game_file(const_cast<cl::SearchPath*>(&g.files()), "qwprogs.qvm", g.module)) return true;
  const cl::GameAdapter& game = cl::qw_adapter();
  cl::FoundProgram found;
  std::string why;
  if (game.find_program == nullptr || !game.find_program(game, g.files(), false, found, why)) {
    // A mission pack's folder holds the campaign's single-player program alone: its maps are
    // played for deathmatch on the baseline mod, as the window hosts them.
    cl::FoundProgram campaign;
    std::string none;
    if (game.find_program != nullptr && game.find_program(game, g.files(), true, campaign, none))
      return cl::baseline_progs(g.progs, error);
    error = "the mod folder " + mod + " holds no multiplayer program this server runs" +
            (why.empty() ? std::string() : " (" + why + ")") + ". Put the mod's qwprogs.dat in " +
            g.files().folder + ", or leave sv_mod empty for the baseline mod.";
    return false;
  }
  g.progs = std::move(found.progs);
  // `*progs`: the program file's 16-bit CRC, so a browser tells one build of a mod from another.
  std::vector<uint8_t> bytes;
  for (const char* name : {"qwprogs.dat", "progs.dat"})
    if (read_game_file(const_cast<cl::SearchPath*>(&g.files()), name, bytes)) {
      g.progs_crc = std::to_string(ge::classic::protocol::crc16(bytes.data(), bytes.size()));
      break;
    }
  return true;
}

void* create(const gs::ServerConfig& c, std::string& error) {
  auto g = std::make_unique<Game>();
  g->masters.family =
      ge::classic::protocol::MasterFamily::qw;  // its own heartbeats, `setmaster` before any frame
  g->settings = c;
  std::string folders;  // sv_mod's game folders, the packages taken out
  if (!load_packages(*g, c, folders, error)) return nullptr;
  if (c.host == nullptr && coop_asked(c)) {
    if (!g->packages.empty()) {
      error =
          "C++ mods can't run in a coop campaign yet. Take the package out of sv_mod, or set "
          "sv_coop to 0.";
      return nullptr;
    }
    g->coop = coop_open(c, error);
    return g->coop ? g.release() : nullptr;
  }
  if (c.host != nullptr) {  // a listen server: the window's program, folder and first map
    g->host = static_cast<cl::ListenHost*>(c.host);
    g->program = g->host->progs;
    if (g->host->module != nullptr) g->module = *g->host->module;  // a mod's compiled module
    g->native_library = g->host->native_library;
    g->host_files = g->host->files;
    g->map = g->host->map;
  } else {
    const std::string mod = top_mod(folders);
    const std::string folder = mod.empty() ? std::string(kGameFolder) : mod;
    // The built-in arena needs no game folder; any other map, a rotation's or a mod's, is read
    // from one (the mod's over the base game's).
    if (!cl::open_game_dir(c.root, folder, g->own_files, error)) {
      if (c.map != "arena" || !mod.empty()) return nullptr;
      g->own_files = cl::SearchPath{};
      error.clear();
    }
    std::filesystem::path lib;
    if (!mod.empty() &&
        sv::folder_library((std::filesystem::path(c.root) / mod).string(), lib) != nullptr) {
      g->native_library = lib.string();  // the mod's game library plays; the baseline stands by
      if (!cl::baseline_progs(g->progs, error)) return nullptr;
    } else if (!open_program(*g, mod, error)) {
      return nullptr;
    }
    if (!mod.empty()) g->cfg.gamedir = mod;  // serverdata names it: a client mounts the mod too
    g->remix_said = cl::open_server_remix(g->remix, c.rules, "q1", c.root, folder,
                                          !g->module.empty() || !g->native_library.empty());
    if (!cl::archive_paths(g->files()).empty()) {
      const profiles::GameProfile& game = profiles::q1_game();
      g->info_lines = profiles::item_name_lines(game.tables.names);
      for (std::string& line : profiles::word_lines(game.words)) g->info_lines.push_back(line);
      if (!game.arena_rules.empty())
        g->info_lines.push_back("localinfo rules " + std::string(game.arena_rules));
    }
  }
  if (!open_map(*g, c.map, g->map, g->rules, error)) return nullptr;
  if (!g->remix_said.empty()) g->rules->console.push_back(g->remix_said);
  if (!open_room(*g, error)) return nullptr;
  g->vote.settings = gs::vote_settings(c);
  g->timeout.settings = gs::timeout_settings(c);
  if (g->host != nullptr) host_bind(*g);
  g->cfg.hostname = c.hostname;
  g->cfg.info = {{"countrycode", c.country},
                 {"city", c.city},
                 {"coords", c.coords},
                 {"hostport", c.public_addr},
                 {"*admin", c.admin}};
  if (const auto w = c.rules.find("sv_watervis"); w != c.rules.end() && w->second == "1")
    g->cfg.info.emplace_back("watervis", "1");
  // A client predicts its own move, so it is told when the server holds its strafes apart.
  if (const auto w = c.rules.find("sv_safestrafe");
      w != c.rules.end() && !w->second.empty() && w->second != "0")
    g->cfg.info.emplace_back("sv_safestrafe", w->second);
  if (const auto w = c.rules.find("cheats"); w != c.rules.end() && w->second == "1")
    g->cfg.cheats = true;
  if (const auto w = c.rules.find("sv_highchars"); w != c.rules.end() && w->second == "0")
    g->cfg.high_chars = false;
  if (const auto w = c.rules.find("sv_mapcheck"); w != c.rules.end() && w->second == "0")
    g->cfg.map_check = false;
  if (const auto z = c.rules.find("sv_zombietime"); z != c.rules.end())
    g->cfg.zombie_s = std::max(0.0, std::atof(z->second.c_str()));
  g->cfg.progs_crc = g->progs_crc;
  g->cfg.password = c.password;
  g->cfg.spectator_password = c.spectator_password;
  g->cfg.rcon_password = c.rcon_password;
  g->cfg.unix_time = [] { return static_cast<int64_t>(std::time(nullptr)); };  // rcon, bans
  // The ban list beside the game's files, where a dedicated server keeps its own (writeip).
  if (g->host == nullptr && !g->files().folder.empty()) {
    g->cfg.ban_file = (std::filesystem::path(g->files().folder) / "listip.cfg").string();
    g->cfg.frag_dir = g->files().folder;  // fraglogfile's frag_<n>.log
    g->cfg.snap_dir = (std::filesystem::path(g->files().folder) / "snap").string();  // snap
    g->cfg.vip_file = (std::filesystem::path(g->files().folder) / "vip_ip.cfg").string();
  }
  g->cfg.seed = c.seed;
  g->cfg.timeout_s = c.timeout_s;
  g->cfg.flood_msg = c.floodprot_msg;
  if (!gs::parse_flood_rule(c.floodprot, g->cfg.flood, error)) return nullptr;
  if (!endpoint_settings(c, g->cfg, error)) return nullptr;
  if (!qtv_settings(c, g->qtv_port, g->qtv_cfg, error)) return nullptr;
  g->cfg.map_repo_told = open_map_repo(
      g->repo, {g->cfg.map_repo, g->cfg.map_repo_folder, g->cfg.map_repo_keep}, g->files());
  return g.release();
}

}  // namespace detail::qw_game

}  // namespace shooters_edge::net
