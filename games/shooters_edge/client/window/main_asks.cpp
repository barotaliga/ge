// WHAT A FRAME WAS ASKED FOR: one stage of the window's frame loop (main.cpp), the changes the
// console, the menu and the server asked of this frame, made before it is drawn. SELECT GAME's
// install or the folder chooser, a game copied in on its own thread, an enhancing run that ended,
// a map's place names, co-op as the window's mode, a map read behind the window and started, a
// save loaded, and a benchmark or a demo started (vsync off, the listen server held).
//
// ge:summary One stage of the window's frame loop: the game, map, save or demo the console or
// ge:summary the menu asked for this frame, started
// ge:keywords asks-frame map-change load-save start-demo select-game frame-loop main-stages
// ge:skill shooter
#include "shooters_edge/client/window/main_internal.hpp"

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
#include "render/gpu_debug.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/place_seen.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/content/cinematic.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/install_ask.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/demos/demo_check.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/demos/demo_free_look.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/hud/corners.hpp"
#include "shooters_edge/client/hud/hud_overlays.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/hud/trouble_icons.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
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
#include "shooters_edge/client/window/manual.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/client/window/title.hpp"
#include "shooters_edge/client/window/window_cvars.hpp"
#include "shooters_edge/client/world/own_maps_job.hpp"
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
#include "shooters_edge/net/window_words.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/words.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "ui/console.hpp"
#include "ui/console_keys.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client::detail::main_window {
namespace {
namespace out = ge::core::output;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::hud;
namespace sn = shooters_edge::net;
namespace slm = shooters_edge::livemap;
namespace sp = shooters_edge::profiles;
}  // namespace

FrameEnd asks_frame(MainRun& r, const AsksFrame& f) {
  auto& adapter = r.adapter;
  auto& args = r.args;
  auto& attract = r.late.attract;
  auto& attract_asked = r.late.attract_asked;
  auto& base = r.base;
  auto& base_seen = r.base_seen;
  auto& bench = r.early.bench;
  auto& bench_ask = r.early.bench_ask;
  auto& bench_map = r.bench_map;
  auto& chat = r.early.chat;
  auto& con_view = r.con_view;
  auto& console = r.early.console;
  auto& coop_mode = r.early.coop_mode;
  auto& copy_in = r.copy_in;
  auto& demo_hold = r.late.demo_hold;
  auto& demo_load = r.demo_load;
  auto& demo_shown = r.late.demo_shown;
  auto& demo_world = r.late.demo_world;
  auto& device = r.device;
  auto& error = r.early.error;
  auto& files = r.early.files;
  auto& folder_ask = r.folder_ask;
  auto& game_content = r.late.game_content;
  auto& game_menu = r.early.game_menu;
  auto& game_start = r.early.game_start;
  auto& h = r.h;
  auto& heard_here = r.heard_here;
  auto& install_ask = r.install_ask;
  auto& listen = r.early.listen;
  auto& load_ask = r.late.load_ask;
  auto& loader = r.loader;
  auto& measured = r.measured;
  auto& menu_host = r.menu_host;
  auto& music = r.early.music;
  auto& next_map = r.early.next_map;
  auto& on_title = r.on_title;
  auto& pack_ask = r.pack_ask;
  auto& pictures_enhanced = r.pictures_enhanced;
  auto& place_seen = r.late.place_seen;
  auto& places = r.late.places;
  auto& play_ask = r.early.play_ask;
  auto& playback = r.early.playback;
  auto& remote = r.early.remote;
  auto& render_words = r.early.render_words;
  auto& surface = r.late.surface;
  auto& switch_t = r.late.switch_t;
  auto& told = r.late.told;
  auto& vsync = r.late.vsync;
  auto& w = r.w;
  auto& window = r.window;
  auto& world = r.world;
  auto& world_current = r.late.world_current;
  auto& forget_seen = r.forget_seen;
  auto& load_pictures = r.load_pictures;
  auto& open_folder = r.open_folder;
  auto& remix_sync = r.remix_sync;
  auto& start_attract = r.start_attract;
  auto& window_at = r.window_at;
  auto& t = f.t;
  videos_frame(r, t);
  stream_frame(r);
  data_frame(r);
  packing_frame(r);
  discord_frame(r, static_cast<int64_t>(ge::platform::now_ns() / 1000));
  join_frame(r);
  // SELECT GAME: a game's install opened at once, or the folder chooser to find one.
  if (shooters_edge::menu::GameMenu::GameAsk ask = game_menu.take_game(); ask.asked) {
    if (ask.browse) ge::platform::pick_folder(*window, "Add game: a game's folder", args.basedir);
    folder_ask = ask.install;  // "" when browsing
    pack_ask = ask.pack;
  }
  // DEMOS: a folder of the player's to search, from the same chooser.
  if (game_menu.take_demo_folder()) {
    ge::platform::pick_folder(*window, "Add a folder with demos", game_menu.demos().pick_from());
    r.early.demo_folder_asked = true;
  }
  if (std::string picked, why; r.early.demo_folder_asked) {
    if (ge::platform::folder_picked(*window, &picked, &why)) {
      r.early.demo_folder_asked = false;
      if (!why.empty()) why += ". You can also type \"demo_folder_add <folder>\" in the console.";
      if (!why.empty()) {
        console.print(why);
      } else if (!picked.empty()) {
        game_menu.demos().folder_picked(picked);
        if (std::string line = cl::keep_picked_folder(picked, r.folder_store); !line.empty())
          console.print(line);
        r.save_settings();
      }
    }
  } else if (ge::platform::folder_picked(*window, &picked, &why)) {
    if (!why.empty())
      game_menu.load_refused(why + ". You can also type \"import <folder>\" in the console.");
    folder_ask = picked;  // "" when the player cancelled
    if (why.empty())      // kept readable for later runs (a sandboxed store build)
      if (std::string line = cl::keep_picked_folder(picked, r.folder_store); !line.empty())
        console.print(line);
    if (!cl::answer_install(*window, install_ask, &folder_ask, &why)) game_menu.load_refused(why);
  }
  cl::ask_base_game(base, &base_seen, &folder_ask, console);  // the settings set: installs.hpp
  // A game pointed at is copied in on its own thread, its bar on the console (take_in.hpp).
  if (!bench.active && copy_in.start(&folder_ask, r.early.data.folders, game_menu.open()))
    game_menu.hide();
  if (copy_in.finished(console, &folder_ask, &error)) {
    const bool from_menu = copy_in.from_menu();  // open_folder hides it
    switch_t = t;
    std::string basedir;
    const std::string was = args.basedir;
    // Asked for in the menu, which was hidden while it was read: SELECT GAME again, saying why.
    const auto refused = [&] {
      if (from_menu)
        game_menu.show_setup(menu_host, error);
      else
        game_menu.load_refused(error);
      if (!folder_ask.empty()) console.print("load game: " + error);  // the copy said its own
    };
    if (folder_ask.empty() || cl::played_install_of(folder_ask, &basedir, &error) == nullptr) {
      refused();
    } else if (open_folder(basedir)) {
      // As the classic games start: the packs added in the console (game_start.hpp).
      if (!measured) {
        const std::vector<std::string> packs =
            cl::start_pack_lines(cl::archive_paths(files), basedir);
        if (r.early.picture.classic)
          cl::start_begin(game_start, con_view, console, t, packs);
        else  // the loading screen stands in for the console held down
          for (const std::string& line : packs) console.print(line);
        on_title = on_title || from_menu;  // a title demo, else no map: the main menu
        if (from_menu && (start_attract() ? (next_map.clear(), false) : next_map.empty()))
          game_menu.show(menu_host);
      }
    } else {
      con_view.set_full(false);
      // Refused before the game played was let go of, it plays on. Let go of, it is opened again.
      const std::string why = error;
      if (args.basedir != was && (was.empty() || !open_folder(was))) {
        out::error("shooters_edge: " + basedir + " did not load: " + why +
                   "; see docs/shooters-edge.md § Playing it");
        return exit_with(2);
      }
      error = why;
      con_view.set_full(false);
      refused();
    }
    folder_ask.clear();
  }
  // What the enhancing has made since: the pictures read again, the world drawn again from it.
  if (const std::optional<shooters_edge::menu::Enhanced> made = game_menu.take_enhanced()) {
    if (!made->said.empty()) console.print(made->said);
    if (made->pictures) pictures_enhanced = load_pictures(false);
    if (made->world && world &&
        (!bench.active || bench.paced))  // here, on a server joined, in a recording
      render_words.reload_asked = true;
  }
  // The bumps of the player's own textures made: the world drawn again with them.
  if (world && (!bench.active || bench.paced) && cl::own_maps_made())
    render_words.reload_asked = true;
  // A setting the drawn world was read with changed, wherever it was: made again behind the window,
  // the old one drawn meanwhile (a timed run keeps the world it is timed with).
  const bool drawn_here = listen.server != nullptr && listen.map && world_current;
  const bool drawn_there = bench_map && (remote.active || bench.paced);
  const bool there = bench.active || remote.active;
  if (there ? drawn_there : drawn_here)  // its own loader's: the other's may stand half done
    render_words.reload_asked |=
        cl::world_reload_due(r.late.reload_watch, world.get(), cl::busy(there ? demo_load : loader),
                             con_view.open() && !con_view.input().empty(), t);
  // A map started on the window's own server: its place names read (the same map keeps them).
  if (!remote.active && !bench.active && listen.map) {
    place_seen.on = false;
    cl::map_started(places, adapter, files, listen.map->name, &listen.map->bsp.map);
  }
  // Co-op as the window's mode: `sv_coop` turned on, the friendly-fire settings, the episodes.
  cl::coop_frame(coop_mode, listen, game_content.campaign != nullptr, game_content.start_map,
                 next_map);
  // A map asked for (the console's `map` or the mod's level change), read behind the window
  // (client/content/map_load.hpp), started once read, drawn once compiled; a timed run waits each
  // step.
  if (next_map.empty() && !listen.pending_map.empty() && !cl::busy(loader) &&
      !cl::cinematic_holds(listen.film))
    next_map = listen.pending_map;
  // A game whose matches are its own server's, joined to one (the window's, after its first map):
  // the map asked for is that server's next, the window's own changed to it or started on it
  // (host_dedicated.hpp), never read here behind the match played.
  if (!next_map.empty() && remote.active && !bench.active && adapter.game != nullptr &&
      adapter.game->module_rules) {
    console.execute("hostdedicated " + next_map + cl::take_asked(listen.opt));
    next_map.clear();
  }
  const bool elsewhere = bench.active || remote.active || bench_map;  // the world is theirs
  if (!elsewhere) told.on = false;   // the player's own cr_ settings again
  if (elsewhere) heard_here.stop();  // a demo or a server joined is heard instead
  const bool remix_ready =
      remix_sync(!cl::remix_waits(listen.map != nullptr || elsewhere, !next_map.empty()));
  tell_lent_map(r);
  // A map asked for while a game is copied in waits for its files (the switch keeps it).
  if (!next_map.empty() && !loader.map.valid() && !elsewhere && remix_ready &&
      !copy_in.running()) {  // remix first
    cl::load_map(loader, files, next_map, t);
    next_map.clear();
    // The console put away (it stays down, full, while the map loads): the new level is played,
    // not watched paused under it (cl_autopause), its first frame held behind the console.
    con_view.set_open(false);
  }
  if (!elsewhere) {
    bool fresh = false;
    // A load that failed with nothing up: the title again. A joined server's level is up.
    const bool was_loading = cl::busy(loader) && !remote.active;
    if (const int code = cl::take_load(loader, window_at(t), listen, console, measured, t, world,
                                       world_current, fresh))
      return exit_with(code);
    if (was_loading && !cl::busy(loader) && !listen.map && !measured && !on_title) {
      on_title = true;
      game_menu.show(menu_host);
    }
    if (fresh) forget_seen();
    if (fresh && listen.map) cl::level_music(music, listen.map->spec.entities);
  }
  // A save asked for: the game it holds now playing (its world made behind the window, below).
  if (!load_ask.empty()) {
    const std::vector<uint8_t> bytes = std::exchange(r.late.load_bytes, {});
    console.print(cl::load_save_asked(listen, game_content, files, load_ask, bytes));
  }
  if (attract_asked && remote.active) {  // a game joined first: no title demo over it
    bench_ask.clear();
    attract_asked = play_ask = false;
  }
  // A benchmark: vsync off, the listen server waits until it is done (a demo at pace keeps it).
  // Asked for while a game is copied in (the first run's command line), it waits for its files.
  if (!bench_ask.empty() && !copy_in.running()) {
    const bool quit_after = bench_ask == args.timedemo || bench_ask == args.playdemo;
    const bool for_attract = std::exchange(attract_asked, false);
    const bool started = cl::timedemo_start(files, bench_ask, bench, error, adapter);
    for (const std::string& line : bench.tries) console.print(line);
    if (!started) {
      // Packed by a program whose files are not here: asked once whether to fetch them.
      if (play_ask && !for_attract && !quit_after && bench.needs != nullptr)
        ask_packing(r, *bench.needs, bench_ask, r.early.with_ask);
      else
        console.print(cl::demo_asked_by(for_attract, play_ask) + error);
      // None of the game's recordings plays: the title's night, the first map loading behind.
      if (for_attract && next_map.empty() && !listen.map) next_map = game_content.first_map;
      if (std::exchange(demo_hold, false) && !game_start.loading) con_view.set_full(false);
      if (quit_after) {
        out::error("shooters_edge: the timedemo did not start: " + error +
                   "; see docs/shooters-edge.md § Benchmarking a demo");
        return exit_with(2);
      }
    } else {
      bench.quit_after = quit_after;
      attract = for_attract;
      r.early.demo_up = play_ask && !for_attract ? bench_ask : std::string();
      demo_world = false;  // the old world is not this demo's: the last frame stays
      demo_shown = false;
      bench.paced = play_ask;
      bench.hear = play_ask;  // its sounds and lines gathered for the draw (demo_heard.hpp)
      bench.demo.track = playback.track;
      console.print(cl::demo_asked_by(false, play_ask) + bench.found);
      cl::demo_event(console, chat, true);
      if (play_ask && !cl::playback_begin(playback, bench, error))
        console.print("playdemo: no highlights: " + error);
      // More players' demos of its match: joined to it while it plays.
      std::vector<cl::TogetherFile> others;
      for (const std::string& name : r.early.with_ask) {
        cl::TogetherFile& other = others.emplace_back();
        other.name = name;
        std::string at, why;
        if (play_ask && adapter.find_demo(adapter, files, name, other.bytes, at, why)) continue;
        if (!why.empty()) console.print("playdemo: " + why);
        others.pop_back();
      }
      if (play_ask && !for_attract) cl::together_begin(playback.together, bench, std::move(others));
      // Picked on DEMOS by a highlight or a player: from there, through his eyes.
      if (const auto from = std::exchange(r.early.demo_start, {}); play_ask) {
        if (from.eyes >= 0) bench.demo.track = from.eyes;
        if (from.eyes < 0 && !from.who.empty()) {
          bench.demo.track = -1;
          playback.together.wanted = from.who;
        }
        if (from.from_ms > 0) playback.seek_ask = static_cast<double>(from.from_ms) / 1000;
      }
      if (!attract) con_view.set_open(false);
      if (!play_ask) {
        vsync = false;  // and unlocked: immediate present, where the platform has it
        surface.configure_unlocked(*device, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
      }
    }
    args.timedemo.clear();
    args.playdemo.clear();
    bench_ask.clear(), r.early.with_ask.clear(), play_ask = false;
    sn::remote_disconnect(remote);  // a demo is not played over a game joined
  }
  return kGoOn;
}

}  // namespace shooters_edge::client::detail::main_window
