// THE WINDOW'S FRAME (main.cpp's run_main): one pass of its loop over the frame's state
// (main_internal.hpp's MainRun): the console and the pacing, the input read, the menu, the mouse,
// the lobby's keys, the asks, the microphone, a joined server's step, then the stage that draws
// it (main_watch.cpp for a demo or a joined game, main_own.cpp for the window's own world).
//
// ge:summary One frame of the window's loop: pacing, input, menu, mouse, asks, joined step, stage
// ge:keywords main-frame frame-loop window-frame main-stages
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
#include "platform/screen_settings.hpp"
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
#include "shooters_edge/client/window/manual.hpp"
#include "shooters_edge/client/window/settings.hpp"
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
namespace main_window = shooters_edge::client::detail::main_window;
namespace se = shooters_edge::hud;
namespace sn = shooters_edge::net;
namespace slm = shooters_edge::livemap;
namespace sp = shooters_edge::profiles;
using CArgs = ge::console::Args;
using Con = ge::console::Console;
}  // namespace

FrameEnd main_frame(MainRun& r) {
  auto& commands = r.commands;
  auto& router = r.router;
  auto& devices = r.devices;
  auto& frame_start_ns = r.frame_start_ns;
  auto& game_t = r.game_t;
  auto& gate = r.gate;
  auto& vendor = r.vendor;
  auto& idle = r.idle;
  auto& last = r.last;
  auto& latency_applied = r.latency_applied;
  auto& vsync_applied = r.vsync_applied;
  auto& longest = r.longest;
  auto& selecting_text = r.selecting_text;
  auto& text_on = r.text_on;
  auto& stop_demo = r.stop_demo;
  auto& attract_at_start = r.attract_at_start;
  auto& speaker = r.speaker;
  auto& title = r.title;
  auto& configure_surface = r.configure_surface;
  auto& to_server = r.to_server;
  auto& adapter = r.adapter;
  auto& args = r.args;
  auto& attract = r.late.attract;
  auto& attract_asked = r.late.attract_asked;
  auto& back_to_listen = r.back_to_listen;
  auto& bench = r.early.bench;
  auto& bench_ask = r.early.bench_ask;
  auto& bench_map = r.bench_map;
  auto& con_keys = r.late.con_keys;
  auto& con_look = r.early.con_look;
  auto& con_view = r.early.con_view;
  auto& console = r.early.console;
  auto& controls = r.early.controls;
  auto& copy_in = r.copy_in;
  auto& demo_hold = r.late.demo_hold;
  auto& demo_shown = r.late.demo_shown;
  auto& device = r.device;
  auto& end_bench = r.end_bench;
  auto& files = r.early.files;
  auto& first_pictures = r.first_pictures;
  auto& focused = r.focused;
  auto& game_content = r.late.game_content;
  auto& game_cvars = r.early.game_cvars;
  auto& game_menu = r.early.game_menu;
  auto& game_start = r.early.game_start;
  auto& h = r.h;
  auto& held = r.late.held;
  auto& input = r.late.input;
  auto& listen = r.early.listen;
  auto& load_line = r.early.load_line;
  auto& load_pictures = r.load_pictures;
  auto& loader = r.loader;
  auto& measured = r.measured;
  auto& menu_at_start = r.menu_at_start;
  auto& menu_host = r.menu_host;
  auto& mouse = r.late.mouse;
  auto& music = r.early.music;
  auto& next_map = r.early.next_map;
  auto& nquake = r.early.nquake;
  auto& pacing = r.early.pacing;
  auto& picture = r.early.picture;
  auto& play_ask = r.early.play_ask;
  auto& pictures_enhanced = r.pictures_enhanced;
  auto& presented = r.late.presented;
  auto& px_per_unit = r.px_per_unit;
  auto& queue = r.late.queue;
  auto& remote = r.early.remote;
  auto& start_attract = r.start_attract;
  auto& surface = r.late.surface;
  auto& synth = r.early.synth;
  auto& tell = r.tell;
  auto& tv_watch = r.tv_watch;
  auto& under_ear = r.early.under_ear;
  auto& user_info = r.early.user_info;
  auto& view_settings = r.early.view_settings;
  auto& vsync = r.late.vsync;
  auto& w = r.w;
  auto& win = r.early.win;
  auto& window = r.window;
  auto& world = r.world;
  const std::string map_unfed = next_map, demo_unfed = bench_ask;
  commands.feed(console, ge::platform::now_ns());
  const bool map_fed = next_map != map_unfed;     // a map asked for by them is the player's ask
  const bool demo_fed = bench_ask != demo_unfed;  // and a demo
  cl::listen_router(listen, router, static_cast<int64_t>(ge::platform::now_ns() / 1000));
  start_due_bots(r.early);                      // a hosted match's BOTS row: sebot children
  ge::platform::profile_tick(console, pacing);  // `profile N`: before any zone opens
  cl::start_apply_speed(console, game_start);
  view_settings.lerp = picture.lerp_models;  // r_lerpmodels: the held weapon's frames too
  nquake.check(console);  // cfg_nquake turned on (the command line, the console): laid now
  listen.opt.match_unasked = nquake.plays_match(console);
  shooters_edge::look::apply_enhance(picture, console.cvars());  // r_enhance 0: none of it
  music.held = cl::cinematic_on(listen.film);  // a movie's own sound: `ogg play` refused meanwhile
  ge::audio::music_frame(music, synth, console);
  cl::directed_music_frame(r.directed, music, synth);  // what the game directs itself
  const bool two_ears = ge::platform::two_ears_on(win);
  cl::hear_swap(synth, under_ear, win.swap_stereo);  // s_swapstereo
  cl::hear_ears(synth, under_ear, two_ears);         // s_hrtf
  picture.q2fx.plain_stereo = !two_ears;             // al_merge_looping 1 merges only then
  if (std::exchange(attract_at_start, false) && !remote.active && next_map.empty() &&  // +map
      bench_ask.empty() &&  // nor +playdemo
      !start_attract())
    next_map = game_content.first_map;
  else if (attract_asked && std::exchange(menu_at_start, false))  // as SELECT GAME starts one
    cl::start_begin(game_start, con_view, console, game_t,
                    cl::start_pack_lines(cl::archive_paths(files), args.basedir));
  if (cl::arrived(first_pictures, measured))
    pictures_enhanced = use_pictures(r, first_pictures.get(), true);
  if (!first_pictures.valid() && picture.ce.pictures != pictures_enhanced)
    pictures_enhanced = load_pictures(false);
  // The frame's pacing BEFORE its input is read, so the input is as fresh as the waits allow:
  // the GPU's queue down to the frame latency, then the cap (a timedemo runs unpaced).
  const uint64_t waits_ns = ge::platform::now_ns();
  if (vsync) {
    GE_ZONE("frame.wait");  // the GPU's queue and the cap: time waited, not spent
    if (pacing.in_force().vsync != vsync_applied || pacing.in_force().latency != latency_applied)
      configure_surface();
    const double gpu_s = gate.wait(*device, latency_applied);
    vendor.before_input(latency_applied == 1);  // the driver starts the frame just in time
    if (r.late.side && latency_applied == 1) {  // Reflex or Anti-Lag on the side's swap chain
      static bool said = false;                 // once: a driver that refuses refuses every frame
      if (std::string why;
          !r.late.side->latency_sleep(surface.side_presenter(), &why) && !std::exchange(said, true))
        out::warn("shooters_edge: the side device's low-latency wait failed (" + why +
                  "); frames go on unpaced by the driver, vid_lowlatency 0 stops asking; skill: "
                  "gpu.");
    }
    frame_start_ns = ge::platform::pace(*window, pacing, gpu_s);
  }
  queue.clear();
  const uint64_t read_ns = ge::platform::now_ns();
  r.early.freeze.waited(1e-6 * static_cast<double>(read_ns - waits_ns));
  ge::platform::poll_input(*window, input, *devices, queue);
  r.early.freeze.read(1e-6 * static_cast<double>(ge::platform::now_ns() - read_ns));
  // The player's controls recorded or played back, and the game's clock (main_controls.cpp).
  const uint64_t now = r.deck.frame(ge::platform::now_ns(), input, queue);
  const int64_t ahead_ns = static_cast<int64_t>(now) - static_cast<int64_t>(ge::platform::now_ns());
  const bool replayed = r.deck.playing();
  if (!replayed) {
    r.early.listen.by_picture = r.early.remote.by_picture = false;
    if (std::exchange(r.late.parts_lent, false)) r.early.controls.held_parts = false;
  }
  if (std::exchange(r.late.play_begins, false)) last = now;  // no time before its first picture
  if (ge::platform::alt_enter(input, console))               // not the menu's ENTER too
    input.pressed[static_cast<size_t>(ge::platform::Key::enter)] = false;
  const double frame_s = static_cast<double>(now - last) * 1e-9;
  // The game's time: whole refreshes at vsync (vid_steady: even motion); a timedemo's measured, and
  // so is a frame of controls recorded or played: the same lengths, whatever screen shows them.
  const double wall =
      vsync && !replayed && !r.deck.recording() ? ge::platform::game_dt(pacing, frame_s) : frame_s;
  game_t += wall;
  const double t = game_t;
  last = now;
  if (presented > 0) longest = std::max(longest, frame_s);
  if (input.quit) {
    r.early.quit = true;  // the window closed: f_exit and the save after the loop, as for `quit`
    return kStop;
  }
  ge::platform::follow_window_cvars(*window, win, speaker.get(), &console);  // and s_device
  cl::follow_display_hdr(*window, surface);  // its white and room move with the window
  ge::input::update(held, queue);
  // What the console and menu ask this frame, against before (a demo held behind it, below).
  const std::string map_before = map_fed ? map_unfed : next_map;
  // A title demo asked for and not started yet; any other demo waiting is the player's ask, also
  // one from the command line or a commands file, which run before this.
  const std::string demo_before =
      cl::demo_asked_before(bench_ask, demo_unfed, demo_fed, attract_asked);
  const bool joined_before = remote.active;
  if (!remote.active) r.late.connection = {};  // the next server's line is judged anew
  // A game's own page over the level has every key and the pointer (game_screen.hpp).
  cl::GameScreen* const page = (listen.map || remote.active) && !bench.active
                                   ? cl::page_screen(game_cvars.screens)
                                   : nullptr;
  const bool page_up = page != nullptr;
  // A menu or a page has the keys: only F1..F12 run their binds, and none under a page.
  con_keys.menu = game_menu.open() || page_up;
  con_keys.taken = cl::lobby_taken_keys(listen);  // the lobby's keys press no pack bind
  // Nor on a row waiting for the key to bind: F6 bound there does not also save.
  if (game_menu.open() ? game_menu.waiting_key() : page_up) cl::page_takes_keys(con_keys.taken);
  // A recorded frame's keys count for the part of it they were held there, whatever it takes here.
  controls.played_at_ns = replayed ? ge::console::steady_now_ns() : 0;
  controls.played_long_ns = replayed ? static_cast<int64_t>(wall * 1e9) : 0;
  ge::ui::feed_console(console, con_view, queue, con_keys);
  // The classic HUD prints its notices as the games did, on the console's own notify lines in its
  // letters, gone at once when their time is up; every other look shows the HUD's feed instead.
  // None over a menu, as in the games: they would stand on its title.
  con_view.set_host_notify(game_menu.open() || se::look_from(r.hud.look) != se::Look::classic);
  // And its centre print the same way, in the console's letters and size (draw_classic_centre).
  r.hud.console_centre = se::look_from(r.hud.look) == se::Look::classic;
  // Quake's tiles beside the bar follow the picture's look (cl_sbar_fill 1: the classic look).
  r.hud.classic_picture = ge::classic::look::look_of(picture) == ge::classic::look::Look::classic;
  r.early.board_view.as_made = r.hud.classic_picture;  // and Quake's scoreboard, faults and all
  // The letters typed: the console's or the chat line's, or those of a menu's row of words.
  if (const bool typing = con_view.typing() || game_menu.wants_text(); typing != text_on) {
    text_on = typing;
    ge::platform::set_text_input(*window, text_on);
  }
  // The console's text selected with the mouse (Command-C copies it, ui/console_keys.hpp).
  ge::ui::select_with_pointer(
      con_view, con_look.on() ? con_look.style : ge::ui::ConsoleStyle{}, w, h,
      input.pointer_x * px_per_unit, input.pointer_y * px_per_unit,
      (input.pointer_buttons & 1u) != 0 && con_view.open() && !game_menu.open(), selecting_text);
  // The main menu: Escape opens it and goes back out of it; while it is up it has the keys and
  // the pointer. Over a played demo it pauses it, the demo's frame the backdrop, and closing it
  // plays on (as it was: a demo paused by hand stays paused).
  const bool was_open = game_menu.open();
  if (shooters_edge::client::WindowFrameGen* fg = r.late.frame_gen.get()) {  // vid_framegen
    fg->want =
        win.frame_gen > 0;  // a frame made only paced, with no menu or console over the world
    fg->allowed = vsync && !was_open && !con_view.open();
    fg->refresh_hz = pacing.refresh;
    fg->pays.always = win.frame_gen_always;
  }
  const bool watched = bench.active && bench.paced;
  if (const FrameEnd end = menu_frame(
          r, MenuFrame{demo_before, joined_before, map_before, t, wall, was_open, watched, page});
      end.kind != FrameEnd::on) {
    if (end.kind == FrameEnd::exit) return end;
    return kNextFrame;
  }
  // The mouse is the look's whenever the window has the focus: a click on the window or on the
  // app's icon in the Dock takes it, no click in the window needed. Only what `m_release`
  // names lets it go: by default the console, a menu (its pointer hovers and clicks) and a demo
  // watched at its pace (its play bar); without the menu's bit the keys drive the menu.
  if (input.focus_lost) focused = false;
  if (input.focus_gained) focused = true;
  if (input.focus_gained) cl::hook_event(console, "f_focusgained");
  // SHIFT held over a demo playing at its pace takes the mouse for free look (demo_free_look).
  const bool shift_look = bench.active && bench.paced && !remote.active && !con_view.open() &&
                          !game_menu.open() &&
                          (ge::input::key_held(held, ge::input::key::left_shift) ||
                           ge::input::key_held(held, ge::input::key::right_shift));
  const ge::input::CaptureFacts facts{
      .focused = focused &&
                 cl::takes_mouse(game_cvars.session,
                                 ge::platform::grab_allowed(win, ge::platform::covers_screen(win))),
      .console = con_view.open(),
      .menu = game_menu.open() || page_up,
      .watching = bench.active && bench.paced && !shift_look};
  if (page_up) page->pointer_worn = game_menu.pointer() != nullptr;
  // Over a demo or TV the pointer goes away with the play bar, and a move brings both back. A
  // server's spectator whose mouse is not held (`m_grab 0`) has it rest the same way.
  const bool over_game = !facts.console && !facts.menu;
  const bool pointer_away =
      over_game && (facts.watching ? !cl::playback_pointer_shown(r.early.playback, t)
                                   : remote.active && sn::remote_watching(remote) &&
                                         !cl::playback_pointer_seen(
                                             r.early.playback, input.pointer_x * px_per_unit,
                                             input.pointer_y * px_per_unit, t));
  mouse_frame(r, facts, pointer_away || (page_up && page->page().own_pointer));
  if (const std::string froze = r.early.freeze.frame(
          {.frame_s = frame_s,
           .in_level = world != nullptr && (listen.map || remote.active) && !bench.active &&
                       !cl::busy(loader),
           .screen_changing = ge::platform::screen_settling(win, ge::platform::now_ns()),
           .fire = cl::fire_held(r.early.controls),
           .focused = focused,
           .mouse_held = mouse.held,
           .mouse_moved = std::ranges::any_of(queue.events,
                                              [](const ge::input::Event& e) {
                                                return e.type == ge::input::EventType::mouse_motion;
                                              }),
           .events = queue.events.size()});
      !froze.empty() && !replayed)  // a play-back's frames are as long as the recorded ones
    console.print(froze);           // the frame before this one stood still
  // The lobby's keys every frame, a server's joined as the window's own: F1 ready or break, F2
  // the other team, F4 the warmup or the screen, there F5 and F6 a bot more or less, ENTER start.
  {
    using ge::platform::Key;
    const bool keys = !con_keys.held && !con_view.open() && !game_menu.open() && !page_up;
    const auto tap = [&](Key k) { return keys && input.tapped(k); };
    const cl::LobbyKeys k{tap(Key::f1), tap(Key::f2), tap(Key::f4),
                          tap(Key::f5), tap(Key::f6), tap(Key::enter)};
    cl::lobby_keys(listen, k, to_server);
  }
  const bool captured = mouse.held;  // a recipe (-recipes) plays with the pointer free too
  const bool playing =
      !(con_keys.held || (!captured && !args.recipes && !replayed) || was_open || page_up);
  const ge::input::InputState& played = playing ? held : idle;
  // The keys set to toggle (cl_crouch_toggle ...): how the player stood in the last frame drawn.
  const cl::RemixFiles& remixed = r.late.remix;
  cl::stand_keys(controls, cl::key_footing(r.early.chat.status, adapter.game->id,
                                           remixed.state.on ? remixed.body : std::string_view(),
                                           bench.active || sn::remote_watching(remote),
                                           remote.active ? -1 - remote.levels : listen.entries));
  // The mouse's buttons and wheel to the game's binds (the keyboard's went with the console's
  // keys above); the moves let go while the menu or the console has the keys.
  if (playing && !game_menu.open()) {
    cl::mouse_to_binds(console, held, &queue);
  } else {
    cl::release_buttons(controls);
  }
  if (input.resized) {
    w = input.width_px;
    h = input.height_px;
    if (vsync) {
      configure_surface();
    } else {
      surface.configure_unlocked(*device, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
    }
    if (world)
      cl::resize_world(*device, *world, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
    cl::resize_world(*device, *title, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
  }
  // A server left: the single player program's packs again, before a map asked for is read.
  const auto own_program = [&r, &remote, &bench] {
    if (!remote.active && !bench.active && r.early.files.multiplayer) mount_program(r, false);
  };
  own_program();
  if (const FrameEnd end = asks_frame(r, AsksFrame{t}); end.kind != FrameEnd::on) {
    if (end.kind == FrameEnd::exit) return end;
    return kNextFrame;
  }
  // A game started: its console let go once its recording is seen, its map is in or a TV is joined.
  cl::start_step(
      game_start, con_view, t,
      (attract && bench.active && demo_shown) || listen.map || game_menu.open() || tv_watch.on);
  mic_frame(r, t);  // the microphone, read into a server joined or the match here
  cl::local_frame(cl::local_server(), console,
                  ahead_ns);  // the game's own server in the window, if any
  auto joined = sn::RemoteStep::waiting;
  if (remote.active || (bench_map && !bench.active)) {
    const bool hands = playing && !game_menu.open();
    remote.speedjump_view = user_info.speedjump_view;  // cl_speedjump_view, live
    cl::Moves moves = hands ? cl::button_moves(controls) : cl::Moves{.caught = true};
    if (remote.active) {  // weapon groups, quick weapon: the server's last word (quick_fire.hpp)
      se::Status said = cl::demo_status(remote.demo.state, t);
      if (const cl::ClientModule* m =
              remote.joined ? cl::client_module(remote.joined->id) : nullptr;
          m != nullptr && m->joined_status != nullptr)
        m->joined_status(remote.demo.state, t, said);
      cl::weapon_moves(controls, adapter.game->weapon_groups, said, t, moves);
    }
    sn::remote_hands(remote, moves, played, controls, wall);
    std::vector<std::string> lines;
    joined = sn::remote_step(remote, wall, lines);
    for (const std::string& line : lines) tell(line, t);
    sn::remote_run_stuffed(remote, console);  // what the server stuffed, run in the console
    if (!remote.active && bench_map && !back_to_listen()) return exit_with(1);
  }
  own_program();
  remote.recording_shown = bench.active && !attract;  // the title's own demo is no watching
  remote.files_coming = !r.folder_ask.empty() || copy_in.running();  // a join waits for the game
  sn::remote_queue_frame(remote, console);                 // `ranked`: the game found is joined
  cl::session_joined(console, game_cvars.session, remote,  // cl_paused ...
                     game_menu.open() || cl::page_stands(game_cvars.screens));
  sn::remote_console_foot(remote, con_view);  // the file coming, its bar, the console held down
  copy_in.show(con_view);                     // the game being copied in, the same way
  if (std::exchange(remote.left, false) && !remote.active && !listen.map && !bench.active &&
      next_map.empty()) {
    if (!start_attract()) next_map = game_content.first_map;
    r.on_title = true;           // read through the stages' run (main_own.cpp)
    menu_host.in_level = false;  // last frame's, when the server was still joined
    game_menu.show(menu_host);   // a server left with no game of our own behind: the title
  }
  const bool drawn_remote = remote.active && (bench_map || joined == decltype(joined)::new_level);
  cl::release_load_line(loader, load_line, con_view, game_start.loading || demo_hold,
                        remote.active || bench.active);
  const bool stop = std::exchange(stop_demo, false);  // `stopdemo` with none playing: nothing
  if (stop && attract_asked && !bench.active) {       // the title's, asked for and not begun
    bench_ask.clear();
    attract_asked = play_ask = false;
    if (std::exchange(demo_hold, false) && !game_start.loading) con_view.set_full(false);
  }
  if (bench.active && (stop || (!bench.paced && input.tapped(ge::platform::Key::escape)))) {
    if (!end_bench(stop ? "stopdemo" : "Escape pressed", t, true)) return exit_with(1);
    return kNextFrame;
  }
  // A live broadcast's blocks onto the demo, played once the lead came (tv_live.hpp); held while
  // the game asked at the start (`+set fs_basegame`) is still being opened, so its map is found.
  if (!r.early.tv_ask.empty()) {  // `watch` in a game with no stream of its own
    if (bench.active && !end_bench("another broadcast", t, true)) return exit_with(1);
    cl::tv_watch_stop(tv_watch);
    tv_watch.node = std::exchange(r.early.tv_ask, {});
    con_view.set_open(false);
    game_menu.hide();  // the wait for it is told over the screen
    r.on_title = false;
  } else if (tv_watch.on && !bench.active && (stop || remote.active)) {
    cl::tv_watch_stop(tv_watch);  // waited for no longer
    remote.left = true;           // with nothing behind it: the title
  }
  const bool live_before = bench.active;
  const bool game_coming = !r.folder_ask.empty() || r.copy_in.running();
  if (std::string why;
      !game_coming &&
      !cl::tv_watch_feed(tv_watch, cl::watched_demo(r.early.playback, bench), now / 1000, why)) {
    if (!end_bench(why, t)) return exit_with(1);
    remote.left = true;  // the title, with nothing behind it
  }
  // The broadcast came in: it takes the screen from a menu the game opened at its start.
  if (!live_before && bench.active && tv_watch.on) game_menu.hide();
  if (films_frame(r, t, wall)) return kNextFrame;  // a film: nothing else is drawn or heard
  // Not begun yet: when it starts, over the game's console background (docs/tv.md). The game of
  // our own behind it waits, neither shown nor heard.
  if (tv_watch.on && !bench.active && !drawn_remote) {
    r.title_frame(t, wall, {}, 0, false, true,
                  cl::tv_waiting_line(tv_watch.live, tv_watch.client.watch, now / 1'000'000));
    ++r.late.presented;
    return kNextFrame;
  }
  if (bench.active || drawn_remote) {
    // A demo, a broadcast or a joined game drawn this frame (main_watch.cpp).
    const FrameEnd end = watch_frame(r, {t, wall, shift_look, joined, drawn_remote});
    if (end.kind == FrameEnd::exit) return end;
    return kNextFrame;
  }
  if (const FrameEnd end = own_frame(r, OwnFrame{played, playing, t, wall, was_open, page_up});
      end.kind != FrameEnd::on) {
    if (end.kind == FrameEnd::exit) return end;
    return kNextFrame;
  }
  return kGoOn;
}

}  // namespace shooters_edge::client::detail::main_window
