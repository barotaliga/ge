// THE WINDOW'S SETUP (main.cpp's run_main): its steps before the first frame, each a function
// over the window's state (main_internal.hpp's MainEarly and MainLate) and the few other values
// it reads: the console's settings and commands, the game folder opened, the menu wired to the
// game, the listen server's options.
//
// ge:summary The window's setup steps over its state: settings and commands, the game folder
// ge:summary opened, the menu wired, the listen server's options
// ge:keywords main-setup window-setup console-commands listen-options menu-wiring frame-loop
// ge:keywords main-stages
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
#include "hud/crosshair_code.hpp"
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
#include "platform/window_cvars.hpp"
#include "play/session_flags.hpp"
#include "play/window_output.hpp"
#include "render/debug_views.hpp"
#include "render/gpu_debug.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/place_seen.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/chat/voices_heard.hpp"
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
#include "shooters_edge/client/remix/remix_dedicated.hpp"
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
namespace main_window = shooters_edge::client::detail::main_window;
namespace se = shooters_edge::hud;
namespace sn = shooters_edge::net;
namespace slm = shooters_edge::livemap;
namespace sp = shooters_edge::profiles;
using CArgs = ge::console::Args;
using Con = ge::console::Console;
}  // namespace

// Each layer's cvars in its own (client/window/cvar_layers.hpp): no name merged unsaid (test held).
void add_view_settings(MainEarly& early) {
  auto& camera_cvars = early.camera_cvars;
  auto& console = early.console;
  auto& controls = early.controls;
  auto& coop_mode = early.coop_mode;
  auto& listen = early.listen;
  auto& picture = early.picture;
  auto& render_words = early.render_words;
  auto& stride_cvars = early.stride_cvars;
  auto& view_from = early.view_from;
  auto& view_settings = early.view_settings;
  cl::add_coop_cvars(console, coop_mode);
  cl::add_cvars(console, controls);  // the shooter's controls in their layer, then the shell's
  cl::default_binds(console);        // before the configs, which rebind what the player changed
  console.cvars().set_layer(cl::kLayerEngine);
  // The window's settings (the engine's s_acoustics among them) before the picture's switches,
  // which meet it as one setting.
  cl::add_window_cvars(console, early.win);
  wire_discord(early);
  wire_stream(early);
  cl::add_window_log(console, early.log);  // con_logfile, the console's sink wrapped
  console.cvars().set_layer(cl::kLayerClassic);
  shooters_edge::look::add_picture_cvars(console, picture);
  view_from.copy = [](std::string_view text) { return ge::platform::set_clipboard_text(text); };
  cl::add_view_from(console, view_from);
  // The map drawn: a joined server's (a game's own when its matches are a server beside the
  // window), a recording's, else the window's own.
  cl::add_render_words(console, render_words, picture.sky_typed, [&, &early = early] {
    if (early.remote.active) return early.remote.demo.state.map;
    if (early.bench.active) return early.bench.demo.state.map;
    return listen.server != nullptr && listen.map ? listen.map->name : std::string();
  });
  console.cvars().set_layer(cl::kLayerEngine);
  shooters_edge::view::add_view_cvars(console.cvars(), view_settings);
  cl::add_view_camera_cvars(console.cvars(), camera_cvars, stride_cvars);
  controls.lens_fov = &camera_cvars.fov;  // m_autosens slows the mouse by the lens
}

bool set_listen_options(MainEarly& early, MainLate& late, const SetListenOptions& a) {
  auto& console = early.console;
  auto& coop_mode = early.coop_mode;
  auto& files = early.files;
  auto& game_menu = early.game_menu;
  auto& listen = early.listen;
  auto& next_map = early.next_map;
  auto& remote = early.remote;
  auto& game_content = late.game_content;
  auto& load_ask = late.load_ask;
  auto& remix = late.remix;
  auto& adapter = a.adapter;
  auto& args = a.args;
  auto& base = a.base;
  auto& base_seen = a.base_seen;
  auto& measured = a.measured;
  auto& opened = a.opened;
  auto& prefs = a.prefs;
  cl::ListenOptions listen_opt;
  shooters_edge::net::played_listen(remote, listen_opt);  // the played game's listen server
  listen_opt.files = &files;
  listen_opt.remix = &remix;  // a campaign's own map changes read through it (cr_monsters)
  if (const ge::console::Cvar* n = console.cvars().find("name"); n != nullptr && !n->value.empty())
    listen_opt.player = n->value;
  cl::take_console_settings(listen_opt, listen.opt);  // the lobby, sv_port, sv_hostname, sv_login
  if (!prefs.empty())
    listen_opt.accounts_dir = (std::filesystem::path(prefs) / "accounts").string();
  listen_opt.registered = game_content.registered;
  listen_opt.episodes = game_content.episodes;
  listen_opt.item_names = game_content.item_names;
  listen_opt.arsenal = game_content.arsenal;
  cl::point_at_rules(listen_opt, game_content);  // a mod's module or library, a pack's own rules
  listen_opt.voice = remote.voip;  // cl_voip: the window's match relays its players' voices
  cl::campaign_commands(console, listen, files, game_content, next_map, load_ask);
  // A game whose matches are its own server's plays them on that server inside the window.
  cl::add_window_dedicated(
      console, prefs, &args.basedir, &adapter.game, &args.game,
      [](std::string_view id) -> const ge::server::ServerGame* {
        const shooters_edge::net::NetModule* m = shooters_edge::net::net_module(id);
        return m != nullptr && m->server_game != nullptr ? &m->server_game() : nullptr;
      },
      [](std::string_view id) {  // each game's own port: Quake's QuakeWorld 27500, 27910, 27960
        const shooters_edge::net::NetModule* m = shooters_edge::net::net_module(id);
        return m != nullptr ? static_cast<int>(m->port) : 0;
      },
      [&early](const std::string& server, int bots) {  // its BOTS: sebot children, once joined
        early.joined_bots_at = server;
        early.joined_bots_due = bots;
      },
      [&early, &args, &adapter, &base, &remix] {  // cr_ on the game's own server, as set right now
        const auto games = cl::known_games(base, args.profile, args.basedir);
        if (adapter.game != nullptr && !adapter.game->module_rules)
          return cl::hosted_remix(early.console.cvars(), args.profile, games);
        return cl::own_server_remix(early.remix_settings, args.profile, games, remix.mod_rules);
      },
      [&early](const std::string& address) {
        return early.remote.active && early.remote.server_name == address;
      });
  // The install's enhancing, in the background unless fs_enhance_auto is off or a run is measured.
  if (std::string basedir, why; opened && cl::check_game_folder(args.basedir, &basedir, &why,
                                                                sp::content_of(*adapter.game))) {
    game_menu.set_game(basedir);
    shooters_edge::net::browse_for(game_menu.servers(), adapter.game->id, &basedir);
    // The game played is the one the next start opens (fs_basegame, fs_basedir_<id>).
    cl::keep_base_game(console.cvars(), base, sp::content_of(*adapter.game).id, basedir,
                       &base_seen);
    cl::demo_packings_look_in(base, early.data.folders.root);
    if (game_menu.auto_enhance() && !measured) {
      if (game_menu.enhance_game(&why))
        out::status("shooters_edge: enhancing " + basedir +
                    " in the background (fs_enhance_auto 0: only when `enhance` is typed)");
      else
        out::warn("shooters_edge: the packs are not enhanced: " + why +
                  "; next: type `enhance` in the console");
    }
  }
  // The first map is started where every map change is (the loop below, behind the window).
  cl::take_options(listen, listen_opt);
  // `sv_coop 1` from a cfg or the command line: the game starts as a coop game on the start map.
  cl::coop_frame(coop_mode, listen, game_content.campaign != nullptr, game_content.start_map,
                 next_map);
  // The command line's own match (`+spmap`), now that the window hosts: joined, no map read here.
  if (!cl::run_held_hosts(console, early.held_hosts) || !remote.active) return false;
  next_map.clear();
  return true;
}

void wire_menu_to_game(MainEarly& early, MainLate& late, const WireMenuToGame& a) {
  auto& console = early.console;
  auto& controls = early.controls;
  auto& files = early.files;
  auto& game_menu = early.game_menu;
  auto& gpu_debug = early.gpu_debug;
  auto& listen = early.listen;
  auto& picture = early.picture;
  auto& playback = early.playback;
  auto& recorder = early.recorder;
  auto& remote = early.remote;
  auto& view_from = early.view_from;
  auto& chat = early.chat;
  auto& place_seen = late.place_seen;
  auto& places = late.places;
  auto& remix = late.remix;
  auto& adapter = a.adapter;
  auto& args = a.args;
  auto& base = a.base;
  auto& con_view = a.con_view;
  auto& device = a.device;
  auto& h = a.h;
  auto& menu_host = a.menu_host;
  auto& opened = a.opened;
  auto& w = a.w;
  cl::add_adapter_commands(console, adapter, files, args.basedir);
  cl::read_configs_from(console, adapter, files);  // `exec` finds a cfg in the game's packs too
  con_view.load_history();                         // the lines typed in the last run
  places.game_dir = own_folder(files);
  wire_videos(early);
  early.bot_children.basedir = args.basedir;  // sebot reads the maps from the player's packs
  playback.places = &places;                  // the demo's players' table names their places
  recorder.places = &places.locs;             // a recording keeps the place names it is played with
  cl::add_place_queries(console, places, listen, place_seen, adapter, files);
  if (args.recipes) cl::add_entity_debug_commands(console, place_seen);  // entlist, enthide
  ge::render::add_gpu_debug(console, gpu_debug, device.get(), [&] {
    return cl::gpu_debug_notes({&view_from, &listen, &place_seen, &picture.classic, &w, &h});
  });
  console.add_command(
      "gfxinfo",
      "gfxinfo: Prints the graphics card, its driver, the window's size and the "
      "picture's settings.",
      [&](ge::console::Console& c, const ge::console::Args&) {
        cl::GfxCard card;
        if (device) {
          const ge::gpu::AdapterReport& r = device->report;
          card = {r.name, r.driver, r.backend, r.software, r.vendor_id, r.device_id};
        }
        for (const std::string& l : cl::gfx_info_lines(device ? &card : nullptr, w, h, c.cvars()))
          c.print(l);
      });
  gpu_debug.shot.build = ge::capture::build_info_line(ge::capture::build_info());
  gpu_debug.shot.to_clipboard = ge::platform::set_clipboard_png;
  // The crosshair's code (`crosshair_code`, the Crosshair page), in the loaded game's colours.
  menu_host.colours = [&files, &adapter]() -> std::vector<uint8_t> {
    if (adapter.game == nullptr || sp::content_of(*adapter.game).palette.empty()) return {};
    std::vector<uint8_t> store;
    const std::span<const uint8_t> rgb =
        cl::game_palette(files, store, sp::content_of(*adapter.game));
    return {rgb.begin(), rgb.end()};
  };
  menu_host.copy = [](std::string_view text) { return ge::platform::set_clipboard_text(text); };
  menu_host.paste = [] { return ge::platform::clipboard_text(); };
  ge::hud::add_crosshair_code_command(
      console, early.hud.crosshair,
      [colours = menu_host.colours, kept = std::vector<uint8_t>()]() mutable {
        kept = colours();
        return std::span<const uint8_t>(kept);
      },
      menu_host.copy);
  chat.places = &places;
  sn::wire_team_chat(chat, listen, remote);  // said to the server joined, else the match hosted
  controls.choice.deathmatch = [&] {
    return cl::deathmatch_now(remote.active ? &remote.demo.state : nullptr, listen);
  };
  cl::add_team_chat(console, chat);
  // DEMOS: the game's recordings in every folder the player named.
  early.demos.show_game(adapter, files.vfs,
                        cl::settings_dir(args.basedir, args.game).parent_path().string());
  menu_host.table = &game_menu.set_table(adapter.menu(adapter), files);  // the game's pages
  menu_host.game_open = opened && !cl::archive_paths(files).empty();     // packs: a game to play
  menu_host.sebot = cl::sebot_installed(early.bot_children);  // the BOTS row only with sebot
  // SELECT GAME: the games added here, those remix plays with marked (client/content/installs.hpp).
  game_menu.games().set_lister([&] {
    std::vector<std::string> lent;
    if (remix.state.on) {
      lent.push_back(remix.state.other);
      for (const cl::KnownGame& g : remix.state.more) lent.push_back(g.id);
    }
    return cl::game_rows(base, args.profile, game_menu.game(), lent, args.game);
  });
}

// Where a bot of the window's plays (bot_children.hpp): the server joined, else the deathmatch
// the window hosts, on the port others join, else on a loopback port opened for the bots when
// `open` (an `addbot`), else, in Quake's campaign or Quake II's single player, as a companion
// (the game turned cooperative for it); what kept it from opening in `said` (sebot missing too:
// a companion is sebot's alone).
cl::BotPlace bot_place(MainEarly& early, bool open, std::string& said) {
  cl::BotPlace p;
  const sn::Remote& r = early.remote;
  cl::Listen& l = early.listen;
  if (r.active) {
    if (r.watch || r.joined == nullptr) return p;
    p.game = r.joined->id;
    p.server = r.server_name;
  } else if (l.server != nullptr && l.campaign_host != nullptr) {
    // A campaign: the companion joins its coop door (Quake's alone yet: sebot plays its monsters).
    const cl::ClientModule* m = cl::listen_module(l);
    if (m == nullptr || std::string_view(m->id) != "q1") return p;
    if (open && !cl::sebot_installed(early.bot_children)) {
      said = cl::kSebotMissing;
      return p;
    }
    if (!open && early.bot_children.pids.empty()) return p;  // `removebot`: none of sebot's here
    const int port = open ? cl::listen_coop_port(l, said) : l.bot_port;
    if (port <= 0) return p;
    p.game = m->id;
    p.server = "127.0.0.1:" + std::to_string(port);
    p.coop = "escort";
  } else if (l.server != nullptr && l.campaign_host == nullptr &&
             cl::listen_setting(l.opt, "deathmatch", "1") == "0") {
    // Quake II's single player, its rules' own game: the companion joins it turned cooperative.
    const cl::ClientModule* m = cl::listen_module(l);
    if (m == nullptr || std::string_view(m->id) != "q2") return p;
    if (open && !cl::sebot_installed(early.bot_children)) {
      said = cl::kSebotMissing;
      return p;
    }
    if (!open && early.bot_children.pids.empty()) return p;  // `removebot`: none of sebot's here
    const int port = open ? cl::listen_company_port(l, said) : l.bot_port;
    if (port <= 0) return p;
    p.game = m->id;
    p.server = "127.0.0.1:" + std::to_string(port);
    p.coop = "escort";
  } else if (l.server != nullptr && l.campaign_host == nullptr) {
    const cl::ClientModule* m = cl::listen_module(l);
    if (m == nullptr || std::string_view(m->id) == "q3") return p;
    if (!l.opt.guest_bots.empty()) return p;  // `cr_bots`: the server seats another game's bots
    int port = l.opt.port > 0 ? l.opt.port : l.bot_port;
    if (open) port = cl::listen_bot_port(l, said);
    if (port <= 0) return p;
    p.game = m->id;
    p.server = "127.0.0.1:" + std::to_string(port);
  }
  if (p.game == "q3") p.server.clear();  // its own bots, in the game
  return p;
}

// The BOTS of a server this window started (MainEarly::joined_bots_due), once the window is on it.
void start_joined_bots(MainEarly& early) {
  if (early.joined_bots_due <= 0 || !early.remote.active || early.remote.joined == nullptr) return;
  std::string said;
  const cl::BotPlace place = bot_place(early, false, said);
  if (place.server != early.joined_bots_at) {  // the window went elsewhere: the bots stay out
    if (!place.server.empty()) early.joined_bots_due = 0;
    return;
  }
  for (; early.joined_bots_due > 0; early.joined_bots_due--) {
    if (!cl::bot_children_word(early.bot_children, place, "addbot", said)) break;
    if (!said.empty()) early.console.print(said);
    if (!cl::sebot_installed(early.bot_children)) {  // said once, not for every bot asked
      early.joined_bots_due = 0;
      break;
    }
  }
}

void start_due_bots(MainEarly& early) {
  start_joined_bots(early);
  cl::Listen& l = early.listen;
  if (l.bots_due <= 0 || (!l.match && !l.campaign_host)) return;
  std::string said;
  const cl::BotPlace place = bot_place(early, true, said);
  if (place.server.empty()) {
    if (!said.empty()) early.console.print(said);
    l.bots_due = 0;
    return;
  }
  const std::string add = l.bots_due_skill.empty() ? "addbot" : "addbot " + l.bots_due_skill;
  for (; l.bots_due > 0; l.bots_due--) {
    if (!cl::bot_children_word(early.bot_children, place, add, said)) break;
    if (!said.empty()) early.console.print(said);
    if (!cl::sebot_installed(early.bot_children)) {  // said once, not for every bot asked
      l.bots_due = 0;
      break;
    }
  }
}

void tell_line(MainEarly& early, ge::hud::Feed& classic_notices, const std::string& line, double at,
               bool chat) {
  auto& console = early.console;
  auto& con_view = early.con_view;
  auto& hud = early.hud;
  auto& remote = early.remote;
  // A line a Quake III mod marks `[skipnotify]` goes to the console alone, never on screen.
  constexpr std::string_view kQuiet = "[skipnotify]";
  if (line.starts_with(kQuiet)) return console.print_quiet(line.substr(kQuiet.size()));
  console.print(line);
  const ge::console::ConsoleView::NotifySettings ns = con_view.notify_settings();
  if (!chat && se::told_frag(hud, line, at)) return;  // the frag feed shows it
  // Not a banner: the feeds (cl_chat_notify, scr_chathud); the classic HUD's notices are the
  // console's own notify lines (client/window/main_frame.cpp), its feed left empty.
  if (!line.starts_with('\n'))
    cl::tell_feeds(remote.ignore.chat,
                   se::look_from(hud.look) == se::Look::classic ? classic_notices : hud.notify,
                   line, chat, se::hud_style().ink, at, &ns);
}

void add_quit_commands(MainEarly& early, bool& farewell_said) {
  auto& console = early.console;
  auto& listen = early.listen;
  auto& quit = early.quit;
  // `quit [reason]` and `recycle [reason]`: a match hosted here tells its players first (quit:
  // the server is gone; recycle: reconnect, as one that comes back), then the window closes.
  const auto farewell = [&listen, &quit, &farewell_said](const CArgs& a, bool restart) {
    std::string reason;
    for (size_t i = 1; i < a.size(); i++) reason += (i > 1 ? " " : "") + a[i];
    cl::listen_farewell(listen, reason, restart);
    farewell_said = quit = true;
  };
  console.add_command("quit",
                      "quit [reason]: Closes the game. A match hosted here tells its players why.",
                      [farewell](Con&, const CArgs& a) { farewell(a, false); });
  console.add_command(
      "recycle",
      "recycle [reason]: Closes the game. A match hosted here tells its players to reconnect.",
      [farewell](Con&, const CArgs& a) { farewell(a, true); });
  console.add_command("net_restart", "net_restart: Opens a match hosted here again on sv_port.",
                      [&listen](Con& c, const CArgs&) {
                        std::string said;
                        cl::listen_net_restart(listen, listen.opt.port, said);
                        if (!said.empty()) c.print(said.substr(0, said.size() - 1));
                      });
}

void add_client_commands(MainEarly& early, const std::string& profile) {
  auto& bench = early.bench;
  auto& bench_ask = early.bench_ask;
  auto& con_view = early.con_view;
  auto& console = early.console;
  auto& listen = early.listen;
  auto& live_map = early.live_map;
  auto& music = early.music;
  auto& next_map = early.next_map;
  auto& pacing = early.pacing;
  auto& play_ask = early.play_ask;
  auto& playback = early.playback;
  auto& remote = early.remote;
  auto& talk = early.talk;
  auto& user_info = early.user_info;
  auto& word_first = early.word_first;
  cl::add_user_info_cvars(console, user_info);
  ge::platform::add_pacing_cvars(console, pacing);
  cl::add_demo_commands(console, bench_ask, play_ask, &early.with_ask);
  cl::hold_host_words(console, early.held_hosts);  // before the configs and the command line
  sn::add_remote_commands(console, remote);
  remote.ignore.here = [&listen, &remote] {  // the players of his own match, while none is joined
    return remote.active ? ge::console::ChatRoster{} : cl::listen_roster(listen);
  };
  remote.hosted_here = [&remote] { return cl::local_is(cl::local_server(), remote.server_name); };
  remote.watch_tv = [&early](const std::string& node) {
    early.tv_ask = node;
    return true;
  };
  remote.own_level = [&listen] { return listen.server != nullptr && listen.map; };
  cl::add_lobby_commands(console, listen, [&remote, &early](const std::string& w) {
    std::string said;  // `addbot` and `removebot`: sebot beside the game, where it plays
    const bool add = w == "addbot" || w.starts_with("addbot ");
    const cl::BotPlace place = bot_place(early, add, said);
    if (add && place.server.empty() && !said.empty()) {
      early.console.print(said);
      return true;
    }
    if (cl::bot_children_word(early.bot_children, place, w, said)) {
      if (!said.empty()) early.console.print(said);
      return true;
    }
    return sn::remote_lobby(remote, w);  // a server joined takes the lobby's words
  });
  console.add_command_synonym("delbot", "removebot");  // the window's bots, by either name
  ge::console::add_talk(console, con_view, talk);
  ge::net::add_voice_cvars(console.cvars(), early.voice_cvars);
  early.microphone.bind(console);  // voice_device, voice_echo, voice_devices, voice_test
  remote.talk = &talk;
  sn::add_server_commands(console, listen, remote);  // users, status, rcon, cmd, score, inven
  sn::add_window_words(console, con_view, listen, remote, next_map, &word_first,
                       &profile);  // map, sv, chat ...
  // The same words on the window's own server, for a game whose matches run on it.
  cl::add_local_admin(console, cl::local_server(),
                      [&remote] { return remote.active ? remote.server_name : std::string(); });
  word_first = [&](const std::string& l) { return cl::playback_pause_word(playback, bench, l); };
  cl::add_playback_commands(console, playback, bench);
  slm::add_live_map_cvars(console.cvars(), live_map.settings);
  ge::audio::add_music_commands(console, music);  // before the game's (Quake II's ogg_volume)
}

// Every setting a game module binds to (client/game_cvars.hpp), each joined game's own too.
cl::GameBindings game_bindings(MainEarly& early) {
  auto& files = early.files;
  auto& hud = early.hud;
  auto& controls = early.controls;
  auto& picture = early.picture;
  auto& nquake = early.nquake;
  auto& view_settings = early.view_settings;
  auto& remote = early.remote;
  auto& pacing = early.pacing;
  auto& con_view = early.con_view;
  auto& music = early.music;
  auto& con_look = early.con_look;
  auto& game_menu = early.game_menu;
  cl::GameBindings bindings{.files = &files,
                            .crosshair = &hud.crosshair,
                            .controls = &controls,
                            .noskins = &picture.stock_figures,
                            .items_still = &picture.items_still,
                            .model_shadows = &picture.model_shadows,
                            .flash_blend = &picture.flash_blend,
                            .sbar_fill = &hud.sbar_fill,
                            .nquake = nquake.on(),
                            .view = &view_settings,
                            .stuff_level = &remote.stuff.level,
                            .frame_cap = &pacing.settings.max_fps,
                            .light_intensity = &picture.light_intensity,
                            .light_lift = &picture.light_lift,
                            .no_glow = &picture.no_glow,
                            .q2fx = &picture.q2fx,
                            .q3fx = &picture.q3fx,
                            .overhead = &picture.overhead,
                            .chat = &remote.ignore.chat,
                            .team_chat = &early.chat,
                            .console_view = &con_view,
                            .music = &music,
                            .console = &con_look,
                            .menu = &game_menu};
  for (const sn::NetModule* m : sn::net_modules())  // each joined game's own settings
    if (m->remote_bindings != nullptr) m->remote_bindings(remote, bindings);
  return bindings;
}

bool hidden_can_end(const MainEarly& early, const Args& args, bool opened) {
  if (!args.hidden) return true;
  const auto asked = [&](std::string_view word) {
    return std::ranges::find(args.plus, word) != args.plus.end();
  };
  for (size_t w = 0; w + 1 < args.plus.size(); w++) {
    std::string text;
    if (args.plus[w] != "+exec" ||
        early.console.read_file(ge::console::cfg_file_name(args.plus[w + 1]), text))
      continue;
    out::error("shooters_edge: +exec " + args.plus[w + 1] +
               ": no such file, so this hidden run would never end; next: put it in the game's "
               "folder, or name one that is there");
    return false;
  }
  if (opened || args.recipes || args.frames != 0 || !args.manual.empty() || !args.tv.empty() ||
      !args.demovideo.empty() || !args.playdemo.empty() || !args.timedemo.empty() ||
      asked("+connect") || asked("+quit"))
    return true;
  out::error("shooters_edge: no game to open (" + early.error +
             "), and -hidden has nobody to pick one; next: name its folder, +set fs_basegame q1 "
             "+set fs_basedir_q1 <folder>");
  return false;
}

// The game folder opened or not, told; false when the window cannot go on without it (a map other
// than the arena asked for), the menu's clicks from the free recordings when there are no packs.
bool tell_game_opened(MainEarly& early, bool opened) {
  auto& next_map = early.next_map;
  auto& error = early.error;
  auto& files = early.files;
  if (!opened) {
    if (!next_map.empty() && next_map != "arena") {
      out::error("shooters_edge: the game folder did not open: " + error +
                 "; see docs/shooters-edge.md § Playing it");
      return false;
    }
    out::status("shooters_edge: no game yet (" + error + "); pick one on SELECT GAME");
    // The menu's clicks: the free recordings under the classic names (own_sounds.hpp).
#ifdef SE_CONTENT_DIR
    const std::string content = cl::find_content_dir(SE_CONTENT_DIR);
#else
    const std::string content = cl::find_content_dir("");
#endif
    cl::OwnSounds own;
    std::string why;
    if (content.empty() || !cl::mount_own_sounds(files, content, own, why))
      out::warn("shooters_edge: the menu is silent: " +
                (content.empty() ? std::string("no games/shooters_edge/content here") : why) +
                "; run from the tree's root");
  } else {
    out::status("shooters_edge: " + std::to_string(cl::archive_paths(files).size()) +
                " archives on the search path of " + files.folder);
    if (!files.added.empty()) {
      std::string names;
      for (const std::string& at : files.added)
        names += (names.empty() ? "" : ", ") + std::filesystem::path(at).filename().string();
      early.console.print("This game is modified: " + names + " added.");
    }
  }
  return true;
}

// `startdemos <names>` sets the title's recordings and starts them with nothing else up; `stopdemo`
// stops the one playing (`stages`: the frame's state, set before any command runs).
void add_demo_list_commands(MainEarly& early, MainLate& late, MainRun* const& stages,
                            bool& stop_demo) {
  auto& console = early.console;
  auto& files = early.files;
  auto& listen = early.listen;
  auto& remote = early.remote;
  auto& bench = early.bench;
  auto& next_map = early.next_map;
  auto& attract_next = late.attract_next;
  console.add_command("startdemos",
                      "startdemos <demo>...: Sets the recordings the title plays in turn.",
                      [&](Con& c, const CArgs& a) {
                        c.cvars().set("menu_attract", a.rest(0), ge::console::Source::local);
                        attract_next = 0;
                        if (!listen.map && !remote.active && !bench.active && next_map.empty())
                          main_window::start_attract(*stages);
                      });
  console.add_command("stopdemo", "stopdemo: Stops the recording playing.",
                      [&](Con&, const CArgs&) { stop_demo = true; });
  console.set_command_related("stopdemo", "playdemo startdemos");
  cl::add_path_command(console, files);
}

}  // namespace shooters_edge::client::detail::main_window
