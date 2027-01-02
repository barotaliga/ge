// THE WINDOW'S OWN GAME FRAME: one stage of the window's frame loop (main.cpp), the rest of a
// frame when no demo plays and no server is joined. The title and the menu over the night while
// no map is in (the spinner, a save's world made behind), the lobby's screen, the quick weapon,
// the program's intermission and its music, then the world from the player's eyes with the held
// weapon, the effects and the overlay, drawn and presented.
//
// ge:summary One stage of the window's frame loop: the title, the lobby or the window's own game
// ge:summary drawn from the player's eyes and presented
// ge:keywords own-frame listen-frame title-frame frame-loop main-stages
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
#include "render/debug_views.hpp"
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
#include "shooters_edge/client/join/download_box.hpp"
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

FrameEnd own_frame(MainRun& r, const OwnFrame& f) {
  auto& adapter = r.adapter;
  auto& bench = r.early.bench;
  auto& board_view = r.early.board_view;
  auto& camera_cvars = r.early.camera_cvars;
  auto& centred = r.centred;
  auto& chat = r.early.chat;
  auto& classic_art = r.early.classic_art;
  auto& con_keys = r.late.con_keys;
  auto& con_look = r.early.con_look;
  auto& con_view = r.con_view;
  auto& console = r.early.console;
  auto& controls = r.early.controls;
  auto& device = r.device;
  auto& drift = r.late.drift;
  auto& files = r.early.files;
  auto& frame_gpu_ms = r.late.frame_gpu_ms;
  auto& free_art = r.free_art;
  auto& fx = r.late.fx;
  auto& fx_state = r.fx_state;
  auto& game_cvars = r.early.game_cvars;
  auto& game_menu = r.early.game_menu;
  auto& game_paused = r.late.game_paused;
  auto& game_start = r.early.game_start;
  auto& gpu_debug = r.early.gpu_debug;
  auto& h = r.h;
  auto& hud = r.hud;
  auto& in_hand = r.late.in_hand;
  auto& listen = r.early.listen;
  auto& load_line = r.early.load_line;
  auto& loader = r.loader;
  auto& menu_host = r.menu_host;
  auto& music = r.early.music;
  auto& on_title = r.on_title;
  auto& overlay = r.late.overlay;
  auto& pacing = r.early.pacing;
  auto& picture = r.early.picture;
  auto& places = r.late.places;
  auto& presented = r.late.presented;
  auto& printed = r.printed;
  auto& recorder = r.early.recorder;
  auto& remix = r.late.remix;
  auto& remote = r.early.remote;
  auto& render_words = r.early.render_words;
  auto& screen_graph = r.early.screen_graph;
  auto& shot_copy = r.shot_copy;
  auto& shots = r.shots;
  auto& shown = r.late.shown;
  auto& death_cam = r.late.death_cam;
  auto& stride_cvars = r.early.stride_cvars;
  auto& surface = r.late.surface;
  auto& synth = r.early.synth;
  auto& user_info = r.early.user_info;
  auto& view_from = r.early.view_from;
  auto& view_settings = r.early.view_settings;
  auto& voice = r.voice;
  auto& w = r.w;
  auto& win = r.early.win;
  auto& world = r.world;
  auto& world_current = r.late.world_current;
  auto& acquire_frame = r.acquire_frame;
  auto& bar_chat_lines = r.bar_chat_lines;
  auto& behind_movers = r.behind_movers;
  auto& forget_seen = r.forget_seen;
  auto& hear_here = r.hear_here;
  auto& hud_look = r.hud_look;
  auto& load_listen_world = r.load_listen_world;
  auto& present_frame = r.present_frame;
  auto& ready_fx = r.ready_fx;
  auto& tell = r.tell;
  auto& title_frame = r.title_frame;
  auto& played = f.played;
  auto& playing = f.playing;
  auto& t = f.t;
  auto& wall = f.wall;
  auto& was_open = f.was_open;
  // The menu opened over the loading screen is seen: the console the load holds down lets go of it.
  const bool menu_over_page = !r.early.picture.classic && game_menu.open();
  cl::release_load_line(loader, load_line, con_view, game_start.loading, menu_over_page);
  // The title (no map's world yet, or the menu up over the title): the menu and console over
  // the night, the spinner while a map loads, the server waiting; a save's world made behind.
  on_title = cl::still_on_title(on_title, game_menu.open(), world && world_current && listen.map);
  if (!world || !world_current || listen.server == nullptr || (on_title && game_menu.open())) {
    if (listen.map_changed && listen.map && listen.server != nullptr) {
      listen.map_changed = false;
      world_current = false;
      load_listen_world(t);
    }
    const bool own_load = !remote.active && !bench.active;  // no game joined, no demo
    std::string caption = own_load ? cl::load_caption(loader) : std::string();  // or console
    const bool console_load = own_load && con_look.on() && !menu_over_page &&
                              cl::console_load_line(loader, load_line, console, con_view, t);
    if (console_load) caption.clear();
    if (!cl::busy(loader)) ge::audio::play_menu_music(music);  // no game: the menu's track
    cl::film_step(listen.film, listen.cinematic, files, synth, cl::film_keys(console),
                  con_view.open(), false, t);
    title_frame(t, wall, caption, loader.since_s, false, console_load);
    ++presented;
    return kNextFrame;
  }
  cl::loading_end(r.late.loading);
  cl::send_user_info(listen, console, user_info);    // the name and colours, as they change
  listen.speedjump_view = user_info.speedjump_view;  // cl_speedjump_view, live
  // The lobby's screen (hud/lobby_page.hpp, or the classic look's) over the main menu's backdrop
  // while the server runs on, until the player joins the warmup or the match starts.
  if (cl::on_lobby_screen(listen)) {
    const int frames = cl::listen_advance(listen, wall, ge::shooter::MoveCmd{});
    cl::record_tick(recorder, listen, frames, console);
    hear_here(wall);
    if (std::exchange(listen.restarted, false)) forget_seen();
    printed = cl::game_lines_joined(remote.ignore, listen.prints, listen.print_levels, printed, t,
                                    [&](const std::string& line) { tell(line, t); });
    title_frame(t, wall, {}, 0, true);
    ++presented;
    return kNextFrame;
  }
  cl::Moves moves = playing ? cl::button_moves(controls) : cl::Moves{};
  // The quick weapon (quick_fire.hpp): the fire keys as the weapon to ask for and the attack.
  if (listen.server != nullptr) {  // the weapon groups first (weapon_groups.hpp)
    const se::Status said = cl::status_of(listen, t);
    cl::weapon_moves(controls, adapter.game->weapon_groups, said, t, moves);
  }
  // A single-player program's intermission holds the view where the program set it.
  const bool held_view = listen.campaign_host && listen.campaign.end != cl::LevelEnd::none;
  if (!held_view) cl::turn_view(played, moves, controls, wall, listen.view);
  const ge::shooter::MoveCmd cmd = cl::read_controls(moves, played, controls);
  if (listen.server != nullptr && !held_view) {
    const cl::PlayerState me = cl::player_state(listen);
    if (listen.campaign_host)  // a keyboard player's pitch drifts to the slope, as the original's
      cl::drift_pitch(moves, controls, drift, me.on_ground, me.noclip, cmd, me.ideal_pitch, wall,
                      listen.view);
    else
      cl::spring_view(played, controls, me.on_ground, cmd, me.ideal_pitch, wall, listen.view);
    // The aim help's turn: toward the player a shot of his was bent onto, while he fires.
    ge::shooter::Vec3f eye, middle;
    const bool seen = cl::aim_turn_points(listen, listen.aim_turn.target, eye, middle);
    cl::aim_turn_view(controls, listen.aim_turn, listen.view, eye, seen ? &middle : nullptr,
                      (cmd.buttons & ge::shooter::kButtonAttack) != 0, wall);
  }
  if (cmd.impulse != 0) listen.impulse = cmd.impulse;
  // Played alone, the game and what it draws wait under the console or menu (cl_autopause).
  const bool ui_up = con_view.open() || game_menu.open();
  const bool movie = cl::film_step(listen.film, listen.cinematic, files, synth, cmd.buttons != 0,
                                   ui_up, !listen.pending_map.empty(), t);
  for (const std::string& line : std::exchange(listen.film.said, {})) tell(line, t);
  const bool page_stands = cl::page_stands(game_cvars.screens);
  const bool waits = (game_cvars.session.autopause && ui_up) || page_stands;
  const bool paused =
      movie || (waits && listen.server != nullptr && cl::listen_players(listen) <= 1);
  const double moved = cl::session_game_dt(game_cvars.session, win.host_framerate, wall);
  cl::session_frame(console, game_cvars.session, remote, listen, paused,
                    game_menu.open() || page_stands);
  const int frames = paused ? 0 : cl::listen_advance(listen, moved, cmd);
  const bool frozen = paused || cl::game_stands(remote, listen);  // `pause`, a menu's stand
  const double drawn_dt = frozen ? 0 : wall, drawn_t = t - (game_paused += wall - drawn_dt);
  cl::record_tick(recorder, listen, frames, console);
  hear_here(wall);
  cl::direct_music(r.directed, music, game_cvars.screens, {.rules = listen.rules, .t = t}, files);
  // A track the program asked for (the intermission's, an episode's end) plays, looping.
  if (const int track = std::exchange(listen.campaign.cdtrack, -1); track >= 0)
    ge::audio::play_level_music(music, track);
  if (!listen.failed.empty()) {
    out::error("shooters_edge: the campaign's next map did not start: " + listen.failed +
               "; see docs/shooters-edge.md § Playing it");
    return exit_with(2);
  }
  if (listen.map_changed) {  // the campaign went on to its next map: its world made behind
    listen.map_changed = false;
    world_current = false;
    load_listen_world(t);
    // The title from the next frame, not the last map from the new one's eyes.
    return kNextFrame;
  }
  if (std::exchange(listen.restarted, false)) forget_seen();  // the lobby's match restarted
  // What the program stuffed into the player's console runs there, as the original's does; a new
  // map's once its world is made (above), or a fog it sets would be the last map's.
  if (const std::string stuffed = cl::listen_stuffed(listen); !stuffed.empty())
    console.execute(stuffed, ge::console::Source::server);
  const bool sky_typed = std::exchange(render_words.sky_asked, false);  // `sky`'s box
  if (std::exchange(render_words.reload_asked, false) || sky_typed) load_listen_world(t);
  if (listen.campaign.sellscreen) {  // the shareware episode's end: the help pages
    listen.campaign.sellscreen = false;
    game_menu.show(menu_host, "help");
  }
  printed = cl::game_lines_joined(remote.ignore, listen.prints, listen.print_levels, printed, t,
                                  [&](const std::string& line) { tell(line, t); });
  if (centred > listen.centres.size()) centred = 0;     // a new listen
  for (; centred < listen.centres.size(); centred++) {  // a centre print: the last one shows
    hud.centre = listen.centres[centred];
    hud.centre_until = hud.centre.empty() ? 0 : t + picture.centre_time;  // scr_centertime
  }
  // The eyes on the player and what the world throws, then the overlay: the HUD, the console.
  shown.lerp = picture.lerp_move != 0;  // r_lerpmove: the eye between the server's frames too
  const cl::ViewRect seen = cl::picture_rect(picture, w, h);  // the 3D view's part of the window
  shown.aspect =
      seen.h > 0 ? static_cast<double>(seen.w) / seen.h : shown.aspect;  // cl_adjustfov 0
  cl::apply_view_cvars(camera_cvars, stride_cvars, shown);
  shown.body = camera_cvars.body;  // v_body, on the game's figure's build
  shown.body_build = cl::own_body_of_game(camera_cvars, adapter.game->id);
  ge::render::FrameView view = cl::frame_view(listen, shown, frames, drawn_t, drawn_dt);
  const double behind = cl::third_person_view(  // cam_chase
      game_cvars.session, view,
      listen.map && !listen.map->spec.models.empty() ? &listen.map->spec.models[0] : nullptr,
      behind_movers(listen.map ? &listen.map->spec.models : nullptr));
  if (behind > 0) shown.body_cut = {};  // the camera behind draws the whole figure
  view.frame = static_cast<uint64_t>(presented);
  fx_state.models = world ? &cl::world_models(*world) : nullptr;
  ready_fx(fx_state);
  fx_state.lent = cl::world_lent(world.get());
  fx_state.on = cl::fx_switches(picture);  // the enhanced weapon effects, by their switches
  fx_state.jolt = &shown.jolt;             // v_jolt: the blasts felt
  fx_state.held = behind > 0 ? nullptr : &view_settings;  // his shots from his moved gun
  cl::step_fx(listen, shown, fx_state, drawn_t, drawn_dt, fx);
  if (behind > cl::kOwnFigureUnits && fx.has_self) {  // fading as a wall pushes the camera in
    fx.models.push_back(fx.self);
    fx.models.back().alpha *= float(cl::own_figure_alpha(behind));
  }
  {  // v_deathcam: dead, the eyes on his head, his body drawn for it to fall as one
    const int entity = fx.has_own ? fx.own.entity : 0;
    const cl::DeathScene death{
        .entity = entity,
        .dead = fx.own_dead,
        .own = fx.has_own ? &fx.own : nullptr,
        .models = fx_state.models,
        .fallen = fx_state.models ? &fx_state.models->fallen.bodies : nullptr,
        .things = cl::death_view_drawn(death_cam)};
    const bool own_eyes = behind <= cl::kOwnFigureUnits;
    if (own_eyes && cl::death_view_draws_own(game_cvars.session.death_cam, death))
      fx.models.push_back(fx.own);
    fx.own_body = own_eyes && cl::death_view_wants_body(game_cvars.session.death_cam, fx.own_dead);
    fx.own_head = &death_cam.drawn;
    cl::death_view(death_cam, own_eyes ? game_cvars.session.death_cam : 0, death, drawn_t, view);
  }
  // See-through liquids where the server allows them (its `watervis`).
  fx.see_through =
      listen.server == nullptr || shooters_edge::look::watervis_allowed(listen.server->serverinfo);
  fx.fullbright_cap = listen.server == nullptr
                          ? 1
                          : shooters_edge::look::fullbright_allowed(listen.server->serverinfo);
  const auto set = hand_set(r);
  // The quick weapon's preview held in place of the game's weapon (quick_fire.hpp).
  in_hand.show =
      listen.server != nullptr ? cl::quick_show(controls.quick, cl::status_of(listen, t), t) : -1;
  // The classic look's weapon moves as the game first moved it (view/hand.hpp).
  view_settings.classic = ge::classic::look::look_of(picture) == ge::classic::look::Look::classic;
  view_settings.classic_lift = shooters_edge::view::classic_gun_lift(hud.viewsize);
  cl::watch_hook(in_hand.hook, fx_state, drawn_t);  // our grapple while his hook is out
  auto hand = cl::step_held(listen, shown, in_hand, view_settings, set.models, drawn_t, drawn_dt);
  if (listen.server != nullptr) {
    cl::quick_hand(controls.quick, hand);
    const cl::PlayerState me = cl::player_state(listen);
    const shooters_edge::hud::Status status = cl::status_of(listen, t);
    cl::lend_hand(r.late.lent_hand, set.names, {me.velocity, me.on_ground, &status}, world.get(),
                  view, drawn_t, hand, fx);
  }
  // The hand's flash lit (r_muzzleflash 1), its fire (r_muzzleflash_smoke) and cases (r_shells).
  cl::hand_fx(fx_state, set.fire, hand, picture.muzzle_flash == 1, view.time_s, drawn_t, fx,
              &listen.sounds, cl::kMostListenSounds,
              view_settings.classic ? cl::held_name(set.names, hand) : std::string_view());
  cl::own_muzzle_fx(r.late.own_hand, cl::fx_of(adapter.game->id), cl::world_own_muzzle(world.get()),
                    view, fx_state, fx);
  overlay.begin(w, h);
  voice.draw_hurt(overlay, w, h);  // cr_hurt's blood on the view, under the HUD (remix_hurt.hpp)
  bool rules_scores_up = false;
  if (listen.campaign.end == cl::LevelEnd::none) {
    se::Status hud_status = cl::status_of(listen, t);
    if (listen.server != nullptr) {  // the thing just taken, for a HUD that shows it
      const cl::PlayerState me = cl::player_state(listen);
      cl::watch_pickups(r.late.pickups, fx.models, listen.server->models, me.origin, t);
      hud_status.picked_model = r.late.pickups.model;
      hud_status.picked_at_s = r.late.pickups.at_s;
    }
    cl::team_frame(console, chat, hud_status, listen.map ? listen.map->name : "", listen.bonuses);
    cl::hurt_frame(chat, hud, int64_t(listen.blows.size()),
                   listen.blows.empty() ? ge::shooter::Vec3f{} : listen.blows.back().from);
    cl::overlay_frame(cl::game_hud(hud, *adapter.game), listen, places, t);  // feed, team
    // A game's own bar (its own, or over the classic status while wearing its things) or ours.
    for (const auto& s : game_cvars.screens) s->muted = listen.muted;  // marked on its scoreboard
    const se::HudArt* worn_art = nullptr;
    cl::GameScreen* own_bar = cl::draw_listen_bar(
        game_cvars.screens, overlay, listen.rules, files, remix, hud_status, !listen.campaign_host,
        cl::shown_crosshair(hud),
        t < hud.centre_until ? std::string_view(hud.centre) : std::string_view(), t, w, h,
        worn_art);
    if (own_bar == nullptr) {
      cl::group_status(controls.groups, hud_status, t);  // the weapon group (weapon_groups.hpp)
      cl::draw_status_2d(overlay, hud, hud_status,
                         worn_art ? *worn_art : cl::hud_art_of(files, classic_art, free_art),
                         hud_look(), game_cvars.screen_2d, screen_graph, t, w, h);
      view.shift_y = se::view_over_bars(hud, h);  // the view over the classic status bars
      cl::draw_classic_centre(overlay, hud, con_view, con_look, game_cvars.screen_2d, t);
    } else {
      bar_chat_lines(*own_bar, hud_status);
      rules_scores_up = own_bar->layout_up();
    }
  }
  if (cl::listen_seats(listen) != nullptr && !rules_scores_up) {
    // The warmup's banner in the packs' own menu pictures when they carry them, else modern; away
    // while the rules' own scores are up.
    se::LobbyView lv = cl::listen_lobby_view(listen);
    // A classic game counts down in its own centre print (server/announce.hpp).
    lv.count = shooters_edge::server::words_of(listen.server->localinfo, "count_head").empty();
    shooters_edge::menu::draw_lobby_in(overlay, game_menu.classic(), game_menu.art(), lv, w, h,
                                       false);
  }
  const bool scores_on =  // the score keys (TAB: +showscores), unless scr_draw2d hides them
      !con_keys.held && !was_open && !f.page_up && cl::shows_scores(game_cvars.screen_2d);
  cl::draw_scores(overlay, listen, game_menu.art(), w, h, scores_on && cl::scores_held(controls),
                  win.level_stats, board_view, scores_on && cl::team_scores_held(controls),
                  win.show_pause, win.print_speed, se::status_bar_unit(hud));
  cl::draw_corners(overlay, w, h, pacing, hud.readouts, cl::corner_readings(&listen));
  cl::draw_trouble_icons(overlay, w, h, cl::hud_art_of(files, classic_art, free_art), pacing.times,
                         win.show_turtle, false);
  r.late.hit_mark.frame(game_cvars.hit_marks, listen.entries, listen.hits,
                        cl::hit_heard(remix, cl::client_module(adapter.game->id)), t, synth);
  r.late.hit_mark.draw(overlay, game_cvars.hit_marks, hud,
                       listen.campaign.end == cl::LevelEnd::none && game_cvars.screen_2d.draw2d > 0,
                       t, w, h);
  voice.draw(overlay, w, h);  // cr_awards' medal (remix_medals.hpp)
  cl::draw_screens_page(game_cvars.screens, overlay, t, w, h);
  cl::draw_cinematic(overlay, listen.film, w, h);
  // A save waiting for its picture: this frame is it, with the menu and the console left out.
  const bool moment = r.save_shot.wants(!movie && !cl::busy(loader), wall);
  if (!moment) game_menu.draw(overlay, w, h, t);
  con_view.frame(wall);
  cl::draw_console_shown(moment || gpu_debug.shot.hiding(), overlay, con_view, con_look,
                         r.late.loading, w, h, t);
  cl::draw_download_box(overlay, game_menu.art(), remote.coming, picture.classic, w, h);
  cl::draw_loading(overlay, loader, listen, game_menu.art(), w, h, t, &game_cvars.screens);
  wgpu::TextureView target = acquire_frame();
  if (!target) return kNextFrame;
  cl::apply_view_from(view_from, view,
                      std::string(adapter.game->id) + " " + (listen.map ? listen.map->name : ""));
  cl::draw_world(*device, *world, view, fx, behind > 0 ? nullptr : &hand, drawn_dt, overlay,
                 target);
  cl::watch_passes(r.early.freeze, cl::world_stats(*world));
  frame_gpu_ms = cl::after_world_frame(*world, gpu_debug.watch, game_menu.quality_auto(), wall,
                                       console, w, h);  // gpustats, r_quality auto
  ge::render::speeds_frame(r.early.speeds_watch, r.early.speeds, cl::world_stats(*world), wall,
                           console);  // r_speeds
  shot_copy.frame(*device, cl::shown_target(r.late.frame_gen.get(), surface), shots, console);
  r.save_copy.frame(*device, cl::shown_target(r.late.frame_gen.get(), surface), r.save_shot,
                    console);
  present_frame();
  ++presented;
  if (const int asked = std::exchange(render_words.refresh_asked, 0); asked > 0)
    console.print(
        cl::refresh_line(cl::time_refresh(*device, *world, view, fx, cl::kTimeRefreshFrames,
                                          asked == 2, w, h, acquire_frame, present_frame),
                         cl::kTimeRefreshFrames));
  return kGoOn;
}

}  // namespace shooters_edge::client::detail::main_window
