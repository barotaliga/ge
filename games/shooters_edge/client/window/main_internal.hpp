// THE WINDOW'S FRAME LOOP IN STAGES: what run_main (main.cpp) shares with the stages it hands a
// frame to, one struct of references to its own state and calls to its own lambdas, built once
// before the loop. Not part of any API: main.cpp and its stage files include it.
//
// ge:summary The frame loop's shared state for main.cpp's stages: references to run_main's own
// ge:summary state and its calls, and each stage's entry
// ge:keywords run-main frame-loop main-stages watch-frame
// ge:skill shooter
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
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
#include <tuple>
#include <utility>
#include <vector>

#include "audio/music_console.hpp"
#include "audio/synth.hpp"
#include "camera/cvars.hpp"
#include "capture/build_info.hpp"
#include "capture/screenshot.hpp"
#include "console/cfg.hpp"
#include "console/clock_macros.hpp"
#include "console/commands_file.hpp"
#include "console/console.hpp"
#include "console/lex.hpp"
#include "console/talk.hpp"
#include "console/view.hpp"
#include "core/output.hpp"
#include "gpu/device.hpp"
#include "gpu/frame_gate.hpp"
#include "gpu/surface.hpp"
#include "gpu/target.hpp"
#include "gpu/vendor_latency.hpp"
#include "hud/hud.hpp"
#include "hud/spinner.hpp"
#include "input/mouse_capture.hpp"
#include "input/names.hpp"
#include "input/state.hpp"
#include "net/net_cvars.hpp"
#include "net/voice_codec.hpp"
#include "platform/audio.hpp"
#include "platform/controls_deck.hpp"
#include "platform/devices.hpp"
#include "platform/menu_keys.hpp"
#include "platform/microphone.hpp"
#include "platform/pacing.hpp"
#include "platform/reveal.hpp"
#include "platform/screen_settings.hpp"
#include "platform/window.hpp"
#include "play/session_flags.hpp"
#include "play/window_output.hpp"
#include "render/debug_views.hpp"
#include "render/gpu_debug.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/chat/aimed_player.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/place_seen.hpp"
#include "shooters_edge/client/chat/talk_gate.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/content/cinematic.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/data_switch.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/install_ask.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/content/map_pictures.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/demos/demo_check.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/demos/demo_free_look.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_library.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/packing_fetch.hpp"
#include "shooters_edge/client/demos/picture_jobs.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "shooters_edge/client/demos/watched_moments.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/held/lent_hand.hpp"
#include "shooters_edge/client/held/own_held.hpp"
#include "shooters_edge/client/held/pickup_watch.hpp"
#include "shooters_edge/client/hud/corners.hpp"
#include "shooters_edge/client/hud/hit_mark.hpp"
#include "shooters_edge/client/hud/hud_overlays.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/hud/trouble_icons.hpp"
#include "shooters_edge/client/join/download_box.hpp"
#include "shooters_edge/client/listen/bot_children.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/listen/listen_sound.hpp"
#include "shooters_edge/client/listen/lobby_console.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_live.hpp"
#include "shooters_edge/client/remix/remix_pictures.hpp"
#include "shooters_edge/client/remix/remix_video.hpp"
#include "shooters_edge/client/remix/remix_voice.hpp"
#include "shooters_edge/client/sound/directed_music.hpp"
#include "shooters_edge/client/sound/menu_sound.hpp"
#include "shooters_edge/client/sound/own_sounds.hpp"
#include "shooters_edge/client/sound/room_ear.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/client/view/death_view.hpp"
#include "shooters_edge/client/view/entity_debug.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/view/view_behind.hpp"
#include "shooters_edge/client/view/view_from.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/crash_note.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/discord_presence.hpp"
#include "shooters_edge/client/window/freeze_watch.hpp"
#include "shooters_edge/client/window/game_start.hpp"
#include "shooters_edge/client/window/gpu_debug.hpp"
#include "shooters_edge/client/window/home_preset.hpp"
#include "shooters_edge/client/window/late_start.hpp"
#include "shooters_edge/client/window/manual.hpp"
#include "shooters_edge/client/window/save_shot.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/client/window/stream_picture.hpp"
#include "shooters_edge/client/window/title.hpp"
#include "shooters_edge/client/window/window_cvars.hpp"
#include "shooters_edge/client/window/window_frame_gen.hpp"
#include "shooters_edge/client/window/window_log.hpp"
#include "shooters_edge/client/window/window_stream.hpp"
#include "shooters_edge/client/world/reload_watch.hpp"
#include "shooters_edge/client/world/render_words.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/hud/lobby_page.hpp"
#include "shooters_edge/hud/status.hpp"
#include "shooters_edge/livemap/watch.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/level_screens.hpp"
#include "shooters_edge/menu/lobby_screen.hpp"
#include "shooters_edge/menu/scoreboard.hpp"
#include "shooters_edge/net/game_browse.hpp"
#include "shooters_edge/net/game_commands.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/remote_rulesets.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/words.hpp"
#include "shooters_edge/view/hand.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "ui/console.hpp"
#include "ui/console_keys.hpp"
#include "ui/draw.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client::detail::main_window {

// A timedemo shows one frame in this many ns (30 a second) and draws the rest offscreen.
inline constexpr uint64_t kBenchShowNs = 33'333'333;

// One of run_main's lambdas called through a reference to it (it outlives every stage).
template <class F>
auto by_ref(F& f) {
  return [&f](auto&&... a) -> decltype(auto) { return f(std::forward<decltype(a)>(a)...); };
}

// run_main's calls that take a default argument, kept with it.
struct RebuildWorld {
  std::function<bool(const LoadedMap&, const ModelLoad&, const SearchPath&, bool, bool)> f;
  bool operator()(const LoadedMap& map, const ModelLoad& load, const SearchPath& from, bool now,
                  bool keep = false) const {
    return f(map, load, from, now, keep);
  }
};
struct EndBench {
  std::function<bool(const std::string&, double, bool)> f;
  bool operator()(const std::string& why, double now_s, bool by_player = false) const {
    return f(why, now_s, by_player);
  }
};
struct Tell {
  std::function<void(const std::string&, double, bool)> f;
  void operator()(const std::string& line, double at, bool chat = false) const {
    f(line, at, chat);
  }
};

struct ForgetSeen {
  std::function<void()> f;
  void operator()() const { f(); }
};

struct HearHere {
  std::function<void(double)> f;
  void operator()(double a0) const { f(a0); }
};

struct LoadListenWorld {
  std::function<void(double)> f;
  void operator()(double a0) const { f(a0); }
};

struct TitleFrame {
  std::function<void(double, double, std::basic_string_view<char>, double, bool, bool,
                     std::basic_string_view<char>)>
      f;
  void operator()(double a0, double a1, std::basic_string_view<char> a2, double a3, bool a4 = false,
                  bool a5 = false, std::basic_string_view<char> a6 = {}) const {
    f(a0, a1, a2, a3, a4, a5, a6);
  }
};

struct LoadPictures {
  std::function<bool(bool)> f;
  bool operator()(bool a0) const { return f(a0); }
};

struct OpenFolder {
  std::function<bool(const std::string&)> f;
  bool operator()(const std::string& a0) const { return f(a0); }
};

struct SaveSettings {
  std::function<void()> f;
  void operator()() const { f(); }
};

// The series' settings read again over the defaults (classic/game_configs.hpp: a game whose own
// config is left for another game or deleted).
struct ReloadGlobal {
  std::function<void()> f;
  void operator()() const { f(); }
};

// The series' config as the loaded game reads it (install_configs.hpp).
struct SeriesNow {
  std::function<client::SeriesConfig()> f;
  client::SeriesConfig operator()() const { return f(); }
};

struct HeldNames {
  std::function<std::span<const std::basic_string_view<char> >(bool)> f;
  std::span<const std::basic_string_view<char> > operator()(bool a0) const { return f(a0); }
};

struct SwitchStep {
  std::function<void(const std::string&, float)> f;
  void operator()(const std::string& a0, float a1) const { f(a0, a1); }
};

struct RemixNow {
  std::function<const shooters_edge::client::RemixSettings&()> f;
  const shooters_edge::client::RemixSettings& operator()() const { return f(); }
};

struct ContentRow {
  std::function<const ge::classic::content::Profile&()> f;
  const ge::classic::content::Profile& operator()() const { return f(); }
};

// A join waiting for its server's game to be the one loaded (main_join.cpp).
struct JoinThen {
  std::string game = {};  // a profile's id
  std::string line = {};  // the console line said once it is loaded; "" none waits
  bool adding = false;    // the game is not added: waits while SELECT GAME is up
};

// The window's first state (declared before its GPU device, so it outlives it), owned by run_main
// and read by the frame's stages: each a default or a constant to begin with.
// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding): fields by subject
struct MainEarly {
  // con_logfile: the console's lines kept in a file (client/window/window_log.hpp); outlives the
  // console.
  WindowLog log;
  // The console: its lines on the terminal and in its scrollback; the client's commands.
  ge::console::Console console;
  ge::console::ConsoleView con_view{console};  // the drop-down console over it
  std::string next_map;
  bool quit = false;
  ControlSettings controls;
  ge::classic::look::Picture picture;
  shooters_edge::client::Listen listen;
  shooters_edge::client::CoopMode
      coop_mode;       // sv_coop and its settings (client/listen/coop_mode.hpp)
  ViewFrom view_from;  // r_viewfrom and viewfrom: a picture of one spot (client/view/view_from.hpp)
  ge::render::GpuDebug gpu_debug;  // gpustats and gpudebug (render/gpu_debug.hpp)
  FreezeWatch freeze;              // a long frame's line in the console (freeze_watch.hpp)
  int speeds = 0;                  // r_speeds (render/debug_views.hpp): the frame's counters
  ge::render::SpeedsWatch speeds_watch;
  RenderWords render_words;  // `sky` and `timerefresh` (client/world/render_words.hpp)
  shooters_edge::view::ViewSettings view_settings;
  StrideSettings stride_cvars;           // v_stride...: Quake III's walk, any game's choice
  ge::camera::CameraCvars camera_cvars;  // v_bob, v_rollangle, v_kick... at the classic look's
  shooters_edge::client::UserInfo
      user_info;    // SETUP's colours (and the console's `name`), sent as they change
  WindowCvars win;  // vid_fullscreen (followed each frame), vid_display, volume, ...
  // vid_vsync, cl_maxfps, cl_maxfps_hz, vid_lowlatency, scr_showfps and `framestats`.
  ge::platform::Pacing pacing;
  std::string bench_ask;              // a demo the console asked to benchmark (`timedemo`) or play
  bool play_ask = false;              // the demo asked for is played at its own pace (`playdemo`)
  std::vector<std::string> with_ask;  // more players' demos of its match (together_play.hpp)
  Timedemo bench;
  WatchedMoments watched;             // the player watched, frame by frame, for controls_record
  shooters_edge::net::Remote remote;  // `connect`: the window on a server elsewhere
  std::string tv_ask;                 // `watch`: one of our TV's broadcasts asked for, host:port
  shooters_edge::client::BotChildren bot_children;  // `addbot`: sebot started beside the game
  // A server this window started with BOTS (host_dedicated.hpp's `sebot_bots`): that many sebot
  // children join it once the window has (start_due_bots).
  std::string joined_bots_at;
  int joined_bots_due = 0;
  HeldHosts held_hosts;   // the command line's own matches, until the window hosts
  DemoPlayback playback;  // a played demo's bar, controls and highlights (demo_playback.hpp)
  shooters_edge::livemap::Watch
      live_map;  // a match from above on TV and in demos (demo_map, livemap/watch.hpp)
  // The window's sound (client/listen/listen_sound.hpp, client/demos/demo_heard.hpp), at `volume`.
  ge::audio::MusicConsole music;  // the kept soundtrack (`cd`, `bgmvolume`): outlives the synth
  ge::audio::Synth synth;         // outlives the device that pulls it (opened with the window)
  // Voice chat: its settings (net/net_cvars.hpp), the microphone and when it is sent (mic_frame).
  ge::net::VoiceConfig voice_config;
  ge::net::VoiceCvars voice_cvars{.config = &voice_config};
  TalkGate talk_gate;
  ge::platform::Microphone microphone;
  ge::platform::WindowDesk desk{win, console};  // the screen, as the menu's rows ask it
  shooters_edge::menu::GameMenu game_menu;
  DemoLibrary demos;        // the recordings DEMOS lists and searches (demo_library.hpp)
  std::string demo_up;      // the demo being watched at its pace, as asked for; "" none
  bool demo_noted = false;  // where it is was written down as the menu opened over it
  ge::replay::RecordingStart demo_start;  // where the demo DEMOS asked for begins
  PackingDesk packing;  // a packed recording's files, asked for and fetched (packing_fetch.hpp)
  DataSwitch data;      // the data folders, and a change of them (data_switch.hpp)
  WindowStream stream;  // the window streamed live, once the player starts it (window_stream.hpp)
  DiscordPresence discord;         // what is played shown on Discord (discord_presence.hpp)
  JoinThen join_then;              // a join waiting for its server's game (main_join.cpp)
  MapPictures map_pictures;        // the picture behind a demo's scores (map_pictures.hpp)
  std::string map_pictures_of;     // the game they are shown for
  PictureJobs picture_jobs;        // ended recordings given their pictures (picture_jobs.hpp)
  VideoSaver videos;               // demos and moments being saved as videos (video_save.hpp)
  bool demo_folder_asked = false;  // the folder chooser is up for DEMOS
  // The console in the loaded classic game's own letters and background (menu/classic_console.hpp).
  shooters_edge::menu::ClassicConsole con_look;
  shooters_edge::menu::BoardView board_view;
  shooters_edge::hud::HudArt classic_art;
  // scr_conspeed in the loaded game's unit (client/window/game_start.hpp), known before the
  // configs.
  GameStart game_start;
  shooters_edge::client::LoadLine
      load_line;  // a classic game's map loading in the console (client/content/map_load.hpp)
  // The loaded game's own settings in its layer (client/window/cvar_layers.hpp), meaning a shared
  // name.
  GameCvarValues game_cvars;
  ge::classic::content::SearchPath files;
  ScreenGraph screen_graph;  // scr_timegraph in every other game (client/hud/screen_2d.hpp)
  shooters_edge::client::HomePreset
      nquake;  // the home game's pack under the player's (Quake's cfg_nquake)
  shooters_edge::client::RemixSettings
      remix_settings;  // bound before the configs and `+cr_enabled 1` run
  shooters_edge::client::ListenRecorder recorder;  // `record` and `stop` (listen_record.hpp)
  std::string error;
  // A joined server's files read from and kept in the window's game folders (net/window_words).
  bool locs_fetched = false;  // a map's place names fetched: read again when its level starts
  // CHAT: the player's line to everyone or to the team, its codes and glyphs filled in first,
  // and the f_ aliases the game's events run (client/chat/team_chat.hpp).
  TeamChat chat;
  ge::console::Talk talk;  // chat and voice (console/talk.hpp): T, Y, U chat; V, B, N talk
  std::function<bool(const std::string&)> word_first;  // `pause` over a played demo
  shooters_edge::hud::Hud hud = shooters_edge::hud::make_hud();
  shooters_edge::client::UnderEar under_ear;  // the muffle under water (s_underwater, room_ear.hpp)
};

// The window's later state (declared after its GPU device), owned by run_main and read by the
// frame's stages: each a default or a constant to begin with.
// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding): fields by subject
struct MainLate {
  // vid_sidepresent: the Vulkan side device whose swap chain shows the frames (null: Dawn's).
  // Declared before the surface, which lets go of its presenter first.
  std::unique_ptr<ge::gpu::VulkanSide> side;
  ge::gpu::Surface surface;  // vid_hdr on an HDR display: a 16-bit float swap chain
  // vid_framegen: frames made between the drawn ones (null: off or not here).
  std::unique_ptr<shooters_edge::client::WindowFrameGen> frame_gen;
  StreamPicture stream_picture;  // the shown frames given to a stream, and its light
  double frame_gpu_ms = 0;
  ge::ui::DrawList overlay;
  // The map's place names, read as it starts and made in the game (client/chat/place_names.hpp).
  PlaceNames places;
  // Where the player is: the view watched, else the window's own (client/chat/place_seen.hpp).
  PlaceSeen place_seen;
  ConnectionWatch connection;  // scr_netgraph 2, in every game joined (client/hud/corners.hpp)
  HitMark hit_mark;            // cl_hit_markers, in every game (client/hud/hit_mark.hpp)
  // scr_upscale: the menu's and the status bar's pictures enhanced from the packs' cache; read
  // again when it flips and when an enhance run ends (client/content/classic_pictures.hpp). The
  // first read is on a thread, behind the title; the menu opens once they are in.
  RemixFiles remix;  // classic remix's other game's files (client/remix/remix.hpp), opened below
  // The programs, the campaign and the first map the folder holds (client/content/game_folder.hpp).
  shooters_edge::client::GameContent game_content;
  // The saves (the campaign's whole game: listen.hpp's `listen_save`), `<game>/saves/<name>.save`.
  std::string load_ask;  // a save the console asked to load (loaded where a map change is made)
  std::vector<uint8_t> load_bytes;  // that save itself, when no file holds it (main_controls.cpp)
  bool play_begins = false;         // recorded controls start on this frame (main_controls.cpp)
  // The held weapons (held.hpp): a classic game's own, else ours (the folder given, or the tree's).
  std::vector<ge::viewmodel::HeldModel> weapons;
  bool weapons_at_eye = false;  // `weapons` is a classic game's own (held.hpp's load_held_set)
  OwnHeld own_held;             // ours in their place (cr_items se: own_held.hpp)
  GlassGuns glass_guns;         // the guns the game draws itself, for an unseen player's glass
  std::vector<std::string> model_dirs;
  HeldFire held_fire;
  std::vector<std::string> weapon_names;  // `weapons`' models (remix.hpp's load_worn_held)
  LentHandState lent_hand;
  PickupWatch pickups;
  OwnHandFire own_hand;        // the fire on a gun the game draws itself (Quake III's)
  bool world_current = false;  // the world is the server's map's (not the last map's)
  HeldState in_hand;
  ServerRemix told;          // a server's or a demo's remix, not the player's own (remix.hpp)
  RemixPlayed remix_played;  // the cr_ settings the map played started with (remix_live.hpp)
  std::string worn_said;     // the last worn_line printed (worn_news)
  std::string missing_said;  // the last missing_games_line printed
  std::string lent_map;      // whose map is played, as the enhancing was told (tell_lent_map)
  // The remix's files as opened: cr_enabled, cr_expansions, the grapple or the techs asked for.
  std::tuple<bool, bool, bool> remix_open{false, true, false};
  std::string remix_for;
  std::string remix_off;     // why the remix is off though cr_enabled is on
  RemixParts remix_items{};  // remix.hpp's `remix_parts`
  // Who has the mouse (input/mouse_capture.hpp): the look, whenever the window has the focus and
  // nothing in `m_release` asks for the pointer. Taken below on the first frame.
  ge::input::MouseCapture mouse;
  ReloadWatch reload_watch;         // the settings the drawn world was read with (reload_watch.hpp)
  bool paused_before_menu = false;  // a played demo's pause when the menu opened over it
  bool vsync = true;  // false while a timedemo runs unlocked; the player's vid_vsync otherwise
  DemoFolder bench_folder;      // the demo's game folder (timedemo.hpp's demo_folder)
  size_t bench_models = 0;      // the model list's length the demo's world was made with
  FxFrame bench_fx;             // the demo's entities, players and effects this frame
  DemoFx bench_demo_fx;         // its temporary entities this level (demo_fx.hpp)
  ge::gpu::Target bench_off;    // the benchmark's frames that are not shown
  bool parts_lent = false;      // `controls.held_parts` is on for a play-back alone
  int64_t watched_frames = -1;  // the joined server's frame `watched` was last told
  uint64_t bench_shown_ns = 0;  // when the benchmark last showed a frame
  // The benchmark over: its report, vsync back, the listen server's world again.
  int bench_failed = 0;
  // `by_player`: the player stopped a played demo (Escape on a timedemo, or something else asked
  // for from the menu or the console over a paused one): not a failure.
  // THE RECORDINGS BEHIND THE MENU (`menu_attract`): the title's, in turn, ESCAPE closing the menu
  // to watch one; anything else asked for (a map, a game joined, a demo picked) stops them.
  bool attract = false;        // the demo playing is one of them
  bool attract_asked = false;  // one was asked for and has not started yet
  size_t attract_next = 0;     // the next one's place in the list
  bool attract_waits = false;  // one ended under the menu: the next once the menu closes
  // The last frame stays until the world is the demo's level; the console waits for `demo_shown`.
  bool demo_world = false;
  bool demo_shown = false;
  // A demo's first frames come before it places the player: seen only kDemoSettle s into its level,
  // the console held over the screen between the title's demos until then (`demo_hold`).
  double demo_level_t = 0;
  bool demo_hold = false;
  ge::shooter::PitchDrift drift;  // the campaign's pitch drift (controls.hpp)
  ge::input::Queue queue;
  ge::input::InputState held;
  ge::ui::ConsoleKeys con_keys;
  double game_paused = 0;  // s the game stood paused: its effects', view's, hand's clock held
  ge::platform::InputSnapshot input;
  ViewState shown;
  DeathView death_cam;     // v_deathcam (death_view.hpp), whichever way the view is drawn
  DemoFreeLook free_look;  // SHIFT held over a demo (demo_free_look.hpp)
  ge::ui::Vec2 last_pointer;
  // The system's pointer as last dressed (`m_pointer`): which reading of the game's pointers, which
  // of them (null: the system's arrow) and how large; dressed again when any changes.
  struct PointerWorn {
    int read = 0;
    const shooters_edge::menu::OfferedPointer* which = nullptr;
    int size = 0;
    bool operator==(const PointerWorn&) const = default;
  } pointer_worn;
  shooters_edge::client::FxFrame fx;
  // The pack's palette for the classic effects' specks, read again when the game folder changes.
  // and the effects the game's files define (particles/*.fx, world_fx.hpp), read with it.
  std::vector<unsigned char> fx_palette;
  ge::particles::Book fx_book;
  bool fx_palette_read = false;
  // A GAME SWITCHED SHOWS ITS LOADING: a frame before each long step of
  // `open_folder`, so the window never looks hung; the new game's look once its pictures are in.
  bool switching = false;
  LoadingScreen loading;  // Shooter's Edge's own, unless the look is a classic one
  double switch_t = 0;
  int64_t presented = 0;
  // The chat lines under a game's own bar: in the bar's letters, kept while its font is the same.
  shooters_edge::hud::HudArt chat_art;
  const ge::ui::Image* chat_font = nullptr;
};

// run_main's state the stages read and change, by reference, and its calls.
// The films played in the window (main_movie.cpp).
struct WindowFilms;
struct WindowFilmsDeleter {
  void operator()(WindowFilms* f) const;
};
using WindowFilmsPtr = std::unique_ptr<WindowFilms, WindowFilmsDeleter>;

struct MainRun {
  MainEarly& early;
  MainLate& late;
  std::unique_ptr<ge::gpu::Device>& device;
  VoiceSpeaker& voice;
  TvWatch& tv_watch;
  shooters_edge::hud::Hud& hud;
  DemoHearing& hearing;
  shooters_edge::hud::HudArt& free_art;
  wgpu::Future& bench_in_flight;
  FxState& bench_fx_state;
  GameAdapter& adapter;
  std::unique_ptr<WorldDraw, WorldDrawDeleter>& world;
  ge::capture::Screenshots& shots;
  ge::render::WindowShots& shot_copy;
  SaveShot& save_shot;  // each save's picture of its moment (save_shot.hpp), and its copy
  ge::render::ScreenshotCopy& save_copy;
  const float& px_per_unit;
  const double& kDemoSettle;
  int& w;
  int& h;
  MapLoad& demo_load;
  DemoEyes& demo_eyes;
  ge::console::ConsoleView& con_view;
  std::unique_ptr<LoadedMap>& bench_map;
  Args& args;
  size_t& centred;
  shooters_edge::client::FxState& fx_state;
  shooters_edge::client::MapLoad& loader;
  shooters_edge::menu::Host& menu_host;
  bool& on_title;
  size_t& printed;
  shooters_edge::client::BaseGame& base;
  std::string& base_seen;
  shooters_edge::client::TakeIn& copy_in;
  std::vector<std::filesystem::path>&
      series;  // the series config's files (client/window/settings.hpp)
  std::string& folder_ask;
  const std::string& folder_store;  // picked folders' rights (client/content/install_ask.hpp)
  shooters_edge::client::ListenHearing& heard_here;
  shooters_edge::client::InstallAsk& install_ask;
  const bool& measured;
  std::string& pack_ask;
  bool& pictures_enhanced;
  std::unique_ptr<ge::platform::Window>& window;
  // The microphone (wanted from the first talk key on) and the mouse's focus.
  bool& mic_tried;
  bool& mic_missing;  // none could be opened, and he was told
  std::vector<float>& mic_samples;
  bool& focused;
  bool& mouse_off_said;
  // The loop's own (main_frame.cpp): the commands file, the router, the pacing and its clock.
  ge::console::CommandsFeed& commands;
  ge::server::RouterKeep& router;
  ge::platform::DevicesPtr& devices;
  ge::platform::ControlsDeck&
      deck;               // the player's controls recorded and played (main_controls.cpp)
  WindowFilmsPtr& films;  // the films (main_movie.cpp)
  uint64_t& frame_start_ns;
  double& game_t;
  ge::gpu::FrameGate& gate;
  ge::gpu::VendorLatency& vendor;
  const ge::input::InputState& idle;
  uint64_t& last;
  int32_t& latency_applied;
  bool& vsync_applied;
  double& longest;
  bool& selecting_text;
  bool& text_on;
  bool& stop_demo;
  bool& attract_at_start;
  const std::unique_ptr<ge::platform::AudioOut>& speaker;
  WorldDrawPtr& title;
  std::future<shooters_edge::client::ClassicPictures>& first_pictures;
  bool& menu_at_start;
  shooters_edge::client::MenuSounds& menu_sounds;
  shooters_edge::client::DirectedMusic& directed;  // the music the game directs itself
  shooters_edge::client::GameBindings& bindings;
  std::function<bool()>& back_to_listen;

  RebuildWorld rebuild_world;
  EndBench end_bench;
  Tell tell;
  std::function<LoadWindow(double)> window_at;
  std::function<bool()> start_attract;
  std::function<void()> configure_surface;  // the surface at the window's size and vid_vsync
  LobbyElsewhere to_server;                 // the lobby's words to a server joined
  std::function<bool(bool)> remix_sync;
  std::function<void(FxState&)> ready_fx;
  std::function<void()> present_frame;
  std::function<ge::hud::Style()> hud_look;
  std::function<void()> set_faders;  // the player's volumes on the synth's buses
  std::function<std::span<const BehindMover>(const std::vector<ge::shooter::BrushModel>*)>
      behind_movers;
  std::function<void(GameScreen&, const shooters_edge::hud::Status&)> bar_chat_lines;
  std::function<wgpu::TextureView()> acquire_frame;
  ForgetSeen forget_seen;
  HearHere hear_here;
  LoadListenWorld load_listen_world;
  TitleFrame title_frame;
  LoadPictures load_pictures;
  OpenFolder open_folder;
  SaveSettings save_settings;
  ReloadGlobal reload_global;
  SeriesNow series_now;
  HeldNames held_names;
  SwitchStep switch_step;
  RemixNow remix_now;
  ContentRow content_row;
};

// Whether a title frame shows Shooter's Edge's loading screen, moved on by `dt` s: a start or a
// switch under way, or `coming` in flight, unless the look is a classic one or something else has
// the screen (`taken`: the menu, the lobby, a line of its own). `view`: the console, whose foot
// names a copy under way.
bool loading_page_due(MainLate& late, const look::Picture& picture, const Args& args, bool opened,
                      const MapLoad& coming, const ge::console::ConsoleView& view, bool joining,
                      bool taken, double dt);

// One frame's own values, made at the top of the loop.
struct FrameNow {
  double t = 0;     // the game's time, s
  double wall = 0;  // this frame's step of it, s
  bool shift_look = false;
  shooters_edge::net::RemoteStep joined = shooters_edge::net::RemoteStep::waiting;
  bool drawn_remote = false;
};

// How a stage leaves the frame: the frame goes on past it, the next frame starts, or run_main
// returns `code` (the window closes).
struct FrameEnd {
  enum Kind : std::uint8_t { on, next, exit, stop };
  Kind kind = on;
  int code = 0;
};
inline constexpr FrameEnd kGoOn{FrameEnd::on};
inline constexpr FrameEnd kNextFrame{FrameEnd::next};
inline constexpr FrameEnd exit_with(int code) { return {FrameEnd::exit, code}; }
inline constexpr FrameEnd kStop{
    FrameEnd::stop};  // the window closed: the loop ends, the run is told

// One frame of the window's loop (main_frame.cpp): kGoOn and kNextFrame both go on to the next.
FrameEnd main_frame(MainRun& r);

// A demo, a broadcast or a joined game drawn this frame (main_watch.cpp): its frames read and
// stepped, the world made for its level, the eyes, the world and the overlay drawn and presented.
FrameEnd watch_frame(MainRun& r, const FrameNow& f);

// OwnFrame: the frame's own values own_frame reads and changes, by reference.
struct OwnFrame {
  const ge::input::InputState& played;
  const bool& playing;
  const double& t;
  const double& wall;
  const bool& was_open;
  const bool& page_up;  // a game's own page over the level had the keys as the frame began
};
FrameEnd own_frame(MainRun& r, const OwnFrame& f);

// AsksFrame: the frame's own values asks_frame reads and changes, by reference.
struct AsksFrame {
  const double& t;
};
FrameEnd asks_frame(MainRun& r, const AsksFrame& f);

// MenuFrame: the frame's own values menu_frame reads and changes, by reference.
struct MenuFrame {
  const std::string& demo_before;
  const bool& joined_before;
  const std::string& map_before;
  const double& t;
  const double& wall;
  const bool& was_open;
  const bool& watched;
  GameScreen* page;  // the game's own page over the level, up as the frame began; null: none
};
FrameEnd menu_frame(MainRun& r, const MenuFrame& f);

// SELECT GAME's folder, `import` or the settings: the install opened in the window, its loading
// shown as it goes (main_calls.cpp).
bool open_folder(MainRun& r, const std::string& basedir);

// The game's folder mounted again with the packs of its multiplayer or its single player program
// (content/load_order.hpp's `two_programs`), what was read from the others let go and read again:
// the world, the menu, the pictures, the weapons, the sounds. A match hosted here ends. False,
// nothing changed, when they are mounted already, do not open, or the game has one program.
bool mount_program(MainRun& r, bool multiplayer);
// The packs a joined server does not play with passed over, or all read again
// (`Remote::shut_packs`): what is being read on a thread is waited for first.
void shut_packs(MainRun& r, const std::vector<bool>& shut);

// The benchmark over: its report, vsync back, the listen server's world again; false: quit.
// Where the demo being watched is, written down for DEMOS to go on from; `end`: it ran out.
void note_watched(MainRun& r, bool end = false);
bool end_bench(MainRun& r, const std::string& why, double now_s, bool by_player = false);

// The cr_ settings worn as they stand (`starting`: a map is about to be read, or none is played),
// or during a map those that apply at once (remix_live.hpp); false: the loader is busy, in step
// next frame.
bool remix_sync(MainRun& r, bool starting);
// The map drawn became another game's, or the played one's again: the enhancing is told, so its
// walls are made (remix_borrowed.hpp).
void tell_lent_map(MainRun& r);
bool use_pictures(MainRun& r, shooters_edge::client::ClassicPictures pics, bool say);
bool load_pictures(MainRun& r, bool say);
void mic_frame(MainRun& r, double t);
// `no_pointer`: none of the system's over the picture (a game's page is up that draws its own, a
// demo is watched with its play bar away).
void mouse_frame(MainRun& r, const ge::input::CaptureFacts& facts, bool no_pointer);
void bar_chat_lines(MainRun& r, GameScreen& bar, const shooters_edge::hud::Status& status);

// The remix `asked` worn: by the next map (`starting`), or by the one played (`reopened`: worn
// again, its files opened again).
bool remix_wear(MainRun& r, const RemixSettings& asked, bool reopened, bool starting);

// The new map's first view: where the player stands.
LoadWindow window_at(MainRun& r, double t);
// The set the hand is stepped with this frame, the world drawn's (own_held.hpp), and its fire; the
// hand told where that set is held.
struct HandSet {
  std::span<const ge::viewmodel::HeldModel> models;
  HeldFire& fire;
  std::span<const std::string> names;  // each one's model, where the set is a game's own
};
HandSet hand_set(MainRun& r);

// The pack's palette and effects' book for the classic effects, read once a folder, handed to `s`.
void ready_fx(MainRun& r, client::FxState& s);

// The next of `startdemos`' list started, with nothing else up; false: none.
bool start_attract(MainRun& r);

// A new map's or a new server's: what was seen of the last one let go, the user info sent again.
void forget_seen(MainRun& r);

// The world drawn again for `map` and `load`'s models, through `from` (a demo's folder).
bool rebuild_world(MainRun& r, const client::LoadedMap& map, const client::ModelLoad& load,
                   const client::SearchPath& from, bool now, bool keep = false);

// Each layer's cvars in its own (client/window/cvar_layers.hpp): no name merged unsaid (test held).
void add_view_settings(MainEarly& early);

// What set_listen_options reads besides the window's state, by reference.
struct SetListenOptions {
  shooters_edge::client::GameAdapter& adapter;
  shooters_edge::client::Args& args;
  shooters_edge::client::BaseGame& base;
  std::string& base_seen;
  const bool& measured;
  const bool& opened;
  const std::string& prefs;
};
// Whether the command line's own match started (`+spmap`): the window joins it, with no title.
bool set_listen_options(MainEarly& early, MainLate& late, const SetListenOptions& a);

// What wire_menu_to_game reads besides the window's state, by reference.
struct WireMenuToGame {
  shooters_edge::client::GameAdapter& adapter;
  shooters_edge::client::Args& args;
  shooters_edge::client::BaseGame& base;
  ge::console::ConsoleView& con_view;
  std::unique_ptr<ge::gpu::Device>& device;
  int& h;
  shooters_edge::menu::Host& menu_host;
  const bool& opened;
  int& w;
};
void wire_menu_to_game(MainEarly& early, MainLate& late, const WireMenuToGame& a);

// `quit`, `recycle` and `net_restart`: what closes the game or opens its match again, on the state
// they set.
void add_quit_commands(MainEarly& early, bool& farewell_said);
// A line told the player: the console, and the HUD's feeds unless it is a frag's or a quiet one
// (`classic_notices`: the classic HUD's feed, never drawn).
void tell_line(MainEarly& early, ge::hud::Feed& classic_notices, const std::string& line, double at,
               bool chat);
void add_client_commands(MainEarly& early, const std::string& profile);
// Where a bot of the window's plays (bot_children.hpp): the server joined, else the deathmatch
// the window hosts; a loopback port opened for the bots when `open`; why none in `said`.
shooters_edge::client::BotPlace bot_place(MainEarly& early, bool open, std::string& said);
// The bots a match the window hosts asked for (`Listen::bots_due`) started as sebot children.
void start_due_bots(MainEarly& early);

// Every setting a game module binds to (client/game_cvars.hpp), each joined game's own too.
shooters_edge::client::GameBindings game_bindings(MainEarly& early);

// The game folder opened or not, told; false when the window cannot go on without it.
bool tell_game_opened(MainEarly& early, bool opened);
// Whether a window never shown (-hidden) can come to its end: nobody is there to pick a game or to
// see that the file it was to run is not there. False once it has said why.
bool hidden_can_end(const MainEarly& early, const Args& args, bool opened);

// Videos saved from the game (main_videos.cpp): DEMOS and `demo_video` given `early.videos`, then
// each frame what was asked of the menu and over the demo watched, and what the saver tells.
void wire_videos(MainEarly& early);
void wire_demos(MainRun& r);  // what DEMOS is handed of the window (demo_library.hpp's `hands`)
void videos_frame(MainRun& r, double t);
// The live stream (main_stream.cpp): its settings and the STREAMING page's calls; each frame its
// state followed; `stream_take` gives it the shown frame, `stream_present` then draws the light
// over that frame and puts it up.
// `pull_streamed` is the audio device's pull, its user a StreamedSound.
struct StreamedSound {
  ge::audio::Synth* synth;
  WindowStream* stream;
};
void wire_stream(MainEarly& early);
void stream_frame(MainRun& r);
void stream_take(ge::gpu::Device& device, MainEarly& early, MainLate& late);
void stream_present(ge::gpu::Device& device, MainEarly& early, MainLate& late);
void pull_streamed(float* out, int frames, void* user);

// The data folders (main_data.cpp): opened at the start with the series config's files and the game
// chosen in them, returning an install to take in first ("" none); each frame, a change of them.
// `prefs_folder`: where what is the program's own is kept, by the command line in `args`.
std::string prefs_folder(const Args& args);
std::string start_folders(DataSwitch& data, Args& args, const std::string& prefs,
                          const std::vector<FoundInstall>& installs,
                          std::vector<std::filesystem::path>& series, BaseGame& base);
// The settings and the servers of the game in `basedir`, its own folder's or the shared ones, from
// here on. True when the settings are another file now.
bool follow_home(MainRun& r, const std::string& basedir);
void data_frame(MainRun& r);
// A recording that waits for another program's files (packing_fetch.hpp): the question put up, then
// its answer, the download and the recording played, a step a frame.
void ask_packing(MainRun& r, const PackingFiles& files, const std::string& demo,
                 const std::vector<std::string>& with);
void packing_frame(MainRun& r);
std::string setup_note(MainRun& r);  // SELECT GAME's note with no game open: a folder not there

// The player's controls recorded and played back (main_controls.cpp): what the window answers the
// deck's questions with (platform/controls_deck.hpp). `stages`: the frame's state, once it is set.
ge::platform::ControlsHost controls_host(MainEarly& early, MainRun* const& stages);

// The films (main_movie.cpp): the movie_ commands, for a `stages` set later; each frame a film's
// picture in place of the game's (true: the frame is drawn, or a video takes it); all closed
// before the GPU goes.
WindowFilmsPtr window_films(MainEarly& early, MainRun* const& stages);
bool films_frame(MainRun& r, double t, double wall);
void close_films(WindowFilms& films, ge::platform::AudioOut* speaker);

// Discord (main_discord.cpp): its settings, and each frame what is played told and a friend joined.
void wire_discord(MainEarly& early);
void discord_frame(MainRun& r, int64_t now_us);

// Joining opens the server's game (main_join.cpp): each frame, a server that answers as another
// game's; and `line` said in the game `game` (a profile's id), that game opened first when another
// is loaded.
void join_frame(MainRun& r);
void join_in_game(MainRun& r, const std::string& game, std::string line);

// `startdemos` and `stopdemo` (and `path`), over the frame's state once it is set.
void add_demo_list_commands(MainEarly& early, MainLate& late, MainRun* const& stages,
                            bool& stop_demo);

}  // namespace shooters_edge::client::detail::main_window
