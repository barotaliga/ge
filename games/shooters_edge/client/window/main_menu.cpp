// WHAT THE MENU TOOK THIS FRAME: one stage of the window's frame loop (main.cpp). Escape opens
// the main menu and goes back out of it; while it is up it has the keys and the pointer. Over a
// played demo it pauses it, the demo's frame the backdrop, and closing it plays on. Then
// something else asked for while a played demo is up (a map, a save, a game folder, a server,
// another demo) stops the demo.
//
// ge:summary One stage of the window's frame loop: the main menu's keys and pointer, and a
// ge:summary played demo stopped for what else was asked
// ge:keywords menu-frame main-menu escape demo-gives-way frame-loop main-stages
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
#include "shooters_edge/client/window/menu_typing.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/client/window/title.hpp"
#include "shooters_edge/client/window/window_cvars.hpp"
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

FrameEnd menu_frame(MainRun& r, const MenuFrame& f) {
  auto& adapter = r.adapter;
  auto& attract = r.late.attract;
  auto& attract_asked = r.late.attract_asked;
  auto& attract_waits = r.late.attract_waits;
  auto& base = r.base;
  auto& bench = r.early.bench;
  auto& bench_ask = r.early.bench_ask;
  auto& con_keys = r.late.con_keys;
  auto& con_view = r.con_view;
  auto& controls = r.early.controls;
  auto& demo_hold = r.late.demo_hold;
  auto& files = r.early.files;
  auto& first_pictures = r.first_pictures;
  auto& folder_ask = r.folder_ask;
  auto& game_cvars = r.early.game_cvars;
  auto& game_menu = r.early.game_menu;
  auto& game_start = r.early.game_start;
  auto& held = r.late.held;
  auto& input = r.late.input;
  auto& last_pointer = r.late.last_pointer;
  auto& listen = r.early.listen;
  auto& load_ask = r.late.load_ask;
  auto& menu_at_start = r.menu_at_start;
  auto& menu_host = r.menu_host;
  auto& menu_sounds = r.menu_sounds;
  auto& mouse = r.late.mouse;
  auto& next_map = r.early.next_map;
  auto& on_title = r.on_title;
  auto& paused_before_menu = r.late.paused_before_menu;
  auto& picture = r.early.picture;
  auto& play_ask = r.early.play_ask;
  auto& playback = r.early.playback;
  auto& px_per_unit = r.px_per_unit;
  auto& queue = r.late.queue;
  auto& remote = r.early.remote;
  auto& end_bench = r.end_bench;
  auto& set_faders = r.set_faders;
  auto& save_settings = r.save_settings;
  auto& start_attract = r.start_attract;
  auto& demo_before = f.demo_before;
  auto& joined_before = f.joined_before;
  auto& map_before = f.map_before;
  auto& t = f.t;
  auto& wall = f.wall;
  auto& was_open = f.was_open;
  auto& watched = f.watched;
  bool page_escape = false;  // ESCAPE was the page's own
  if (f.page != nullptr && !con_keys.held && !was_open) {
    cl::PageInput in{.queue = &queue, .held = &held, .width = r.w, .height = r.h, .t = t};
    in.pointer = mouse.pointer();  // a held pointer is frozen: the page then reads only the keys
    if (in.pointer) {
      in.pointer_x = input.pointer_x * px_per_unit;
      in.pointer_y = input.pointer_y * px_per_unit;
    }
    page_escape = f.page->page_input(in);
  }
  {
    using ge::platform::Key;
    ge::ui::MenuInput mi;
    if (!con_keys.held && was_open) {
      // the browser's keys (1 to 9 the saved filters), DEMOS, the quit box's Y and N, the
      // screenshots page's O (show in Finder)
      ge::platform::menu_keys(input, "bcefghjklmnopqtuvxy123456789", mi);
      if (input.tapped(Key::space) && (game_menu.in_demos() || game_menu.in_servers()))
        mi.letter = ' ';  // the board; the server's map and scores
      if (game_menu.in_demos()) {
        const auto hit = [&input](uint8_t usage) { return input.pressed[usage]; };
        game_menu.set_list_keys({.tab = input.tapped(Key::tab),
                                 .page_up = hit(75),
                                 .page_down = hit(78),
                                 .home = hit(74),
                                 .end = hit(77),
                                 .wheel = -static_cast<int>(held.mouse.wheel_y)});
      }
      if (game_menu.wants_text()) cl::type_in_row(queue, held, con_keys.paste, mi);
      if (mouse.pointer()) {  // a held pointer is frozen: the menu then reads only the keys
        mi.pointer_x = input.pointer_x * px_per_unit;
        mi.pointer_y = input.pointer_y * px_per_unit;
        mi.pointer_moved = mi.pointer_x != last_pointer.x || mi.pointer_y != last_pointer.y;
        last_pointer = {mi.pointer_x, mi.pointer_y};
        mi.click = held.mouse.buttons.went_up(0);
        mi.pointer_held = held.mouse.buttons.down(0);  // the setup page's figure turned
      }
    }
    menu_host.server = cl::listen_settings(listen, base.game);
    if (!menu_host.tone)
      menu_host.tone = [&world = r.world, &picture](float rgb[3]) {
        cl::world_tone(world.get(), picture, rgb);
      };
    menu_host.in_level = (listen.server || remote.active) && !attract;  // ESCAPE's in-game page
    menu_host.escape_held = ge::input::key_held(held, ge::input::key::escape);  // held: the menu
    cl::screens_frame(game_cvars.screens,  // F1: the layout; ESCAPE puts it away first
                      ge::input::key_held(held, 58) ? (bench.active ? 2 : 1) : 0,
                      menu_host.screen_up, picture.view_size, !con_keys.held, &controls);
    const cl::ViewRect box = cl::screens_view_box(game_cvars.screens, r.w, r.h);
    picture.view_box = {box.x, box.y, box.w, box.h};
    // Nothing loaded in a game whose menu stays (`menu_stays`): closed, it opens again. A game's
    // start does not hold it back: the start's console is let go once the menu is up
    // (game_start.hpp), so waiting on it left the console's backdrop up for the whole hold.
    const bool idle = adapter.game != nullptr && adapter.game->menu_stays && !listen.map &&
                      !remote.active && !bench.active && !play_ask && !attract_asked &&
                      !cl::cinematic_on(listen.film) && next_map.empty() && load_ask.empty() &&
                      folder_ask.empty() && !r.tv_watch.asked();
    menu_host.stays = idle;
    // A benchmark's Escape stops the run (below) and opens nothing.
    const bool at_start = !first_pictures.valid() && std::exchange(menu_at_start, false) &&
                          !game_menu.asking() &&  // a question is up: it would be closed
                          !remote.active &&       // a server joined meanwhile: its level, no menu
                          (!bench.active || attract);  // nor over a demo asked for
    const bool opening = (!con_keys.held && !was_open && !page_escape &&
                          (!bench.active || watched) && input.tapped(Key::escape)) ||
                         at_start || (idle && !was_open);
    const bool load_menu = cl::keep_autosave(listen, files);  // Quake II's; a death's ask
    if (opening || load_menu || game_menu.toggling())         // the slots' lines read again
      menu_host.saves = cl::save_slot_labels(
          files, shooters_edge::menu::slot_names(shooters_edge::menu::table_of(menu_host)));
    game_menu.update(mi, opening, menu_host, wall);
    if (at_start && !menu_host.game_open && game_menu.open())  // the first run: no game yet
      game_menu.show_setup(menu_host, main_window::setup_note(r));
    if (load_menu) game_menu.show(menu_host, "load");
    if (watched && !attract && !was_open &&
        game_menu.open()) {  // (Escape or `togglemenu`): held behind it
      paused_before_menu = playback.paused;
      playback.paused = true;
    }
    cl::keys_to_menu(game_menu, menu_host, queue, held);  // CUSTOMIZE CONTROLS' key
    // The clicks (and a mod's own menus' sounds), from the game's recordings, at its volume.
    set_faders();
    cl::play_menu_frame(menu_sounds, game_menu, adapter, files, cl::kDemoVolume);
    r.early.demos.frame(!game_menu.open() && !attract &&
                        (listen.server || remote.active || bench.active));
    if (std::string demo = game_menu.take_demo(); !demo.empty()) {  // DEMOS: checked, played
      bench_ask = std::move(demo);
      r.early.demo_start = game_menu.take_demo_start();
      r.early.with_ask = cl::files_to_join(game_menu.take_demo_copies());
      play_ask = true;
    }
    if (was_open && !game_menu.open()) {
      if (watched && !attract) playback.paused = paused_before_menu;  // the demo plays on
      if (std::exchange(attract_waits, false) && next_map.empty() && !listen.map && !bench.active)
        start_attract();
      save_settings();   // what the menu changed is kept
      on_title = false;  // the title's menu closed: the map is played (once it has loaded)
    }
  }
  if (std::exchange(r.early.demo_noted, game_menu.open()) != game_menu.open() && game_menu.open())
    note_watched(r);  // DEMOS over it says where it is
  // Something else asked for while a played demo is up (a map, a save, a game folder, a server,
  // another demo): the demo stops (a title demo about to start is not started).
  const cl::AskedElsewhere elsewhere_ask{next_map != map_before, !load_ask.empty(),
                                         !folder_ask.empty(), remote.active && !joined_before,
                                         bench_ask != demo_before};
  if (cl::menu_gives_way(elsewhere_ask, attract_asked, game_menu.in_servers())) game_menu.hide();
  if (watched && cl::demo_gives_way(elsewhere_ask)) {
    bench.quit_after = false;  // `-playdemo`'s window stays for what was asked
    if (!end_bench("the player asked for something else", t, true)) return exit_with(1);
    game_menu.hide();
  }
  if (attract_asked && !bench.active && cl::demo_gives_way(elsewhere_ask)) {
    if (bench_ask == demo_before) bench_ask.clear();  // another demo asked for plays instead
    attract_asked = false;
    play_ask = !bench_ask.empty();
    if (std::exchange(demo_hold, false) && !game_start.loading) con_view.set_full(false);
  }
  return kGoOn;
}

}  // namespace shooters_edge::client::detail::main_window
