// Quake III Arena's dedicated server, made (q3_dedicated.hpp): the port opened and the game
// created from the core's config: its settings, the rules and their module, the bots, the TV and
// the recordings.
//
// ge:summary Quake III Arena's dedicated server: the port opened and the served game created
// ge:keywords q3 dedicated create-server server-config sv_mapstart map-start-lines
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include "shooters_edge/q3/net/q3_dedicated_internal.hpp"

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

// The settings classic remix sends this server (client/remix.hpp's `own_server_remix`): whether
// other games' maps are played, and where those games are installed.
void bind_other_games(Game& g) {
  g.cvars.bind({.name = "cr_enabled",
                .fallback = "0",
                .flags = con::kServer,
                .help = "Whether the server plays Quake's and Quake II's maps too: one asked for "
                        "that this game does not have is read out of theirs, its items made this "
                        "game's.",
                .kind = con::CvarKind::boolean,
                .values = "0: this game's maps alone (the default); 1: the other games' too",
                .related = "fs_basedir_q1 fs_basedir_q2 cr_expansions"},
               &g.remix);
  g.cvars.bind({.name = "cr_expansions",
                .fallback = "1",
                .flags = con::kServer,
                .help = "Whether the other games' mission packs' maps are played too while "
                        "cr_enabled is on.",
                .kind = con::CvarKind::boolean,
                .values = "1: played (the default); 0: their base games' maps alone",
                .related = "cr_enabled"},
               &g.remix_packs);
  for (size_t i = 0; i < std::size(g.installs); i++) {
    const std::string id = i == 0 ? "q1" : "q2";
    g.cvars.bind({.name = client::basedir_setting(id),
                  .fallback = "",
                  .flags = con::kServer,
                  .help = std::string("The folder ") + (i == 0 ? "Quake" : "Quake II") +
                          " is installed in, whose maps are read while cr_enabled is on.",
                  .kind = con::CvarKind::text,
                  .values = "\"\": none (the default); FOLDER: that install",
                  .related = "cr_enabled"},
                 &g.installs[i]);
  }
}

void* create(const gs::ServerConfig& c, std::string& error) {
  auto g = std::make_unique<Game>();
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
  // its folder (q3/server/q3_mod_host.hpp); the base game's own module is never taken, nor Team
  // Arena's unless `sv_packrules` asks: our rules play its game.
  const auto pack_rules = c.rules.find("sv_packrules");
  const bool team_arena =
      sv::q3_team_arena_folder(mod) && (pack_rules == c.rules.end() || pack_rules->second != "1");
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
    host.folder = c.root + "/" + mod;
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
        c.root + "/" + (mod.empty() ? std::string(g->content->base_dir) : mod));
    g->own_bots = true;
  }
  g->cvars.bind({.name = "sv_fps",
                 .fallback = "20",
                 .flags = con::kServer | con::kLatch,
                 .help = "The rules' frames a second, from the next map on.",
                 .min = 10,
                 .max = 125,
                 .values = "20 by default",
                 .related = "sv_maxclients"},
                &g->fps);
  g->log.folder = c.root + "/" + std::string(g->content->base_dir);
  g->pov.files.name_template = c.demo_name_pov;
  g->pov.map_name = [held = g.get()] { return held->serve.map_name; };
  g->pov.unix_time = [] { return static_cast<int64_t>(std::time(nullptr)); };
  g->cvars.bind({.name = "g_log",
                 .fallback = "games.log",
                 .flags = con::kServer,
                 .help = "The file the match log is added to, in the game's base folder: every "
                         "start, join, kill, item, chat line and score with the match clock.",
                 .kind = con::CvarKind::text,
                 .values = "games.log by default; empty: no file",
                 .related = "g_logsync"},
                &g->log.name);
  g->cvars.bind({.name = "g_logsync",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Whether each line of the match log reaches the disk as it is written.",
                 .values = "0: when the system writes it (the default); 1: at once",
                 .related = "g_log"},
                &g->log.sync);
  g->cvars.bind({.name = "sv_pure",
                 .fallback = "1",
                 .flags = con::kServer | con::kLatch,
                 .help = "Whether clients must prove they play out of the server's own pk3 "
                         "files, from the next map on.",
                 .values = "1: checked (the default); 0: any files",
                 .related = "sv_allowdownload"},
                &g->pure);
  g->cvars.bind({.name = "sv_allowdownload",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Whether a client is sent a pk3 the level needs and it lacks. The "
                         "game's own pk3 files are never sent.",
                 .values = "0: not sent (the default); 1: sent",
                 .related = "sv_pure"},
                &g->sends);
  g->cvars.bind({.name = "sv_maxrate",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "The most bytes a second any client is sent, whatever rate it asks for.",
                 .min = 0,
                 .max = 100000,
                 .values = "0: each client's own rate (the default); else a ceiling, 1000 at "
                           "least",
                 .related = "sv_fps"},
                &g->max_rate);
  g->cvars.bind({.name = "sv_lanforcerate",
                 .fallback = "1",
                 .flags = con::kServer,
                 .help = "Sends players on the server's own network every frame, whatever rate "
                         "and snaps they ask for.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: every frame (the default); 0: paced like any other player",
                 .related = "sv_maxrate sv_fps"},
                &g->lan_unpaced);
  g->cvars.bind(
      {.name = "sv_minping",
       .fallback = "0",
       .flags = con::kServer,
       .help = "The least ping a player may join with, by the time the join's first answer took.",
       .min = 0,
       .max = 999,
       .values = "0: no limit (the default); else milliseconds",
       .related = "sv_maxping"},
      &g->min_ping);
  g->cvars.bind(
      {.name = "sv_maxping",
       .fallback = "0",
       .flags = con::kServer,
       .help = "The most ping a player may join with, by the time the join's first answer took.",
       .min = 0,
       .max = 999,
       .values = "0: no limit (the default); else milliseconds",
       .related = "sv_minping"},
      &g->max_ping);
  g->cvars.bind({.name = "sv_timeout",
                 .fallback = "200",
                 .flags = con::kServer,
                 .help = "How long a player may send nothing before the server lets go of them.",
                 .min = 1,
                 .max = 3600,
                 .values = "seconds; 200 by default",
                 .related = "sv_zombietime"},
                &g->timeout_s);
  g->cvars.bind(
      {.name = "sv_zombietime",
       .fallback = "2",
       .flags = con::kServer,
       .help =
           "How long a slot is kept after its player was dropped, so the last word reaches them.",
       .min = 1,
       .max = 60,
       .values = "seconds; 2 by default",
       .related = "sv_timeout"},
      &g->zombie_s);
  g->cvars.bind({.name = "sv_reconnectlimit",
                 .fallback = "3",
                 .flags = con::kServer,
                 .help = "The least time before the same player may connect again.",
                 .min = 0,
                 .max = 60,
                 .values = "seconds; 3 by default",
                 .related = "sv_timeout"},
                &g->reconnect_s);
  g->cvars.bind({.name = "sv_floodprotect",
                 .fallback = "1",
                 .flags = con::kServer,
                 .help = "Holds a player in the match to one command for the game a second.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: held (the default); 0: every command taken at once",
                 .related = "sv_maxrate"},
                &g->flood_protect);
  g->cvars.bind({.name = "sv_privateclients",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "How many of the slots are kept for players who join with "
                         "sv_privatepassword as their password.",
                 .min = 0,
                 .max = 64,
                 .values = "0: none (the default)",
                 .related = "sv_privatepassword sv_maxclients"},
                &g->reserved);
  g->cvars.bind({.name = "sv_privatepassword",
                 .fallback = "",
                 .flags = con::kServer,
                 .help = "The password that seats a player in a slot kept by sv_privateclients.",
                 .kind = con::CvarKind::text,
                 .values = "\"\": nobody is seated there (the default)",
                 .related = "sv_privateclients"},
                &g->reserved_password);
  g->cvars.bind({.name = "sv_keywords",
                 .fallback = "",
                 .flags = con::kServer,
                 .help = "Free words about this server, told to server lists that filter on them.",
                 .kind = con::CvarKind::text,
                 .values = "\"\": none (the default)",
                 .related = "sv_hostname"},
                &g->keywords);
  g->cvars.bind({.name = "sv_killserver",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Set to 1, every player is let go; it then reads 0.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: nothing (the default); 1: empty the server now",
                 .related = "sv_timeout"},
                &g->kill);
  g->cvars.bind({.name = "ui_singleplayeractive",
                 .fallback = "0",
                 .help = "1 while the single-player ladder plays on this server: it answers no "
                         "challenge and no info ask, so it is never found or joined from outside.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: an ordinary server (the default); 1: the ladder's own; killserver "
                           "sets it back to 0",
                 .related = "g_gametype killserver"},
                &g->single_player);
  g->cvars.bind({.name = "sv_mapstart",
                 .fallback = "",
                 .help = "Lines run once a match the map command started is up, as typed at the "
                         "console: the bots a hosting page seats by name, their skill and team.",
                 .kind = con::CvarKind::text,
                 .values = "\"\": nothing (the default); else lines apart by ;",
                 .related = "map addbot"},
                &g->map_start);
  g->cvars.bind({.name = "sv_padpackets",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Adds this many operations that do nothing to every snapshot, to test "
                         "how players' rates hold.",
                 .min = 0,
                 .max = 1000,
                 .values = "0: none (the default)",
                 .related = "sv_maxrate showpackets"},
                &g->pad_packets);
  g->cvars.add({.name = "sv_mapchecksum",
                .fallback = "",
                .flags = con::kServer | con::kReadOnly,
                .help = "The checksum of the map file being served.",
                .kind = con::CvarKind::text,
                .values = "written by the server",
                .related = "sv_pure"});
  g->cvars.add({.name = "sv_running",
                .fallback = "0",
                .flags = con::kServer | con::kReadOnly,
                .help = "1 while a match runs on this server.",
                .kind = con::CvarKind::boolean,
                .values = "written by the server",
                .related = "sv_paused"});
  g->cvars.add({.name = "sv_paused",
                .fallback = "0",
                .flags = con::kServer | con::kReadOnly,
                .help =
                    "1 while the match stands under the menu of the one person in, who plays on "
                    "this machine.",
                .kind = con::CvarKind::boolean,
                .values = "written by the server",
                .related = "sv_running"});
  g->cvars.add({.name = "com_errormessage",
                .fallback = "",
                .flags = con::kServer | con::kReadOnly,
                .help = "The last error that dropped the match's players.",
                .kind = con::CvarKind::text,
                .values = "written by the server",
                .related = "lasterror"});
  g->cvars.bind({.name = "showpackets",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Prints every datagram of a player's channel, in and out, on the console.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: quiet (the default); 1: a line a datagram",
                 .related = "showdrop"},
                &g->show_packets);
  g->cvars.bind({.name = "showdrop",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Prints every datagram a player's channel lost or got out of its order.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: quiet (the default); 1: a line a loss",
                 .related = "showpackets"},
                &g->show_drop);
  g->cvars.bind({.name = "sv_public",
                 .fallback = "1",
                 .flags = con::kServer,
                 .help = "Whether the server tells the masters it is up, so the internet's server "
                         "lists show it; else only this network's lists find it.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: told (the default); 0: this network only",
                 .related = "sv_master1"},
                &g->listed);
  for (size_t i = 0; i < std::size(g->masters); i++) {
    static constexpr const char* kNames[] = {"sv_master1", "sv_master2", "sv_master3", "sv_master4",
                                             "sv_master5"};
    g->cvars.bind(
        {.name = kNames[i],
         .fallback =
             i < std::size(kQ3CommunityMasters) && ship_masters ? kQ3CommunityMasters[i] : "",
         .flags = con::kServer,
         .help = "A master server this server tells it is up, so server lists find it.",
         .kind = con::CvarKind::text,
         .values = "\"\": none (a debug build's default; a release build's first three "
                   "are the community's masters); else a host name or an address, with "
                   "a port when it is not 27950",
         .related = "sv_hostname"},
        &g->masters[i]);
  }
  bind_other_games(*g);
  // A name nobody registered is kept as the config's own: `vstr` runs such a setting's text.
  for (const auto& [name, value] : c.created) g->cvars.set(name, value, con::Source::local, true);
  g->cvars.apply_latched();
  set.dedicated = true;
  if (const auto it = c.rules.find("cheats"); it != c.rules.end())
    set.cheats = it->second == "1";  // the first map's, as `devmap` serves one
  if (!c.password.empty()) set.password = c.password;
  g->config.host.server.rcon_password = c.rcon_password;
  g->config.host.server.max_clients = std::clamp(c.maxclients, 1, int(gc::kQ3MaxClients));
  g->config.host.server.seed = c.seed * 2654435761u + 5;
  g->config.host.node_seed = uint64_t(c.seed) + 1;
  if (const auto mode = c.rules.find("sv_protocol"); mode != c.rules.end())
    g->config.host.protocol = mode->second;
  g->config.seed = c.seed;
  g->config.host_name = c.hostname;
  g->config.version = kProgramVersion;
  for (size_t at = 0; at < c.maprotation.size();) {
    const size_t stop = std::min(c.maprotation.find(' ', at), c.maprotation.size());
    if (stop > at) g->rotation.push_back(c.maprotation.substr(at, stop - at));
    at = stop + 1;
  }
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
