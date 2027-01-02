// SHOOTER'S EDGE'S WINDOW: the game played on one machine. The game folder's packs are the search
// path (files.hpp), the baseline mod is compiled from the sources built into the game and runs as
// a LISTEN SERVER in this process with the player as its client (listen.hpp), and each frame the
// window reads the keys and the raw mouse (controls.hpp), steps the server by the frames the wall
// time makes due, and draws the map from the player's eyes (engine/camera's first-person rig:
// the view height, the stairs smoothed, the landing's dip) with the game's effects (world_fx.hpp:
// rocket trails, explosions and their light, the screen's blend), the weapon in hand (held.hpp:
// switched, kicked and flashing as the mod fires it), the HUD (hud/layout.hpp) and the console.
//
//   se [-game <dir>] [-progs <file>] [-models <dir>] [-config f] [+set fs_basegame q1|q2]
//                 [-timedemo <demo>] [-playdemo <demo>] [-tv <node>] [--frames=N] [--size=WxH]
//                 [-hidden] (the window never shown: a run that draws and takes screenshots)
//                 [-demovideo <demo> <file> [--from=m:ss --to=m:ss | --highlight=N] ...]
//                 [-logfile <file>] [+<command> ...]
//
// `fs_basegame` names the game played and `fs_basedir_<id>` its install
// (client/content/installs.hpp), else the window asks for it (client/content/install_ask.hpp);
// `-game` a mod's folder over it. SELECT GAME, `import <folder>` or the settings load another in
// place, enhanced in the background (client/content/game_folder.hpp). `-progs` runs a mod's progs
// in place of the baseline mod,
// `-models` names the held weapons' folder (by default the game's `content/models/view`). The other
// words are console lines run at start (a `+` before each after the first): `map dm6` loads that
// map; with none, the title (client/window/title.hpp) with the menu up, `start` (else the arena)
// loading behind it. Every map loads behind the window, a spinner up (client/content/map_load.hpp).
//
// THE KEYS are binds (controls.hpp: W A S D, SPACE jumps, the left button fires, SHIFT walks, 1..8
// and the wheel the weapons, F12 a screenshot; OPTIONS ▸ CUSTOMIZE CONTROLS); TAB held shows the
// scores (client/hud/scores.hpp; `scr_levelstats 0|1`); the mouse looks (taken on focus;
// `m_release` frees it); ESCAPE opens the main menu (menu/game_menu.hpp: drawn in the pack's
// own pictures when the packs carry them, the rows the game cannot do yet dimmed), and ESCAPE again
// goes back out of it; the key under ESCAPE drops the console, where `map <name>` changes the map,
// `sv <line>` is a line for the server's console (`sv timelimit 10`) and `save <name>` and `load
// <name>` keep and bring back a single-player game, in the player's own folder
// (client/content/installs.hpp's `own_files`) as the settings are in theirs
// (client/window/settings.hpp). Quake II's unit movie and the game's last picture play over the
// window (cinematic.hpp). THE LOBBY: its own screen over the title's night until F4 joins the
// warmup (lobby_console). THE BENCHMARK: `timedemo <demo>` (`-timedemo`, which quits when done)
// plays a recorded game one demo frame a drawn frame, most drawn offscreen, and prints the frame
// rates and the GPU's dearest passes (client/demos/timedemo.hpp). `playdemo <demo>` plays one at
// its own pace (`demo_speed`, `demo_track <slot>` for a multiview's view; every format, `.gz` and
// the voice formats too), watched like a video (client/demos/demo_playback.hpp); `-demovideo <demo>
// <file>` makes one a video or a GIF with no window and quits (client/demos/demo_video.hpp,
// client/demos/video_cfg.hpp).
// ge:summary Shooter's Edge's window: the listen server, the keys and mouse, the world and the HUD
// ge:keywords app main window listen-server basedir game-folder plus-commands map console relative-
// ge:keywords mouse mouse-look hud first-person effects vid_classic quit shooters-edge benchmark
// ge:keywords title timedemo demo vsync-off fps playdemo demo_track demo_speed demovideo main-menu
// ge:keywords escape vid_fullscreen offscreen vid_display vid_displays lobby scores-key cinematic
// ge:keywords scoreboard scr_levelstats settings config-cfg topcolor bottomcolor gamma binds f12
// ge:skill platform input camera render ui shooter
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/faders.hpp"
#include "capture/build_info.hpp"
#include "capture/screenshot.hpp"
#include "console/cfg.hpp"
#include "console/clock_macros.hpp"
#include "console/commands_file.hpp"
#include "console/lex.hpp"
#include "console/view.hpp"
#include "core/output.hpp"
#include "gpu/device.hpp"
#include "gpu/frame_gate.hpp"
#include "gpu/surface.hpp"
#include "gpu/target.hpp"
#include "gpu/vendor_latency.hpp"
#include "hud/spinner.hpp"
#include "input/names.hpp"
#include "input/state.hpp"
#include "net/voice_codec.hpp"
#include "platform/audio.hpp"
#include "platform/devices.hpp"
#include "platform/menu_keys.hpp"
#include "platform/pacing.hpp"
#include "platform/reveal.hpp"
#include "platform/window.hpp"
#include "play/session_flags.hpp"
#include "play/window_output.hpp"
#include "render/bakes.hpp"
#include "render/gpu_debug.hpp"
#include "shooters_edge/classic/game_configs.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/place_seen.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/chat/voices_heard.hpp"
#include "shooters_edge/client/content/cinematic.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/game_home_setup.hpp"
#include "shooters_edge/client/content/install_ask.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/content/kept_games.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/content/map_still.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/demos/demo_check.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/demos/demo_free_look.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_pictures.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/hud/corners.hpp"
#include "shooters_edge/client/hud/hud_overlays.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/hud/trouble_icons.hpp"
#include "shooters_edge/client/join/download_box.hpp"
#include "shooters_edge/client/join/join_greeting.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/client/listen/host_local.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/listen/listen_sound.hpp"
#include "shooters_edge/client/listen/lobby_console.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_pictures.hpp"
#include "shooters_edge/client/remix/remix_video.hpp"
#include "shooters_edge/client/sound/menu_sound.hpp"
#include "shooters_edge/client/sound/own_sounds.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/client/view/entity_debug.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/view/view_from.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/crash_note.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/game_start.hpp"
#include "shooters_edge/client/window/gpu_debug.hpp"
#include "shooters_edge/client/window/home_preset.hpp"
#include "shooters_edge/client/window/late_start.hpp"
#include "shooters_edge/client/window/main_internal.hpp"
#include "shooters_edge/client/window/manual.hpp"
#include "shooters_edge/client/window/save_shot.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/client/window/settings_report.hpp"
#include "shooters_edge/client/window/title.hpp"
#include "shooters_edge/client/window/window_cvars.hpp"
#include "shooters_edge/client/window/window_frame_gen.hpp"
#include "shooters_edge/client/world/render_words.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/hud/lobby_page.hpp"
#include "shooters_edge/livemap/watch.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/level_screens.hpp"
#include "shooters_edge/menu/lobby_screen.hpp"
#include "shooters_edge/net/game_browse.hpp"
#include "shooters_edge/net/game_commands.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/remote_rulesets.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/words.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "ui/console.hpp"
#include "ui/console_keys.hpp"
#include "ui/draw.hpp"

namespace {
namespace out = ge::core::output;
namespace cl = shooters_edge::client;
namespace main_window = shooters_edge::client::detail::main_window;
namespace se = shooters_edge::hud;
namespace sn = shooters_edge::net;
namespace slm = shooters_edge::livemap;
namespace sp = shooters_edge::profiles;
using shooters_edge::client::detail::main_window::asks_frame;
using shooters_edge::client::detail::main_window::AsksFrame;
using shooters_edge::client::detail::main_window::by_ref;
using shooters_edge::client::detail::main_window::FrameEnd;
using shooters_edge::client::detail::main_window::MainEarly;
using shooters_edge::client::detail::main_window::MainLate;
using shooters_edge::client::detail::main_window::MainRun;
using shooters_edge::client::detail::main_window::menu_frame;
using shooters_edge::client::detail::main_window::MenuFrame;
using shooters_edge::client::detail::main_window::own_frame;
using shooters_edge::client::detail::main_window::OwnFrame;
using shooters_edge::client::detail::main_window::watch_frame;
}  // namespace

int run_main(int argc, char** argv) {
  MainRun* stages = nullptr;  // the stages' state, from stage_run on; the calls below reach it
  cl::Args args;
  std::string log_error;
  // The flags every game takes (play/session_flags.hpp): -config and -logfile (every line), first.
  ge::play::SessionFlags session;
  if (std::string why; !ge::play::take_session_flags(argc, argv, session, why)) {
    ge::play::attach_window_output("", log_error);
    out::error("shooters_edge: the command line was refused: " + why +
               "; next: -config <file> and -logfile <file> each take a file");
    return 2;
  }
  if (std::string why; !cl::parse(argc, argv, args, why)) {
    ge::play::attach_window_output("", log_error);
    out::error("shooters_edge: the command line was refused: " + why + " Usage: " + cl::usage() +
               "; next: rerun with only those flags.");
    return 2;
  }
  if (args.help) return cl::print_help();  // the usage and every flag, nothing started
  if (!ge::play::apply_session_flags(session, nullptr, log_error))
    out::error("shooters_edge: the log file was not opened, the terminal only: " + log_error +
               "; next: name a file in a folder you can write");
  // The window's first state, owned here and read by the frame's stages (main_internal.hpp).
  MainEarly early;
  auto& console = early.console;
  auto& next_map = early.next_map;
  auto& quit = early.quit;
  auto& picture = early.picture;
  auto& listen = early.listen;
  auto& gpu_debug = early.gpu_debug;
  auto& win = early.win;
  auto& pacing = early.pacing;
  auto& bench_ask = early.bench_ask;
  auto& play_ask = early.play_ask;
  auto& bench = early.bench;
  auto& remote = early.remote;
  auto& playback = early.playback;
  auto& music = early.music;
  auto& synth = early.synth;
  auto& game_menu = early.game_menu;
  auto& con_look = early.con_look;
  auto& classic_art = early.classic_art;
  auto& game_start = early.game_start;
  auto& game_cvars = early.game_cvars;
  auto& files = early.files;
  auto& nquake = early.nquake;
  auto& remix_settings = early.remix_settings;
  auto& recorder = early.recorder;
  auto& error = early.error;
  auto& locs_fetched = early.locs_fetched;
  auto& con_view = early.con_view;
  console.set_sink([&con_view](std::string_view line) {
    con_view.add(ge::console::LineKind::output, line);
    if (!line.empty() && line.back() == '\n') line.remove_suffix(1);  // the print's own newline
    out::status("console: " + std::string(line));
  });
  main_window::add_view_settings(early);
  bool farewell_said = false;  // a match hosted here has told its players the game closes
  main_window::add_quit_commands(early, farewell_said);
  const auto to_server = [&remote](const std::string& w) { return sn::remote_lobby(remote, w); };
  main_window::add_client_commands(early, args.profile);
  auto& hud = early.hud;
  ge::hud::Feed classic_notices;  // never drawn: the classic HUD's notices are the console's
  const auto tell = [&](const std::string& line, double at, bool chat = false) {
    main_window::tell_line(early, classic_notices, line, at, chat);
  };
  hud.chat = &remote.ignore.chat.feed;  // the chat lines on screen (scr_chathud)
  se::add_cvars(console, hud);
  console.cvars().set_layer(cl::kLayerShell);   // the menus and the attract loop (menu_attract)
  game_menu.add_cvars(console, args.recipes);   // -recipes: a recipe's commands too
  console.cvars().set_layer(cl::kLayerEngine);  // the engine's again (screenshots, the console)
  // The HUD's pictures: a classic game's own once its packs are open (below), Shooter's Edge's
  // free set only for its own content (client/content/classic_pictures.hpp's hud_art_of).
  se::HudArt free_art = se::free_art();
  free_art.finish();
  // One notify area: the HUD's feed, or the console's own lines under the classic HUD (each frame,
  // client/window/main_frame.cpp); never both, or each line would show twice.
  con_view.set_host_notify(true);
  // The install (client/content/game_folder.hpp): fs_basegame's fs_basedir_<id>; multiplayer over
  // `id1`. Installs around the game (client/content/install_search.hpp): listed for `games`, one
  // game's build's.
  const std::string prefs = main_window::prefs_folder(args);
  early.demos.attach(console, game_menu, prefs);  // `demo_folders`, before the configs
  // The game CLI's account file (`account signin`): our client logs itself in by it on a server
  // whose master is the same (net/remote.hpp § Logging in).
  if (!prefs.empty())
    sn::remote_login_from(
        remote, (std::filesystem::path(prefs) / "cli" / "account.txt").string(), [] {
          return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                          std::chrono::system_clock::now().time_since_epoch())
                                          .count());
        });
  // Folders picked in earlier runs opened again (a sandboxed store build's rights: install_ask.hpp)
  const std::string folder_store = cl::picked_folders_store(prefs);
  if (std::string line = cl::restore_picked_folders(folder_store); !line.empty())
    console.print(line);
  // The data folders (client/content/data_folders.hpp), the series config in them, the program's
  // own over the player's (client/window/settings.hpp), and in it the game played and its install.
  cl::DataSwitch& data = early.data;
  std::vector<std::filesystem::path> series;
  cl::BaseGame base;
  std::vector<std::string> beside = cl::environment_folders();
  beside.insert(beside.begin(), cl::placed_folder(ge::platform::app_dir()));
  const auto installs = cl::installs_near(beside);  // `games`
  const std::string copy_first =                    // taken in (bar)
      main_window::start_folders(data, args, prefs, installs, series, base);
  remote.files_coming = !copy_first.empty();  // a `+connect` waits for the copy (remote.hpp)
  shooters_edge::net::set_shared_data(
      cl::shared_data_of(data.folders, args.basedir));  // the masters every program shares
  const cl::BaseGame chosen = cl::bind_base_game(console.cvars(), &base);  // set again below
  // The player's settings (client/window/settings.hpp), then the install's configs
  // (install_configs.hpp).
  const auto content_row = [&]() -> const ge::classic::content::Profile& {
    const ge::classic::content::Profile* c = ge::classic::content::find_profile(args.profile);
    return c != nullptr ? *c : ge::classic::content::q1_profile();
  };
  console.set_search_path(cl::config_dirs(args.basedir, args.game, content_row()));
  // A session's own config (`-config <file>`): read and saved there, the player's left alone.
  if (!session.config.empty()) console.set_config_file(session.config);
  // The player's saves, recordings and F12's screenshots (engine/capture/screenshot.hpp): under the
  // game folder, or its install (installs.hpp); made before the + lines for `+screenshot`.
  const std::string own_files = base.own_files(args.profile, args.basedir, args.game);
  ge::capture::ScreenshotSettings shot_settings;  // scr_format, scr_quality
  ge::capture::Screenshots shots(own_files + "/screenshots", "shooters_edge", &shot_settings);
  ge::capture::add_screenshot_cvars(console.cvars(), shot_settings);
  ge::capture::add_screenshot_command(console, shots, "<game folder>/screenshots/");
  // The map's picture for the menus (`levelshots/<map>`), asked by a game's own rules too (Quake
  // III Arena's server sends `clientLevelShot`: games/q3/client/q3_game_screen.cpp).
  // With no name, the picture is of the map being played (`$cl_mapname`,
  // client/chat/team_chat.cpp).
  console.add_command(
      "levelshot",
      "levelshot [map]: Saves the next frame as the picture in the menus of the map being played, "
      "or of the map named.",
      [&shots](ge::console::Console& c, const ge::console::Args& a) {
        std::string map = a.size() >= 2 ? a[1] : std::string();
        const auto& macros = c.macros();
        if (const auto at = macros.find("cl_mapname"); map.empty() && at != macros.end())
          map = at->second();
        std::string why;
        if (map.empty())
          c.print("No map is being played: name the one the picture is of (levelshot e1m1).");
        else if (!shots.request_levelshot(map, &why))
          c.print(why);
      });
  console.set_related("levelshot", "screenshot");
  ge::platform::add_reveal_command(console);  // the screenshots page's SHOW IN FINDER
  game_menu.set_screenshots(shots.dir());     // OPTIONS > SCREENSHOTS looks through them
  gpu_debug.shot.folder = [&shots] { return shots.dir(); };  // debugshot saves beside them
  shooters_edge::net::browse_for(game_menu.servers(), sp::game_or_home(args.profile).id);
  con_view.set_dump_folder(std::filesystem::path(shots.dir()).parent_path().string());  // condump
  const auto& started_game = sp::game_or_home(args.profile);
  cl::add_start_cvars(console, game_start, started_game);
  // The game modules' own screens (game_screen.hpp: Quake II's status bar from its rules' program).
  game_cvars.screens =
      cl::make_game_screens({.files = &files,
                             .binds = &console.binds().table(ge::console::BindMode::game),
                             .shared_2d = &game_cvars.screen_2d,
                             .rules_view = &game_cvars.rules_view,
                             .fx = &picture.q2fx,
                             .gamma = &picture.gamma,
                             .console = &console});
  auto& under_ear = early.under_ear;
  cl::add_under_cvars(console, under_ear);
  cl::GameBindings bindings = main_window::game_bindings(early);
  cl::add_game_cvars(console, game_cvars, started_game, bindings);
  remote.stuff_file =
      cl::settings_dir(args.basedir, args.game).parent_path() / "stufftext-whitelist.txt";
  cl::add_save_global_command(console, series);  // the player's own config, not this copy's
  cl::add_auto_save_setting(console, series);
  const auto saves = [&console, &series, &con_view, &early](const auto& save) {
    cl::let_go_keys(early.controls);  // a toggled zoom's view and mouse are not the player's own
    save(console, series.empty() ? std::filesystem::path() : series.back());
    con_view.save_history();  // the typed lines, beside the config
  };
  const auto save_settings = [&saves] { saves(cl::auto_save_settings); };  // unasked
  const std::function<void()> save_now = [&saves] {                        // cfg_save's
    saves([](auto& con, const auto& file) { cl::save_settings(con, file); });
  };
  const auto outside = [&](const std::function<void()>& run) {
    cl::without_game_cvars(console, game_cvars, started_game, bindings, run);
  };
  // A game's own config over the series' (classic/game_configs.hpp): cfg_save_game,
  // cfg_load_game, cfg_reset_game; when it goes away the series' settings are read again, by the
  // game loaded now.
  const auto series_now = [&]() -> cl::SeriesConfig {
    return {series,
            [&](const std::function<void()>& run) {
              cl::without_game_cvars(console, game_cvars, sp::game_or_home(args.profile), bindings,
                                     run);
            },
            {}};
  };
  const auto reload_global = [&] {
    cl::run_global_settings(console, args.basedir, args.game, series_now());
  };
  const ge::classic::GameConfigHost game_configs{
      .reload_global = [&reload_global](ge::console::Console&) { reload_global(); },
      .keeps = cl::game_setup_setting,
      .save = [&save_now](ge::console::Console&) { save_now(); }};
  ge::classic::add_game_config_commands(console, game_configs);
  cl::add_series_config_commands(console, series, save_now);
  cl::add_data_settings(console, data.folders, args.profile);
  cl::watch_saves(console, &data.saved);  // a data folder set takes hold with them
  // cfg_open, cfg_open_dir: the series' config the settings are saved to (a named one beside it),
  // then the game folder's own.
  ge::platform::add_config_open_commands(console, [&console, &series](std::string_view name) {
    std::vector<std::filesystem::path> at;
    if (!series.empty() && console.config_file().empty())
      at.push_back(name.empty() ? series.back()
                                : series.back().parent_path() / ge::console::cfg_file_name(name));
    for (std::filesystem::path& p : ge::platform::console_config_files(console, name))
      at.push_back(std::move(p));
    return at;
  });
  // `cfg_reset` deletes the player's config for every game (each series file) with this game's
  // own file and its own config (a config layer, found in the game's folder).
  console.set_remover([&console, &series, &args](std::string_view name) {
    if (name == ge::console::kConfigFile)
      return cl::remove_player_configs(series, args.basedir, args.game);
    std::error_code ec;
    const std::filesystem::path dir =
        console.search_path().empty() ? std::filesystem::path(".") : console.search_path()[0];
    std::filesystem::remove(dir / std::string(name), ec);
    return !ec;
  });
  remote.game = [&args] { return sn::net_module(sp::game_or_home(args.profile).id); };
  const uint64_t first_ns = ge::platform::now_ns();
  ge::console::add_clock_macros(
      console, {.local = [] { return cl::local_time(); },
                .uptime_s =
                    [first_ns] {
                      return static_cast<double>(ge::platform::now_ns() - first_ns) * 1e-9;
                    }});  // $com_date, $com_time, $com_uptime, $random
  cl::bind_remix(console.cvars(), &remix_settings);
  // Settings whose commands come later, registered now so the config's saved values are kept.
  cl::add_team_chat_cvars(console.cvars());
  cl::add_place_cvars(console.cvars(), sp::game_or_home(args.profile).place_range);
  // controls_record, controls_play and the rest: before the + lines, which may play one.
  ge::platform::ControlsDeck deck(console, main_window::controls_host(early, stages));
  main_window::WindowFilmsPtr films = main_window::window_films(early, stages);  // movie_play ...
  ge::render::add_speeds_cvar(console.cvars(), early.speeds);  // r_speeds: the frame's counters
  if (!args.report.empty()) args.plus = cl::without_game_words(args.plus);
  cl::start_configs_told(console, args.basedir, args.game, content_row(), args.plus,
                         {series, outside, nquake.under(console)});
  cl::settle_settings(console.cvars(), chosen, data.folders);
  std::string base_seen = cl::set_base_game(console.cvars(), chosen);  // last opened (installs.hpp)
  console.cvars().apply_latched();
  if (!args.report.empty()) return cl::report_main(console, args.report);
  const ge::core::RunningMark running = cl::hold_running_mark(console, series);

  // The HUD's type: the loaded classic game's glyph sheet writes its messages (hud/layout.hpp).
  const auto hud_look = [&] { return se::hud_style(cl::hud_art_of(files, classic_art, free_art)); };
  cl::add_record_commands(console, recorder, listen, files, playback.record, &remote.joined_record);
  game_cvars.screen_2d.joined_record = &remote.joined_record;  // a screen's RECORDING line
  remote.snap_grab = [&shots](int w, int h, int q) { return shots.grab(w, h, q); };  // snap
  remote.snap_take = [&shots](std::vector<uint8_t>& out) { return shots.take_grab(out); };
  // No packs: the menu over the title; only `+map arena` starts the arena (the tests' fixture).
  files.added = args.added;
  const bool opened = cl::open_game_dir(args.basedir, args.game, files, error,
                                        sp::content_of(sp::game_or_home(args.profile)));
  files.own = own_files;
  if (!main_window::tell_game_opened(early, opened)) return 2;
  if (!main_window::hidden_can_end(early, args, opened)) return 2;
  sn::wire_remote_files(remote, files, args.basedir, args.game, args.profile, locs_fetched);
  if (!args.mapstill.empty()) return cl::map_still_main(args, files);
  if (!args.demopictures.empty())
    return cl::demo_pictures_main(args, files, base, &console, &picture);
  if (cl::RemixFiles r; !args.demovideo.empty())  // a remixed recording: the other game's too
    return cl::demo_video_main(console, args,
                               cl::open_demo_remix(r, files, args, base, picture.all_figures),
                               picture, playback, &hud, &early.view_settings);
  // The renderer's CPU tables (the clouds' noise, the decals' atlas) baked on a thread of their
  // own while the window and the first map come up, so the map's load finds them made.
  ge::render::start_bakes();
  // The window first, the title's night in it at once (client/window/title.hpp); the rest of the
  // start (the pictures, the programs) and the first map (client/content/map_load.hpp) come in
  // behind it.
  auto window = ge::platform::open_window({.title = "Shooter's Edge",
                                           .width = args.width,
                                           .height = args.height,
                                           .hidden = args.hidden});
  if (!window) return 1;
  game_menu.set_screen(&early.desk);
  game_menu.set_microphone(&early.microphone);
  auto device = ge::gpu::create_device();
  // The window's later state, owned here and read by the frame's stages (main_internal.hpp).
  MainLate late;
  auto& surface = late.surface;
  auto& frame_gpu_ms = late.frame_gpu_ms;
  auto& overlay = late.overlay;
  auto& places = late.places;
  auto& remix = late.remix;
  auto& game_content = late.game_content;
  auto& weapons = late.weapons;
  auto& model_dirs = late.model_dirs;
  auto& held_fire = late.held_fire;
  auto& in_hand = late.in_hand;
  auto& told = late.told;
  auto& vsync = late.vsync;
  auto& bench_folder = late.bench_folder;
  auto& bench_models = late.bench_models;
  auto& bench_failed = late.bench_failed;
  auto& con_keys = late.con_keys;
  auto& shown = late.shown;
  auto& switching = late.switching;
  auto& switch_t = late.switch_t;
  auto& presented = late.presented;
  if (!device) return 1;
  if (!cl::open_surface(*device, *window, win.hdr, surface)) return 1;
  ge::render::WindowShots shot_copy(gpu_debug.shot);  // screenshot's and gpudebug's frames
  cl::SaveShot save_shot(listen, files);              // each save's picture of its moment
  ge::render::ScreenshotCopy save_copy;
  int w = 0, h = 0;
  window->pixel_size(w, h);
  // The pointer comes in the window's logical units; the menu is laid out in pixels.
  const float px_per_unit =
      args.width > 0 ? static_cast<float>(w) / static_cast<float>(args.width) : 1;
  // The frames the GPU may queue (the frame latency): waited on before each frame reads its input.
  ge::gpu::FrameGate gate;
  // The GPU vendor's low-latency mode (Anti-Lag 2 or Reflex), asked just before each frame's
  // input while one frame is in flight (vid_lowlatency); else the gate's
  // wait alone.
  ge::gpu::VendorLatency vendor;
  if (std::string why; vendor.open(*device, &why))
    out::info(std::string("shooters_edge: the GPU's low-latency mode is ") + vendor.name());
  else
    out::info("shooters_edge: no GPU vendor low-latency mode (" + why + ")");
  bool vsync_applied = pacing.in_force().vsync;
  int32_t latency_applied = pacing.in_force().latency;
  surface.configure(*device, static_cast<uint32_t>(w), static_cast<uint32_t>(h), vsync_applied);
  // vid_sidepresent: the frames moved onto the Vulkan side device's swap chain, before the title
  // world is made at the surface's format (the side's frame is RGBA8, RGBA16Float for HDR).
  late.side = cl::open_side_present(*device, *window, win.side_present, picture.classic, win.hdr,
                                    pacing.in_force().latency == 1, surface);
  // vid_framegen: frames made between the drawn ones, before any world is made (every
  // world's last passes then write the interpolator's RGBA8, window_frame_gen.hpp).
  late.frame_gen = cl::open_frame_gen(*device, win.frame_gen, picture.classic, late.side != nullptr,
                                      surface.hdr(), surface.format());
  cl::set_world_frame_gen(late.frame_gen.get());
  ge::platform::set_swap_images(*window, ge::platform::swap_images(pacing.settings));
  pacing.present = surface.present_mode();
  // Every frame the player watches is acquired and presented through these two, so the pacing
  // sees each one: the acquire timed (framestats' image wait; one that blocked marks a refresh
  // for vid_vsync_lagfix), and after the present the gate told and the frame's cost given.
  const auto acquire_image = [&](bool timed) {
    GE_ZONE("frame.acquire");
    const uint64_t before = ge::platform::now_ns();
    wgpu::TextureView view = surface.acquire(*device);
    if (timed) ge::platform::acquired(pacing, before, ge::platform::now_ns());
    early.freeze.acquired(1e-6 * static_cast<double>(ge::platform::now_ns() - before),
                          view != nullptr);
    return view;
  };
  if (late.frame_gen) {  // vid_framegen: the images asked for after the scene
                         // (window_frame_gen.hpp)
    late.frame_gen->acquire = acquire_image;
    late.frame_gen->present = [&] { main_window::stream_present(*device, early, late); };
  }
  const auto acquire_frame = [&] {
    if (late.frame_gen)
      if (wgpu::TextureView stand =
              cl::frame_gen_stand_in(*device, *late.frame_gen, static_cast<uint32_t>(w),
                                     static_cast<uint32_t>(h), surface.format()))
        return stand;
    return acquire_image(true);
  };
  uint64_t frame_start_ns = 0;  // the late start's measures (late_start.hpp)
  const auto present_frame = [&] {
    GE_ZONE("frame.present");
    const uint64_t submit_ns = ge::platform::now_ns();
    main_window::stream_take(*device, early, late);
    if (!cl::frame_gen_presented(late.frame_gen.get()))
      main_window::stream_present(*device, early, late);
    gate.submitted(*device);
    early.freeze.presented(1e-6 * static_cast<double>(ge::platform::now_ns() - submit_ns));
    shooters_edge::client::late_start_cost(pacing, frame_start_ns, submit_ns,
                                           std::exchange(frame_gpu_ms, 0.0));
  };
  cl::WorldDrawPtr title = cl::make_title_world(
      *device, static_cast<uint32_t>(w), static_cast<uint32_t>(h),
      cl::world_format(late.frame_gen.get(), surface.format()), picture, error);
  if (!title) {
    out::error("shooters_edge: the title did not load: " + error + "; see docs/rendering.md");
    return 1;
  }
  cl::MapLoad loader;     // the next world made behind the window
  cl::MapLoad demo_load;  // a demo's or a joined server's
  // Shooter's Edge's own loading screen (client/window/loading_screen.hpp), but in the classic
  // look.
  auto& loading = late.loading;
  cl::loading_begin(loading, opened ? sp::content_of(sp::game_or_home(args.profile)).what : "");
  // The title with what loads over it: the first frame, and a map's frames with no world.
  // `lobby`: the lobby's screen under the menu; `centre`: a line in the game's letters.
  const auto title_frame = [&](double t, double dt, std::string_view caption, double since,
                               bool lobby = false, bool no_night = false,
                               std::string_view centre = {}) {
    overlay.begin(w, h);
    cl::draw_title_backdrop(overlay, con_look, w, h, no_night);  // a classic game's own
    // A joined server's level: its name and greeting when asked for (scr_greeting).
    const bool joins = remote.active && cl::busy(demo_load);
    const cl::JoinGreeting greeting =
        joins ? cl::joined_greeting(remote.demo.state, remote.server_name) : cl::JoinGreeting{};
    const cl::JoinGreeting* host_says =
        joins && game_cvars.screen_2d.greeting ? &greeting : nullptr;
    const cl::MapLoad& coming = joins || cl::busy(demo_load) ? demo_load : loader;
    const bool page =
        main_window::loading_page_due(late, picture, args, opened, coming, con_view, remote.active,
                                      game_menu.open() || lobby || !centre.empty(), dt) &&
        cl::draw_title_page(overlay, coming, game_cvars.screens, caption, t - since, t, w, h,
                            host_says, loading);
    if (lobby)
      shooters_edge::menu::draw_lobby_in(overlay, game_menu.classic(), game_menu.art(),
                                         cl::listen_lobby_view(listen), w, h, true);
    if (!game_menu.open()) ge::classic::draw_game_centre(overlay, con_view, con_look, centre);
    if (!cl::draw_cinematic(overlay, listen.film, w, h)) game_menu.draw(overlay, w, h, t);
    if (!page)
      cl::draw_screens_joining(game_cvars.screens, overlay, sn::remote_join_shown(remote), t, w, h);
    con_view.frame(dt);
    // Over the page, only a console the player opened: one a load holds down says no more than it.
    cl::draw_console_shown(gpu_debug.shot.hiding() || (page && !con_view.open()), overlay, con_view,
                           con_look, loading, w, h, t);
    cl::draw_download_box(overlay, game_menu.art(), remote.coming, picture.classic, w, h);
    if (!page)
      cl::draw_title_loading(overlay, coming, game_cvars.screens, caption, t - since, t, w, h,
                             host_says);
    const wgpu::TextureView target = acquire_frame();
    if (!target) return;
    cl::draw_world(*device, *title, cl::title_view(t), {}, nullptr, dt, overlay, target);
    shot_copy.frame(*device, cl::shown_target(late.frame_gen.get(), surface), shots, console);
    present_frame();
  };
  // A step of the start said on the loading screen: a frame before the work it names.
  const auto start_step = [&](std::string_view what, float done) {
    cl::loading_step(loading, what, done);
    if (done == 0 || !picture.classic) title_frame(0, 0, "LOADING", 0);
  };
  if (!picture.classic) ge::platform::set_pointer_shown(*window, false);  // until the first frame
  start_step("Starting up", 0);
  // The main menu's maps, its classic pictures when the packs carry them, and enhance's packs.
  // The install's game's adapter, copied: SELECT GAME of another install swaps it for every reader.
  cl::GameAdapter adapter = cl::adapter_of(sp::game_or_home(args.profile));
  remote.game = [&adapter] { return sn::net_module(adapter.game->id); };
  remote.enters_loaded = true;
  shooters_edge::menu::Host menu_host{.console = &console,
                                      .maps = adapter.list_maps(adapter, files),
                                      .files = &files.vfs,
                                      .sheet = &remote.sheet.sheet,  // SERVER SETTINGS
                                      .server_maps = &remote.sheet.repo_maps,
                                      .pointers = &game_menu.pointers(),
                                      .crosshair = &hud.crosshair};
  main_window::wire_menu_to_game(early, late,
                                 {adapter, args, base, con_view, device, h, menu_host, opened, w});
  const auto load_pictures = [&](bool say) { return main_window::load_pictures(*stages, say); };
  bool pictures_enhanced = picture.ce.pictures;
  std::future<cl::ClassicPictures> first_pictures =
      std::async(std::launch::async, [&files, &adapter, enhance = picture.ce.pictures] {
        return cl::load_classic_pictures(files, enhance, {}, &adapter);
      });
  start_step("Loading the game's rules", 0.2f);
  if (!cl::load_programs(adapter, files, args.progs, game_content, error, *adapter.game)) {
    out::error("shooters_edge: the mod did not load: " + error +
               "; see docs/shooters-edge.md § Running your own mod");
    return 2;
  }
  // No map: the title, a classic game's recordings (`menu_attract`) under the console, or the menu
  // where none play; a measured run (timedemo, --frames) loads its map; -tv and `+connect` join.
  const bool measured = !args.timedemo.empty() || !args.playdemo.empty() || args.frames != 0;
  bool on_title = next_map.empty() && !measured && args.tv.empty() && !remote.active;
  bool menu_at_start = on_title;
  const bool title_plays = on_title && opened && !game_menu.attract().empty();
  bool attract_at_start = title_plays && !args.hidden;  // nobody would see them
  if (next_map.empty() && !title_plays && !remote.active) next_map = game_content.first_map;
  if (main_window::set_listen_options(early, late,
                                      {adapter, args, base, base_seen, measured, opened, prefs}))
    on_title = menu_at_start = attract_at_start = false;
  if (!args.models.empty()) model_dirs.push_back(args.models);
  model_dirs.emplace_back("games/shooters_edge/content/models/view");
#ifdef SE_MODELS_DIR
  model_dirs.emplace_back(SE_MODELS_DIR);
#endif
  start_step("Loading the weapons", 0.4f);
  const bool weapons_at_eye = late.weapons_at_eye =
      cl::load_held_set(adapter, files, model_dirs, weapons);
  // Each weapon's muzzle fire (world_fx.hpp) at its gun's size; a classic game's, its table's.
  const auto held_names = [&](bool at_eye) {
    return at_eye && adapter.game != nullptr ? adapter.game->held_weapons
                                             : std::span<const std::string_view>{};
  };
  if (std::string why; !cl::load_held_fire(held_fire, &why, held_names(weapons_at_eye))) {
    out::error("shooters_edge: " + why +
               "; next: fix the weapon's fire in games/shooters_edge/view/weapons.cpp");
    return 1;
  }
  cl::WorldDrawPtr world;  // the map's, made behind the window (client/content/map_load.hpp)
  const ge::render::AssetLists world_lists = cl::world_asset_lists(world);
  ge::render::add_asset_list_commands(console, world_lists);  // imagelist, modellist, ...
  const auto load_listen_world = [&](double at) {
    cl::load_world(loader, files, *listen.map, picture, listen.server->models, adapter, at,
                   listen.server->vwep);
  };
  loader.remix = &remix;
  const auto bar_chat_lines = [&](cl::GameScreen& bar, const se::Status& status) {
    main_window::bar_chat_lines(*stages, bar, status);
  };
  std::vector<cl::BehindMover> behind_scratch;  // cam_chase's doors and platforms
  const auto behind_movers = [&](const std::vector<ge::shooter::BrushModel>* models) {
    return cl::behind_movers(world.get(), models, behind_scratch);
  };
  in_hand.hand.at_eye = weapons_at_eye;
  const auto remix_now = [&]() -> const auto& { return told.of(remix_settings); };
  const auto remix_sync = [&](bool starting) { return main_window::remix_sync(*stages, starting); };
  // A campaign's own change of map (a level's exit, the start map's skill gates) takes the cr_
  // settings changed during the map before it reads the next one, as the console's `map` does.
  listen.opt.before_map = [&] { remix_sync(true); };
  start_step("Starting the sound", 0.7f);
  ge::platform::DevicesPtr devices = ge::platform::open_devices();
  if (!devices) return 1;
  main_window::StreamedSound sounded{&synth, &early.stream};
  // The hearings before the device (closed first: its thread never reads what they free).
  // A demo's sounds, voices and lines; the window's own game's (cl_footsteps, s_ambient over both).
  cl::DemoHearing hearing(synth, &picture.ce.sounds, &picture.q2fx);
  cl::ListenHearing heard_here(synth, &picture.ce.sounds, &picture.q2fx);
  hearing.own_from(&picture.own_things);
  heard_here.own_from(&picture.own_things);
  cl::add_sound_list_command(console, [&] {
    return bench.active || remote.active ? hearing.sounds() : heard_here.sounds();
  });
  // The main menu's clicks (menu_sound.hpp) and `play`, on a bus a game's own dimming leaves alone.
  cl::MenuSounds menu_sounds(synth, ge::audio::kBusVoices);
  cl::DirectedMusic directed;  // the music the game directs itself (directed_music.hpp)
  cl::VoiceSpeaker voice(synth, base, args.profile, args.basedir, console);  // cr_announcer
  cl::add_local_sound_commands(console, menu_sounds, adapter, files, synth, music.player.bus());
  cl::hear_worlds_on(&synth, &under_ear);  // each world's room on it (s_acoustics)
  const std::unique_ptr<ge::platform::AudioOut> speaker = ge::platform::open_audio(
      {.rate = ge::audio::kRate, .pull = main_window::pull_streamed, .user = &sounded});
  cl::add_sound_status_commands(console, speaker ? speaker->driver() : nullptr, synth);
  // The microphone (main_calls.cpp, mic_frame) is opened the first time it is wanted (the system
  // asks the player's leave then, never at start) and read every frame after (net/remote.hpp).
  bool mic_tried = false, mic_missing = false;
  std::vector<float> mic_samples(static_cast<size_t>(sn::kMicMostSamples));
  bool focused = ge::platform::has_focus(*window);
  // The player's faders on the synth's buses (audio/faders.hpp): `volume` the master over the
  // effects and the ambience (the hearings play at kDemoVolume, so `volume`'s default is their
  // level), `bgmvolume` the music's; the game's own share over its sounds (directed_music.hpp),
  // never over the menu's clicks, whose bus is the effects' fader without it; all silent while
  // s_enable or s_autofocus says so.
  const auto set_faders = [&] {
    namespace au = ge::audio;
    const bool on = ge::platform::heard(win, focused, ge::platform::minimised(*window));
    const au::BusGains g = au::mix_of(
        {.effects = win.effects, .music = music.volume, .ambience = win.ambience, .heard = on});
    const float master = static_cast<float>(win.volume) / cl::kDemoVolume;
    const float share = std::clamp(directed.sounds(), 0.0f, 1.0f);
    synth.bus_gain(au::kBusEffects, g.effects * master * share);
    synth.bus_gain(au::kBusVoices, g.effects * master);
    synth.bus_gain(au::kBusMusic, g.music);
    synth.bus_gain(au::kBusAmbience, g.ambience * master * share);
  };
  // The surface at the window's size, its present mode the player's vid_vsync (a timedemo's
  // unlocked one aside), its swap chain's images by the frame latency.
  const auto configure_surface = [&] {
    vsync_applied = pacing.in_force().vsync;
    latency_applied = pacing.in_force().latency;
    surface.configure(*device, static_cast<uint32_t>(w), static_cast<uint32_t>(h), vsync_applied);
    ge::platform::set_swap_images(*window, ge::platform::swap_images(pacing.settings));
    pacing.present = surface.present_mode();
  };
  std::unique_ptr<cl::LoadedMap> bench_map;  // the benchmark's level (the world draws it)
  cl::FxState bench_fx_state = cl::fx_state_for(&places);  // the demo's effects
  wgpu::Future bench_in_flight{};  // the frame before this one, waited before the next
  if (!args.timedemo.empty()) bench_ask = args.timedemo;
  if (!args.playdemo.empty() || (on_title && !playback.startup.empty())) {  // or demo_startup
    bench_ask = args.playdemo.empty() ? playback.startup : args.playdemo;
    early.with_ask = args.playdemo_with;
    play_ask = true;
    attract_at_start = false;
  }
  cl::TvWatch tv_watch{args.tv};  // `-tv <node>`: a live broadcast watched (client/tv/tv_live.hpp)
  const auto window_at = [&](double t) { return main_window::window_at(*stages, t); };
  // The world drawn again for `map` and `load`'s models, through `from` (a demo's folder): `now`
  // before the next frame, else read on a thread and built a step a frame (`keep`: the old drawn).
  const auto rebuild_world = [&](const cl::LoadedMap& map, const cl::ModelLoad& load,
                                 const cl::SearchPath& from, bool now, bool keep = false) {
    return main_window::rebuild_world(*stages, map, load, from, now, keep);
  };
  std::function<bool()> back_to_listen;  // below
  constexpr double kDemoSettle = 0.5;
  const auto start_attract = [&]() { return main_window::start_attract(*stages); };
  // `startdemos <names>` sets the list and starts it with nothing else up; `stopdemo` stops one.
  bool stop_demo = false;
  main_window::add_demo_list_commands(early, late, stages, stop_demo);
  const auto end_bench = [&](const std::string& why, double now_s, bool by_player = false) {
    return main_window::end_bench(*stages, why, now_s, by_player);
  };
  // A demo or a server left: the listen server's world again, vsync back.
  back_to_listen = [&] {
    late.place_seen = {};  // the view watched: its map is freed here
    game_cvars.screen_2d.world = nullptr;
    bench_map.reset();
    cl::cancel_load(demo_load);  // its threads read the demo's folder, let go next
    bench_folder = {};
    bench_models = 0;
    hearing.stop();
    hud.centre.clear();
    vsync = true;
    configure_surface();
    if (!listen.map || listen.server == nullptr) {  // run from the title: back to it
      world.reset();
      return true;
    }
    return rebuild_world(*listen.map, {listen.server->models, {}, listen.server->vwep}, files,
                         true);
  };
  const ge::input::InputState idle;
  con_keys.paste = [] { return ge::platform::clipboard_text(); };  // Command-V in the console
  con_keys.copy = [](const std::string& text) { ge::platform::set_clipboard_text(text); };
  bool selecting_text = false;  // the mouse's left button went down on the console's text
  bool text_on = false;
  shown.rules_settings = &game_cvars.rules_view;  // the rules' view (Quake II's cl_adjustfov)
  bool mouse_off_said = false;  // the system refused the mouse once: said, never again
  cl::DemoEyes demo_eyes{.view = &shown, .view_kick = &game_cvars.rules_view.kick_angles};
  cl::FxState fx_state = cl::fx_state_for(&places);  // loc_draw's markers among the effects
  const auto ready_fx = [&](cl::FxState& s) { return main_window::ready_fx(*stages, s); };
  // SELECT GAME's folder, `import` or the settings (client/content/game_folder.hpp): the install
  // opened in place of the one playing (the old world and servers let go first), its first map
  // started where the map changes, enhanced in the background, kept. False, nothing changed, when
  // it does not open. `pack_ask`: SELECT GAME's mission pack over it, or -game's over a copy still
  // to come in (copy_in, the copy into the data folder); `install_ask`: fs_basegame's, none set.
  std::string folder_ask = copy_first, pack_ask = copy_first.empty() ? "" : args.game;
  cl::TakeIn copy_in;
  cl::InstallAsk install_ask = cl::ask_install(*window, args, measured);
  cl::add_take_in_commands(console, &folder_ask, &args.basedir, &music, &args.game,
                           &game_cvars.session.remap_tracks, &early.files);
  if (const std::string note = cl::folders_note(data.folders, args.profile); !note.empty())
    console.print(note);
  if (!data.note.empty()) console.print(data.note);  // a folder nothing can be written in
  if (!measured) early.demos.start();  // DEMOS' folders read beside the game from here
  if (!measured && data.folders.only.empty())
    cl::offer_packs(console, data.folders);  // the packs here not yet taken in
  cl::add_games_command(console, installs, folder_ask, pack_ask, args.game, game_menu);
  const auto switch_step = [&](const std::string& what, float done) {
    if (!switching) return;
    console.print(what + "...");
    cl::loading_step(loading, what, done);
    title_frame(switch_t, 0, "", switch_t);
  };
  const auto open_folder = [&](const std::string& basedir) {
    return main_window::open_folder(*stages, basedir);
  };
  const auto forget_seen = [&]() { return main_window::forget_seen(*stages); };
  // The window's own game heard this frame (`dt` s), at the player's volume.
  const auto hear_here = [&](double dt) {
    set_faders();
    voice.own_hits = fx_state.own_hits;  // cr_hitsound where the rules report no hits
    cl::drop_voices(remote.ignore, game_cvars.voice_from, listen);  // and who is muted
    heard_here.frame(listen, remix, files, static_cast<float>(dt), voice);
  };
  size_t printed = 0, centred = 0;
  uint64_t last = first_ns;
  double game_t = 0;         // the game's clock, s: the sum of the frames' game times
  double longest = 0;        // the longest frame, s: a hitch a load or a stall made
  if (!args.manual.empty())  // every command and setting registered: the manual's source
    return cl::write_manual(console, game_cvars, bindings, game_start, *adapter.game, args.manual);
  int quit_frames = 0;  // frames drawn after `quit` for a screenshot asked before it (at most 3)
  // -commands: a launcher's lines (`secli host send`), run as typed four times a second.
  ge::console::CommandsFeed commands{ge::console::commands_file_open(args.commands)};
  ge::server::RouterKeep router;  // sv_open_port: a hosted match's port forwarded by the router
  // What the frame loop's stages read and change (main_internal.hpp), built once.
  MainRun stage_run{.early = early,
                    .late = late,
                    .device = device,
                    .voice = voice,
                    .tv_watch = tv_watch,
                    .hud = hud,
                    .hearing = hearing,
                    .free_art = free_art,
                    .bench_in_flight = bench_in_flight,
                    .bench_fx_state = bench_fx_state,
                    .adapter = adapter,
                    .world = world,
                    .shots = shots,
                    .shot_copy = shot_copy,
                    .save_shot = save_shot,
                    .save_copy = save_copy,
                    .px_per_unit = px_per_unit,
                    .kDemoSettle = kDemoSettle,
                    .w = w,
                    .h = h,
                    .demo_load = demo_load,
                    .demo_eyes = demo_eyes,
                    .con_view = con_view,
                    .bench_map = bench_map,
                    .args = args,
                    .centred = centred,
                    .fx_state = fx_state,
                    .loader = loader,
                    .menu_host = menu_host,
                    .on_title = on_title,
                    .printed = printed,
                    .base = base,
                    .base_seen = base_seen,
                    .copy_in = copy_in,
                    .series = series,
                    .folder_ask = folder_ask,
                    .folder_store = folder_store,
                    .heard_here = heard_here,
                    .install_ask = install_ask,
                    .measured = measured,
                    .pack_ask = pack_ask,
                    .pictures_enhanced = pictures_enhanced,
                    .window = window,
                    .mic_tried = mic_tried,
                    .mic_missing = mic_missing,
                    .mic_samples = mic_samples,
                    .focused = focused,
                    .mouse_off_said = mouse_off_said,
                    .commands = commands,
                    .router = router,
                    .devices = devices,
                    .deck = deck,
                    .films = films,
                    .frame_start_ns = frame_start_ns,
                    .game_t = game_t,
                    .gate = gate,
                    .vendor = vendor,
                    .idle = idle,
                    .last = last,
                    .latency_applied = latency_applied,
                    .vsync_applied = vsync_applied,
                    .longest = longest,
                    .selecting_text = selecting_text,
                    .text_on = text_on,
                    .stop_demo = stop_demo,
                    .attract_at_start = attract_at_start,
                    .speaker = speaker,
                    .title = title,
                    .first_pictures = first_pictures,
                    .menu_at_start = menu_at_start,
                    .menu_sounds = menu_sounds,
                    .directed = directed,
                    .bindings = bindings,
                    .back_to_listen = back_to_listen,
                    .rebuild_world = {by_ref(rebuild_world)},
                    .end_bench = {by_ref(end_bench)},
                    .tell = {by_ref(tell)},
                    .window_at = by_ref(window_at),
                    .start_attract = by_ref(start_attract),
                    .configure_surface = by_ref(configure_surface),
                    .to_server = to_server,
                    .remix_sync = by_ref(remix_sync),
                    .ready_fx = by_ref(ready_fx),
                    .present_frame = by_ref(present_frame),
                    .hud_look = by_ref(hud_look),
                    .set_faders = by_ref(set_faders),
                    .behind_movers = by_ref(behind_movers),
                    .bar_chat_lines = by_ref(bar_chat_lines),
                    .acquire_frame = by_ref(acquire_frame),
                    .forget_seen = {by_ref(forget_seen)},
                    .hear_here = {by_ref(hear_here)},
                    .load_listen_world = {by_ref(load_listen_world)},
                    .title_frame = {by_ref(title_frame)},
                    .load_pictures = {by_ref(load_pictures)},
                    .open_folder = {by_ref(open_folder)},
                    .save_settings = {by_ref(save_settings)},
                    .reload_global = {by_ref(reload_global)},
                    .series_now = {by_ref(series_now)},
                    .held_names = {by_ref(held_names)},
                    .switch_step = {by_ref(switch_step)},
                    .remix_now = {by_ref(remix_now)},
                    .content_row = {by_ref(content_row)}};
  stages = &stage_run;
  shooters_edge::client::detail::main_window::wire_demos(stage_run);
  remote.mount_program = [&stage_run](bool multiplayer) {
    return main_window::mount_program(stage_run, multiplayer);
  };
  remote.shut_packs = [&stage_run](const std::vector<bool>& shut) {
    main_window::shut_packs(stage_run, shut);
  };
  // However the window closes, both ends hear it, before what they read (the game's module) goes: a
  // server joined is left (else it holds the player's place until it times him out), the players of
  // a match hosted here are told, and the window's own server and bots end.
  struct LocalEnd {
    cl::BotChildren& bots;
    sn::Remote& remote;
    cl::Listen& listen;
    const bool& farewell_said;
    ~LocalEnd() {
      sn::remote_disconnect(remote);
      if (!farewell_said) cl::listen_farewell(listen, "", false);
      cl::bot_children_stop(bots);  // what this window started, its ports freed
      cl::stop_window_servers();
    }
  } local_end{early.bot_children, remote, listen, farewell_said};
  while ((args.frames == 0 || presented < args.frames) &&
         (!quit || (shots.asked() && quit_frames++ < 3))) {
    const FrameEnd end = main_frame(stage_run);
    if (end.kind == FrameEnd::exit) return end.code;
    if (end.kind == FrameEnd::stop) break;
  }
  main_window::note_watched(*stages);  // a demo still up
  main_window::close_films(*films, speaker.get());
  deck.close();  // a recording under way ends well; one played gives the settings back, then saved
  if (quit) {    // the player's exit hook first (f_exit, console/cfg.hpp), then the save
    ge::console::run_exit_hook(console);
    save_settings();
  }
  ge::server::router_keep_end(router, static_cast<int64_t>(ge::platform::now_ns() / 1000));
  const double seconds = static_cast<double>(ge::platform::now_ns() - first_ns) * 1e-9;
  out::status(cl::run_line(presented, seconds, longest, w, h, device->errors.load()));
  return device->errors.load() == 0 && !device->lost.load() && bench_failed == 0 ? 0 : 1;
}

// What nothing else caught ends the program here with a line saying so, not std::terminate's.
int main(int argc, char** argv) { return cl::guarded_main(argc, argv, run_main); }
