// THE FRAME OF A DEMO, A BROADCAST OR A JOINED GAME: one stage of the window's frame loop
// (main.cpp), taken whole when a timedemo or a paced demo plays or a server is joined. Its frames
// are read and stepped (timedemo.hpp, demo_playback.hpp), the world is made for each level it
// enters, the eyes are rebuilt on the recorded or predicted player, and the world, the live map,
// the HUD and the console are drawn and presented; a timedemo draws most frames offscreen.
//
// ge:summary One stage of the window's frame loop: a demo, a broadcast or a joined game read,
// ge:summary stepped, drawn and presented
// ge:keywords watch-frame demo-frame timedemo joined-game frame-loop main-stages
// ge:skill shooter
#include "shooters_edge/client/chat/voices_heard.hpp"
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
#include "shooters_edge/client/demos/demo_ahead.hpp"
#include "shooters_edge/client/demos/demo_check.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/demos/demo_follow.hpp"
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
#include "shooters_edge/client/join/download_box.hpp"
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

// THE PLAYER WATCHED, handed on for controls_record (client/demos/watched_moments.hpp): whose
// movement he goes by and over which map, a server's new frames, and the commands a broadcast has.
void watched_source(MainRun& r, bool drawn_remote) {
  cl::WatchedMoments& to = r.early.watched;
  const sn::Remote& remote = r.early.remote;
  const cl::Demo& d = drawn_remote ? remote.demo : r.early.bench.demo;
  const cl::ClientModule* const m =
      d.state.module != nullptr ? d.state.module : cl::client_module("q1");
  const bool stream = !drawn_remote && r.tv_watch.on;
  to.source(drawn_remote ? "server"
            : stream     ? "stream"
                         : "demo",
            m != nullptr ? m->watched : nullptr, r.bench_map.get());
  if (drawn_remote) {
    const bool his_eyes = sn::remote_watching(remote) && r.early.live_map.fly.p >= 1;
    if (!his_eyes)
      to.nobody();
    else if (d.state.frames != r.late.watched_frames)
      to.frame(d, d.state.time);
    r.late.watched_frames = d.state.frames;
  } else if (stream) {
    cl::LiveCommands& has = r.tv_watch.live.commands;
    to.promises_commands(has.any());
    if (!has.fresh.empty()) to.commands(has.fresh, has.layout());
    has.fresh.clear();
  }
}
}  // namespace

FrameEnd watch_frame(MainRun& r, const FrameNow& f) {
  auto& console = r.early.console;
  auto& files = r.early.files;
  auto& places = r.late.places;
  auto& surface = r.late.surface;
  auto& device = r.device;
  auto& demo_world = r.late.demo_world;
  auto& bench_folder = r.late.bench_folder;
  auto& voice = r.voice;
  auto& tv_watch = r.tv_watch;
  auto& remix = r.late.remix;
  auto& locs_fetched = r.early.locs_fetched;
  auto& live_map = r.early.live_map;
  auto& input = r.late.input;
  auto& hud = r.hud;
  auto& hearing = r.hearing;
  auto& gpu_debug = r.early.gpu_debug;
  auto& free_art = r.free_art;
  auto& demo_level_t = r.late.demo_level_t;
  auto& demo_hold = r.late.demo_hold;
  auto& classic_art = r.early.classic_art;
  auto& bench_off = r.late.bench_off;
  auto& bench_models = r.late.bench_models;
  auto& bench_in_flight = r.bench_in_flight;
  auto& bench_fx_state = r.bench_fx_state;
  auto& bench_fx = r.late.bench_fx;
  auto& bench_demo_fx = r.late.bench_demo_fx;
  auto& attract = r.late.attract;
  auto& adapter = r.adapter;
  auto& world = r.world;
  auto& win = r.early.win;
  auto& view_settings = r.early.view_settings;
  auto& view_from = r.early.view_from;
  auto& told = r.late.told;
  auto& stride_cvars = r.early.stride_cvars;
  auto& shown = r.late.shown;
  auto& death_cam = r.late.death_cam;
  auto& shots = r.shots;
  auto& shot_copy = r.shot_copy;
  auto& screen_graph = r.early.screen_graph;
  auto& render_words = r.early.render_words;
  auto& remote = r.early.remote;
  auto& quit = r.early.quit;
  auto& px_per_unit = r.px_per_unit;
  auto& presented = r.late.presented;
  auto& playback = r.early.playback;
  auto& place_seen = r.late.place_seen;
  auto& picture = r.early.picture;
  auto& pacing = r.early.pacing;
  auto& overlay = r.late.overlay;
  auto& music = r.early.music;
  auto& mouse = r.late.mouse;
  auto& kDemoSettle = r.kDemoSettle;
  auto& in_hand = r.late.in_hand;
  auto& held = r.late.held;
  auto& w = r.w;
  auto& h = r.h;
  auto& game_start = r.early.game_start;
  auto& game_menu = r.early.game_menu;
  auto& game_cvars = r.early.game_cvars;
  auto& free_look = r.late.free_look;
  auto& frame_gpu_ms = r.late.frame_gpu_ms;
  auto& error = r.early.error;
  auto& demo_shown = r.late.demo_shown;
  auto& demo_load = r.demo_load;
  auto& demo_eyes = r.demo_eyes;
  auto& controls = r.early.controls;
  auto& con_view = r.con_view;
  auto& con_look = r.early.con_look;
  auto& chat = r.early.chat;
  auto& camera_cvars = r.early.camera_cvars;
  auto& board_view = r.early.board_view;
  auto& bench_shown_ns = r.late.bench_shown_ns;
  auto& bench_map = r.bench_map;
  auto& bench_ask = r.early.bench_ask;
  auto& bench = r.early.bench;
  auto& attract_waits = r.late.attract_waits;
  auto& args = r.args;
  auto& rebuild_world = r.rebuild_world;
  auto& end_bench = r.end_bench;
  auto& tell = r.tell;
  auto& window_at = r.window_at;
  auto& start_attract = r.start_attract;
  auto& remix_sync = r.remix_sync;
  auto& ready_fx = r.ready_fx;
  auto& present_frame = r.present_frame;
  auto& hud_look = r.hud_look;
  auto& set_faders = r.set_faders;
  auto& behind_movers = r.behind_movers;
  auto& bar_chat_lines = r.bar_chat_lines;
  auto& acquire_frame = r.acquire_frame;
  const double t = f.t;
  const double wall = f.wall;
  const bool shift_look = f.shift_look;
  const auto joined = f.joined;
  const bool drawn_remote = f.drawn_remote;
  std::vector<std::string> said;
  const bool paced = bench.paced || drawn_remote;  // every frame shown, nothing timed
  // r_lerpmove in every mode: a demo's frames and a monster's strides, a server's movers, TV.
  playback.lerp = picture.lerp_move;
  playback.lerp_even = !picture.classic;  // as first made: each move at the recording's own pace
  bench.smooth = remote.lerp = bench.lerp.strides = picture.lerp_move != 0;
  const bool keys_free = !con_view.open() && !game_menu.open();  // else the bar's left alone
  const int zoom = keys_free ? cl::zoom_of(cl::button_moves(controls)) : 0;  // cam_zoomspeed
  const bool watching = !drawn_remote || sn::remote_watching(remote);  // TV, demos, spectating
  if (const int to = slm::watch_keys(live_map, input.pressed, bench.demo.state, tv_watch.on,
                                     keys_free && watching);
      to >= 0)
    cl::follow_slot(playback, bench, to);  // the live map's Space (livemap/watch.hpp)
  // The map's fly (M), stepped for a joined game's spectator too: at rest it says he looks through
  // the player's eyes, and the weapon in the hand is drawn. A server's clock waits for nobody.
  const double fly_rate = slm::watch_fly_step(live_map, wall);
  playback.rate = drawn_remote ? 1 : fly_rate;
  cl::PlaybackInput keys =
      keys_free ? cl::PlaybackInput{input.pressed, input.pointer_x * px_per_unit,
                                    input.pointer_y * px_per_unit,
                                    (input.pointer_buttons & 1u) != 0, zoom}
                : cl::PlaybackInput{{}, playback.pointer_x, playback.pointer_y, false};
  // Jump, whatever key it is on, once a press: the next player of a joined match.
  const bool jump = controls.buttons.jump != nullptr && controls.buttons.jump->held != 0;
  keys.jump = keys_free && jump && !playback.together.jump_held;
  playback.together.jump_held = jump;
  // Action replays for a person watching, none by itself under a menu, the scores or the live map.
  playback.replays.watched = bench.paced && !drawn_remote && !attract;
  playback.replays.hold = !keys_free || live_map.fly.p < 1 || cl::scores_held(controls) ||
                          cl::team_scores_held(controls);
  if (!bench.each_frame)
    bench.each_frame = [&w = r.early.watched](const cl::Demo& d) { w.frame(d, d.state.time); };
  const cl::TimedemoStep step =
      drawn_remote  ? (joined == decltype(joined)::new_level ? cl::TimedemoStep::new_level
                                                             : cl::TimedemoStep::frame)
      : tv_watch.on ? cl::watch_live_step(playback, bench, tv_watch.live, tv_watch.client.watch,
                                          keys, w, h, wall, t, said, error)  // as a demo is
      : bench.paced ? cl::playback_step(playback, bench, keys, w, h,
                                        cl::held_dt(playback, cl::busy(demo_load), !world, wall), t,
                                        said, error)
                    : cl::timedemo_step(bench, error);
  for (const std::string& line : said) console.print(line);
  // A paced demo is drawn between its frames (demo_lerp.hpp), so it moves smoothly.
  const cl::DemoState& ds = drawn_remote ? remote.demo.state : cl::demo_drawn(bench);
  if (cl::demo_fx_jump(playback.jumps, ds, bench_demo_fx, bench_fx_state, bench_fx))
    con_view.clear_notify();  // a jump in time: nothing of the moment left stays
  if (!cl::direct_music(r.directed, music, game_cvars.screens, {.shown = &ds, .t = t}, files))
    cl::demo_music(music, ds);   // the track its server names, unless the game directs its music
  cl::see_from(place_seen, ds);  // where it stands, looks, and what it draws
  const auto see_map = [&] {
    place_seen.map = game_cvars.screen_2d.world = bench_map ? &bench_map->bsp : nullptr;
  };
  see_map();
  // The place names the recording kept (or the server stuffed) are the ones it played with:
  // they stand in for any file while its level lasts.
  if (!ds.places.points.empty() &&
      (place_seen.kept_level != ds.levels || place_seen.kept_count != ds.places.points.size())) {
    place_seen.kept_level = ds.levels;
    place_seen.kept_count = ds.places.points.size();
    places.locs = ds.places;
    places.locs.from = "the recording";
    places.map = ds.map;  // the level's start keeps them (map_started: the same map)
  }
  if (step == cl::TimedemoStep::new_level) {
    std::vector<std::string> lines;
    // Its server's remix: the level read from it. The window's own server of a game whose matches
    // are its own plays the player's own remix (sent as its settings, host_dedicated.hpp), which
    // its info never names: the player's settings go on standing.
    // A level of the game's own is read as it is: its server does the remix.
    const bool own_server = drawn_remote && adapter.game != nullptr && adapter.game->module_rules &&
                            cl::local_is(cl::local_server(), remote.server_name);
    if (own_server)
      told.on = false;
    else
      told.follow(ds.serverinfo);
    cl::cancel_load(demo_load);  // the last level's reads may hold the files replaced here
    remix_sync(true);
    const cl::SearchPath& own =
        told.level_remixed(remix.state.on) && !own_server
            ? files
            : cl::demo_folder(bench_folder, args.basedir, args.game, ds, files, lines);
    for (const std::string& line : lines)  // a server joined plays from what the window has
      if (!drawn_remote) console.print("playdemo: " + line);
    bench_map = cl::load_remixed_map(own, ds.map, &remix, error);
    see_map();  // never the level just freed, which the console may ask before the next frame
    // While the remix is on, the other games' files too, whoever serves the level: another game's
    // map, its players' figure, its sounds.
    const cl::SearchPath& from =
        told.level_remixed(remix.state.on) && !remix.files.vfs.sources.empty() ? remix.files : own;
    if (locs_fetched) places.map.clear();  // the same map, with the file it just fetched
    locs_fetched = false;
    // Its place names, from where it played and the map's own.
    cl::map_started(places, adapter, from, ds.map, bench_map ? &bench_map->bsp.map : nullptr);
    if (!bench_map) {
      const std::string& nowhere = remote.map_nowhere;
      if (!end_bench(drawn_remote && !nowhere.empty() ? nowhere
                                                      : "the demo's map " + ds.map + ": " + error,
                     t))
        return exit_with(1);
      return kNextFrame;
    }
    if (std::string v = cl::map_version(ds.map_checksum, bench_map->file, drawn_remote);
        !v.empty()) {  // a server's other map drops the game; a recording's plays on
      console.print(v);
      if (drawn_remote) console.append("disconnect");
    }
    // A recording's level read ahead: its world made with the model list the level ends with, so
    // nothing is read in the middle of play (a server joined has no ahead to read).
    cl::ModelLoad level_load = cl::demo_models(ds, demo_load);
    std::vector<std::string> ahead;
    if (!drawn_remote) {
      ahead = cl::level_models_ahead(bench.demo);
      level_load.names = ahead;
    }
    if (!rebuild_world(*bench_map, level_load, from, !paced)) return exit_with(1);
    demo_world = true;
    demo_level_t = t;
    bench_models = level_load.names.size();
    bench_fx_state = cl::fx_state_for(&places);  // a new level: nothing burning
    bench_demo_fx = {};
    if (drawn_remote)
      sn::remote_world(remote, &bench_map->spec.models, bench_map->spec.brushes.get(),
                       &bench_map->bsp.map);
    if (paced)
      hearing.level(ds, from, &bench_map->bsp.map, remix.heard, remix.heard_theirs(),
                    remix.heard_things());
  } else if (step != cl::TimedemoStep::frame) {
    const bool next = attract && step != cl::TimedemoStep::error;  // the next one, in turn
    if (!end_bench(step == cl::TimedemoStep::error ? error : "", t, attract)) return exit_with(1);
    // The next one, unless the menu is up: then the loop waits for it to close.
    attract_waits = next && game_menu.open();
    if (next && !quit && !attract_waits && start_attract()) {
      // The next one loads under the console, as the classic games went from demo to demo.
      console.print("Loading " + bench_ask + "...");
      con_view.set_full(true);
      demo_hold = true;
    }
    return kNextFrame;
  }
  watched_source(r, drawn_remote);
  // The server's remix changed during the level (a server joined, or in a recording): worn from the
  // next frame (main_asks.cpp's `remix_sync`), the sounds here once it is.
  if (told.on && told.info != ds.serverinfo) told.follow(ds.serverinfo);
  const bool lent = told.level_remixed(remix.state.on) &&
                    !remix.files.vfs.sources.empty();  // the other games' files too
  const cl::SearchPath& level_files = lent                ? remix.files
                                      : bench_folder.path ? *bench_folder.path
                                                          : files;
  if (paced && bench_map && hearing.heard() != remix.heard)
    hearing.level(ds, level_files, &bench_map->bsp.map, remix.heard, remix.heard_theirs(),
                  remix.heard_things());
  // A client recording's model list may grow after its level started: the world made again
  // (and `r_reload`'s and a typed `sky`'s, read from the files again).
  if (bench_map && std::exchange(render_words.sky_asked, false)) render_words.reload_asked = true;
  const bool remade = bench_map && (cl::remake_asked(playback, render_words.reload_asked) ||
                                    cl::figures_due(world.get(), demo_load, ds, paced));
  if (bench_map && (ds.models.size() > bench_models || remade)) {
    const cl::SearchPath& from = level_files;
    // A timedemo's grown list alone: the models read again in the world drawn, the map kept (a
    // played one reads the whole world on a thread while the last stays drawn).
    std::string grow_error;
    const bool grown = !remade && !paced && world && !cl::busy(demo_load) &&
                       cl::remake_world_models(*device, *world, from,
                                               cl::demo_models(ds, demo_load), grow_error, adapter);
    if (!grown && !rebuild_world(*bench_map, cl::demo_models(ds, demo_load), from, !paced, true))
      return exit_with(1);
    bench_models = ds.models.size();
  }
  if (cl::busy(demo_load) && !cl::step_demo_world(demo_load, window_at(t), false, world))
    return exit_with(1);
  // A joined server's level read with none drawn: its loading page (join_greeting.hpp), over the
  // console held down where the game has no screen of its own for the way in.
  if (!world && drawn_remote && cl::busy(demo_load)) {
    if (!remote.join_shown) con_view.set_full(remote.console_held = true);
    r.title_frame(t, wall, cl::load_caption(demo_load), t - wall);
    ++presented;
    return kNextFrame;
  }
  // A recording's first world in the same way, on Shooter's Edge's loading screen.
  if (!world && paced && !r.early.picture.classic && cl::busy(demo_load)) {
    r.title_frame(t, wall, cl::load_caption(demo_load), t - wall);
    ++presented;
    return kNextFrame;
  }
  if (world) cl::loading_end(r.late.loading);
  if (paced) {  // what the frames read carried: heard, and its lines shown
    set_faders();
    std::vector<std::string> lines;
    std::vector<cl::HeardLine> kinds;  // which are chat (cl_chat_notify, scr_chathud) or quiet
    cl::DemoHeard joined_heard;        // a game joined: what its frames read carried (remote_step)
    if (drawn_remote) {  // the voices he wants to hear, and who is muted on the scoreboard
      cl::drop_voices(remote.ignore, game_cvars.voice_from, remote.demo.state);
      joined_heard = {ds.started, ds.stopped, ds.voice, ds.prints, ds.centre};
    }
    cl::hear_fx(bench_fx, (drawn_remote ? joined_heard : bench.heard).started);  // r_shells
    if (hearing.frame(ds, drawn_remote ? joined_heard : bench.heard, static_cast<float>(wall),
                      lines, hud.centre, &kinds))
      hud.centre_until = t + picture.centre_time;  // scr_centertime
    for (size_t i = 0; i < lines.size(); ++i) {
      if (kinds[i] == cl::HeardLine::quiet)
        console.print_quiet(lines[i]);
      else
        tell(lines[i], t, kinds[i] == cl::HeardLine::chat);
    }
    voice.own_hits = bench_fx_state.own_hits;  // cr_hitsound where the server reports no hits
    voice.frame(remix, cl::demo_voice_standing(ds, voice.clock));  // cr_announcer, cr_hurt...
  }
  // No level of the demo's yet, or no frame has placed the eye in it (it would look at the level
  // from the map's origin, outside it): the last frame stays (a joined game's world is its own).
  // A recording that never places it is drawn after kEyeWait s, as before.
  constexpr double kEyeWait = 3;
  const bool eye_waits = ds.eye_unset && t - demo_level_t < kEyeWait;
  if (!world || (!drawn_remote && !demo_world) || eye_waits) return kNextFrame;
  // Bob, roll and kick rebuilt on the recorded eye; a game joined by its prediction.
  cl::apply_view_cvars(camera_cvars, stride_cvars, shown);
  shown.body = camera_cvars.body;  // v_body, on the figure's build of the game played
  shown.body_build = cl::own_body_of_game(camera_cvars, ds.module != nullptr      ? ds.module->id
                                                        : adapter.game != nullptr ? adapter.game->id
                                                                                  : "q1");
  cl::DemoBody body;
  if (drawn_remote && remote.predicted && !ds.following) {  // a followed player's is his record's
    body.known = true;
    body.velocity = remote.ahead.velocity;
    body.on_ground = remote.ahead.ground >= 0;
  }
  const cl::DemoState& ds_read = drawn_remote ? remote.demo.state : bench.demo.state;
  const ge::shooter::BrushModel* ground =
      bench_map && !bench_map->spec.models.empty() ? &bench_map->spec.models[0] : nullptr;
  cl::third_person_eyes(playback, !drawn_remote || sn::remote_watching(remote), demo_eyes);
  const cl::ViewRect seen = cl::picture_rect(picture, w, h);  // the 3D view's part of the window
  ge::render::FrameView view = cl::demo_eyes_view(
      ds, ds_read, demo_eyes, shown.row, ground, body,
      cl::screens_demo_fov_y(game_cvars.screens, ds, camera_cvars.fov, !drawn_remote, seen.w,
                             seen.h, shown.row.fov_y),  // fov, as on a map played here
      drawn_remote      ? t
      : bench.clock < 0 ? ds.time
                        : bench.clock,
      drawn_remote ? t : playback.fx_t);
  const bool was_free = free_look.held;  // SHIFT lets go of the player and takes him back
  cl::free_look_step(free_look, shift_look && mouse.held, held.mouse.dx, held.mouse.dy, controls);
  if (free_look.held != was_free)
    cl::hook_event(console, free_look.held ? "f_freeflyspectate" : "f_trackspectate");
  cl::free_look_apply(free_look, view);
  const double own_behind =  // cam_chase: the player's own view from behind him
      demo_eyes.behind > 0
          ? 0
          : cl::third_person_view(game_cvars.session, view, ground,
                                  behind_movers(bench_map ? &bench_map->spec.models : nullptr));
  // v_deathcam rides his head while the view is his own eyes: dead, his body drawn to fall
  // (whether he wears one, as of the last frame's effects).
  const bool own_eyes =
      !free_look.held && demo_eyes.behind <= 0 && own_behind <= cl::kOwnFigureUnits;
  const cl::DeathScene last_death{.entity = bench_fx.has_own ? bench_fx.own.entity : 0,
                                  .dead = bench_fx.own_dead,
                                  .own = bench_fx.has_own ? &bench_fx.own : nullptr,
                                  .models = &cl::world_models(*world)};
  bench_demo_fx.draw_own =
      demo_eyes.behind > 0 || own_behind > cl::kOwnFigureUnits ||
      (own_eyes && cl::death_view_draws_own(game_cvars.session.death_cam, last_death));
  bench_demo_fx.own_alpha = demo_eyes.behind > 0 ? 1 : float(cl::own_figure_alpha(own_behind));
  // His own body from his eyes (v_body): none while a camera behind draws the whole figure.
  bench_demo_fx.body = bench_demo_fx.draw_own || own_behind > 0 ? cl::OwnBodyCut{} : demo_eyes.body;
  view.frame = static_cast<uint64_t>(presented);
  cl::from_above(*world,
                 watching && slm::watch_fly_view(live_map, view, w, h, playback.bar_bottom_px));
  overlay.begin(w, h);
  if (watching && bench_map)  // the live map under the HUD: watching, never playing
    slm::watch_frame(live_map, bench_folder.path ? *bench_folder.path : files, bench_map->file, ds,
                     overlay, w, h, playback.bar_bottom_px);
  if (own_eyes) voice.draw_hurt(overlay, w, h);  // cr_hurt's blood on his view, under the HUD
  se::Status hud_status = cl::demo_status(ds, t);
  if (bench_map) cl::demo_liquid(hud_status, ds, bench_map->bsp.world);  // off the level
  if (drawn_remote) {
    cl::team_frame(console, chat, hud_status, ds.map, ds.bonuses, &ds);
    cl::hurt_frame(chat, hud, ds.blows_taken,
                   ds.blows.empty() ? ge::shooter::Vec3f{} : ds.blows.back().from);
  }
  if (drawn_remote) cl::group_status(controls.groups, hud_status, t);  // the weapon group
  cl::overlay_frame(cl::game_hud(hud, *adapter.game), ds_read, places,
                    !drawn_remote || sn::remote_team_overlay_allowed(remote),
                    !drawn_remote || sn::remote_watching(remote));
  // A game's own bar: its crosshair as on a map played here, moved up with the view while Quake's
  // bar stands over its HUD (as of the last frame drawn), in the 480 lines it is placed by.
  const ge::hud::CrosshairSettings* cross = cl::shown_crosshair(hud);
  ge::hud::CrosshairSettings risen;
  if (cross != nullptr && hud.layout.view_rise > 0 && h > 0) {
    risen = *cross;
    risen.offset[1] -= double(hud.layout.view_rise) * 480 / h;
    cross = &risen;
  }
  cl::GameScreen* own_bar = cl::draw_recorded_bar(  // its own bar, the centre in its letters
      game_cvars.screens, overlay, ds_read, drawn_remote ? sn::remote_net(remote) : nullptr,
      sn::remote_unanswered(remote), t, w, h,
      t < hud.centre_until ? std::string_view(hud.centre) : std::string_view(), cross);
  cl::own_screen_says(hud, own_bar);
  // How far the view stands over the classic status bars: measured as they are drawn, as the chat
  // lines draw the same layout again.
  double over_bars = 0;
  if (own_bar == nullptr) {  // the HUD as on a map played here (scr_draw2d, scr_timegraph)
    playback.bar_bottom_px =
        cl::draw_status_2d(overlay, hud, hud_status, cl::hud_art_of(files, classic_art, free_art),
                           hud_look(), game_cvars.screen_2d, screen_graph, t, w, h);
    over_bars = se::view_over_bars(hud, h);
    cl::draw_classic_centre(overlay, hud, con_view, con_look, game_cvars.screen_2d, t);
  } else {
    if (cl::draw_status_over(overlay, hud, own_bar->worn_over(), game_cvars.screen_2d, w, h))
      over_bars = se::view_over_bars(hud, h);
    else
      hud.layout.view_rise = 0;
    bar_chat_lines(*own_bar, hud_status);
  }
  if (drawn_remote && !cl::busy(demo_load)) remote.drawn_level = ds.levels;  // he enters it now
  cl::draw_watched_screens(overlay, ds, game_menu.art(), w, h, win.print_speed, controls,
                           board_view, se::status_bar_unit(hud),
                           cl::shows_scores(game_cvars.screen_2d), win.level_stats);
  if (bench.active && bench.paced && !attract && !game_menu.open())  // none on a game joined
    cl::playback_draw(overlay, playback, bench, w, h, t);
  const ge::hud::NetHistory* packets = drawn_remote ? sn::remote_net(remote) : nullptr;
  r.late.connection.follow(packets, ds.levels, remote.standing, wall);
  cl::draw_corners(overlay, w, h, pacing, hud.readouts, cl::corner_readings(nullptr, t), packets,
                   &r.late.connection);
  cl::draw_trouble_icons(overlay, w, h, cl::hud_art_of(files, classic_art, free_art), pacing.times,
                         win.show_turtle, sn::remote_net_trouble(remote));
  // The hit mark of the player whose eyes these are: afresh on a level, a jump or another player.
  const int64_t hits_of = (int64_t{ds.levels} + playback.jumps) * 64 + ds.player;
  r.late.hit_mark.frame(game_cvars.hit_marks, hits_of, ds.hits, cl::hit_heard(remix, ds.module), t,
                        r.early.synth);
  r.late.hit_mark.draw(overlay, game_cvars.hit_marks, hud,
                       game_cvars.screen_2d.draw2d > 0 && !free_look.held && !ds.intermission, t, w,
                       h);
  voice.draw(overlay, w, h);  // cr_awards' medal (remix_medals.hpp)
  if (paced) {                // a demo watched or a game joined: the menu and the console over it
    if (drawn_remote) cl::draw_screens_page(game_cvars.screens, overlay, t, w, h);
    game_menu.draw(overlay, w, h, t);
    con_view.frame(wall);
    cl::draw_console_shown(gpu_debug.shot.hiding(), overlay, con_view, con_look, r.late.loading, w,
                           h, t);
    cl::draw_download_box(overlay, game_menu.art(), remote.coming, picture.classic, w, h);
  }
  // Every frame is drawn, but only one in kBenchShowNs is shown, the rest offscreen in the
  // surface's format: a window's present waits for the display (macOS's compositor hands an
  // image back once a refresh), so a rate timed through it is the display's, offscreen ours.
  const uint64_t frame_ns = ge::platform::now_ns();
  wgpu::TextureView target;
  const bool show = paced || frame_ns - bench_shown_ns >= kBenchShowNs;
  if (show) target = paced ? acquire_frame() : surface.acquire(*device);
  if (target) {
    bench_shown_ns = frame_ns;
  } else {
    if (bench_off.width != static_cast<uint32_t>(w) || bench_off.height != static_cast<uint32_t>(h))
      bench_off = ge::gpu::create_target(*device, "benchmark frame", static_cast<uint32_t>(w),
                                         static_cast<uint32_t>(h), surface.format());
    target = bench_off.view;
  }
  // Its entities, other players and effects (its explosions, trails, hits, beams).
  ready_fx(bench_fx_state);
  bench_fx_state.lent = cl::world_lent(world.get());
  bench_fx_state.models = &cl::world_models(*world);
  bench_fx_state.on = slm::watch_fx(live_map, cl::fx_switches(picture));
  const double fx_dt =  // the demo's own clock: it stands while the demo is held
      cl::playback_fx_step(playback, !drawn_remote && bench.paced && !tv_watch.on, wall);
  const double fx_t = playback.fx_t;
  // A joined game's effects are born on this clock, so the world is drawn on it too: the wall
  // clock runs ahead of it by every moment spent outside this stage (the menu before the join),
  // and an explosion drawn on the wall clock would be over before its first frame.
  if (drawn_remote) view.time_s = fx_t;
  // His own shots from the gun he moved, while the view is his eyes (own_shots.hpp).
  bench_fx_state.jolt = &demo_eyes.jolt;  // v_jolt: the blasts felt
  bench_fx_state.held = (watching && live_map.fly.p < 1) || demo_eyes.behind > 0 || own_behind > 0
                            ? nullptr
                            : &view_settings;
  cl::demo_fx_step(ds, bench_demo_fx, bench_map.get(), view, bench_fx_state, fx_t, fx_dt, bench_fx);
  {  // v_deathcam: dead, the eyes on his head (death_view.hpp)
    const int entity = bench_fx.has_own ? bench_fx.own.entity : 0;
    const cl::DeathScene death{.entity = entity,
                               .dead = bench_fx.own_dead,
                               .own = bench_fx.has_own ? &bench_fx.own : nullptr,
                               .models = bench_fx_state.models,
                               .fallen = &bench_fx_state.models->fallen.bodies,
                               .things = cl::death_view_drawn(death_cam)};
    const int mode = own_eyes ? game_cvars.session.death_cam : 0;
    bench_fx.own_body = cl::death_view_wants_body(mode, bench_fx.own_dead);
    bench_fx.own_head = &death_cam.drawn;
    cl::death_view(death_cam, mode, death, fx_t, view);
  }
  bench_fx.xray = watching ? &playback.xray : nullptr;  // demo_xray: never a live player's
  // See-through liquids on a joined server where its `watervis` allows; a demo always may.
  bench_fx.see_through = !drawn_remote || shooters_edge::look::watervis_allowed(ds.serverinfo);
  bench_fx.fullbright_cap =
      drawn_remote ? shooters_edge::look::fullbright_allowed(ds.serverinfo) : 1;
  const auto set = hand_set(r);
  // The quick weapon's preview held in place of the game's weapon (quick_fire.hpp).
  in_hand.show = drawn_remote ? cl::quick_show(controls.quick, cl::demo_status(ds, t), t) : -1;
  in_hand.recording = watching;  // r_viewmodel_lastfired
  // The classic look's weapon moves as the game first moved it (view/hand.hpp).
  view_settings.classic = ge::classic::look::look_of(picture) == ge::classic::look::Look::classic;
  view_settings.classic_lift = shooters_edge::view::classic_gun_lift(hud.viewsize);
  cl::watch_hook(in_hand.hook, bench_fx_state, fx_t);  // our grapple while his hook is out
  auto hand =
      cl::step_demo_held(ds, in_hand, view_settings, set.models, view, fx_t, fx_dt, &demo_eyes);
  if (drawn_remote) cl::quick_hand(controls.quick, hand);
  {
    const shooters_edge::hud::Status status = cl::demo_status(ds, t);
    cl::lend_hand(
        r.late.lent_hand, set.names,
        {body.known ? body.velocity : ds.velocity, !body.known || body.on_ground, &status},
        world.get(), view, fx_t, hand, bench_fx);
  }
  // The hand's flash lit, its fire and cases, as on a map played here (r_muzzleflash...).
  cl::hand_fx(bench_fx_state, set.fire, hand, picture.muzzle_flash == 1, view.time_s, fx_t,
              bench_fx, nullptr, SIZE_MAX,
              view_settings.classic ? cl::held_name(set.names, hand) : std::string_view());
  cl::own_muzzle_fx(r.late.own_hand, cl::fx_of(adapter.game->id), cl::world_own_muzzle(world.get()),
                    view, bench_fx_state, bench_fx);
  view.shift_y = over_bars;  // the view over the classic bars
  auto* gun =
      (watching && live_map.fly.p < 1) || demo_eyes.behind > 0 || own_behind > 0 ? nullptr : &hand;
  bench_fx.glass_guns = cl::glass_guns_now(r.late.glass_guns, world.get(), gun);
  cl::apply_view_from(view_from, view, std::string(adapter.game->id) + " " + ds.map,
                      drawn_remote && sn::remote_playing(remote));
  cl::draw_world(*device, *world, view, bench_fx, gun, fx_dt, overlay, target);
  cl::watch_passes(r.early.freeze, cl::world_stats(*world));
  frame_gpu_ms = cl::after_world_frame(*world, gpu_debug.watch, game_menu.quality_auto(), wall,
                                       console, w, h);  // as on a map played here
  ge::render::speeds_frame(r.early.speeds_watch, r.early.speeds, cl::world_stats(*world), wall,
                           console);  // r_speeds
  if (!paced && bench.skip == 0) cl::record_span(*world, bench.passes);
  if (bench_shown_ns == frame_ns) {
    shot_copy.frame(*device, cl::shown_target(r.late.frame_gen.get(), surface), shots, console);
    if (paced) {
      present_frame();
    } else {
      surface.present();  // a timedemo's shown frame: unpaced, untimed
    }
  }
  if (const int asked = std::exchange(render_words.refresh_asked, 0); asked > 0 && paced)
    console.print(
        cl::refresh_line(cl::time_refresh(*device, *world, view, bench_fx, cl::kTimeRefreshFrames,
                                          asked == 2, w, h, acquire_frame, present_frame),
                         cl::kTimeRefreshFrames));
  if (paced) {  // playback: every frame shown, nothing timed
    if (demo_world && t - demo_level_t >= kDemoSettle) {
      demo_shown = true;
      if (std::exchange(demo_hold, false) && !game_start.loading) con_view.set_full(false);
    }
    ++presented;
    return kNextFrame;
  }
  // At most one frame in flight (a swap chain of two): the GPU's time is in the frame rate.
  const wgpu::Future done = device->queue.OnSubmittedWorkDone(
      wgpu::CallbackMode::WaitAnyOnly, [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {});
  if (bench_in_flight.id != 0) ge::gpu::wait(*device, bench_in_flight);
  bench_in_flight = done;
  cl::timedemo_mark(bench, ge::platform::now_ns());
  ++presented;
  return kNextFrame;
}

}  // namespace shooters_edge::client::detail::main_window
