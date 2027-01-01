// `sesv`: Shooter's Edge's headless dedicated server, the engine's dedicated process
// (engine/server/main.hpp: server.cfg, the flags, the run loop, the status lines, the digest) over
// one of the game's playable ServerGames, the one `fs_basegame` names on the command line
// (`+set fs_basegame q2`, client/content/installs.hpp). By default the home game's (the first
// SE_GAMES names; `q1` in a full build: QuakeWorld's, games/q1/net/qw_game.hpp, the mod's
// deathmatch served over the QuakeWorld protocol, so a QuakeWorld client connects and plays); `q2`
// serves Quake II's rules on its own protocol (games/q2/net/q2_game.hpp), so an existing client of
// Quake II connects and plays; `q3` serves Quake III Arena's on its own
// (games/q3/net/q3_dedicated.hpp). Its install is `fs_basedir_<id>` when `--root` is not given;
// with neither, the folder the player chose for the game's data (`fs_data`, `fs_data_game`:
// client/content/data_folders.hpp), then the one the window plays the game from
// (client/content/kept_games.hpp), unless the folder it starts in holds the game.
// `-game <folder>` runs a mod's folder over the base game, as each classic game names one (the
// engine's `--mod=<folder>`). `--help` lists the flags.
//
// voice: agent (a command-line tool's main: its errors are for whoever runs it;
// docs/architecture.md § Player text).
//
// ge:summary The dedicated server `sesv`: the engine's process over Quake's or Quake II's game
// ge:keywords dedicated-server sesv headless main qw-protocol server-cfg q2 protocol-34
// ge:keywords fs_basegame fs_basedir game-folder fs_data fs_data_game
// ge:skill shooter net
// ge:test tests/shooters_edge_qw_game_test.cpp
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cli/game/gamecli.hpp"
#include "server/main.hpp"
#include "server/process.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/client/content/data_folders.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/game_home_setup.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/demos/hot_append.hpp"
#include "shooters_edge/client/demos/net_refine.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/scale_games.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/server/rules_manual.hpp"

namespace cl = shooters_edge::client;

// The value `+set <name> <value>` (or `+<name> <value>`) gives on the command line, or "".
std::string plus_value(int argc, char** argv, std::string_view name) {
  std::string out;
  for (int i = 1; i + 1 < argc; i++) {
    const bool set = (std::strcmp(argv[i], "+set") == 0 || std::strcmp(argv[i], "+seta") == 0);
    if (set && i + 2 < argc && name == argv[i + 1]) {
      out = argv[i + 2];
    } else if (argv[i][0] == '+' && name == argv[i] + 1) {
      out = argv[i + 1];
    }
  }
  return out;
}

// `dir` as a folder: a relative one from the folder the program is in (`fs_basedir_<id>` reads as
// in the window: client/content/installs.hpp), an absolute one as it is.
std::string from_self(const std::string& dir, const char* argv0) {
  const std::filesystem::path p(dir);
  if (dir.empty() || p.is_absolute()) return dir;
  return (std::filesystem::path(ge::server::self_dir(argv0)) / p).lexically_normal().string();
}

// The games as the player set them up in the window (client/content/installs.hpp).
cl::BaseGame window_games(const std::string& placed, const cl::DataFolders& folders) {
  cl::BaseGame base = cl::read_base_game(cl::series_settings_files(folders.root, placed), {});
  base.from = placed;
  cl::settle_installs(base, folders, {});
  return base;
}

// `game` served from the folder the window plays it from, when the folder this program starts in
// does not hold it.
void root_from_window(const std::string& game, const std::string& placed,
                      const cl::DataFolders& folders, std::vector<std::string>& owned) {
  const ge::classic::content::Profile* row = ge::classic::content::find_profile(game);
  std::string basedir, why;
  if (row == nullptr || cl::check_game_folder(".", &basedir, &why, *row)) return;
  const std::string kept = window_games(placed, folders).dir(game);
  if (!kept.empty() && cl::check_game_folder(kept, &basedir, &why, *row))
    owned.push_back("--root=" + basedir);
}

// Whether this run only starts other servers as they are needed (`--scale`,
// engine/server/scale.hpp): each of them is this program again and finds its own game's install, so
// none is settled here.
bool starts_others(int argc, char** argv) {
  return std::any_of(argv + 1, argv + argc, [](const char* w) {
    const std::string_view word(w);
    return word == "--scale" || word.starts_with("--scale=");
  });
}

// Which classic game the server serves (`fs_basegame`): a game module's (net_module.hpp) when this
// build holds it, "" the home game's (the first SE_GAMES names); false after saying why. `-game
// <folder>` is passed on as the engine's `--mod=<folder>`, and `fs_basedir_<id>` as
// `--root=<folder>` when no `--root` is given; every other word as it stands.
bool pick_game(int argc, char** argv, std::vector<char*>& rest, std::vector<std::string>& owned,
               bool& help, const shooters_edge::net::NetModule*& module,
               const shooters_edge::client::FolderWords& said) {
  const std::string placed = cl::placed_folder(ge::server::self_dir(argv[0]));
  cl::DataFolders folders =
      cl::open_folders(placed, ge::gamecli::prefs_dir("gameengine2", "shooters_edge"), said);
  std::string id = plus_value(argc, argv, "fs_basegame");
  if (id.empty()) id = folders.only;  // started in a game's own folder: that game
  module = nullptr;
  if (!id.empty()) {
    module = shooters_edge::net::net_module(id);
    if (module == nullptr) {
      std::string ids;
      for (const shooters_edge::net::NetModule* m : shooters_edge::net::net_modules())
        ids.append(ids.empty() ? "" : ", ").append(m->id);
      std::fprintf(stderr,
                   "sesv: fs_basegame %s is no game in this build; next: +set fs_basegame "
                   "with one of %s\n",
                   id.c_str(), ids.c_str());
      return false;
    }
  }
  bool rooted = false;
  for (int i = 0; i < argc; i++) {
    if (i > 0 && std::strcmp(argv[i], "-game") == 0 && i + 1 < argc) {
      owned.push_back(std::string("--mod=") + argv[++i]);
      continue;
    }
    // A relative install (`+set fs_basedir_<id> <folder>`, the remix reads the other game's) from
    // the program's folder, as the window reads it.
    if ((std::strcmp(argv[i], "+set") == 0 || std::strcmp(argv[i], "+seta") == 0) && i + 2 < argc &&
        std::strncmp(argv[i + 1], "fs_basedir_", 11) == 0) {
      static std::vector<std::string> dirs;  // `rest` points into it
      dirs.reserve(static_cast<size_t>(argc));
      dirs.push_back(from_self(argv[i + 2], argv[0]));
      rest.insert(rest.end(), {argv[i], argv[i + 1], dirs.back().data()});
      i += 2;
      continue;
    }
    if (std::strcmp(argv[i], "--help") == 0) help = true;
    if (std::strncmp(argv[i], "--root=", 7) == 0) rooted = true;
    rest.push_back(argv[i]);
  }
  const shooters_edge::net::NetModule* served =
      module != nullptr ? module : shooters_edge::net::home_net_module();
  const std::string game(served != nullptr ? served->id : "");
  if (served != nullptr) cl::place_game(folders, said, game, placed);
  if (const std::string note = cl::use_folders(folders, placed); !note.empty())
    std::fprintf(stderr, "sesv: %s\n", note.c_str());
  // The masters every program shares, or those this game's own folder keeps.
  const auto own = folders.games.find(game);
  shooters_edge::net::set_shared_data(
      cl::shared_data_of(folders, own != folders.games.end() ? own->second : std::string()));
  if (rooted || served == nullptr || starts_others(argc, argv)) return true;
  if (const std::string dir = plus_value(argc, argv, "fs_basedir_" + game); !dir.empty()) {
    owned.push_back("--root=" + from_self(dir, argv[0]));
    return true;
  }
  std::string why;
  if (const std::string dir = cl::chosen_install(folders, game, &why); !dir.empty())
    owned.push_back("--root=" + dir);
  else if (!why.empty())
    std::fprintf(stderr,
                 "sesv: %s\nnext: give the game's install with --root=<folder>, or set fs_data or "
                 "fs_data_game again in the game\n",
                 why.c_str());
  else
    root_from_window(game, placed, folders, owned);
  return true;
}

// What the server writes for a game in the player's own folder goes in that folder's `se/`
// (classic/content/game_homes.hpp), unless the command line says where.
void keep_in_home(const std::vector<char*>& given, std::vector<std::string>& owned) {
  std::string root;
  for (const char* w : given) {
    if (std::strncmp(w, "--keep=", 7) == 0) return;
    if (std::strncmp(w, "--root=", 7) == 0) root = w + 7;
  }
  for (const std::string& w : owned)
    if (w.starts_with("--root=")) root = w.substr(7);
  if (const std::string keep = ge::classic::content::kept_root(root); !keep.empty())
    owned.push_back("--keep=" + keep);
}

int main(int argc, char** argv) {
  // `+set fs_data` and its kin are this program's own words, never the server console's.
  std::vector<std::string> words(argv, argv + argc);
  const cl::FolderWords said = cl::take_folder_words(&words);
  std::vector<char*> given;
  given.reserve(words.size());
  for (std::string& w : words) given.push_back(w.data());
  argc = static_cast<int>(given.size());
  argv = given.data();
  bool help = false;
  std::vector<char*> args;
  std::vector<std::string> owned;
  owned.reserve(words.size() + 8 +
                3 * (said.games.size() + 2));  // `args` points into it: never reallocated
  const shooters_edge::net::NetModule* module = nullptr;
  if (!pick_game(argc, argv, args, owned, help, module, said)) return 1;
  if (starts_others(argc, argv)) {
    // The folders named on the command line were taken out of it; the servers read them too.
    const auto hand_on = [&owned](const std::string& name, const std::string& value) {
      if (!value.empty()) owned.insert(owned.end(), {"+set", name, value});
    };
    hand_on("fs_data", said.data);
    for (const auto& [id, folder] : said.games) hand_on("fs_data_" + id, folder);
    hand_on("fs_data_game", said.game);
  } else {
    keep_in_home(args, owned);
  }
  for (std::string& w : owned) args.push_back(w.data());
  if (help && module == nullptr)
    std::puts(
        "sesv [-game <folder>] [flags] [+set fs_basegame q1|q2|q3] [+set fs_basedir_<id> "
        "<folder>]: fs_basegame q2 serves Quake II's rules on its own protocol, q3 Quake III "
        "Arena's on its own, fs_basedir_<id> is its install (when no --root); -game runs a mod's "
        "folder over the base game\n");
  const shooters_edge::net::NetModule* served =
      module != nullptr ? module : shooters_edge::net::home_net_module();
  if (served == nullptr) {
    std::fputs("sesv: this build holds no game to serve; next: build it with SE_GAMES naming one\n",
               stderr);
    return 1;
  }
#ifdef NDEBUG
  // A release build's server is found where the game's players look; a debug build's nowhere.
  if (served->release_defaults != nullptr) served->release_defaults();
#endif
  const ge::server::ServerGame& game =
      shooters_edge::net::scaled_server_game(served->server_game());
  // The reference manual (`--manual=PATH`): the server's games, this run's pass and its own flags.
  ge::console::ManualInfo manual;
  manual.program = {"sesv", "Dedicated server", {}, {}};
  // Each game by the name its server plays under (Quake's: QuakeWorld).
  const auto served_id = [](const shooters_edge::net::NetModule& m) {
    return std::string(m.served_id != nullptr ? m.served_id : m.id);
  };
  for (const shooters_edge::net::NetModule* m : shooters_edge::net::net_modules())
    manual.games.push_back(
        {served_id(*m), m->served_name != nullptr ? m->served_name : m->name, {}, {}});
  manual.pass = served_id(*served);
  manual.flags = {
      {"-game", "<folder>", "Run a mod's folder over the base game (the same as --mod=<folder>)."}};
  // The rules' own settings (deathmatch, coop...), which the console hands to the game's rules.
  manual.more = [](std::string_view games, std::vector<ge::console::ManualEntry>& out) {
    shooters_edge::server::rules_manual(games, out);
    // Then those the pass's server keeps beside its rules' (Quake III Arena's sv_pure).
    const std::string first(games.substr(0, games.find(',')));
    for (const shooters_edge::net::NetModule* m : shooters_edge::net::net_modules()) {
      if (m->server_manual == nullptr || first != (m->served_id != nullptr ? m->served_id : m->id))
        continue;
      for (ge::console::ManualEntry& e : m->server_manual("game:" + first))
        if (std::none_of(out.begin(), out.end(),
                         [&e](const ge::console::ManualEntry& had) { return had.name == e.name; }))
          out.push_back(std::move(e));
    }
  };
  const int code =
      ge::server::server_main(static_cast<int>(args.size()), args.data(), game, manual);
  // The recordings still being read end before the program: a static their threads first used is
  // gone before one that was made earlier could wait for them.
  shooters_edge::client::hot_wait();
  shooters_edge::client::net_wait();
  return code;
}
