// THE WINDOW'S CALLS (main.cpp's run_main): what its frame stages and its console commands call,
// each a function over the run's state (main_internal.hpp's MainRun): a game folder opened, the
// benchmark ended, the remix worn, the first view of a new map, the demos' list started, the
// effects' palette read, what was seen of the last map let go.
//
// ge:summary The window's calls over its run's state: open a game folder, end a benchmark, wear
// ge:summary the remix, the new map's first view
// ge:keywords main-calls open-folder end-bench remix-sync window-at start-attract forget-seen
// ge:keywords frame-loop main-stages
// ge:skill shooter
#include "shooters_edge/client/hud/board_draw.hpp"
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
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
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
#include "shooters_edge/classic/game_configs.hpp"
#include "shooters_edge/classic/picture_opener.hpp"
#include "shooters_edge/classic/video_modes.hpp"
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
#include "shooters_edge/client/demos/demo_archive.hpp"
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
#include "shooters_edge/client/remix/remix_borrowed.hpp"
#include "shooters_edge/client/remix/remix_dedicated.hpp"
#include "shooters_edge/client/remix/remix_live.hpp"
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

// What reads the packs mounted or was made from them let go, before others take their place: the
// loads on their threads, the world, the match hosted here (its settings gone with it).
void let_go_files(MainRun& r) {
  cl::cancel_load(r.loader);
  if (r.first_pictures.valid()) r.first_pictures.wait();
  r.first_pictures = {};
  r.world.reset();
  r.late.world_current = false;
  cl::listen_stop(r.early.listen);
  r.menu_host.server = nullptr;
}

// The held weapons and their fire read from the packs mounted now.
void read_weapons(MainRun& r) {
  auto& in_hand = r.late.in_hand;
  r.late.weapons.clear();
  r.late.weapon_names.clear();
  cl::held_read_again(r.late.own_held);
  r.late.glass_guns.tried = false;
  in_hand = {};
  in_hand.hand.at_eye = r.late.weapons_at_eye =
      cl::load_held_set(r.adapter, r.early.files, r.late.model_dirs, r.late.weapons);
  if (std::string why;
      !cl::load_held_fire(r.late.held_fire, &why, r.held_names(in_hand.hand.at_eye)))
    out::error("shooters_edge: " + why + "; next: fix the weapon's fire in its table");
  r.late.fx_palette_read = false;
}

// DEMOS' recordings, from the packs mounted now and the game's folder.
void list_recordings(MainRun& r) {
  r.early.demos.show_game(r.adapter, r.early.files.vfs,
                          cl::settings_dir(r.args.basedir, r.args.game).parent_path().string());
}

}  // namespace

bool mount_program(MainRun& r, bool multiplayer) {
  auto& files = r.early.files;
  auto& game_menu = r.early.game_menu;
  auto& remote = r.early.remote;
  auto& menu_host = r.menu_host;
  if (files.multiplayer == multiplayer || r.adapter.game == nullptr) return false;
  const ge::classic::content::Profile& content = sp::content_of(*r.adapter.game);
  if (!ge::classic::content::two_programs(content)) return false;
  cl::SearchPath fresh;
  fresh.groups = files.groups;  // the player's own map groups and links go on
  fresh.links = files.links;
  fresh.added = files.added;
  if (std::string why; !cl::open_game_dir(r.args.basedir, r.args.game, fresh, why, content,
                                          multiplayer)) {  // what is mounted plays on, said once
    r.early.console.print("The game's files could not be opened again: " + why);
    files.multiplayer = multiplayer;
    return false;
  }
  fresh.own = files.own;
  fresh.pure = files.pure;  // the server joined goes on checking them
  if (remote.active) sn::remote_world(remote, nullptr, nullptr, nullptr);  // the old level's
  let_go_files(r);
  r.back_to_listen();  // the joined level drawn, its sounds and its loads let go too
  r.heard_here.stop();
  r.directed.forget();
  files = std::move(fresh);
  r.menu_sounds.forget();
  r.late.remix_for.clear();  // the remix opens its own copy of these packs again
  const bool up = game_menu.open();
  if (up) game_menu.hide();
  menu_host.table = &game_menu.set_table(r.adapter.menu(r.adapter), files);
  menu_host.maps = r.adapter.list_maps(r.adapter, files);
  r.pictures_enhanced = r.load_pictures(false);
  read_weapons(r);
  list_recordings(r);
  if (up) game_menu.show(menu_host);
  out::status(std::string("shooters_edge: the ") + (multiplayer ? "multiplayer" : "single player") +
              " game's packs in " + files.folder);
  return true;
}

void shut_packs(MainRun& r, const std::vector<bool>& shut) {
  auto& sources = r.early.files.vfs.sources;
  bool moves = false;
  for (size_t i = 0; i < sources.size(); i++)
    moves = moves || sources[i].shut != (i < shut.size() && shut[i]);
  if (!moves) return;  // as nearly always: nothing waits
  if (r.first_pictures.valid()) r.first_pictures.wait();
  if (r.loader.map.valid()) r.loader.map.wait();
  if (r.loader.world.valid()) r.loader.world.wait();
  for (const auto& dropped : r.loader.dropped) dropped.wait();
  ge::vfs::shut_sources(&r.early.files.vfs, shut);
}

bool open_folder(MainRun& r, const std::string& basedir) {
  auto& adapter = r.adapter;
  auto& args = r.args;
  auto& base = r.base;
  auto& base_seen = r.base_seen;
  auto& bindings = r.bindings;
  auto& con_view = r.con_view;
  auto& console = r.early.console;
  auto& error = r.early.error;
  auto& files = r.early.files;
  auto& game_content = r.late.game_content;
  auto& game_cvars = r.early.game_cvars;
  auto& game_menu = r.early.game_menu;
  auto& game_start = r.early.game_start;
  auto& listen = r.early.listen;
  auto& load_ask = r.late.load_ask;
  auto& measured = r.measured;
  auto& menu_host = r.menu_host;
  auto& menu_sounds = r.menu_sounds;
  auto& directed = r.directed;
  auto& next_map = r.early.next_map;
  auto& nquake = r.early.nquake;
  auto& pack_ask = r.pack_ask;
  auto& pictures_enhanced = r.pictures_enhanced;
  auto& places = r.late.places;
  auto& remote = r.early.remote;
  auto& shots = r.shots;
  auto& switching = r.late.switching;
  auto& load_pictures = r.load_pictures;
  auto& save_settings = r.save_settings;
  auto& switch_step = r.switch_step;
  // The loading shown as it goes (switch_step): the menu gone, the loading screen up, or in the
  // classic look the console down over the screen.
  struct Shown {
    bool& on;
    ~Shown() { on = false; }
  } shown_while{switching};
  std::string root;  // whichever game the install is: its rows and adapter from here on
  const ge::classic::content::Profile* content = cl::played_install_of(basedir, &root, &error);
  if (content == nullptr) return false;
  if (const cl::DataFolders& data = r.early.data.folders;
      !data.only.empty() && content->id != data.only) {
    error = data.out_of_reach(content->id);
    return false;
  }
  if (!measured) {
    game_menu.hide();
    switching = true;
    if (r.early.picture.classic) con_view.set_full(true);
    con_view.set_foot("");  // the copy's, done
    cl::loading_begin(r.late.loading, content->what);
    switch_step("Opening " + std::string(content->what), 0);
  }
  cl::SearchPath fresh;
  const std::string game_folder = cl::folder_over(basedir, *content, &pack_ask);
  if (!cl::open_game_dir(basedir, game_folder, fresh, error, *content)) return false;
  let_go_files(r);
  // Every server this window started for the game left (its own in-process one, a dedicated
  // program), so the next game finds its ports free.
  if (cl::stop_window_servers()) console.print("Stopped the server you started for the last game.");
  if (cl::bot_children_stop(r.early.bot_children))  // its bots played on that server
    console.print("Your bots left with the last game.");
  sn::remote_leave_game(remote, menu_host.game_open);  // its server plays the game left
  directed.forget();                                   // a file of its being read off the old packs
  files = std::move(fresh);
  menu_sounds.forget();  // the new game's own clicks
  args.basedir = basedir;
  args.profile = std::string(content->id);
  args.game = game_folder;
  files.own = base.own_files(args.profile, basedir, args.game);  // saves, recordings, pictures
  game_menu.set_screenshots(shots.set_dir(files.own + "/screenshots"));
  con_view.set_dump_folder(files.own);  // condump's, as at the start
  places.locs = {};
  places.map.clear();
  places.game_dir = own_folder(files);
  const sp::GameProfile& was_game = *adapter.game;
  adapter = cl::adapter_of(sp::game_or_home(args.profile));
  // A game left with its own config (classic/game_configs.hpp): the next one starts from the
  // series' settings, never that game's own.
  save_settings();  // the game left keeps its own settings in its folder
  const bool left_own = ge::classic::has_game_config(console);  // cfg_save_auto 2 just made it
  // The resolution and the full screen are the player's in every game: what the next one's configs
  // say of them is put back once they have run.
  std::optional<ge::classic::ClassicWindowHeld> window_held(std::in_place, console);
  cl::start_switch_game(console, game_start, was_game, *adapter.game);
  cl::switch_game_cvars(console, game_cvars, *adapter.game, bindings);
  menu_host.table = &game_menu.set_table(adapter.menu(adapter), files);
  menu_host.game_open = true;
  console.set_search_path(cl::config_dirs(args.basedir, args.game, *content));
  const bool other_series = main_window::follow_home(r, basedir);
  if (left_own || other_series) r.reload_global();
  cl::run_game_settings(console, args.basedir, args.game, *content, nquake.under(console));
  window_held.reset();
  switch_step("Loading the game's rules", 0.25f);
  if (!cl::load_programs(adapter, files, args.progs, game_content, error, *adapter.game))
    return false;
  sn::played_listen(remote, listen.opt);  // the game switched to hosts its own games
  listen.opt.registered = game_content.registered;
  listen.opt.episodes = game_content.episodes;
  listen.opt.item_names = game_content.item_names;
  listen.opt.arsenal = game_content.arsenal;
  cl::campaign_commands(console, listen, files, game_content, next_map, load_ask);
  cl::add_adapter_commands(console, adapter, files, basedir);
  menu_host.maps = adapter.list_maps(adapter, files);
  switch_step("Loading the game's pictures", 0.5f);
  pictures_enhanced = load_pictures(true);
  switch_step("Loading the weapons", 0.8f);  // the console in the new game's look from here
  read_weapons(r);
  // A map typed while the game was copied in or switched (`map e1m1` at the console) is kept.
  if (next_map.empty()) next_map = game_content.first_map;
  game_menu.set_game(basedir);
  shooters_edge::net::browse_for(game_menu.servers(), adapter.game->id, &basedir);
  list_recordings(r);
  cl::keep_base_game(console.cvars(), base, content->id, basedir, &base_seen);
  cl::demo_packings_look_in(base, r.early.data.folders.root);
  cl::show_game_folder(console, r.early.data.folders, args.profile);  // fs_data_game is this game's
  save_settings();  // the player's settings go on in the new folder
  out::status("shooters_edge: loaded " + basedir + " (" + files.folder + ")");
  if (std::string why; game_menu.auto_enhance() && !game_menu.enhance_game(&why))
    console.print("classic enhance: " + why);
  return true;
}

void note_watched(MainRun& r, bool end) {
  auto& early = r.early;
  if (early.demo_up.empty()) return;
  const WatchedPlace at = picked_place(early.playback, early.bench);
  early.demos.watched(early.demo_up, at.at_s, at.length_s, end);
}

bool loading_page_due(MainLate& late, const look::Picture& picture, const Args& args, bool opened,
                      const MapLoad& coming, const ge::console::ConsoleView& view, bool joining,
                      bool taken, double dt) {
  LoadingScreen& s = late.loading;
  if (picture.classic || taken) {
    cl::loading_end(s);
    return false;
  }
  // A server on its way in tells of itself on its own page unless it comes at once.
  constexpr double kJoinMostS = 10;
  shooters_edge::menu::LoadingWork now;
  std::string_view game;
  if (cl::busy(coming)) {
    now = cl::load_work(coming);
    if (opened || !args.basedir.empty()) game = sp::content_of(sp::game_or_home(args.profile)).what;
  } else if (!joining && view.full() && !view.foot().empty()) {
    // What a held console's foot says it is at: a game copied in, the data folder moved.
    now = {"", view.foot(), static_cast<float>(std::max(0.0, view.foot_progress()))};
  } else {
    return cl::loading_frame(s, nullptr, "", dt, joining ? kJoinMostS : cl::kIdleMostS);
  }
  return cl::loading_frame(s, &now, game, dt);
}

bool end_bench(MainRun& r, const std::string& why, double now_s, bool by_player) {
  auto& args = r.args;
  auto& attract = r.late.attract;
  auto& back_to_listen = r.back_to_listen;
  auto& bench = r.early.bench;
  auto& bench_failed = r.late.bench_failed;
  auto& bench_in_flight = r.bench_in_flight;
  auto& bench_off = r.late.bench_off;
  auto& chat = r.early.chat;
  auto& con_view = r.con_view;
  auto& console = r.early.console;
  auto& demo_hold = r.late.demo_hold;
  auto& device = r.device;
  auto& game_start = r.early.game_start;
  auto& h = r.h;
  auto& picture = r.early.picture;
  auto& playback = r.early.playback;
  auto& quit = r.early.quit;
  auto& tv_watch = r.tv_watch;
  auto& w = r.w;
  auto& tell = r.tell;
  attract = false;
  note_watched(r, !by_player && why.empty());
  r.early.demo_up.clear();
  if (std::exchange(demo_hold, false) && !game_start.loading)  // the next demo holds it again
    con_view.set_full(false);
  cl::demo_event(console, chat, false, !by_player);  // ran out: the game's nextdemo
  cl::tv_watch_stop(tv_watch);
  cl::replays_reset(playback.replays);
  cl::together_reset(playback.together);
  const std::string setup = std::to_string(w) + "x" + std::to_string(h) +
                            ", drawn offscreen, shown at 30 Hz, vid_classic " +
                            (picture.classic ? "1" : "0") + ", " + device->report.name + " on " +
                            device->report.backend;
  if (cl::bench_end_report(console, bench, why, by_player, setup, playback.bench_dumps,
                           cl::settings_dir(args.basedir, args.game).parent_path() / "timedemo.log",
                           [&](const std::string& line) { tell(line, now_s); }))
    bench_failed = 1;
  if (bench_in_flight.id != 0) ge::gpu::wait(*device, bench_in_flight);
  bench_in_flight = {};
  bench_off = {};
  bench.active = false;
  if (bench.quit_after) quit = true;
  return back_to_listen();
}

bool remix_sync(MainRun& r, bool starting) {
  auto& args = r.args;
  auto& base = r.base;
  auto& console = r.early.console;
  auto& game_content = r.late.game_content;
  auto& listen = r.early.listen;
  auto& remix = r.late.remix;
  auto& remix_for = r.late.remix_for;
  auto& remix_items = r.late.remix_items;
  auto& remix_off = r.late.remix_off;
  auto& remix_open = r.late.remix_open;
  const bool theirs = r.late.told.on;
  const cl::RemixSettings& now = r.remix_now();
  cl::RemixPlayed& played = r.late.remix_played;
  // The player's own settings changed while he hosts: his server program plays by them too.
  if (cl::window_servers_run() && !(played.hosted == r.early.remix_settings)) {
    played.hosted = r.early.remix_settings;
    if (r.adapter.game != nullptr && !r.adapter.game->module_rules)
      (void)cl::window_servers_told(cl::hosted_remix(
          console.cvars(), args.profile, cl::known_games(base, args.profile, args.basedir)));
  }
  if (!starting && played.current(now, theirs)) return true;
  const cl::RemixSettings asked = starting ? now : cl::live_remix(played.of(theirs).taken, now);
  if (starting) remix.balance = r.early.remix_settings.balance;  // the next map read weighs by them
  const auto open = std::tuple(asked.enabled, asked.expansions, cl::asks_flag_things(asked));
  const bool same_files = open == remix_open && remix_for == args.basedir;
  const bool changed = cl::remix_parts(asked) != remix_items;
  if (!same_files || changed ||
      (starting && remix.mod_rules != cl::rules_keep_own(game_content, remix, listen.opt))) {
    // A world being read may hold the other game's files: next frame.
    if (cl::busy(r.loader) || cl::busy(r.demo_load)) return false;
    remix_items = cl::remix_parts(asked);
    if (!same_files) {
      remix_open = open;
      remix_for = args.basedir;
      const std::string said = cl::open_remix_for(remix, asked, base, args.profile, args.basedir,
                                                  args.game, r.early.files.multiplayer);
      // Ours alone (`cr_items se`, waiting for the next map or not) misses no second game.
      const bool alone = cl::asks_ours(now) && !cl::asks_others(now);
      if (!said.empty() && (remix.state.on || !alone))
        console.print(said), remix_off = remix.state.on ? "" : said;
    }
    // A cr_ setting changed while the remix is off takes nothing: the console says why.
    if (!same_files || remix.state.on || remix.ours != nullptr || cl::asks_ours(asked))
      remix_wear(r, asked, !same_files, starting);
    else if (changed && played.asked_anew(now, theirs))
      console.print(cl::remix_off_line(remix_off));
  }
  if (std::string missing = cl::missing_games_line(
          now, remix.state, args.profile, theirs ? cl::MissingFor::joined : cl::MissingFor::own);
      missing != r.late.missing_said) {
    if (!missing.empty()) console.print(missing);
    r.late.missing_said = std::move(missing);
  }
  if (!starting && !theirs && played.own.began &&
      (remix.state.on || remix.ours != nullptr || cl::asks_ours(now)))
    if (const std::string waits =
            cl::remix_waits_line(played.of(theirs).taken, played.of(theirs).seen, now);
        !waits.empty())
      console.print(waits);
  played.take(now, theirs, starting);
  r.early.game_menu.set_borrowed(
      cl::borrowed_games(asked, remix.state, args.profile, r.late.lent_map));
  return true;
}

void tell_lent_map(MainRun& r) {
  const cl::LoadedMap* map = r.bench_map ? r.bench_map.get() : r.early.listen.map.get();
  if (map == nullptr || map->from_game == r.late.lent_map) return;
  r.late.lent_map = map->from_game;
  r.early.game_menu.set_borrowed(
      cl::borrowed_games(r.remix_now(), r.late.remix.state, r.args.profile, r.late.lent_map));
}

bool remix_wear(MainRun& r, const cl::RemixSettings& asked, bool reopened, bool starting) {
  auto& adapter = r.adapter;
  auto& args = r.args;
  auto& base = r.base;
  auto& console = r.early.console;
  auto& files = r.early.files;
  auto& game_content = r.late.game_content;
  auto& game_cvars = r.early.game_cvars;
  auto& in_hand = r.late.in_hand;
  auto& listen = r.early.listen;
  auto& model_dirs = r.late.model_dirs;
  auto& picture = r.early.picture;
  auto& pictures_enhanced = r.pictures_enhanced;
  auto& remix = r.late.remix;
  auto& weapons = r.late.weapons;
  auto& worn_said = r.late.worn_said;
  if (starting) remix.mod_rules = cl::rules_keep_own(game_content, remix, listen.opt);
  const auto held = [&] { return std::tuple(remix.worn, remix.looks, remix.arms, remix.ours); };
  const auto held_before = held();
  const std::string figures_before = picture.all_figures;
  const auto* physics_before = remix.physics;
  const bool dressed = cl::remix_dress(remix, asked, args.profile);
  cl::tell_remix(listen.opt, remix, base, args.profile, args.basedir);  // info, cr_bots
  if (!dressed && !reopened) return true;
  for (auto& sc : game_cvars.screens) sc->remix_reset(remix);  // read again from the files
  pictures_enhanced = !picture.ce.pictures;                    // the pictures read again (cr_menu)
  cl::wear_lines(listen.opt, remix, game_content.arsenal);
  listen.opt.files = remix.from_files() ? &remix.files : &files;
  if (starting || held() != held_before) {  // the gun in his hand stays there during a map
    in_hand = {};
    in_hand.hand.at_eye = r.late.weapons_at_eye =
        cl::load_worn_held(adapter, remix, files, model_dirs, weapons, &r.late.weapon_names);
    if (std::string why;
        r.late.weapons_at_eye && !cl::load_worn_fire(r.late.held_fire, &why, r.late.weapon_names))
      out::error("shooters_edge: " + why + "; next: fix the weapon's fire in its table");
    cl::held_read_again(r.late.own_held);
  }
  picture.all_figures = remix.figure != nullptr ? std::string(remix.figure->folder) : "";
  picture.own_things = remix.ours != nullptr;
  if (!starting) {
    // The figures are the world's: it is made again behind the game, the last one drawn until then.
    if (picture.all_figures != figures_before) r.early.render_words.reload_asked = true;
    if (!r.late.told.on) {
      cl::listen_remix(listen);
      // A game whose matches are its own server's: that one told, when it is this window's.
      if (cl::LocalServer& own = cl::local_server();
          adapter.game != nullptr && adapter.game->module_rules && cl::local_running(own))
        for (const std::string& line : cl::own_server_changes(remix, physics_before))
          own.run.console(line);
    }
  }
  if (const std::string news = cl::worn_news(remix, worn_said); !news.empty()) console.print(news);
  return true;
}

shooters_edge::client::LoadWindow window_at(MainRun& r, double t) {
  auto& adapter = r.adapter;
  auto& device = r.device;
  auto& files = r.early.files;
  auto& game_content = r.late.game_content;
  auto& h = r.h;
  auto& listen = r.early.listen;
  auto& picture = r.early.picture;
  auto& surface = r.late.surface;
  auto& w = r.w;
  const auto* row = ge::classic::content::find_profile(adapter.game->id);
  const bool packs = row != nullptr && ge::classic::content::plays_mission_pack(files, *row);
  auto held = cl::held_for_world(r.late.own_held, picture.own_things, adapter, r.late.model_dirs,
                                 r.late.weapons, packs, !r.late.remix.grapple.empty());
  // The classic look keeps the game's own fading gun: no glass is read for its world.
  if (held.empty() && ge::classic::look::look_of(picture) != ge::classic::look::Look::classic)
    held = cl::glass_for_world(r.late.glass_guns, adapter, files);
  cl::LoadWindow at{device.get(),
                    static_cast<uint32_t>(w),
                    static_cast<uint32_t>(h),
                    cl::world_format(r.late.frame_gen.get(), surface.format()),
                    &picture,
                    held,
                    &files,
                    &adapter,
                    &game_content,
                    {}};
  at.view = [&, t] {
    cl::ViewState first;
    return cl::frame_view(listen, first, 0, t, 0);
  };
  return at;
}

void ready_fx(MainRun& r, cl::FxState& s) {
  auto& console = r.early.console;
  auto& files = r.early.files;
  auto& fx_book = r.late.fx_book;
  auto& fx_palette = r.late.fx_palette;
  auto& fx_palette_read = r.late.fx_palette_read;
  if (!fx_palette_read) {
    cl::read_fx_palette(files, fx_palette);
    fx_book = {};
    std::vector<std::string> faults;
    cl::load_effects(files, fx_book, faults);
    for (const std::string& f : faults) console.print("particles: " + f);
    fx_palette_read = true;
    s.palette.clear();
  }
  if (s.palette.empty()) s.palette = fx_palette;
  // Each game's effects in its own colours while the remix's files hold two paletted games.
  const cl::RemixFiles& remix = r.late.remix;
  s.palettes = remix.from_files() ? cl::read_both_palettes(remix.files) : cl::BothPalettes{};
  s.book = &fx_book;
}

bool start_attract(MainRun& r) {
  auto& adapter = r.adapter;
  auto& args = r.args;
  auto& attract_asked = r.late.attract_asked;
  auto& attract_next = r.late.attract_next;
  auto& bench_ask = r.early.bench_ask;
  auto& files = r.early.files;
  auto& game_menu = r.early.game_menu;
  auto& play_ask = r.early.play_ask;
  auto& remote = r.early.remote;
  auto& content_row = r.content_row;
  const std::string list = cl::attract_list(game_menu.attract(), args.basedir, args.game,
                                            content_row(), adapter.game->attract);
  const std::vector<std::string> words = cl::attract_words(list, files, adapter);
  if (args.hidden || words.empty() || cl::archive_paths(files).empty() || remote.active)
    return false;
  bench_ask = words[attract_next++ % words.size()];
  play_ask = true;
  attract_asked = true;
  return true;
}

HandSet hand_set(MainRun& r) {
  auto& late = r.late;
  auto& hand = late.in_hand.hand;
  const bool own = r.world != nullptr && cl::holds_own(late.own_held, *r.world);
  const uint32_t ours = own ? late.own_held.ours : 0;
  const bool at_eye = own ? ours != 0 : late.weapons_at_eye;
  if (hand.at_eye != at_eye) {  // the other set's hand: at rest, as a weapon just picked up
    late.in_hand = {};
    hand.at_eye = at_eye;
  }
  late.in_hand.hook.place = own ? late.own_held.grapple : -1;
  hand.ours = ours;
  hand.looks = own ? std::span<const view::WeaponLook* const>(late.own_held.looks)
                   : std::span<const view::WeaponLook* const>();
  if (own) return {late.own_held.models, late.own_held.fire, {}};
  return {late.weapons, late.held_fire, late.weapon_names};
}

void forget_seen(MainRun& r) {
  auto& fx_state = r.fx_state;
  auto& held_fire = r.late.held_fire;
  auto& in_hand = r.late.in_hand;
  auto& places = r.late.places;
  auto& shown = r.late.shown;
  auto& user_info = r.early.user_info;
  shown = {};
  fx_state = cl::fx_state_for(&places);
  const bool at_eye = in_hand.hand.at_eye;  // the loaded set's, not the level's
  in_hand = {};
  in_hand.hand.at_eye = at_eye;
  held_fire.shots = {};
  user_info.sent_to = nullptr;  // the remix stays as worn for this map (dressed before it)
}

bool rebuild_world(MainRun& r, const cl::LoadedMap& map, const cl::ModelLoad& load,
                   const cl::SearchPath& from, bool now, bool keep) {
  auto& adapter = r.adapter;
  auto& demo_load = r.demo_load;
  auto& music = r.early.music;
  auto& picture = r.early.picture;
  auto& world = r.world;
  auto& window_at = r.window_at;
  if (!keep) world.reset();
  cl::load_world(demo_load, from, map, picture, load.names, adapter, 0, load.vweps, load.figures);
  cl::level_music(music, map.spec.entities);  // the level's own track
  return !now || cl::step_demo_world(demo_load, window_at(0), true, world);
}

// The classic pictures put to use: the screens' words, the menu's art, the console's look and the
// HUD's (the loaded game's own, or cr_menu's game's: client/remix/remix_pictures.hpp).
bool use_pictures(MainRun& r, cl::ClassicPictures pics, bool say) {
  auto& classic_art = r.early.classic_art;
  auto& con_look = r.early.con_look;
  auto& files = r.early.files;
  auto& game_cvars = r.early.game_cvars;
  auto& game_menu = r.early.game_menu;
  for (auto& sc : game_cvars.screens) sc->pictures(pics);  // its words in cr_menu's letters
  game_menu.set_art(std::move(pics.menu));
  // SPACE on JOIN A GAME: the loaded game's own board of a server's players, in these letters.
  const auto board = std::make_shared<const cl::BoardPack>(
      cl::read_board_pack(r.adapter, files, game_menu.art().glyphs));
  game_menu.servers().preview.board = [board](ge::ui::DrawList& list, const ge::net::Status& s,
                                              const ge::ui::Rect& box) {
    return cl::draw_board(list, *board, s, box);
  };
  game_menu.servers().game.has_map = [&pictures = r.early.map_pictures](const std::string& map) {
    return pictures.match_holds(map);
  };
  game_menu.set_upgrade(ge::classic::picture_upgrade(files, pics.cache));
  game_menu.wear(std::move(pics.menu_look));
  game_menu.set_pointers(std::move(pics.pointers));
  shooters_edge::menu::classic_console(game_menu.art(), con_look);
  classic_art = std::move(pics.hud);
  classic_art.finish();
  if (say) cl::say_hud_pictures(classic_art, files, pics.hud_why);
  return pics.enhanced;
}

// The pictures read again for the remixed game and put to use.
bool load_pictures(MainRun& r, bool say) {
  return use_pictures(
      r, cl::remixed_pictures(r.early.files, r.late.remix, r.early.picture.ce.pictures, r.adapter),
      say);
}

// Under a game's own bar (game_screen.hpp): its chat lines (scr_chathud) alone, in its letters.
void bar_chat_lines(MainRun& r, GameScreen& bar, const se::Status& status) {
  auto& hud = r.early.hud;
  auto& remote = r.early.remote;
  auto& console = r.early.console;
  auto& overlay = r.late.overlay;
  auto& chat_art = r.late.chat_art;
  auto& chat_font = r.late.chat_font;
  const int w = r.w;
  const int h = r.h;
  const ge::ui::Image* font = bar.chat_font();
  if (font != chat_font) {
    chat_font = font;
    chat_art.glyphs = font != nullptr ? *font : ge::ui::Image{};
  }
  se::fill_hud(hud, status, chat_art);
  se::keep_overlays_only(hud);
  const ge::hud::Frame f = hud.layout.frame(w, h, se::hud_style());
  const cl::ChatExtras& x = remote.ignore.chat;  // at Quake II's scr_chathud_x and _y
  const auto kept = se::place_chat_px(hud, f, x.hud_x, x.hud_y, bar.chat_scale(w, h));
  if (console.cvars().find("scr_chathud_x") == nullptr) se::restore_chat(hud, kept);  // remix
  hud.layout.draw(overlay, f, se::hud_style(chat_art)), se::restore_chat(hud, kept);
}

// The microphone (platform/microphone.hpp), followed every frame, in the menus too, where its test
// runs. It is wanted from the first talk key on where voice is carried (a server joined, or the
// window's own match), or there at once when `voice_mode` sends it without a key. The key names
// who hears it.
void mic_frame(MainRun& r, double t) {
  auto& talk = r.early.talk;
  auto& remote = r.early.remote;
  auto& listen = r.early.listen;
  auto& mic = r.early.microphone;
  auto& gate = r.early.talk_gate;
  auto& voice = r.early.voice_config;
  auto& mic_tried = r.mic_tried;
  auto& mic_samples = r.mic_samples;
  ge::net::voice_cvars_apply(r.early.voice_cvars);
  sn::voice_codec() = voice.codec;
  const auto held_back = static_cast<float>(r.early.voice_cvars.jitter_s);
  r.hearing.voices_at(voice.volume, remote.active ? held_back : 0);  // a recording plays whole
  r.heard_here.voices_at(voice.volume, held_back);
  const ge::console::TalkVoice talking = ge::console::talk_voice(talk);
  const bool talk_key = talking.on || (remote.voip_key != nullptr && remote.voip_key->down());
  const bool voice_here = !remote.active && cl::listen_voice(listen);
  const bool carried = voice_here || sn::remote_has_voice(remote);
  const bool by_itself = cl::talks_by_itself(voice);
  if (!mic_tried && carried && (talk_key || by_itself)) {
    mic_tried = true;
    r.tell(by_itself ? "voice: the microphone is on; voice_mode 0 sends it only while you hold a "
                       "talk key"
                     : "voice: the microphone is on while you hold a talk key",
           t);
  }
  mic.talk(mic_tried && carried);
  mic.follow(r.speaker.get(), r.early.synth, ge::audio::kBusVoices, voice, r.early.console,
             ge::platform::now_ns());
  const bool was_missing = std::exchange(r.mic_missing, mic.missing());
  if (r.mic_missing && !was_missing)
    r.tell(
        "voice: no microphone (there is none, or the system refused permission). Allow the "
        "microphone for Shooter's Edge and restart the game.",
        t);
  const int n = mic.read(mic_samples.data(), static_cast<int>(mic_samples.size()));
  const std::span<const float> heard{mic_samples.data(), static_cast<size_t>(n)};
  const bool sent = cl::talk_gate(gate, voice, heard, talk_key) && carried && !mic.testing();
  const bool to_all = cl::route_back(gate, talking.on, sent);
  remote.voice_open = sent && !talk_key;
  remote.voice_to_all = remote.voice_to_all || (remote.active && to_all);
  if (remote.active) {
    sn::remote_mic(remote, heard);
  } else if (voice_here) {
    if (talking.on || to_all)  // told every frame he talks: a new map seats him afresh
      cl::listen_command(listen, "voicetarg " + std::string(ge::console::chat_to_word(talking.to)));
    cl::listen_mic(listen, heard, sent);
  }
}

// The system's pointer dressed as `m_pointer` asks (menu/pointers.hpp), again when the choice, the
// game or the window's size changes. A menu that draws a pointer of its own hides it, dress and
// all.
void dress_pointer(MainRun& r) {
  const auto& menu = r.early.game_menu;
  MainLate::PointerWorn now{menu.pointers_read(), menu.pointer(), 0};
  if (now.which != nullptr)
    now.size = shooters_edge::menu::pointer_size(
        static_cast<int>(static_cast<float>(r.h) / r.px_per_unit));
  if (now == r.late.pointer_worn) return;
  r.late.pointer_worn = now;
  ge::ui::PointerPicture made;
  if (now.which != nullptr) {
    ge::ui::PointerArt art = now.which->art;
    art.size = now.size;
    made = ge::ui::make_pointer(art);
  }
  ge::platform::set_pointer_picture(*r.window, made);
}

// Who has the mouse this frame (input/mouse_capture.hpp): taken, let go, or taken again when the
// system let relative mode go while the keys hold it.
void mouse_frame(MainRun& r, const ge::input::CaptureFacts& facts, bool no_pointer) {
  auto& window = r.window;
  auto& mouse = r.late.mouse;
  auto& controls = r.early.controls;
  auto& console = r.early.console;
  auto& mouse_off_said = r.mouse_off_said;
  const bool focused = r.focused;
  switch (ge::input::follow_capture(mouse, facts, controls.mouse_release)) {
    case ge::input::CaptureStep::take:
      ge::platform::set_relative_mouse(*window, true, controls.mouse.raw);
      if (!ge::platform::relative_mouse(*window) && !std::exchange(mouse_off_said, true))
        console.print("The mouse could not be taken, so it does not turn the view.");
      break;
    case ge::input::CaptureStep::let_go:
      ge::platform::set_relative_mouse(*window, false);
      break;
    case ge::input::CaptureStep::none:
      // Held with the keys, but the OS let relative mode go (or held it back): asked again.
      if (mouse.held && focused && !ge::platform::relative_mouse(*window))
        ge::platform::set_relative_mouse(*window, true, controls.mouse.raw);
      break;
  }
  // A menu look with its own pointer draws it in place of the system's, and so does a game's page;
  // over a demo watched it rests with the play bar (both `no_pointer`; relative mode hides it
  // anyway while the mouse is held). None over the loading screen.
  if (!mouse.held) {
    const auto& menu = r.early.game_menu;
    const bool drawn = menu.open() ? menu.draws_pointer()
                                   : no_pointer || r.late.loading.up || r.late.loading.showing;
    if (ge::platform::pointer_shown(*window) == drawn)
      ge::platform::set_pointer_shown(*window, !drawn);
    dress_pointer(r);
  }
}

}  // namespace shooters_edge::client::detail::main_window
