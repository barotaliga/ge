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
#include "console/view.hpp"
#include "core/output.hpp"
#include "gpu/device.hpp"
#include "gpu/frame_gate.hpp"
#include "gpu/surface.hpp"
#include "gpu/target.hpp"
#include "hud/hud.hpp"
#include "hud/spinner.hpp"
#include "input/mouse_capture.hpp"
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
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/args.hpp"
#include "shooters_edge/client/bot_client.hpp"
#include "shooters_edge/client/cinematic.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/controls.hpp"
#include "shooters_edge/client/coop_mode.hpp"
#include "shooters_edge/client/corners.hpp"
#include "shooters_edge/client/crash_note.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/client/demo_check.hpp"
#include "shooters_edge/client/demo_eyes.hpp"
#include "shooters_edge/client/demo_free_look.hpp"
#include "shooters_edge/client/demo_fx.hpp"
#include "shooters_edge/client/demo_heard.hpp"
#include "shooters_edge/client/demo_pack.hpp"
#include "shooters_edge/client/demo_playback.hpp"
#include "shooters_edge/client/demo_video.hpp"
#include "shooters_edge/client/entity_debug.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/game_folder.hpp"
#include "shooters_edge/client/game_screen.hpp"
#include "shooters_edge/client/game_start.hpp"
#include "shooters_edge/client/gpu_debug.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/client/home_preset.hpp"
#include "shooters_edge/client/host_dedicated.hpp"
#include "shooters_edge/client/hud_overlays.hpp"
#include "shooters_edge/client/install_ask.hpp"
#include "shooters_edge/client/install_configs.hpp"
#include "shooters_edge/client/install_search.hpp"
#include "shooters_edge/client/installs.hpp"
#include "shooters_edge/client/late_start.hpp"
#include "shooters_edge/client/listen_record.hpp"
#include "shooters_edge/client/listen_sound.hpp"
#include "shooters_edge/client/lobby_console.hpp"
#include "shooters_edge/client/manual.hpp"
#include "shooters_edge/client/map_load.hpp"
#include "shooters_edge/client/menu_sound.hpp"
#include "shooters_edge/client/own_sounds.hpp"
#include "shooters_edge/client/place_names.hpp"
#include "shooters_edge/client/place_seen.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/client/remix_pictures.hpp"
#include "shooters_edge/client/remix_video.hpp"
#include "shooters_edge/client/remix_voice.hpp"
#include "shooters_edge/client/render_words.hpp"
#include "shooters_edge/client/scores.hpp"
#include "shooters_edge/client/screen_2d.hpp"
#include "shooters_edge/client/settings.hpp"
#include "shooters_edge/client/take_in.hpp"
#include "shooters_edge/client/team_chat.hpp"
#include "shooters_edge/client/timedemo.hpp"
#include "shooters_edge/client/title.hpp"
#include "shooters_edge/client/trouble_icons.hpp"
#include "shooters_edge/client/tv_live.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/view_behind.hpp"
#include "shooters_edge/client/view_from.hpp"
#include "shooters_edge/client/window_cvars.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_models.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/classic_art.hpp"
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
#include "shooters_edge/server/commands.hpp"
#include "shooters_edge/server/mod_match.hpp"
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
  std::function<void(double, double, std::basic_string_view<char>, double, bool, bool)> f;
  void operator()(double a0, double a1, std::basic_string_view<char> a2, double a3, bool a4 = false,
                  bool a5 = false) const {
    f(a0, a1, a2, a3, a4, a5);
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

struct HeldNames {
  std::function<std::span<const std::basic_string_view<char> >(bool)> f;
  std::span<const std::basic_string_view<char> > operator()(bool a0) const { return f(a0); }
};

struct SwitchStep {
  std::function<void(const std::string&)> f;
  void operator()(const std::string& a0) const { f(a0); }
};

struct RemixNow {
  std::function<const shooters_edge::client::RemixSettings&()> f;
  const shooters_edge::client::RemixSettings& operator()() const { return f(); }
};

struct RemixWear {
  std::function<bool(bool)> f;
  bool operator()(bool a0) const { return f(a0); }
};

struct ContentRow {
  std::function<const ge::classic::content::Profile&()> f;
  const ge::classic::content::Profile& operator()() const { return f(); }
};

// run_main's state the stages read and change, by reference, and its calls.
struct MainRun {
  ge::console::Console& console;
  ge::classic::content::SearchPath& files;
  PlaceNames& places;
  ge::gpu::Surface& surface;
  std::unique_ptr<ge::gpu::Device>& device;
  bool& demo_world;
  DemoFolder& bench_folder;
  VoiceSpeaker& voice;
  TvWatch& tv_watch;
  RemixFiles& remix;
  bool& locs_fetched;
  shooters_edge::livemap::Watch& live_map;
  ge::platform::InputSnapshot& input;
  shooters_edge::hud::Hud& hud;
  DemoHearing& hearing;
  ge::render::GpuDebug& gpu_debug;
  shooters_edge::hud::HudArt& free_art;
  double& demo_level_t;
  bool& demo_hold;
  shooters_edge::hud::HudArt& classic_art;
  ge::gpu::Target& bench_off;
  size_t& bench_models;
  wgpu::Future& bench_in_flight;
  FxState& bench_fx_state;
  FxFrame& bench_fx;
  DemoFx& bench_demo_fx;
  bool& attract;
  GameAdapter& adapter;
  std::unique_ptr<WorldDraw, WorldDrawDeleter>& world;
  WindowCvars& win;
  std::vector<ge::viewmodel::HeldModel>& weapons;
  shooters_edge::view::ViewSettings& view_settings;
  ViewFrom& view_from;
  ServerRemix& told;
  ge::audio::Synth& synth;
  StrideSettings& stride_cvars;
  ViewState& shown;
  ge::capture::Screenshots& shots;
  ge::render::WindowShots& shot_copy;
  ScreenGraph& screen_graph;
  RenderWords& render_words;
  shooters_edge::net::Remote& remote;
  bool& quit;
  const float& px_per_unit;
  int64_t& presented;
  DemoPlayback& playback;
  PlaceSeen& place_seen;
  ge::classic::look::Picture& picture;
  ge::platform::Pacing& pacing;
  ge::ui::DrawList& overlay;
  ge::audio::MusicConsole& music;
  ge::input::MouseCapture& mouse;
  const double& kDemoSettle;
  HeldState& in_hand;
  HeldFire& held_fire;
  ge::input::InputState& held;
  int& w;
  int& h;
  GameStart& game_start;
  shooters_edge::menu::GameMenu& game_menu;
  GameCvarValues& game_cvars;
  DemoFreeLook& free_look;
  double& frame_gpu_ms;
  std::string& error;
  bool& demo_shown;
  MapLoad& demo_load;
  DemoEyes& demo_eyes;
  ControlSettings& controls;
  ge::console::ConsoleView& con_view;
  shooters_edge::menu::ClassicConsole& con_look;
  TeamChat& chat;
  ge::camera::CameraCvars& camera_cvars;
  shooters_edge::menu::BoardView& board_view;
  uint64_t& bench_shown_ns;
  std::unique_ptr<LoadedMap>& bench_map;
  std::string& bench_ask;
  Timedemo& bench;
  bool& attract_waits;
  Args& args;
  uint64_t& centred;
  ge::ui::ConsoleKeys& con_keys;
  ge::shooter::PitchDrift& drift;
  shooters_edge::client::FxFrame& fx;
  shooters_edge::client::FxState& fx_state;
  double& game_paused;
  shooters_edge::client::Listen& listen;
  shooters_edge::client::LoadLine& load_line;
  shooters_edge::client::MapLoad& loader;
  shooters_edge::menu::Host& menu_host;
  bool& on_title;
  uint64_t& printed;
  shooters_edge::client::ListenRecorder& recorder;
  shooters_edge::client::UserInfo& user_info;
  bool& world_current;
  bool& attract_asked;
  shooters_edge::client::BaseGame& base;
  std::string& base_seen;
  shooters_edge::client::CoopMode& coop_mode;
  shooters_edge::client::TakeIn& copy_in;
  const std::string& data_root;
  std::string& folder_ask;
  shooters_edge::client::GameContent& game_content;
  shooters_edge::client::ListenHearing& heard_here;
  shooters_edge::client::InstallAsk& install_ask;
  std::string& load_ask;
  const bool& measured;
  std::string& next_map;
  std::string& pack_ask;
  bool& pictures_enhanced;
  bool& play_ask;
  double& switch_t;
  bool& vsync;
  std::unique_ptr<ge::platform::Window>& window;
  std::future<shooters_edge::client::ClassicPictures>& first_pictures;
  ge::ui::Vec2& last_pointer;
  bool& menu_at_start;
  shooters_edge::client::MenuSounds& menu_sounds;
  bool& paused_before_menu;
  ge::input::Queue& queue;
  shooters_edge::client::GameBindings& bindings;
  bool& fx_palette_read;
  std::vector<std::string>& model_dirs;
  shooters_edge::client::HomePreset& nquake;
  bool& switching;
  std::function<bool()>& back_to_listen;
  int& bench_failed;
  std::string& remix_for;
  std::array<std::string, 10>& remix_items;
  std::string& remix_off;
  std::pair<bool, bool>& remix_open;
  shooters_edge::client::RemixSettings& remix_settings;
  std::string& worn_said;
  ge::particles::Book& fx_book;
  std::vector<unsigned char>& fx_palette;
  uint64_t& attract_next;

  RebuildWorld rebuild_world;
  EndBench end_bench;
  Tell tell;
  std::function<LoadWindow(double)> window_at;
  std::function<bool()> start_attract;
  std::function<bool()> remix_sync;
  std::function<void(FxState&)> ready_fx;
  std::function<void()> present_frame;
  std::function<ge::hud::Style()> hud_look;
  std::function<double()> heard;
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
  HeldNames held_names;
  SwitchStep switch_step;
  RemixNow remix_now;
  RemixWear remix_wear;
  ContentRow content_row;
};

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
  enum Kind : std::uint8_t { on, next, exit };
  Kind kind = on;
  int code = 0;
};
inline constexpr FrameEnd kGoOn{FrameEnd::on};
inline constexpr FrameEnd kNextFrame{FrameEnd::next};
inline constexpr FrameEnd exit_with(int code) { return {FrameEnd::exit, code}; }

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
};
FrameEnd menu_frame(MainRun& r, const MenuFrame& f);

// SELECT GAME's folder, `import` or the settings: the install opened in the window, its loading
// shown as it goes (main_calls.cpp).
bool open_folder(MainRun& r, const std::string& basedir);

// The benchmark over: its report, vsync back, the listen server's world again; false: quit.
bool end_bench(MainRun& r, const std::string& why, double now_s, bool by_player = false);

// The cr_ settings worn as they stand; false: the loader is busy, in step next frame.
bool remix_sync(MainRun& r);

// The remix worn from the next map (`reopened`: worn again as its settings say).
bool remix_wear(MainRun& r, bool reopened);

// The new map's first view: where the player stands.
LoadWindow window_at(MainRun& r, double t);

// The pack's palette and effects' book for the classic effects, read once a folder, handed to `s`.
void ready_fx(MainRun& r, client::FxState& s);

// The next of `startdemos`' list started, with nothing else up; false: none.
bool start_attract(MainRun& r);

// A new map's or a new server's: what was seen of the last one let go, the user info sent again.
void forget_seen(MainRun& r);

// The world drawn again for `map` and `load`'s models, through `from` (a demo's folder).
bool rebuild_world(MainRun& r, const client::LoadedMap& map, const client::ModelLoad& load,
                   const client::SearchPath& from, bool now, bool keep = false);

}  // namespace shooters_edge::client::detail::main_window
