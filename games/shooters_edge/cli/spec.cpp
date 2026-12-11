// Shooter's Edge's player CLI's Spec and its own commands (spec.hpp).
//
// ge:summary Shooter's Edge's player CLI: the Spec's functions and the demos commands
// ge:keywords secli locate join_words listen_words demos demos-play demos-pack add_places
// ge:keywords path screenshots saves condumps game-words
// ge:keywords demos-unpack ged replay-v2 demos-split demos-merge geds demo-series
// ge:skill shooter agent-interface
// ge:test tests/gamecli_cli_test.cpp
#include "shooters_edge/cli/spec.hpp"

#include "shooters_edge/cli/bots_train.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/cli/hotspots.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

#include "brush/cli/commands.hpp"
#include "capture/screenshot.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#if SE_CLASSIC_ENHANCE
#include "shooters_edge/classicenhance/cli/commands.hpp"
#endif
#include "console/clock_macros.hpp"
#include "console/ruleset.hpp"
#include "console/view.hpp"
#include "core/json_write.hpp"
#include "progs/cli/commands.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "server/process.hpp"
#include "shooters_edge/cli/map_pack.hpp"
#include "shooters_edge/cli/mod_run.hpp"
#include "shooters_edge/client/controls.hpp"
#include "shooters_edge/client/coop_mode.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_convert.hpp"
#include "shooters_edge/client/demo_export.hpp"
#include "shooters_edge/client/demo_pack.hpp"
#include "shooters_edge/client/demo_radar.hpp"
#include "shooters_edge/client/demo_timeline.hpp"
#include "shooters_edge/client/demo_v2.hpp"
#include "shooters_edge/client/game_folder.hpp"
#include "shooters_edge/client/install_search.hpp"
#include "shooters_edge/client/settings.hpp"
#include "shooters_edge/client/take_in.hpp"
#include "shooters_edge/client/team_chat.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/hand.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::cli {

namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;

// The flags named for the window's settings: fs_basegame, fs_artifacts_basedir and each
// fs_basedir_<id>.
std::vector<std::string> setting_flags() {
  std::vector<std::string> out = {std::string(cl::kBaseGame), std::string(cl::kArtifactsBasedir)};
  for (const auto& [id, dir] : cl::BaseGame().dirs) out.push_back(cl::basedir_setting(id));
  return out;
}

// The window's data folder (client/take_in.hpp).
std::string data_folder(const gc::Ctx& ctx) {
  return cl::data_root(cl::placed_folder(ctx.self_dir),
                       gc::prefs_dir("gameengine2", "shooters_edge"));
}

// The series config's files the window reads, the program's own last (client/settings.hpp).
std::vector<fs::path> series_files(const gc::Ctx& ctx) {
  return cl::series_settings_files(data_folder(ctx), cl::placed_folder(ctx.self_dir));
}

// The one of them the window writes its settings to.
fs::path series_file(const gc::Ctx& ctx) {
  const std::vector<fs::path> files = series_files(ctx);
  return files.empty() ? fs::path() : files.back();
}

// The window's game and install (client/installs.hpp): its settings as the series config keeps
// them, each flag named for a setting (`--fs_basegame=q2`, `--fs_basedir_q2=<dir>`) over them.
cl::BaseGame base_game(const gc::Ctx& ctx) {
  std::vector<std::string> plus;
  for (const std::string& name : setting_flags())
    if (ctx.has(name)) plus.insert(plus.end(), {"+set", name, ctx.flag(name)});
  cl::BaseGame base = cl::read_base_game(series_files(ctx), plus);
  base.from = cl::placed_folder(ctx.self_dir);  // a relative install: from the programs' folder
  return base;
}

// The window's choice of install and game folder, as it chooses them (`--game` its `-game`). Where
// the window would ask for the install (the folder holds no game it can play), the CLI still reads
// the folder the setting names: its settings, recordings and server lists need no packs.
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
    // where the window took it in (client/take_in.hpp), when there is one.
    std::string copy, why;
    if (cl::check_game_folder((fs::path(data_folder(ctx)) / content->id).string(), &copy, &why,
                              *content)) {
      a.basedir = copy;
      if (!a.game_set) a.game = cl::game_of(copy, *content);
    }
  }
  std::error_code ec;
  fs::path abs = fs::absolute(a.basedir, ec).lexically_normal();
  if (!ec && abs.filename().empty()) abs = abs.parent_path();  // "dir/" read as "dir"
  if (!ec) a.basedir = abs.string();
  return a;
}

// The window's words for the same game, install and game folder.
std::vector<std::string> game_words(const gc::Ctx& ctx) {
  const cl::Args a = folders(ctx);
  const cl::BaseGame base = base_game(ctx);
  std::vector<std::string> w = {"-game", a.game, "+set", std::string(cl::kBaseGame), base.game};
  if (!base.game.empty()) w.insert(w.end(), {"+set", cl::basedir_setting(base.game), a.basedir});
  return w;
}

// The game's words after the program the CLI put first (the words hold the window's path in
// `w[0]`, so they are appended, never assigned).
void add_game_words(const gc::Ctx& ctx, std::vector<std::string>& w) {
  for (std::string& word : game_words(ctx)) w.push_back(std::move(word));
}

// Every player setting the libraries without a window register, as the window registers them
// (client/main.cpp): the console's (its look, the player's name), the controls, the user info, the
// co-op options, the HUD, the held weapons, the menus (the browser's sb_ settings among them) and
// the screenshots. The window's own (the picture, the window, the pacing) come from its catalog.
struct Registered {
  cl::ControlSettings controls;
  cl::UserInfo user_info;
  cl::CoopMode coop;
  shooters_edge::hud::Hud hud = shooters_edge::hud::make_hud();
  shooters_edge::view::ViewSettings view;
  shooters_edge::menu::GameMenu menu;
  ge::capture::ScreenshotSettings shots;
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
  cl::add_game_cvars(con, *values, shooters_edge::profiles::game_or_quake(base_game(ctx).game), {});
  con.keep(values);
}

// The rulesets the game `--fs_basegame` names plays under: Quake II's, else QuakeWorld's.
std::span<const ge::console::Ruleset> rulesets_of(const gc::Ctx& ctx) {
  return profiles::rulesets_of(profiles::game_or_quake(base_game(ctx).game));
}

// `path`'s rows beyond the engine's: the folders the window writes for the game played
// (client/game_folder.hpp § Where the player's files go), each game's apart.
void add_places(const gc::Ctx& ctx, const cl::Args& a, gc::Places& out) {
  const cl::BaseGame base = base_game(ctx);
  const auto* content = ge::classic::content::find_profile(base.game);
  out.game = content != nullptr ? std::string(content->what) : "Shooter's Edge";
  const fs::path game = fs::path(a.basedir) / a.game;
  const fs::path own = base.own_files(a.profile, a.basedir, a.game);
  const std::string prefs = gc::prefs_dir("gameengine2", "shooters_edge");
  std::vector<std::string> demo_endings;
  for (std::string_view e : profiles::game_or_quake(a.profile).demo_extensions)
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
  add("data", data_folder(ctx), "the data folder: every game's copy, settings and files");
  if (!prefs.empty()) {
    add("home", prefs, "the game's per-user folder, which holds the data folder");
    add("accounts", fs::path(prefs) / "accounts", "the accounts of servers hosted in the window");
  }
}

bool locate(const gc::Ctx& ctx, gc::Places& out, std::string& error) {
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
  out.settings = cl::settings_dir(a.basedir, a.game).string();
  out.series = series_file(ctx).string();
  add_places(ctx, a, out);
  if (const net::NetModule* home = net::home_net_module();
      home != nullptr && home->asks.install_masters != nullptr)
    out.masters = home->asks.install_masters(a.basedir);
  return true;
}

void join_words(const gc::Ctx& ctx, const std::string& address, std::vector<std::string>& w) {
  add_game_words(ctx, w);
  // A listed game joined through its rendezvous (`--reach`, cl_reach's "<reach>@<address>").
  if (ctx.has("rendezvous")) w.insert(w.end(), {"+set", "sb_rendezvous", ctx.flag("rendezvous")});
  if (ctx.has("reach")) w.insert(w.end(), {"+set", "cl_reach", ctx.flag("reach") + "@" + address});
  w.insert(w.end(), {"+connect", address});
}

// A hub's Spectate link: the window joins as a spectator (the `spectator` setting it sends).
void spectate_words(const gc::Ctx& ctx, const std::string& address, std::vector<std::string>& w) {
  add_game_words(ctx, w);
  w.insert(w.end(), {"+set", "spectator", "1", "+connect", address});
}

// A hub's Watch link ("Open in the game"): the window plays the TV node's live broadcast
// (client/tv_live.hpp); a node carries one stream, so `stream` names nothing more.
void tv_words(const gc::Ctx& ctx, const std::string& node, uint32_t /*stream*/,
              std::vector<std::string>& w) {
  add_game_words(ctx, w);
  w.insert(w.end(), {"-tv", node});
}

// A hub's Play link: the replay file (version 2) the CLI fetched, unpacked beside it into the
// recording the demo player reads (client/demo_v2.hpp), then played.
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
  if (ask.bots >= 0) w.insert(w.end(), {"+sv_bots", std::to_string(ask.bots)});
  if (ask.open_port) w.insert(w.end(), {"+sv_open_port", "1"});
  if (!ask.gateway.empty()) w.insert(w.end(), {"+sv_gateway", ask.gateway});
  if (!ask.rendezvous.empty())
    w.insert(w.end(), {"+sv_rendezvous", ask.rendezvous, "+sv_visibility", "listed"});
  const std::string map =
      ask.map.empty() ? std::string(ge::classic::content::q1_profile().start_map) : ask.map;
  w.insert(w.end(), {"+map", map});
}

// The recordings in the game folder, its demos/ folder and the player's own folder
// (client/installs.hpp's `own_files`: the install's with fs_artifacts_basedir 1), by name.
std::vector<fs::path> demo_files(const gc::Ctx& ctx, const cl::Args& a) {
  std::vector<fs::path> out;
  const fs::path game = fs::path(a.basedir) / a.game;
  std::vector<fs::path> dirs = {game, game / "demos"};
  if (const fs::path own = base_game(ctx).own_files(a.profile, a.basedir, a.game); own != game)
    dirs.push_back(own);
  for (const fs::path& dir : dirs) {
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
      const std::string ext = e.path().extension().string();
      for (std::string_view known : profiles::kQ1Demos)
        if (ext == known) out.push_back(e.path());
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

// `import <source>`: a game, its mission packs, or the packs alone taken into the data folder
// (shooters_edge/classic/content/import.hpp), as the window takes them in.
int cmd_import(gc::Ctx& ctx) {
  if (ctx.words.size() > 1)
    return gc::refuse(ctx, 2, "import takes one folder, disc image or release archive",
                      "secli import <folder, .iso, .cue, .mdf, .zip or .7z>");
  const auto data = ctx.flags.find("data");
  const std::string root = data != ctx.flags.end() ? data->second : data_folder(ctx);
  if (ctx.words.empty()) {  // the packs on this machine not yet taken in, as the window offers
    const auto from = ctx.flags.find("from");
    const std::vector<std::string> roots = from != ctx.flags.end()
                                               ? std::vector<std::string>{from->second}
                                               : ge::classic::content::store_folders();
    std::vector<std::string> rows;
    std::string text;
    for (const ge::classic::content::Offer& o : ge::classic::content::find_offers(roots, root)) {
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
  if (!ge::classic::content::import_game(ctx.words[0], root, &r, &why))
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

int cmd_demos(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  const cl::Args a = folders(ctx);
  std::vector<std::string> rows;
  std::string text;
  for (const fs::path& f : demo_files(ctx, a)) {
    std::error_code ec;
    const auto bytes = fs::file_size(f, ec);
    rows.push_back(json_obj({{"name", json_str(f.stem().string())},
                             {"file", json_str(f.string())},
                             {"bytes", json_num(static_cast<long long>(bytes))}}));
    text += f.stem().string() + "  " + std::to_string(bytes / 1024) + " KiB  " + f.string() + "\n";
  }
  return gc::answer(ctx, json_obj({{"demos", json_arr(rows)}}), text,
                    std::to_string(rows.size()) + " recordings in " + a.basedir + "/" + a.game,
                    rows.empty() ? "record one in the game's console: record <name>"
                                 : "secli demos play <name> watches one");
}

int cmd_demos_play(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos play takes one recording's name", "secli demos (lists them)");
  if (!gc::need_places(ctx)) return 1;
  const cl::Args a = folders(ctx);
  fs::path file;
  for (const fs::path& f : demo_files(ctx, a))
    if (f.stem() == ctx.words[0] || f.filename() == ctx.words[0]) file = f;
  if (file.empty())
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  std::vector<std::string> argv = {ge::server::program_path(ctx.flag("bin", ctx.self_dir), "se")};
  for (std::string& word : game_words(ctx)) argv.push_back(std::move(word));
  argv.insert(argv.end(), {"-playdemo", file.string()});
  if (!fs::exists(argv[0]))
    return gc::refuse(ctx, 1, argv[0] + " is not there",
                      "build it, or pass --bin=<the folder holding se>");
  const std::string log = (fs::path(ctx.places.logs) / "demo.log").string();
  std::error_code ec;
  fs::create_directories(ctx.places.logs, ec);
  long pid = 0;
  std::string error;
  if (!ge::server::spawn_detached(argv, "", log, pid, error))
    return gc::refuse(ctx, 1, error, "read " + log);
  return gc::answer(ctx, json_obj({{"file", json_str(file.string())}, {"pid", json_num(pid)}}),
                    "playing " + file.string(), "", "secli logs demo says what it did");
}

// The recording a name or a file names: one of `demos`' list, else a path.
fs::path find_demo_file(const gc::Ctx& ctx, const std::string& word) {
  for (const fs::path& f : demo_files(ctx, folders(ctx)))
    if (f.stem() == word || f.filename() == word) return f;
  std::error_code ec;
  return fs::is_regular_file(word, ec) ? fs::path(word) : fs::path();
}

bool read_bytes(const fs::path& f, std::vector<uint8_t>& out) {
  std::ifstream in(f, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

bool write_bytes(const fs::path& f, std::span<const uint8_t> bytes) {
  std::ofstream o(f, std::ios::binary);
  o.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  return static_cast<bool>(o);
}

std::string kib(size_t bytes) { return std::to_string((bytes + 512) / 1024) + " KiB"; }

// `map pack`: the folders as the window finds them (cli/map_pack.hpp).
int cmd_map_pack(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  const cl::Args a = folders(ctx);
  const cl::BaseGame base = base_game(ctx);
  const ge::classic::content::Profile* content = ge::classic::content::find_profile(base.game);
  return run_map_pack(ctx, a.basedir, a.game,
                      content != nullptr ? *content : ge::classic::content::q1_profile());
}

// `demos pack <name>`: the recording (unpacked first if it is packed) as a replay file version 2
// beside it, `<name>.ged`, read back to check it gives the same bytes.
int cmd_demos_pack(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos pack takes one recording's name or file",
                      "secli demos (lists them)");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  if (file.empty())
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  std::vector<uint8_t> bytes;
  if (!read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "cannot read " + file.string(), "check the file's permissions");
  const size_t on_disk = bytes.size();
  if (ge::vfs::wrapping_of(bytes) != ge::vfs::Wrapping::none) {
    ge::vfs::Unpacked u;
    std::string error;
    if (!ge::vfs::unpack_one(std::move(bytes), u, error))
      return gc::refuse(ctx, 1, file.string() + " does not unpack: " + error,
                        "secli demos (pick another)");
    bytes = std::move(u.bytes);
  }
  if (ge::replay::is_stream(bytes))
    return gc::refuse(ctx, 1, file.string() + " is already a replay file",
                      "secli demos unpack " + ctx.words[0]);
  const fs::path out = fs::path(file).replace_extension(".ged");
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, then pack again");
  std::vector<uint8_t> packed, back;
  std::string error;
  client::DemoPackReport rep;
  if (!client::pack_demo(bytes, packed, error, {}, &rep))
    return gc::refuse(ctx, 1, "the recording does not pack: " + error, "report it with the file");
  if (!client::unpack_demo(packed, back, error) || back != bytes)
    return gc::refuse(ctx, 1, "the packed file does not give back the recording's bytes",
                      "report it with the file; nothing was written");
  // A multiview recording also carries its radar, so a hub can draw the match as a map.
  bool radar = false;
  if (rep.format == "multiview") {
    std::vector<uint8_t> with;
    if (client::add_radar(bytes, packed, with, error)) {
      packed = std::move(with);
      radar = true;
    }
  }
  if (!write_bytes(out, packed))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  const double share =
      on_disk > 0 ? static_cast<double>(packed.size()) / static_cast<double>(on_disk) : 0;
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(out.string())},
                {"from", json_str(file.string())},
                {"format", json_str(rep.format)},
                {"plain_bytes", json_num(static_cast<long long>(bytes.size()))},
                {"from_bytes", json_num(static_cast<long long>(on_disk))},
                {"bytes", json_num(static_cast<long long>(packed.size()))},
                {"blocks", json_num(static_cast<long long>(rep.blocks))},
                {"keyframes", json_num(static_cast<long long>(rep.keyframes))},
                {"radar", ge::core::json_bool(radar)}}),
      out.string() + "  " + kib(packed.size()) + " (" + file.filename().string() + " " +
          kib(on_disk) + ", plain " + kib(bytes.size()) + ")\n",
      "packed " + std::to_string(std::lround(share * 100)) + "% of " + file.filename().string(),
      "secli demos play " + out.filename().string());
}

// A conversion one of the game modules has for `file` into `out` (by `out`'s extension), done
// and answered: the exit code, or -1 when no module has the pair.
int module_convert(gc::Ctx& ctx, const fs::path& file, const fs::path& out) {
  std::string ext = out.extension().string();
  if (!ext.empty()) ext.erase(0, 1);
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  std::vector<uint8_t> bytes;
  bool read = false;
  for (const net::NetModule* m : net::net_modules()) {
    if (m->demo_convert == nullptr || (ext != "ged" && ext != m->record_ext)) continue;
    if (!read && !read_bytes(file, bytes))
      return gc::refuse(ctx, 1, "cannot read " + file.string(), "check the file's permissions");
    read = true;
    int pov = -1;
    if (ctx.has("pov")) pov = std::atoi(ctx.flag("pov").c_str());
    std::vector<uint8_t> converted;
    std::string said, error;
    const int done = m->demo_convert(bytes, ext, pov, converted, said, error);
    if (done == 0) continue;
    if (done < 0)
      return gc::refuse(ctx, 1, file.filename().string() + " does not convert: " + error,
                        "secli demos convert <a ." + std::string(m->record_ext) +
                            "> <name>.ged   or   <a .ged> <name>." + m->record_ext +
                            " --pov=<player>");
    if (fs::exists(out))
      return gc::refuse(ctx, 1, out.string() + " is already there",
                        "delete or rename it, then convert again");
    if (!write_bytes(out, converted))
      return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
    return gc::answer(ctx,
                      json_obj({{"file", json_str(out.string())},
                                {"from", json_str(file.string())},
                                {"game", json_str(m->name)},
                                {"bytes", json_num(static_cast<long long>(converted.size()))},
                                {"said", json_str(said)}}),
                      out.string() + "  " + kib(converted.size()) + "\n  " + said + "\n",
                      std::string("converted (") + m->name + ")",
                      "secli demos play " + out.filename().string());
  }
  return -1;
}

// `demos timeline <name>`: one player's recording as the marks several views of a match are
// lined up by (client/demo_timeline.hpp): a level a row, with its server clock marks, its
// printed lines' keys and each player's path. `--json` gives every mark.
int cmd_demos_timeline(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos timeline takes one player's recording",
                      "secli demos timeline final.dem --json");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  if (file.empty() || !read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  std::vector<client::ViewMarks> lines;
  std::string error;
  if (!client::demo_timelines(std::move(bytes), lines, error))
    return gc::refuse(ctx, 1, file.filename().string() + " gives no timeline: " + error,
                      "secli demos timeline <a .dem or a .qwd of one player's view>");
  const auto num = [](int64_t v) { return json_num(static_cast<long long>(v)); };
  std::vector<std::string> rows;
  std::string text;
  for (const client::ViewMarks& l : lines) {
    std::vector<std::string> clock, events, paths;
    for (const client::TimelineClock& c : l.clock)
      clock.push_back(json_arr({num(c.local_ms), num(c.server_ms)}));
    for (const client::TimelineEvent& e : l.events)
      events.push_back(json_arr({num(e.local_ms), json_str(std::to_string(e.key))}));
    size_t points = 0;
    for (const client::TimelinePath& path : l.paths) {
      std::vector<std::string> at;
      at.reserve(path.points.size());
      for (const client::TimelinePoint& pt : path.points)
        at.push_back(json_arr({num(pt.local_ms), num(std::lround(pt.x * 8)),
                               num(std::lround(pt.y * 8)), num(std::lround(pt.z * 8))}));
      points += path.points.size();
      paths.push_back(json_obj({{"player", json_num(path.player)}, {"points", json_arr(at)}}));
    }
    rows.push_back(json_obj({{"map", json_str(l.map)},
                             {"format", json_str(client::format_words(l.format))},
                             {"player", json_num(l.player)},
                             {"start_ms", num(l.start_ms)},
                             {"end_ms", num(l.end_ms)},
                             {"step_eighths", num(std::lround(l.step * 8))},
                             {"clock", json_arr(clock)},
                             {"events", json_arr(events)},
                             {"paths", json_arr(paths)}}));
    text += l.map + "  player " + std::to_string(l.player) + "  " +
            std::to_string(l.end_ms / 1000) + " s  " + std::to_string(l.clock.size()) +
            " clock marks, " + std::to_string(l.events.size()) + " events, " +
            std::to_string(l.paths.size()) + " players' paths (" + std::to_string(points) +
            " points)\n";
  }
  return gc::answer(ctx, json_obj({{"levels", json_arr(rows)}}), text,
                    std::to_string(rows.size()) + (rows.size() == 1 ? " level" : " levels") +
                        " of " + file.filename().string(),
                    "secli demos timeline " + ctx.words[0] + " --json gives every mark");
}

// `demos convert <name> <file>`: the recording converted to the format `<file>`'s name asks for
// (client/demo_convert.hpp), written there (beside the recording when it names no folder); a
// packed name (`.mvdz`) is packed as the recorders pack. What the target could not hold is listed.
int cmd_demos_convert(gc::Ctx& ctx) {
  if (ctx.words.size() != 2)
    return gc::refuse(ctx, 2, "demos convert takes a recording and the file to write",
                      "secli demos convert demo1.dem demo1.mvd");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  if (file.empty())
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  fs::path out = ctx.words[1];
  if (!out.has_parent_path()) out = file.parent_path() / out;
  // A game module's own pair first (its recording into a server's replay file, or one player's
  // eye of a replay file as its recording: NetModule::demo_convert).
  if (const int done = module_convert(ctx, file, out); done >= 0) return done;
  client::DemoFormat to{};
  if (!client::format_of_name(out.string(), to))
    return gc::refuse(ctx, 2, out.filename().string() + " names no recording format",
                      "end the name in .dem, " +
                          client::plain_extension(client::DemoFormat::client) +
                          ", .mvd or .dm2 (a z after it packs it)");
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, then convert again");
  std::vector<uint8_t> bytes;
  if (!read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "cannot read " + file.string(), "check the file's permissions");
  std::vector<uint8_t> converted;
  client::ConvertNotes notes;
  std::string error;
  if (!client::convert_demo(std::move(bytes), to, {}, converted, notes, error))
    return gc::refuse(ctx, 1, file.filename().string() + " does not convert: " + error,
                      "secli demos convert <a .dem> <name>.mvd");
  const std::string ext = out.extension().string();
  const bool packed = ext.size() == 5 && (ext.back() == 'z' || ext.back() == 'Z');
  if (packed) converted = ge::vfs::zstd_pack(converted);
  if (!write_bytes(out, converted))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  std::vector<std::string> dropped, rewritten;
  std::string text = out.string() + "  " + kib(converted.size()) + ", " +
                     std::to_string(notes.frames) + " frames\n";
  for (const auto& [what, n] : notes.dropped) {
    dropped.push_back(
        json_obj({{"what", json_str(what)}, {"count", json_num(static_cast<long long>(n))}}));
    text += "  dropped " + std::to_string(n) + "x " + what + "\n";
  }
  for (const auto& [what, n] : notes.rewritten) {
    rewritten.push_back(
        json_obj({{"what", json_str(what)}, {"count", json_num(static_cast<long long>(n))}}));
    text += "  rewritten " + std::to_string(n) + "x " + what + "\n";
  }
  return gc::answer(ctx,
                    json_obj({{"file", json_str(out.string())},
                              {"from", json_str(file.string())},
                              {"format", json_str(client::format_words(to))},
                              {"bytes", json_num(static_cast<long long>(converted.size()))},
                              {"frames", json_num(static_cast<long long>(notes.frames))},
                              {"dropped", json_arr(dropped)},
                              {"rewritten", json_arr(rewritten)}}),
                    text, "converted to a " + client::format_words(to),
                    "secli demos play " + out.filename().string());
}

// `demos unpack <name>`: a replay file version 2 back to the recording's own bytes beside it.
int cmd_demos_unpack(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos unpack takes one replay file's name or file",
                      "secli demos (lists them)");
  if (!gc::need_places(ctx)) return 1;
  fs::path file = find_demo_file(ctx, ctx.words[0] + ".ged");
  if (file.empty()) file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  if (file.empty() || !read_bytes(file, bytes) || !ge::replay::is_stream(bytes))
    return gc::refuse(ctx, 1, "no replay file is called '" + ctx.words[0] + "'", "secli demos");
  std::vector<uint8_t> plain;
  std::string cut;
  if (!client::unpack_demo(bytes, plain, cut))
    return gc::refuse(ctx, 1, file.string() + " does not open: " + cut, "pack the recording again");
  const char* ext = client::is_multiview(plain) ? ".mvd" : ".dem";
  const fs::path out = fs::path(file).replace_extension(ext);
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, then unpack again");
  if (!write_bytes(out, plain))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(out.string())},
                {"bytes", json_num(static_cast<long long>(plain.size()))},
                {"cut", json_str(cut)}}),
      out.string() + "  " + kib(plain.size()) + "\n",
      cut.empty() ? "unpacked " + file.filename().string() : "unpacked what was whole: " + cut,
      "secli demos play " + out.filename().string());
}

// A recording's bytes as a replay file or a series: kept as they are when they are one, else
// unpacked when packed and packed as a replay file (`demos pack`'s way, checked to come back).
bool as_series_part(const fs::path& file, std::vector<uint8_t>& bytes, std::string& error) {
  if (!read_bytes(file, bytes)) {
    error = "cannot read " + file.string();
    return false;
  }
  if (ge::replay::is_stream(bytes) || ge::replay::is_series(bytes)) return true;
  if (ge::vfs::wrapping_of(bytes) != ge::vfs::Wrapping::none) {
    ge::vfs::Unpacked u;
    if (!ge::vfs::unpack_one(std::move(bytes), u, error)) {
      error = file.string() + " does not unpack: " + error;
      return false;
    }
    bytes = std::move(u.bytes);
    if (ge::replay::is_stream(bytes) || ge::replay::is_series(bytes)) return true;
  }
  std::vector<uint8_t> packed, back;
  if (!client::pack_demo(bytes, packed, error) || !client::unpack_demo(packed, back, error) ||
      back != bytes) {
    error = file.string() + " does not pack as a replay file: " + error;
    return false;
  }
  bytes = std::move(packed);
  return true;
}

// The name an entry of a recording keeps: its file's name less every extension.
std::string entry_name(const fs::path& file) {
  std::string n = file.filename().string();
  if (const size_t dot = n.find('.'); dot != std::string::npos && dot > 0) n.resize(dot);
  return n;
}

// `demos split <series> [<n>...]`: a demo series' recordings written beside it as replay files,
// `<series>-<n>-<entry>.ged`, each the very bytes merged into it (only entries `n`, from 1, when
// named).
int cmd_demos_split(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "demos split takes a demo series (.geds) and, if you like, entries",
                      "secli demos split final.geds   or   secli demos split final.geds 2 3");
  if (!gc::need_places(ctx)) return 1;
  fs::path file = find_demo_file(ctx, ctx.words[0] + ".geds");
  if (file.empty()) file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  if (file.empty() || !read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "no demo series is called '" + ctx.words[0] + "'", "secli demos");
  ge::replay::SeriesView v;
  std::string error;
  if (!ge::replay::read_series(bytes, v, error))
    return gc::refuse(ctx, 1, file.string() + ": " + error,
                      "secli demos merge <series> <recordings...> makes one");
  std::vector<size_t> pick;
  for (size_t i = 1; i < ctx.words.size(); i++) {
    char* end = nullptr;
    const long n = std::strtol(ctx.words[i].c_str(), &end, 10);
    if (end == ctx.words[i].c_str() || *end != 0 || n < 1 ||
        static_cast<size_t>(n) > v.entries.size())
      return gc::refuse(ctx, 2,
                        "'" + ctx.words[i] + "' is not an entry: the series holds 1 to " +
                            std::to_string(v.entries.size()),
                        "secli demos split " + ctx.words[0]);
    pick.push_back(static_cast<size_t>(n - 1));
  }
  if (pick.empty())
    for (size_t i = 0; i < v.entries.size(); i++) pick.push_back(i);
  const std::string stem = entry_name(file);
  std::vector<std::string> rows;
  std::string text;
  for (const size_t i : pick) {
    const ge::replay::SeriesEntry& e = v.entries[i];
    const std::string n = (i < 9 ? "0" : "") + std::to_string(i + 1);
    std::string leaf = stem;
    leaf.append("-").append(n).append("-").append(e.name).append(".ged");
    const fs::path out = file.parent_path() / leaf;
    if (fs::exists(out))
      return gc::refuse(ctx, 1, out.string() + " is already there",
                        "delete or rename it, then split again");
    if (!write_bytes(out, e.bytes))
      return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
    rows.push_back(json_obj({{"entry", json_num(static_cast<long long>(i) + 1)},
                             {"name", json_str(e.name)},
                             {"map", json_str(ge::replay::meta_get(e.meta, "map"))},
                             {"file", json_str(out.string())},
                             {"bytes", json_num(static_cast<long long>(e.bytes.size()))}}));
    text += out.string() + "  " + kib(e.bytes.size()) + "\n";
  }
  return gc::answer(ctx, json_obj({{"files", json_arr(rows)}, {"cut", json_str(v.cut)}}), text,
                    std::to_string(rows.size()) + " of " + std::to_string(v.entries.size()) +
                        " recordings split out of " + file.filename().string() +
                        (v.cut.empty() ? std::string() : "; the rest was not whole: " + v.cut),
                    "secli demos play <file> watches one");
}

// `demos export <name>`: every single-view recording a replay file (.ged), a demo series (.geds)
// or a plain multiview recording holds, in the game's own format: one a player a level, or one
// player's with `--pov` (a slot or a name), in another of the game's formats with `--as`. The
// same export as `replay export` (the engine's, over cli/demo_formats.hpp); a plain multiview
// recording is packed as a replay file first. Written beside the file.
int cmd_demos_export(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "demos export takes a replay file (.ged) or a demo series (.geds)",
                      "secli demos export final.ged   or   secli demos export final.ged --pov=2");
  if (!gc::need_places(ctx)) return 1;
  const fs::path file = find_demo_file(ctx, ctx.words[0]);
  std::vector<uint8_t> bytes;
  if (file.empty() || !read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[0] + "'", "secli demos");
  ge::replay::ExportAsk ask;
  ask.stem = entry_name(file);
  ask.player = ctx.flag("pov");
  ask.extension = ctx.flag("as");
  const std::vector<ge::replay::DemoFormat> formats = se_demo_formats();
  ge::replay::ExportResult made;
  std::string error;
  if (!ge::replay::export_demos(bytes, ask, formats, made, error)) {
    // Not a replay file or a series: a plain multiview recording is one once packed.
    std::vector<uint8_t> packed;
    std::string why;
    if (!client::pack_demo(bytes, packed, why) ||
        !ge::replay::export_demos(packed, ask, formats, made, why))
      return gc::refuse(ctx, 1, file.filename().string() + " does not export: " + error,
                        "secli demos export <a server's .ged or .geds, an .mvd or an .mvd2> "
                        "[--pov=<player>] [--as=<format>]");
  }
  std::vector<std::string> rows;
  std::string text;
  for (const ge::replay::ExportFile& f : made.files) {
    const fs::path out = file.parent_path() / f.name;
    if (fs::exists(out))
      return gc::refuse(ctx, 1, out.string() + " is already there",
                        "delete or rename it, then export again");
    if (!write_bytes(out, f.bytes))
      return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
    rows.push_back(json_obj({{"file", json_str(out.string())},
                             {"entry", json_str(f.entry)},
                             {"map", json_str(f.map)},
                             {"level", json_num(f.level + 1)},
                             {"player", json_num(f.player.id)},
                             {"name", json_str(f.player.name)},
                             {"bytes", json_num(static_cast<long long>(f.bytes.size()))}}));
    text += out.string() + "  " + kib(f.bytes.size()) + "  " + f.map + ", player " +
            std::to_string(f.player.id) + "\n";
  }
  std::vector<std::string> skipped;
  skipped.reserve(made.skipped.size());
  for (const std::string& line : made.skipped) skipped.push_back(json_str(line));
  return gc::answer(
      ctx, json_obj({{"files", json_arr(rows)}, {"skipped", json_arr(skipped)}}), text,
      std::to_string(rows.size()) + (rows.size() == 1 ? " recording" : " recordings") + " out of " +
          file.filename().string(),
      "secli demos play <file> watches one");
}

// `demos merge <series> <recording>...`: the recordings, replay files and series in order as one
// demo series (`<series>.geds`); a classic recording is packed as a replay file first.
int cmd_demos_merge(gc::Ctx& ctx) {
  if (ctx.words.size() < 2)
    return gc::refuse(ctx, 2, "demos merge takes the series to write and the recordings in order",
                      "secli demos merge clanfight dm2.ged dm3.ged e1m2.mvd");
  if (!gc::need_places(ctx)) return 1;
  fs::path out = ctx.words[0];
  if (out.extension() != ".geds") out += ".geds";
  if (!out.has_parent_path()) {
    const cl::Args a = folders(ctx);
    out = fs::path(a.basedir) / a.game / "demos" / out;
  }
  if (fs::exists(out))
    return gc::refuse(ctx, 1, out.string() + " is already there",
                      "delete or rename it, or merge into another name");
  std::vector<std::vector<uint8_t>> held(ctx.words.size() - 1);
  std::vector<ge::replay::SeriesPart> parts;
  for (size_t i = 1; i < ctx.words.size(); i++) {
    const fs::path file = find_demo_file(ctx, ctx.words[i]);
    if (file.empty())
      return gc::refuse(ctx, 1, "no recording is called '" + ctx.words[i] + "'", "secli demos");
    std::string error;
    if (!as_series_part(file, held[i - 1], error))
      return gc::refuse(ctx, 1, error, "leave it out, or report it with the file");
    parts.push_back({entry_name(file), held[i - 1]});
  }
  ge::replay::Meta meta;
  if (ctx.has("title")) meta.emplace_back(ge::replay::kSeriesTitle, ctx.flag("title"));
  std::vector<uint8_t> series;
  std::string error;
  if (!ge::replay::series_merge(parts, meta, series, error))
    return gc::refuse(ctx, 1, error, "split a damaged series first, then merge its files");
  ge::replay::SeriesView v;
  ge::replay::read_series(series, v, error);
  std::error_code ec;
  fs::create_directories(out.parent_path(), ec);
  if (!write_bytes(out, series))
    return gc::refuse(ctx, 1, "cannot write " + out.string(), "check the folder's permissions");
  std::vector<std::string> rows;
  std::string text = out.string() + "  " + kib(series.size()) + "\n";
  for (size_t i = 0; i < v.entries.size(); i++) {
    const ge::replay::SeriesEntry& e = v.entries[i];
    const std::string map = ge::replay::meta_get(e.meta, "map");
    rows.push_back(json_obj({{"entry", json_num(static_cast<long long>(i) + 1)},
                             {"name", json_str(e.name)},
                             {"map", json_str(map)},
                             {"bytes", json_num(static_cast<long long>(e.bytes.size()))}}));
    text += "  " + std::to_string(i + 1) + ". " + e.name + (map.empty() ? "" : "  " + map) + "  " +
            kib(e.bytes.size()) + "\n";
  }
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(out.string())},
                {"bytes", json_num(static_cast<long long>(series.size()))},
                {"entries", json_arr(rows)}}),
      text, std::to_string(v.entries.size()) + " recordings merged into " + out.filename().string(),
      "secli demos play " + out.filename().string());
}

gc::Spec make() {
  gc::Spec s;
  s.game = "shooters_edge";
  s.title = "Shooter's Edge";
  s.cli = "secli";
  s.window = "se";
  s.server = "sesv";
  s.prefs_app = "shooters_edge";
  // The servers it lists, queries and runs commands on: the home game's (the first SE_GAMES names).
  if (const net::NetModule* home = net::home_net_module(); home != nullptr) {
    s.default_port = home->port;
    s.lan_first = home->asks.lan_first;
    s.lan_last = home->asks.lan_last;
    s.master_port = home->asks.master_port;
    if (home->asks.query != nullptr) s.query = home->asks.query();
    if (home->asks.routes != nullptr) s.routes = home->asks.routes();
    s.server_game = &home->server_game();
    s.rcon = home->asks.rcon;
    s.read_rcon = home->asks.read_rcon;
  }
  s.add_cvars = add_cvars;
  s.add_script = add_script;
  s.add_game_layer = add_game_layer;
  s.rulesets = rulesets_of;
  s.locate = locate;
  s.join_words = join_words;
  s.listen_words = listen_words;
  s.spectate_words = spectate_words;
  s.tv_words = tv_words;
  s.demo_words = demo_words;
#if SE_CLASSIC_ENHANCE
  s.commands = ge::classicenhance::cli::commands();  // classic enhance's group, when built
#endif
  for (const ge::gamecli::Command& c : ge::brush::cli::commands()) s.commands.push_back(c);
  s.command_flags = ge::brush::cli::command_flags();
  // The toolkit's qc and map rows, their tools run in this process, and its mod rows: the game
  // loads C++ mod packages.
  s.offers = ge::progs::cli::tools();
  for (const std::string& t : ge::brush::cli::tools()) s.offers.push_back(t);
  s.offers.emplace_back("mod");
  s.offers.emplace_back("demo-export");
  s.offers.emplace_back("demo-merge");
  s.demo_formats = se_demo_formats();
  s.view_readers = se_view_readers();
  s.tool = [](std::string_view program, std::string_view name,
              const std::vector<std::string>& args) {
    return name == "brush" ? ge::brush::cli::run_tool(program, name, args)
                           : ge::progs::cli::run_tool(program, name, args);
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
  s.commands.push_back({"demos", "", "the recordings in the game folder: name, size, file",
                        "demos --json", "shooters_edge", cmd_demos});
  s.commands.push_back({"demos play", "<name>", "watch a recording in the window",
                        "demos play final", "shooters_edge", cmd_demos_play});
  s.commands.push_back(
      {"demos pack", "<name>",
       "a recording packed as a replay file (.ged) beside it, checked to come back",
       "demos pack final", "shooters_edge", cmd_demos_pack});
  s.commands.push_back(
      {"demos convert", "<name> <file>",
       "a recording converted to the format the file's name asks for (--pov=<player>: "
       "whose eye of a server's replay file)",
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
  s.commands.push_back({"demos unpack", "<name>", "a replay file (.ged) back to the recording",
                        "demos unpack final.ged", "shooters_edge", cmd_demos_unpack});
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
       {{"pov", "<player>", "whose eye of a server's replay file (default: the first in it)"}}});
  for (const gc::Command& c : hotspots_commands()) s.commands.push_back(c);
  for (const gc::CommandFlags& f : hotspots_flags()) s.command_flags.push_back(f);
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
  s.flags = {{"fs_basegame", "q1|q2|q3",
              "the game: Quake, Quake II or Quake III Arena (default: the window's)"},
             {"fs_basedir_q1", "<dir>", "Quake's install (default: the window's)"},
             {"fs_basedir_q2", "<dir>", "Quake II's install (default: the window's)"},
             {"fs_basedir_q3", "<dir>", "Quake III Arena's install (default: the window's)"},
             {"fs_artifacts_basedir", "0|1",
              "1: the player's saves and recordings in the install (default: the window's)"},
             {"game", "<folder>", "the game folder over it (default: the multiplayer one)"}};
  s.game_words = {{"quake", "fs_basegame", "q1"},       {"q1", "fs_basegame", "q1"},
                  {"quakeworld", "fs_basegame", "q1"},  {"qw", "fs_basegame", "q1"},
                  {"quake2", "fs_basegame", "q2"},      {"q2", "fs_basegame", "q2"},
                  {"quake3", "fs_basegame", "q3"},      {"q3", "fs_basegame", "q3"},
                  {"shooters_edge", "fs_basegame", ""}, {"se", "fs_basegame", ""}};
  s.notes =
      "Shooter's Edge plays the player's own classic packs: `--fs_basedir_q1` and "
      "`--fs_basedir_q2` are their installs and `--fs_basegame` the game (the window's settings "
      "by default, so they are rarely needed), and `content` says which game "
      "and release the packs are. Servers speak the classic protocol, so `servers` lists this "
      "game's servers and the classic ones already on the internet alike; a classic server's "
      "address is usually `host:27500`. The player's name is the setting `name`, the colours "
      "`topcolor` and `bottomcolor`; `cl_speedjump 1` asks a server for the easy jump. "
      "`demos` lists recordings and `demos play <name>` watches one; `demos pack <name>` writes "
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
      "the older ones (a daily job's command; `sv_botnet` names the net a server's bots move "
      "with).";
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

const gc::Spec& spec() {
  static const gc::Spec s = make();
  return s;
}

}  // namespace shooters_edge::cli
