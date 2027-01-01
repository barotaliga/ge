// Quake III Arena's dedicated server, made (q3_dedicated.hpp): the port opened and the game
// created from the core's config: its settings, the rules and their module, the bots, the TV and
// the recordings.
//
// ge:summary Quake III Arena's dedicated server: the port opened and the served game created
// ge:keywords q3 dedicated create-server server-config sv_mapstart map-start-lines
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated_internal.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/net/shared_masters.hpp"

namespace shooters_edge::net {

using namespace detail::q3_dedicated;

namespace detail::q3_dedicated {

bool open_on(Game& g, ge::net::Transport& port, std::string& error) {
  if (!q3_serve_open(g.serve, port, g.config, error)) {
    error = "Quake III Arena's server did not open on its port: " + error +
            ". Set sv_protocol to classic, native or hybrid.";
    return false;
  }
  g.open = true;
  q3_pov_attach(g.pov, g.serve.host.end);  // sv_demo_pov
  g.serve.host.end.make_room = [&g](int n) { return drop_bot(g, n, "only bots on server"); };
  std::unique_ptr<Q3ServeLevel> first = std::move(g.level);
  if (!serve_level(g, std::move(first))) {
    error = "Quake III Arena's rules cannot play the map " + g.level->name + ": " + g.serve.fault +
            ". Name another map in sv_map.";
    return false;
  }
  g.map_start_due = true;
  drain(g);
  return true;
}

void* create(const gs::ServerConfig& c, std::string& error) {
  auto g = std::make_unique<Game>();
  g->shared_masters = announce_masters("q3", c.masters);
  g->content = gc::content::find_profile("q3");
  if (g->content == nullptr) {
    error =
        "this build has no content row for Quake III Arena, so its game folder is unknown; "
        "build it with q3 among its games";
    return nullptr;
  }
  // THE MOD FOLDER: the top of `sv_mod`'s folders is searched over the base game's, and told to
  // browsers (`game`) and to clients (the system info's `fs_game`), who switch to theirs.
  std::string mod =
      c.mod.substr(c.mod.find_last_of(',') == std::string::npos ? 0 : c.mod.find_last_of(',') + 1);
  while (!mod.empty() && mod.front() == ' ') mod.erase(0, 1);
  while (!mod.empty() && mod.back() == ' ') mod.pop_back();
  std::string refused;
  gc::content::game_folder_check(mod, g->content->base_dir, refused);
  if (!refused.empty())
    g->said.push_back("The mod folder's name may hold letters, digits, _ and - only.");
  if (!gc::content::open_game_dir(c.root, mod, g->files, error, *g->content)) return nullptr;
  // The folder files are kept in (a map a repository gave): the mod's, else the base game's.
  if (mod.empty()) g->files.folder = c.root + "/" + std::string(g->content->base_dir);
  g->mod = mod;
  // The rules' settings, bound to the match the port will serve.
  g->serve.game = std::make_unique<sv::Q3Game>();
  sv::Q3Settings& set = g->serve.game->set;
  sv::q3_bind_settings(g->cvars, set);
  // A mod folder's own compiled rules play in place of ours, reading its files and writing under
  // its folder (games/q3/server/q3_mod_host.hpp); the base game's own module is never taken, nor
  // Team Arena's unless `sv_packrules` asks: our rules play its game.
  const auto pack_rules = c.rules.find("sv_packrules");
  const bool team_arena =
      q3_team_arena_folder(mod) && (pack_rules == c.rules.end() || pack_rules->second != "1");
  set.team_arena = team_arena;
  if (team_arena)
    g->said.push_back(
        "Team Arena plays on this server's own rules (sv_packrules 1 plays the pack's own).");
  if (std::vector<uint8_t> rules;
      !team_arena &&
      gc::content::mod_file(g->files, "vm/qagame.qvm", g->content->base_dir, rules)) {
    sv::Q3ModHost host;
    host.cvars = &g->cvars;
    host.read = recorded_reader(*g);
    host.list = [files = &g->files](std::string_view dir, std::string_view ext) {
      std::string folder = std::string(dir);
      while (!folder.empty() && (folder.back() == '/' || folder.back() == '\\')) folder.pop_back();
      std::vector<std::string> names = gc::content::files_in(*files, folder + "/", ext);
      for (std::string& name : names) name.erase(0, folder.size() + 1);
      return names;
    };
    host.folder = ge::classic::content::kept_path(c.root + "/" + mod);
    Game* held = g.get();  // its bots sit in slots no client is given
    host.seat_bot = [held]() -> int32_t {
      Q3ServerEnd& end = held->serve.host.end;
      const int most = std::min({held->serve.game->set.max_clients, int(end.slots.size()), 64});
      for (int n = 0; n < most; n++) {
        if (end.slots[size_t(n)].state != Q3SlotState::free || ((end.bots >> n) & 1U) != 0)
          continue;
        end.bots |= uint64_t{1} << n;
        return n;
      }
      return -1;
    };
    host.free_bot = [held](int32_t n) { held->serve.host.end.bots &= ~(uint64_t{1} << n); };
    if (!sv::q3_mod_take(*g->serve.game, rules, std::move(host), error)) {
      error = "the mod's own rules vm/qagame.qvm do not load: " + error;
      return nullptr;
    }
    g->said.push_back("The mod's own rules play.");
  } else {
    q3_serve_bots_open(
        g->bots, g->serve, g->cvars, recorded_reader(*g),
        [files = &g->files](std::string_view dir, std::string_view ext) {
          return gc::content::files_as_listed(*files, dir, ext);
        },
        ge::classic::content::kept_path(c.root + "/" +
                                        (mod.empty() ? std::string(g->content->base_dir) : mod)));
    g->own_bots = true;
  }
  bind_server_settings(*g);
  g->desk.drop_bot = [held = g.get()](int n, const char* why) { return drop_bot(*held, n, why); };
  g->desk.bot_name = [held = g.get()](int n) {
    return ge::gen3::info_get(held->serve.game->user_info[n], "name");
  };
  g->log.folder = ge::classic::content::kept_path(c.root + "/" + std::string(g->content->base_dir));
  g->pov.files.name_template = c.demo_name_pov;
  g->pov.map_name = [held = g.get()] { return held->serve.map_name; };
  g->pov.unix_time = [] { return static_cast<int64_t>(std::time(nullptr)); };
  // What was set of the rules' own settings (rules_settings.hpp): those bound here. An empty one is
  // unset, and the rest are read by name where they are used (sv_protocol).
  for (const auto& [name, value] : c.rules)
    if (!value.empty() && g->cvars.find(name) != nullptr)
      g->cvars.set(name, value, con::Source::local);
  // A name nobody registered is kept as the config's own: `vstr` runs such a setting's text.
  for (const auto& [name, value] : c.created) g->cvars.set(name, value, con::Source::local, true);
  take_remix_words(*g);
  g->cvars.apply_latched();
  set.dedicated = true;
  if (const auto it = c.rules.find("cheats"); it != c.rules.end())
    set.cheats = it->second == "1";      // the first map's, as `devmap` serves one
  if (c.cheats != 0) set.cheats = true;  // the console's sv_cheats: this map's and every next one's
  if (!c.password.empty()) set.password = c.password;
  g->config.host.server.rcon_password = c.rcon_password;
  g->set.timeout_s = static_cast<int32_t>(c.timeout_s);
  g->told = c;
  g->serve.tell_watched = c.demo_inputs != 0;
  g->config.host.server.max_clients = std::clamp(c.maxclients, 1, int(gc::kQ3MaxClients));
  gen3_voice_paced(g->config.host.server.words);
  g->config.host.server.seed = c.seed * 2654435761u + 5;
  g->config.host.node_seed = uint64_t(c.seed) + 1;
  if (const auto mode = c.rules.find("sv_protocol"); mode != c.rules.end())
    g->config.host.protocol = mode->second;
  if (const auto rs = c.rules.find("sv_ruleset"); rs != c.rules.end())
    g->config.ruleset = rs->second;
  g->config.seed = c.seed;
  g->config.host_name = c.hostname;
  g->config.version = kProgramVersion;
  g->rotation = ge::gen3::read_rotation(c.maprotation);
  MapRepoSettings repo;
  if (!read_map_repo_settings(c, repo, error)) return nullptr;
  g->repo_told = open_map_repo(g->repo, repo, g->files);
  g->first_map = c.map.empty() ? std::string(kFirstMap) : c.map;
  std::string why;
  g->level = read_map(*g, g->first_map, why);
  if (!g->level) {
    error = why + " Name one of the maps under " + c.root + "/" +
            std::string(g->content->base_dir) + " in sv_map.";
    return nullptr;
  }
  if (c.offline && !open_on(*g, g->idle, error)) return nullptr;
  return g.release();
}

void destroy(void* g) { delete static_cast<Game*>(g); }

}  // namespace detail::q3_dedicated

}  // namespace shooters_edge::net
