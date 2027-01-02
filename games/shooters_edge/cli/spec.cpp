// Shooter's Edge's player CLI's Spec (spec.hpp): the window's settings and folders, the places,
// the words that join, spectate, watch, play a demo or host, the import command, and the Spec's
// table of commands.
//
// ge:summary Shooter's Edge's player CLI: the Spec's functions, places, launch words, import
// ge:keywords secli locate join_words listen_words add_places path screenshots saves condumps
// ge:keywords game-words import
// ge:skill shooter agent-interface
// ge:test tests/gamecli_cli_test.cpp
#include "shooters_edge/cli/spec.hpp"

#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/cli/bots_train.hpp"
#include "shooters_edge/cli/demo_finder.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/cli/host_templates.hpp"
#include "shooters_edge/cli/hotspots.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>

#include "bsp/cli/commands.hpp"
#include "capture/screenshot.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#if SE_CLASSIC_ENHANCE
#include "shooters_edge/client/content/game_home_setup.hpp"
#include "shooters_edge/enhance/cli/commands.hpp"
#endif
#include "cli/game/player_config.hpp"
#include "console/clock_macros.hpp"
#include "console/ruleset.hpp"
#include "console/view.hpp"
#include "core/json_write.hpp"
#include "net/local_pipe.hpp"
#include "quakec/cli/commands.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "server/process.hpp"
#include "shooters_edge/classic/game_configs.hpp"
#include "shooters_edge/cli/controls_ways.hpp"
#include "shooters_edge/cli/files.hpp"
#include "shooters_edge/cli/games.hpp"
#include "shooters_edge/cli/map_pack.hpp"
#include "shooters_edge/cli/mod_run.hpp"
#include "shooters_edge/cli/scale.hpp"
#include "shooters_edge/cli/side_settings.hpp"
#include "shooters_edge/cli/spec_internal.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/kept_games.hpp"
#include "shooters_edge/client/content/map_pictures.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/demo_export.hpp"
#include "shooters_edge/client/demos/demo_library.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_radar.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/client/window/settings_report.hpp"
#include "shooters_edge/hub/settings.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/net/game_browse.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/hand.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zstd.hpp"

namespace ge::gamecli {
std::vector<std::string> shooters_edge_topics();  // cli/skills/, compiled in (ge_embed_topics)
}

namespace shooters_edge::cli {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;

using namespace detail::spec;

namespace detail::spec {

std::vector<std::string> setting_flags() {
  std::vector<std::string> out = {std::string(cl::kBaseGame), std::string(cl::kArtifactsBasedir),
                                  std::string(cl::kDataSetting), std::string(cl::kGameDataSetting)};
  for (const auto& [id, dir] : cl::BaseGame().dirs) out.push_back(cl::basedir_setting(id));
  return out;
}

cl::DataFolders data_folders(const gc::Ctx& ctx) {
  cl::FolderWords said;
  if (ctx.has(cl::kDataSetting)) said.data = ctx.flag(cl::kDataSetting);
  if (ctx.has(cl::kGameDataSetting)) said.game = ctx.flag(cl::kGameDataSetting);
  if (ctx.has(cl::kBaseGame)) said.plays = ctx.flag(cl::kBaseGame);
  for (const auto& [id, dir] : cl::BaseGame().dirs)
    said.install = said.install || ctx.has(cl::basedir_setting(id));
  const std::string placed = cl::placed_folder(ctx.self_dir);
  cl::DataFolders f = cl::open_folders(placed, gc::prefs_dir("gameengine2", "shooters_edge"), said);
  if (said.game.empty()) return f;
  std::vector<std::string> plus;  // the game it is the folder of
  if (ctx.has(cl::kBaseGame)) plus = {"+set", std::string(cl::kBaseGame), ctx.flag(cl::kBaseGame)};
  cl::place_game(f, said, cl::read_base_game(cl::series_settings_files(f.root, placed), plus).game,
                 placed);
  return f;
}

std::string data_folder(const gc::Ctx& ctx) { return data_folders(ctx).root; }

// What is written for each game goes where the window puts it (client/content/game_home_setup.hpp);
// a folder that cannot be written is told once a run.
void use_homes(const gc::Ctx& ctx) {
  static std::string told;
  const std::string note = cl::use_folders(data_folders(ctx), cl::placed_folder(ctx.self_dir));
  if (!note.empty() && note != told) std::fprintf(stderr, "secli: %s\n", note.c_str());
  told = note;
}

std::vector<fs::path> series_files(const gc::Ctx& ctx) {
  return cl::series_settings_files(data_folder(ctx), cl::placed_folder(ctx.self_dir));
}

// Game `content`'s copy in the data folder (or the folder of its own), where the window took
// it in (client/content/take_in.hpp); "" none.
std::string taken_copy(const gc::Ctx& ctx, const ge::classic::content::Profile& content) {
  std::string copy, why;
  return cl::check_game_folder(data_folders(ctx).of(content.id), &copy, &why, content) ? copy : "";
}

// The game a hub's link names (`Ctx::link_game`), by its content row; null: it names none we know.
const ge::classic::content::Profile* link_content(const gc::Ctx& ctx) {
  return ctx.link_game.empty()
             ? nullptr
             : ge::classic::content::find_profile(ctx.link_game == "qw" ? "q1" : ctx.link_game);
}

// The game played: a hub link's when the player has it, else the one the settings and flags name.
cl::BaseGame base_game(const gc::Ctx& ctx) {
  std::vector<std::string> plus;
  for (const std::string& name : setting_flags())
    if (ctx.has(name)) plus.insert(plus.end(), {"+set", name, ctx.flag(name)});
  use_homes(ctx);
  cl::BaseGame base = cl::read_base_game(series_files(ctx), plus);
  base.from = cl::placed_folder(ctx.self_dir);  // a relative install: from the programs' folder
  cl::settle_installs(base, data_folders(ctx), plus);
  if (const auto* content = link_content(ctx);
      content != nullptr && (!base.dir(content->id).empty() || !taken_copy(ctx, *content).empty()))
    base.game = content->id;
  return base;
}

cl::Args folders(const gc::Ctx& ctx) {
  cl::Args a;
  if (ctx.has("game")) {
    a.game = ctx.flag("game");
    a.game_set = true;
  }
  const cl::BaseGame base = base_game(ctx);
  cl::choose_folder(a, base, cl::own_game_folder(data_folder(ctx)));
  if (const std::string named = base.dir(base.game); a.ask_install && !named.empty()) {
    a.basedir = named;
    if (!a.game_set) a.game = cl::game_of(named, *ge::classic::content::find_profile(base.game));
  } else if (const auto* content = ge::classic::content::find_profile(base.game);
             a.ask_install && content != nullptr) {
    // No install named (a game asked for by name, `path quake3`): its copy in the data folder,
    // when there is one.
    if (const std::string copy = taken_copy(ctx, *content); !copy.empty()) {
      a.basedir = copy;
      if (!a.game_set) a.game = cl::game_of(copy, *content);
    }
  }
  std::error_code ec;
  fs::path abs = fs::absolute(a.basedir, ec).lexically_normal();
  if (!ec && abs.filename().empty()) abs = abs.parent_path();  // "dir/" read as "dir"
  if (!ec) a.basedir = abs.string();
  ge::classic::content::set_played_install(a.basedir);
  return a;
}

std::vector<std::string> game_words(const gc::Ctx& ctx) {
  const cl::Args a = folders(ctx);
  const cl::BaseGame base = base_game(ctx);
  std::vector<std::string> w = {"-game", a.game, "+set", std::string(cl::kBaseGame), base.game};
  if (!base.game.empty()) w.insert(w.end(), {"+set", cl::basedir_setting(base.game), a.basedir});
  return w;
}

std::vector<fs::path> demo_files(const gc::Ctx& ctx, const cl::Args& a) {
  std::vector<fs::path> out;
  const fs::path game = fs::path(a.basedir) / a.game;
  const profiles::GameProfile& played = profiles::game_or_home(base_game(ctx).game);
  std::vector<fs::path> dirs = {game, game / "demos"};
  if (const fs::path own = base_game(ctx).own_files(a.profile, a.basedir, a.game); own != game)
    dirs.insert(dirs.end(), {own, own / "demos"});
  for (const fs::path& dir : dirs) {
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
      const std::string ext = e.path().extension().string();
      for (std::string_view known : played.demo_extensions)
        if (ext == known) out.push_back(e.path());
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

}  // namespace detail::spec

namespace {

// The flags `secli bot` hands to sebot: sebot's own (bot/cli/main.cpp), named here so secli
// refuses a typo the same way as for its own commands.
const std::vector<gc::Flag>& bot_flags() {
  static const std::vector<gc::Flag> flags = {
      {"game", "<id>", "the game the server plays (q1, q2, q3, rtcw)"},
      {"config", "<bot.cfg>", "the bots' settings file"},
      {"count", "<n>", "how many bots join"},
      {"password-file", "<file>", "its first line is the password the server asks of players"},
      {"team", "<name>", "the bots' team"},
      {"colour", "<n>", "the bots' colour"},
      {"basedir", "<folder>", "the folder holding the game's folder"},
      {"skills", "<a,b,...>", "each bot's skill (expert, average ...)"},
      {"traits", "<a,b,...>", "the bots' traits"},
      {"features", "<-name,+name>", "features off and on"},
      {"name", "<prefix>", "names prefix1, prefix2 ..."},
      {"names", "<a,b,c>", "each bot's name"},
      {"seconds", "<n>", "leave after this long"},
      {"until-end", "", "leave when the match ends"},
      {"report", "<s>", "seconds between status lines (0: none)"},
      {"seed", "<n>", "the bots' seed"},
      {"qport", "<n>", "the first bot's qport"},
      {"brain", "own|shared", "each bot its own mind, or one shared"},
      {"voice", "1|0", "the bots' voice to each other"},
      {"say-gap", "<s>", "seconds between one bot's teamsays"},
      {"coop", "escort|helper",
       "a co-op campaign's companions: at the first player's shoulder, or working the level"},
      {"net", "<file.genet>", "a trained net the bots move with"},
      {"where", "<file.genet>", "a trained where head the bots choose their key area with"},
      {"locs", "<folder>", "a folder with locs/"},
      {"out", "<folder>", "the match folder"},
  };
  return flags;
}

// `secli bot ...`: the standalone bots' program, `sebot`, run beside this one with the same words
// (docs/sebot.md): `secli bot connect 127.0.0.1:27500 --count=4`. Refused, saying so, where the
// build or the install has no `sebot`.
int cmd_bot(gc::Ctx& ctx) {
  const std::string program = ge::server::program_path(ctx.self_dir, "sebot");
  std::error_code ec;
  if (!fs::is_regular_file(program, ec))
    return gc::refuse(ctx, 2,
                      "the bots are a program of their own, sebot, and none is beside secli",
                      "build it: make sebot (it goes beside secli)");
  // Run through the shell so sebot's lines reach this terminal as it plays (its console reads
  // this one's input too).
  const auto word = [](const std::string& w) {
    std::string out = "\"";
    for (char c : w) {
      if (c == '"' || c == '\\' || c == '$' || c == '`') out += '\\';
      out += c;
    }
    return out + "\"";
  };
  std::string command = word(program);
  for (const std::string& w : ctx.words) command += " " + word(w);
  for (const gc::Flag& f : bot_flags())
    if (const auto it = ctx.flags.find(f.name); it != ctx.flags.end())
      command += " " + word("--" + it->first + (it->second.empty() ? "" : "=" + it->second));
  // The bots leave when this program ends, however it ends.
  if (!ctx.words.empty() && ctx.words[0] == "connect")
    command += " " + word("--parent=" + std::to_string(ge::net::local_process_id()));
  // The game and its folder, as every other command here finds them; `--game` names the game
  // itself for sebot, never a mod's folder.
  if (!ctx.words.empty() && ctx.words[0] == "connect") {
    gc::Ctx of = ctx;
    if (ctx.has("game")) of.flags[std::string(cl::kBaseGame)] = ctx.flag("game");
    of.flags.erase("game");
    if (const std::string id = base_game(of).game; !id.empty()) {
      if (!ctx.has("game")) command += " " + word("--game=" + id);
      if (!ctx.has("basedir")) command += " " + word("--basedir=" + folders(of).basedir);
    }
  }
  std::fflush(stdout);
  std::fflush(stderr);
  if (std::system(command.c_str()) != 0)
    return gc::refuse(ctx, 1, "sebot ended with an error (" + command + ")",
                      "read its last lines above; a locked server takes --password-file=<file>");
  return gc::answer(ctx, json_obj({{"program", json_str(program)}, {"code", json_num(0)}}), "",
                    "sebot ran");
}

// The one of them the window writes its settings to while `install` is played: a game's own
// folder's (client/content/game_home_setup.hpp), except for which game is played and where each
// one is, which every game shares.
fs::path series_file(const gc::Ctx& ctx, const std::string& install) {
  const bool setup = !ctx.words.empty() && cl::game_setup_setting(ctx.words[0]);
  const std::vector<fs::path> files = cl::settings_files(
      data_folders(ctx), cl::placed_folder(ctx.self_dir), setup ? std::string() : install);
  return files.empty() ? fs::path() : files.back();
}

// The game's words after the program the CLI put first (the words hold the window's path in
// `w[0]`, so they are appended, never assigned).
void add_game_words(const gc::Ctx& ctx, std::vector<std::string>& w) {
  for (std::string& word : game_words(ctx)) w.push_back(std::move(word));
}

// Every player setting the libraries without a window register, as the window registers them
// (client/window/main.cpp): the console's (its look, the player's name), the controls, the user
// info, the co-op options, the HUD, the held weapons, the menus (the browser's sb_ settings among
// them) and the screenshots. The window's own (the picture, the window, the pacing) come from its
// catalog.
struct Registered {
  cl::ControlSettings controls;
  cl::UserInfo user_info;
  cl::CoopMode coop;
  shooters_edge::hud::Hud hud = shooters_edge::hud::make_hud();
  shooters_edge::view::ViewSettings view;
  shooters_edge::menu::GameMenu menu;
  ge::capture::ScreenshotSettings shots;
  ge::replay::LibrarySettings demos;  // what DEMOS keeps, as `demos find` reads it
  ge::replay::NetRecordings demo_sites;
  std::string demo_names;
};

void add_cvars(ge::console::Console& con) {
  con.keep(std::make_shared<ge::console::ConsoleView>(con));  // con_ and the player's name
  auto r = std::make_shared<Registered>();
  cl::add_coop_cvars(con, r->coop);
  cl::add_cvars(con, r->controls);
  shooters_edge::view::add_view_cvars(con.cvars(), r->view);
  cl::add_user_info_cvars(con, r->user_info);
  shooters_edge::hud::add_cvars(con, r->hud);
  r->menu.add_cvars(con);
  ge::capture::add_screenshot_cvars(con.cvars(), r->shots);
  cl::add_demo_settings(con, r->demos, r->demo_sites, r->demo_names);
  con.keep(r);
}

// `script help`'s lists: the team macros and the game's values and functions (game_values.hpp),
// read over a team chat that has seen no frame, and the clock's macros with random(a, b).
void add_script(const gc::Ctx&, ge::console::Console& con) {
  auto chat = std::make_shared<cl::TeamChat>();
  cl::add_team_chat(con, *chat);
  ge::console::add_clock_macros(con, {});
  con.keep(chat);
}

// `settings import`'s spellings: the layer of the game `--fs_basegame` names (Quake's when it
// names none), its own settings and its names for ours, registered as the window registers them.
void add_game_layer(const gc::Ctx& ctx, ge::console::Console& con) {
  auto values = std::make_shared<cl::GameCvarValues>();
  cl::add_game_cvars(con, *values, shooters_edge::profiles::game_or_home(base_game(ctx).game), {});
  con.keep(values);
  // The window's commands as it told them, so a config's `enemycolor 4 4` is known here too.
  const cl::Args a = folders(ctx);
  std::ifstream f(cl::settings_dir(a.basedir, a.game) / cl::kCommandsFile, std::ios::binary);
  cl::add_told_commands(con, std::string(std::istreambuf_iterator<char>(f), {}));
}

// The rulesets the game `--fs_basegame` names plays under: Quake II's, else QuakeWorld's.
std::span<const ge::console::Ruleset> rulesets_of(const gc::Ctx& ctx) {
  return profiles::rulesets_of(profiles::game_or_home(base_game(ctx).game));
}

// `path`'s rows beyond the engine's: the folders the window writes for the game played
// (client/content/game_folder.hpp § Where the player's files go), each game's apart.
void add_places(const gc::Ctx& ctx, const cl::Args& a, gc::Places& out) {
  const cl::BaseGame base = base_game(ctx);
  const auto* content = ge::classic::content::find_profile(base.game);
  out.game = content != nullptr ? std::string(content->what) : "Shooter's Edge";
  const fs::path game = fs::path(a.basedir) / a.game;
  const fs::path own = base.own_files(a.profile, a.basedir, a.game);
  const cl::DataFolders data = data_folders(ctx);
  const std::string prefs =
      data.only.empty() ? gc::prefs_dir("gameengine2", "shooters_edge") : data.root;
  if (!data.only.empty()) {  // started in a game's own folder: all of it stays there
    out.logs = (fs::path(data.root) / "logs").string();
    out.state = (fs::path(data.root) / "cli").string();
  }
  std::vector<std::string> demo_endings;
  for (std::string_view e : profiles::game_or_home(a.profile).demo_extensions)
    demo_endings.emplace_back(e);
  const auto add = [&](std::string name, const fs::path& path, std::string what,
                       std::vector<std::string> also = {}, std::vector<std::string> endings = {}) {
    out.more.push_back({std::move(name), path.lexically_normal().string(), std::move(what),
                        std::move(also), std::move(endings)});
  };
  add("gamedir", game, "the game folder played over the install");
  add("files", own, "the player's own files: saves, recordings, screenshots, console dumps");
  add("screenshots", own / "screenshots", "the pictures F12 and `screenshot` take", {},
      {".png", ".jpg", ".jpeg", ".tga", ".webp"});
  add("demos", own, "the recordings: `record`'s, and those in the game folder",
      {(own / "demos").string(), game.string(), (game / "demos").string()}, demo_endings);
  add("saves", own / "saves", "the saved games (`save`), the classic text saves beside them",
      {own.string()}, {".save", ".sav"});
  add("condumps", own, "the console's text written out by `condump`", {}, {".txt"});
  add("server-lists", own / "sb" / "cache", "the server browser's lists kept between starts");
  add("enhanced", ge::classic::default_cache_root(),
      "classic enhance's cache: the packs' pictures upscaled, shared by every game");
  add("data", data.root,
      "the data folder (fs_data): the settings, and every game's copy and files that has no "
      "folder of its own");
  if (content != nullptr)
    add("gamedata", data.of(content->id), "the data folder of the game played (fs_data_game)");
  if (!prefs.empty()) {
    add("home", prefs, "the game's per-user folder, which holds the data folder");
    add("accounts", fs::path(prefs) / "accounts", "the accounts of servers hosted in the window");
  }
}

// The dedicated server of the game played (`fs_basegame`): its settings, its folder and its ladder;
// the home game's when none is played or its server is not in this build.
const net::NetModule* served(const gc::Ctx& ctx) {
  const net::NetModule* m = net::net_module(base_game(ctx).game);
  return m != nullptr ? m : net::home_net_module();
}

bool locate(const gc::Ctx& ctx, gc::Places& out, std::string& error) {
  // A game named to play on a server (`servers find --game=quake3`): without its files it cannot.
  if (const auto* named = link_content(ctx); named != nullptr &&
                                             base_game(ctx).dir(named->id).empty() &&
                                             taken_copy(ctx, *named).empty()) {
    error = std::string(named->what) + " is not added: none of its files are known here; next: " +
            "secli import <its folder or disc image>";
    return false;
  }
  const cl::Args a = folders(ctx);
  // Shooter's Edge's own folder is the game's to make: on a machine where the window never ran,
  // the CLI makes it as the window's first start would, so `where`, the settings and hosting the
  // built-in maps work from the first command. An install the player named must exist.
  std::error_code made;
  if (!fs::exists(a.basedir) &&
      fs::path(a.basedir) == fs::absolute(cl::own_game_folder(data_folder(ctx))).lexically_normal())
    fs::create_directories(a.basedir, made);
  if (!fs::is_directory(a.basedir)) {
    error = "the install " + a.basedir + " is not a folder";
    return false;
  }
  out.install = a.basedir;
  out.keep = ge::classic::content::kept_root(a.basedir);
  out.settings = cl::settings_dir(a.basedir, a.game).string();
  out.series = series_file(ctx, a.basedir).string();
  const std::vector<fs::path> shared = {out.series};
  out.running = cl::running_mark_file(shared).string();
  // Where the window finds a config by name: `cfg_load` in the shared folder first.
  const auto find_in = [&out](const fs::path& dir) {
    std::error_code ec;
    if (fs::is_directory(dir, ec) &&
        std::ranges::find(out.configs, dir.string()) == out.configs.end())
      out.configs.push_back(dir.string());
  };
  find_in(fs::path(out.series).parent_path());
  if (const auto* row = ge::classic::content::find_profile(a.profile); row != nullptr)
    for (const fs::path& dir : cl::config_dirs(a.basedir, a.game, *row))
      if (dir != ".") find_in(dir);
  // Each game's folder, kept in a file of its own before it (client/content/kept_games.hpp).
  for (const fs::path& f : cl::game_files(out.series)) out.first.push_back(f.string());
  // The game's own config over the series' (classic/game_configs.hpp), read last when it is there.
  // None there: the CLI never makes one, or the window would keep every later change in it.
  if (const auto* played = profiles::find_game(base_game(ctx).game); played != nullptr) {
    const fs::path own =
        fs::path(out.settings) / ge::classic::game_config_name(cl::game_scope(*played));
    std::error_code ec;
    if (fs::is_regular_file(own, ec)) out.own = own.string();
  }
  add_places(ctx, a, out);
  if (const net::NetModule* m = served(ctx); m != nullptr && m->asks.install_masters != nullptr)
    out.masters = m->asks.install_masters(a.basedir);
  return true;
}

const ge::server::ServerGame* server_game_of(const gc::Ctx& ctx) {
  const net::NetModule* m = served(ctx);
  return m != nullptr ? &told_server_game(*m) : nullptr;
}

// How the servers of the game played are listed, queried and commanded.
gc::Asks asks_of(const gc::Ctx& ctx) {
  gc::Asks out;
  const net::NetModule* m = served(ctx);
  if (m == nullptr) return out;
  out.default_port = m->port;
  out.lan_first = m->asks.lan_first;
  out.lan_last = m->asks.lan_last;
  out.master_port = m->asks.master_port;
  if (m->asks.query != nullptr) out.query = m->asks.query();
  if (m->asks.routes != nullptr) out.routes = m->asks.routes();
  out.rcon = m->asks.rcon;
  out.read_rcon = m->asks.read_rcon;
  out.shared_game = m->id;
  return out;
}

// What the game's page in the window knows beyond that: the same filters, words and needs
// (net/game_browse.hpp), and the maps the player has.
void browser_game(const gc::Ctx& ctx, ge::serverlist::BrowserGame& game) {
  const net::NetModule* m = served(ctx);
  if (m == nullptr) return;
  // Read when a server first asks for one: most ask for nothing.
  const auto player = std::make_shared<std::optional<gc::Player>>();
  auto own = std::make_shared<gc::Ctx>(ctx);
  net::browse_game(game, m->id, [player, own](std::string_view name) {
    if (!*player) gc::load_player(*own, player->emplace(), true, false);
    const ge::console::Cvar* v = (*player)->console->cvars().find(name);
    return v == nullptr ? std::string() : v->value;
  });
  if (!ctx.located) return;
  const cl::Args a = folders(ctx);
  const auto& profile = profiles::game_or_home(base_game(ctx).game);
  const auto files = std::make_shared<std::optional<cl::SearchPath>>();
  game.has_map = [files, &profile, basedir = a.basedir, folder = a.game](const std::string& map) {
    if (!*files) {
      std::string why;
      if (!cl::open_game_dir(basedir, folder, files->emplace(), why, profiles::content_of(profile),
                             true))
        **files = {};
    }
    // Files that do not open say nothing of a map; the window says what is wrong with them.
    return (*files)->folder.empty() || cl::holds_map(**files, profile, map);
  };
}

// Which game `sesv` serves; its folder is the CLI's `--root`.
void dedicated_words(const gc::Ctx& ctx, std::vector<std::string>& w) {
  // `--game=<folder>`: the mod (or mission pack) the server runs over its base game.
  if (const std::string mod = ctx.flag("game"); !mod.empty()) w.push_back("--mod=" + mod);
  if (const net::NetModule* m = served(ctx); m != nullptr)
    w.insert(w.end(), {"+set", std::string(cl::kBaseGame), std::string(m->id)});
}

// The password the player was given, sent to this one server and kept nowhere.
void add_password(const gc::Ctx& ctx, std::vector<std::string>& w) {
  if (!ctx.flag("password").empty()) w.insert(w.end(), {"+set", "password", ctx.flag("password")});
}

// The window's settings report (client/window/settings_report.hpp).
void report_words(const gc::Ctx& ctx, const std::string& ask, std::vector<std::string>& w) {
  // Only what was asked for: the rest the window finds itself, as on the player's own start, and a
  // word given here would be told as set by the command line.
  w.insert(w.end(), {"-report", ask});
  if (ctx.has("game")) w.insert(w.end(), {"-game", ctx.flag("game")});
  for (const std::string& name : setting_flags())
    if (ctx.has(name)) w.insert(w.end(), {"+set", name, ctx.flag(name)});
  // A game the window would not find by itself: its copy in the data folder, never opened yet.
  const cl::BaseGame base = base_game(ctx);
  if (!base.game.empty() && base.dir(base.game).empty())
    w.insert(w.end(), {"+set", cl::basedir_setting(base.game), folders(ctx).basedir});
}

void join_words(const gc::Ctx& ctx, const std::string& address, std::vector<std::string>& w) {
  add_game_words(ctx, w);
  // A listed game joined through its rendezvous (`--reach`, cl_reach's "<reach>@<address>").
  if (ctx.has("rendezvous")) w.insert(w.end(), {"+set", "sb_rendezvous", ctx.flag("rendezvous")});
  if (ctx.has("reach")) w.insert(w.end(), {"+set", "cl_reach", ctx.flag("reach") + "@" + address});
  add_password(ctx, w);
  w.insert(w.end(), {"+connect", address});
}

// A hub's Spectate link: the window watches this one server; the player's own `spectator` setting
// stays as it is.
void spectate_words(const gc::Ctx& ctx, const std::string& address, std::vector<std::string>& w) {
  add_game_words(ctx, w);
  add_password(ctx, w);
  w.insert(w.end(), {"+observe", address});
}

// A hub's Watch link ("Open in the game"): the window plays the TV node's live broadcast
// (client/tv/tv_live.hpp); a node carries one stream, so `stream` names nothing more. A broadcast
// of a game the player has not added starts the window in that game, which asks for its folder
// first.
void tv_words(const gc::Ctx& ctx, const std::string& node, uint32_t /*stream*/,
              std::vector<std::string>& w) {
  if (const auto* content = link_content(ctx);
      content != nullptr && base_game(ctx).game != content->id)
    w.insert(w.end(), {"+set", std::string(cl::kBaseGame), std::string(content->id)});
  else
    add_game_words(ctx, w);
  w.insert(w.end(), {"-tv", node});
}

// A hub's Play link: the replay file (version 2) the CLI fetched, unpacked beside it into the
// recording the demo player reads (client/demos/demo_v2.hpp), then played.
bool demo_words(const gc::Ctx& ctx, const std::string& path, std::vector<std::string>& w,
                std::string& error) {
  std::vector<uint8_t> file;
  {
    std::ifstream f(path, std::ios::binary);
    file.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  }
  std::vector<uint8_t> recording;
  if (!cl::unpack_demo(file, recording, error)) {
    error = "the demo is not one this game plays: " + error;
    return false;
  }
  cl::Demo demo;
  if (!cl::open_demo(recording, demo, error)) {
    error = "the demo does not open: " + error;
    return false;
  }
  fs::path out = path;
  out.replace_extension(cl::plain_extension(demo.state.format));
  std::ofstream f(out, std::ios::binary);
  f.write(reinterpret_cast<const char*>(recording.data()),
          static_cast<std::streamsize>(recording.size()));
  if (!f) {
    error = "the demo cannot be written to " + out.string();
    return false;
  }
  add_game_words(ctx, w);
  w.insert(w.end(), {"-playdemo", out.string()});
  return true;
}

void listen_words(const gc::Ctx& ctx, const gc::HostAsk& ask, std::vector<std::string>& w) {
  // As HOST GAME's START does it: the server's lines (`sv <name> <value>`), then the map.
  add_game_words(ctx, w);
  // The console file `host send` appends to, run as typed on the window's console.
  if (!ask.commands.empty()) w.insert(w.end(), {"-commands", ask.commands});
  w.insert(w.end(), {"+sv_port", std::to_string(ask.port), "+sv", "deathmatch", "1"});
  if (ask.maxclients > 0) w.insert(w.end(), {"+sv", "maxclients", std::to_string(ask.maxclients)});
  // The window's own hosting settings (server/listen_console.hpp), the dedicated server's names.
  if (!ask.name.empty()) w.insert(w.end(), {"+sv_hostname", ask.name});
  if (!ask.password.empty()) w.insert(w.end(), {"+sv_password", ask.password});
  if (ask.open_port) w.insert(w.end(), {"+sv_open_port", "1"});
  if (!ask.gateway.empty()) w.insert(w.end(), {"+sv_gateway", ask.gateway});
  if (!ask.rendezvous.empty())
    w.insert(w.end(), {"+sv_rendezvous", ask.rendezvous, "+sv_visibility", "listed"});
  const std::string map =
      ask.map.empty() ? std::string(ge::classic::content::q1_profile().start_map) : ask.map;
  w.insert(w.end(), {"+map", map});
}

// `import <source>`: a game, its mission packs, or the packs alone taken into the data folder
// (shooters_edge/classic/content/import.hpp), as the window takes them in.
int cmd_import(gc::Ctx& ctx) {
  if (ctx.words.size() > 1)
    return gc::refuse(ctx, 2, "import takes one folder, disc image or release archive",
                      "secli import <folder, .iso, .cue, .mdf, .zip or .7z>");
  const auto data = ctx.flags.find("data");
  const cl::DataFolders folders = data_folders(ctx);
  const std::string root = data != ctx.flags.end() ? data->second : folders.root;
  // Each game into the folder the window keeps it in, unless `--data` names one for them all.
  ge::classic::content::ImportOptions opts;
  if (data == ctx.flags.end()) cl::place_games(opts, folders);
  const auto place = [&folders](const ge::classic::content::Profile& p) {
    return folders.of(p.id);
  };
  if (ctx.words.empty()) {  // the packs on this machine not yet taken in, as the window offers
    const auto from = ctx.flags.find("from");
    const std::vector<std::string> roots = from != ctx.flags.end()
                                               ? std::vector<std::string>{from->second}
                                               : ge::classic::content::store_folders();
    std::vector<std::string> rows;
    std::string text;
    for (const ge::classic::content::Offer& o : ge::classic::content::find_offers(
             roots, root,
             data == ctx.flags.end()
                 ? std::function<std::string(const ge::classic::content::Profile&)>(place)
                 : nullptr)) {
      rows.push_back(json_obj({{"game", json_str(o.game->id)},
                               {"folder", json_str(o.pack->folder)},
                               {"name", json_str(o.pack->name)},
                               {"source", json_str(o.source)}}));
      text += cl::offer_words(o) + "\n";
    }
    return gc::answer(ctx, json_obj({{"offers", json_arr(rows)}}), text,
                      std::to_string(rows.size()) + " mission packs found and not yet taken in",
                      rows.empty() ? "" : "secli import <source>");
  }
  ge::classic::content::ImportReport r;
  std::string why;
  if (!ge::classic::content::import_game(ctx.words[0], root, &r, &why, opts))
    return gc::refuse(ctx, 1, why, "secli import <your game's folder, disc image or archive>");
  std::vector<std::string> packs;
  packs.reserve(r.packs.size());
  for (const auto* m : r.packs)
    packs.push_back(json_obj({{"folder", json_str(m->folder)}, {"name", json_str(m->name)}}));
  std::vector<std::string> notes;
  notes.reserve(r.notes.size());
  for (const std::string& n : r.notes) notes.push_back(json_str(n));
  const std::string words = cl::take_in_words(r, ctx.words[0]);
  std::string notes_text;  // what was found and left, a line each
  for (const std::string& n : r.notes) notes_text += n + "\n";
  return gc::answer(
      ctx,
      json_obj({{"game", json_str(r.game->id)},
                {"base", ge::core::json_bool(r.base)},
                {"packs", json_arr(packs)},
                {"game_dir", json_str(r.game_dir)},
                {"copied", json_num(static_cast<long long>(r.copied.size()))},
                {"same", json_num(static_cast<long long>(r.same.size()))},
                {"tracks", json_num(static_cast<long long>(r.tracks.size()))},
                {"unchanged", ge::core::json_bool(r.unchanged)},
                {"notes", json_arr(notes)}}),
      notes_text, words,
      "se +set fs_basegame " + std::string(r.game->id) + " +set " +
          cl::basedir_setting(r.game->id) + " " + r.game_dir +
          (r.packs.empty() ? std::string() : " -game " + std::string(r.packs[0]->folder)));
}

gc::Spec make() {
  gc::Spec s;
  s.game = "shooters_edge";
  s.title = "Shooter's Edge";
  s.cli = "secli";
  s.window = "se";
  s.server = "sesv";
  s.prefs_app = "shooters_edge";
  s.asks_of = asks_of;
  s.browser_game = browser_game;
  s.masters.shipped = net::shipped_masters();
  s.data_folder = data_folder;
  s.server_game_of = server_game_of;
  s.hub = &hub::settings_spec();
  s.programs = side_programs();
  s.dedicated_words = dedicated_words;
  s.add_cvars = add_cvars;
  s.add_script = add_script;
  s.add_game_layer = add_game_layer;
  s.rulesets = rulesets_of;
  s.topics = ge::gamecli::shooters_edge_topics();
  s.locate = locate;
  s.report_words = report_words;
  s.join_words = join_words;
  s.listen_words = listen_words;
  s.spectate_words = spectate_words;
  s.tv_words = tv_words;
  s.demo_words = demo_words;
#if SE_CLASSIC_ENHANCE
  s.commands = ge::enhance::cli::commands();  // classic enhance's group, when built
  s.command_flags = ge::enhance::cli::command_flags();
#endif
  for (const gc::Command& c : controls_ways_commands()) s.commands.push_back(c);
  for (const ge::gamecli::Command& c : ge::bsp::cli::commands()) s.commands.push_back(c);
  for (const gc::CommandFlags& f : ge::bsp::cli::command_flags()) s.command_flags.push_back(f);
  // The toolkit's qc and map rows, their tools run in this process, and its mod rows: the game
  // loads C++ mod packages.
  s.offers = ge::quakec::cli::tools();
  for (const std::string& t : ge::bsp::cli::tools()) s.offers.push_back(t);
  s.offers.emplace_back("mod");
  s.offers.emplace_back("demo-export");
  s.offers.emplace_back("demo-merge");
  s.demo_formats = se_demo_formats();
  s.demo_readers = client::demo_metadata_readers();
  s.view_readers = se_view_readers();
  s.tool = [](std::string_view program, std::string_view name,
              const std::vector<std::string>& args) {
    return name == "bsp" ? ge::bsp::cli::run_tool(program, name, args)
                         : ge::quakec::cli::run_tool(program, name, args);
  };
  s.commands.push_back({"import", "[source]",
                        "a game, its mission packs or a pack alone copied into the data folder "
                        "from a folder, disc image (.iso, .cue, .mdf), .zip or .7z; none: the "
                        "packs found on this machine",
                        "import ~/Downloads/reckoning.cue", "shooters_edge", cmd_import});
  s.command_flags.push_back(
      {"import",
       {{"data", "<dir>", "the data folder to copy into (default: the game's own)"},
        {"from", "<dir>",
         "with no source: the folder to look for packs in (default: the stores' "
         "libraries and the mounted volumes)"}}});
  for (const gc::Command& c : games_commands()) s.commands.push_back(c);
  for (const gc::Command& c : scale_commands()) s.commands.push_back(c);
  for (const gc::Command& c : files_commands()) s.commands.push_back(c);
  for (const gc::CommandFlags& f : games_command_flags()) s.command_flags.push_back(f);
  for (const gc::Command& c : template_commands()) s.commands.push_back(c);
  for (const gc::CommandFlags& f : template_command_flags()) s.command_flags.push_back(f);
  for (const gc::CommandFlags& f : files_command_flags()) s.command_flags.push_back(f);
  s.commands.push_back({"demos", "", "the recordings in the game folder: name, size, file",
                        "demos --json", "shooters_edge", cmd_demos});
  add_demo_finder(s);
  s.commands.push_back(
      {"demos pack", "<name>",
       "a recording packed as a replay file (.ged) beside it, checked to come back",
       "demos pack final", "shooters_edge", cmd_demos_pack});
  s.commands.push_back(
      {"demos convert", "<name> <file>",
       "a recording converted to the format the file's name asks for, or packed as an .mvdz "
       "(--pov=<player>: "
       "whose eye, out of a recording of everybody)",
       "demos convert demo1.dem demo1.mvd", "shooters_edge", cmd_demos_convert});
  s.commands.push_back(
      {"demos export", "<name>",
       "every player's own recording out of a replay file (.ged) or a demo series (.geds), one "
       "a player a level, in the game's own format (--pov=<player>: only that player's)",
       "demos export final.ged", "shooters_edge", cmd_demos_export});
  s.command_flags.push_back(
      {"demos export",
       {{"pov", "<player>", "only this player's (default: every player's)"},
        {"as", "<ext>",
         "the format to write where the recording has two (dem: single-player demos; default: "
         "client recordings)"}}});
  s.commands.push_back(
      {"demos timeline", "<name>",
       "one player's recording as the marks views of one match are lined up by: the server's "
       "clock, printed lines, players' paths",
       "demos timeline final.dem --json", "shooters_edge", cmd_demos_timeline});
  s.commands.push_back(
      {"demos show", "<name>...",
       "what recordings are of: map, mode, length, server, day, and the scoreboard "
       "each ended with",
       "demos show final.mvd", "shooters_edge", cmd_demos_show});
  s.commands.push_back(
      {"demos pictures", "<name>|<folder>",
       "a picture of every match in a recording, or in all of a folder's and its sub-folders': the "
       "map's intermission view with the final scores over it, beside the recording; or, with "
       "--embed, small ones and the best moments inside a .ged",
       "demos pictures ~/demos --out=~/pictures", "shooters_edge", cmd_demos_pictures});
  s.command_flags.push_back(
      {"demos pictures",
       {{"out", "<dir>", "the folder to put them in (default: beside each recording)"},
        {"format", "jpeg|png", "the pictures' format (default: jpeg)"},
        {"size", "<w>x<h>", "how large (default: 1280x1024)"},
        {"embed", "", "put them inside each .ged and .geds, with up to three moments a match"},
        {"again", "", "make the ones that are there already anew"}}});
  s.commands.push_back({"demos unpack", "<name>",
                        "a packed recording (.ged, .mvdz) back to the recording",
                        "demos unpack final.ged", "shooters_edge", cmd_demos_unpack});
  s.commands.push_back(
      {"demos fetch-files", "",
       "the files that recordings packed by another program need (Qizmo's, for .qwz), downloaded "
       "from a web archive into the game's data folder",
       "demos fetch-files", "shooters_edge", cmd_demos_fetch_files});
  s.command_flags.push_back(
      {"demos fetch-files",
       {{"from", "<url>", "where its own archive is (default: the archives the game knows)"}}});
  s.commands.push_back({"demos split", "<series> [<n>...]",
                        "a demo series (.geds) split into its replay files (.ged) beside it",
                        "demos split clanfight.geds", "shooters_edge", cmd_demos_split});
  s.commands.push_back(
      {"demos merge", "<series> <recording>...",
       "recordings, replay files and series merged in order into one demo series (.geds)",
       "demos merge clanfight dm2.ged dm3.ged e1m2.mvd", "shooters_edge", cmd_demos_merge});
  s.command_flags.push_back(
      {"demos merge", {{"title", "<text>", "the series' title (\"Slackers vs Hell's Fire\")"}}});
  s.command_flags.push_back(
      {"demos convert",
       {{"pov", "<name|slot>",
         "whose eye, out of a recording of everybody (default: the first in it)"}}});
  for (const gc::Command& c : hotspots_commands()) s.commands.push_back(c);
  for (const gc::CommandFlags& f : hotspots_flags()) s.command_flags.push_back(f);
  s.commands.push_back({"bot", "<sebot's words>...",
                        "the standalone bots (sebot, beside secli) run with these words: bots that "
                        "join a server as players",
                        "bot connect 127.0.0.1:27500 --count=4", "shooters_edge", cmd_bot});
  s.command_flags.push_back({"bot", bot_flags()});
  for (const gc::Command& c : bots_train_commands()) s.commands.push_back(c);
  for (const gc::CommandFlags& f : bots_train_flags()) s.command_flags.push_back(f);
  s.commands.push_back(
      {"map pack", "<name>|--all",
       "a map and the files it names (sounds, models, sky, light) packed as maps/<name>.pak "
       "beside it; --all: every loose map of the game folder",
       "map pack 2forts5 --dry-run", "shooters_edge", cmd_map_pack});
  s.command_flags.push_back(map_pack_flags());
  s.commands.push_back(mod_run_command());
  s.command_flags.push_back(mod_run_flags());
  s.flags = {{"fs_basegame", "q1|q2|q3|rtcw|doom",
              "the game: Quake, Quake II, Quake III Arena, Return to Castle Wolfenstein or Doom "
              "(default: the window's)"},
             {"fs_basedir_q1", "<dir>", "Quake's install (default: the window's)"},
             {"fs_basedir_q2", "<dir>", "Quake II's install (default: the window's)"},
             {"fs_basedir_q3", "<dir>", "Quake III Arena's install (default: the window's)"},
             {"fs_basedir_rtcw", "<dir>",
              "Return to Castle Wolfenstein's install (default: the window's)"},
             {"fs_basedir_doom", "<dir>", "Doom's or Doom II's install (default: the window's)"},
             {"fs_data", "<dir>",
              "the data folder: settings, and a folder for each game (default: the window's)"},
             {"fs_data_game", "<dir>", "the data folder of the game alone (default: the window's)"},
             {"fs_artifacts_basedir", "0|1",
              "1: the player's saves and recordings in the install (default: the window's)"},
             {"game", "<folder>", "the game folder over it (default: the multiplayer one)"}};
  s.game_words = {{"quake", "fs_basegame", "q1"},         {"q1", "fs_basegame", "q1"},
                  {"quakeworld", "fs_basegame", "q1"},    {"qw", "fs_basegame", "q1"},
                  {"quake2", "fs_basegame", "q2"},        {"q2", "fs_basegame", "q2"},
                  {"quake3", "fs_basegame", "q3"},        {"q3", "fs_basegame", "q3"},
                  {"wolfenstein", "fs_basegame", "rtcw"}, {"rtcw", "fs_basegame", "rtcw"},
                  {"doom", "fs_basegame", "doom"},        {"doom2", "fs_basegame", "doom"},
                  {"shooters_edge", "fs_basegame", ""},   {"se", "fs_basegame", ""}};
  s.notes =
      "Shooter's Edge plays the player's own classic packs: `--fs_basedir_q1` and "
      "`--fs_basedir_q2` are their installs and `--fs_basegame` the game (the window's settings "
      "by default, so they are rarely needed), and `content` says which game "
      "and release the packs are. Servers speak the classic protocol, so `servers` lists this "
      "game's servers and the classic ones already on the internet alike; a classic server's "
      "address is usually `host:27500`. The player's name is the setting `name`, the colours "
      "`topcolor` and `bottomcolor`; `cl_speedjump 1` asks a server for the easy jump. "
      "`demos find 9 vs dr` searches the player's demos and his sources on the net and `demos play "
      "1` fetches and watches the first; `demos` lists the game folder's; `demos pack <name>` "
      "writes "
      "the replay file (.ged), about half the size of a packed recording; `demos convert <name> "
      "<file>` "
      "writes it in another format (`demo1.dem` to `demo1.mvd`). `demos merge <series> "
      "<recordings...>` "
      "keeps a clan fight's maps or a run's levels in one demo series (.geds) that plays in "
      "order, and `demos split <series>` gives its replay files back. `map build <plan|svg>` makes "
      "a "
      "map from a text plan or an SVG floor plan with the install's own textures; put the .bsp in "
      "the game folder's `maps` and start it with `map <name>`. `mod run <package>` plays a C++ "
      "mod "
      "package in the game's mod scenario twice and says whether it replays. `qc build "
      "<progs.src>` compiles a community mod's QC sources, and `qc disasm`, `qc run`, `qc trace` "
      "and `qc profile` look inside a progs; `pak ls` and `pak extract` read the packs. `mod "
      "check` "
      "loads a C++ mod package as the game would, and `mod pack`, `mod key` and `mod sign` ready "
      "one to share. `hotspots build <recordings or folders>` reads matches into each map's hot "
      "spot file (`<map>.hot`: where damage was dealt and taken, kills, deaths, rocket jumps, time "
      "spent) and its pictures from above; `hotspots draw <file>` draws one again and `hotspots "
      "maps <folder>` says which map each recording is of. `bots train <folders>` reads new "
      "recordings into the bots' training store and trains their net again on them and a share of "
      "the older ones (a daily job's command; `sebot --net` names the net the bots move "
      "with).";
  s.notes += games_notes();
  s.notes += files_notes();
  return s;
}

}  // namespace

bool game_files(const gc::Ctx& ctx, std::string_view id, ge::classic::content::SearchPath& out,
                std::string& error) {
  const ge::classic::content::Profile* profile = ge::classic::content::find_profile(id);
  const cl::BaseGame base = base_game(ctx);
  const std::string dir = profile == nullptr ? std::string() : base.dir(std::string(id));
  if (profile == nullptr || dir.empty()) {
    error = "no install is set for the game `" + std::string(id) + "`; next: pass --fs_basedir_" +
            std::string(id) + "=<its folder>";
    return false;
  }
  const std::string game = ctx.has("game") ? ctx.flag("game") : cl::game_of(dir, *profile);
  return cl::open_game_dir(dir, game, out, error, *profile);
}

void prepare_recordings(const std::vector<std::string>& args, const std::string& self_dir) {
  gc::Ctx ctx(spec());
  ctx.self_dir = self_dir;
  bool reads = false;
  for (const std::string& a : args) {
    reads = reads || a == "demos" || a == "replay" || a == "hotspots";
    const size_t eq = a.find('=');
    if (a.starts_with("--fs_") && eq != std::string::npos)
      ctx.flags[a.substr(2, eq - 2)] = a.substr(eq + 1);
  }
  if (reads) cl::demo_packings_look_in(base_game(ctx), data_folder(ctx));
}

const gc::Spec& spec() {
  static const gc::Spec s = make();
  return s;
}

}  // namespace shooters_edge::cli
