// THE WINDOW'S FRAME LOOP IN STAGES: what run_main (main.cpp) shares with the stages it hands a
// frame to, one struct of references to its own state and calls to its own lambdas, built once
// before the loop. Not part of any API: main.cpp and its stage files include it.
//
// ge:summary The frame loop's shared state for main.cpp's stages: references to run_main's own
// ge:summary state and its calls, and each stage's entry
// ge:keywords run-main frame-loop main-stages watch-frame
// ge:skill shooter
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "audio/music_console.hpp"
#include "audio/synth.hpp"
#include "camera/cvars.hpp"
#include "capture/screenshot.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "gpu/target.hpp"
#include "hud/hud.hpp"
#include "input/mouse_capture.hpp"
#include "input/state.hpp"
#include "platform/pacing.hpp"
#include "platform/window.hpp"
#include "render/gpu_debug.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/args.hpp"
#include "shooters_edge/client/controls.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/client/demo_eyes.hpp"
#include "shooters_edge/client/demo_free_look.hpp"
#include "shooters_edge/client/demo_fx.hpp"
#include "shooters_edge/client/demo_heard.hpp"
#include "shooters_edge/client/demo_playback.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/game_screen.hpp"
#include "shooters_edge/client/game_start.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/client/map_load.hpp"
#include "shooters_edge/client/place_names.hpp"
#include "shooters_edge/client/place_seen.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/client/remix_voice.hpp"
#include "shooters_edge/client/render_words.hpp"
#include "shooters_edge/client/screen_2d.hpp"
#include "shooters_edge/client/settings.hpp"
#include "shooters_edge/client/team_chat.hpp"
#include "shooters_edge/client/timedemo.hpp"
#include "shooters_edge/client/tv_live.hpp"
#include "shooters_edge/client/view_behind.hpp"
#include "shooters_edge/client/view_from.hpp"
#include "shooters_edge/client/window_cvars.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_models.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/hud/status.hpp"
#include "shooters_edge/livemap/watch.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/scoreboard.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/view/hand.hpp"
#include "ui/console_keys.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client::detail::main_window {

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
};

// One frame's own values, made at the top of the loop.
struct FrameNow {
  double t = 0;     // the game's time, s
  double wall = 0;  // this frame's step of it, s
  bool shift_look = false;
  shooters_edge::net::RemoteStep joined = shooters_edge::net::RemoteStep::waiting;
  bool drawn_remote = false;
};

// How a stage leaves the frame: the frame goes on past it, the next frame starts, or the window
// closes (run_main returns 1; `fail`: 2, a campaign's map that did not start).
enum class FrameEnd { on, next, quit, fail };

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

}  // namespace shooters_edge::client::detail::main_window
