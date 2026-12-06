// FALL LINE'S APP: the window, the frame loop, the GPU and the sound, put together. Each frame:
// read the window and every device (engine/platform/devices.hpp) into one input state, read it
// through the player's bindings (games/fall_line/controls), hand the run clock the frame's wall
// time (engine/loop/run_clock.hpp: focus lost pauses it), take the steps it grants (the PLAYER
// skis the race through the play contract, controls/by_hand.hpp; each step's events routed to the
// bank, sound/route.hpp, and to the pads' motors, controls/felt.hpp), steer the ride bed off the
// skier, and draw the map's frame (frame.hpp) at vsync, the racers drawn where the run has them,
// from the camera ladder on the player (games/fall_line/camera: the chase to start with, the
// camera key walks tips, helmet, chase, far and high by its hand-overs, and on a machine its own
// ladder: camera/machines.hpp; --view names the rung to start on, or a still view of the map).
//
// THE PLAYER: the keys (A D or the arrows, W tuck, S brake, SPACE jump, R reset, C camera), a pad
// or a wheel, all at once, as the player's bindings file says (controls/bindings.hpp; the defaults
// until F5 walks the rebinding, controls/rebinding.hpp, and saves it; F12 a screenshot to the
// per-user folder's `screenshots/`, engine/capture/screenshot.hpp). The run is written as an
// INPUT LOG when the window closes (play/inputs.hpp), which `ge replay` plays back to the digest
// it records. --bot hands the skis to the game's bot (the same loop, the same log).
//
// A SCRIPTED SESSION: --events plays a device event log (engine/input/event_log.hpp) into this loop
// in place of the devices, each frame its logged frame and the clock fed the log's frame times, so
// the session steps the same run on any machine, and the window closes once the session is played
// and the run is done; --record-events writes the session's own.
//
// THE SHELL (menus.hpp): the front door over the live mountain (the bot skis behind it), PLAY
// into the player's run, Escape to the pause page, OPTIONS from the cvars; menus.hpp says the
// rest. --play, --bot or a scripted session start on the run.
//
// THE SOUND: one synth, rendered on the audio device's thread (platform/audio.hpp) and fed from
// this one through its ring. No device (a container, SDL_AUDIO_DRIVER=dummy failing) is not an
// error: the app runs silent. Focus lost fades the buses out with the clock.
//
// THE CAPTURE: --capture=PATH.webm (AV1, Opus), .mp4 (the platform's H.264 where it has an
// encoder, as on a Mac, else AV1; Opus) or .mkv (raw) records the window and its sound as played,
// never waiting on either (capture/live.hpp, docs/replays.md § The live capture).
//
//   fall_line [--frames=N] [--size=WxH] [--no-vsync] [--seed=N] [--rivals=N] [--view=NAME]
//             [--hour=H] [--mute] [--bot] [--bindings=PATH] [--inputs=PATH] [--events=PATH]
//             [--record-events=PATH] [--capture=PATH] [--play] [+<command> <args>...]
//
// THE SETTINGS are cvars (cfg/cvars.hpp): the console execs default.cfg, config.cfg and
// autoexec.cfg from the current directory, then the command line's `+set r_bloom 0 +exec my.cfg`
// (console/cfg.hpp's order), and the app reads the Settings they wrote. The --flags are the same
// cvars spelled the old way (--size sets vid_width and vid_height, --no-vsync vid_vsync 0, --seed
// sv_seed, --view cl_view, --hour sv_hour, --mute s_mute 1), applied before the command line. A
// sky picked by the sv_ cvars (sim/sky.hpp) is skied as well as drawn, so its run's log names a
// map `ge replay` does not build from the seed alone.
//
// --bindings is the player's file, --inputs the run's log (defaults in the per-user directory).
// --frames quits after N frames and prints the frame pace. Closing the window, or QUIT, quits.
//
// THE CONSOLE: the key under the tilde drops it over the run (engine/console/view.hpp's model, fed
// by ui/console_keys.hpp, drawn by ui/console.hpp through the frame's 2D pass); while it is down
// the run reads no keys (the skier coasts), typed text goes to its input line, and Escape closes
// it rather than quitting. Every line the console prints is in its scrollback and on stdout.
//
// ge:summary Fall Line's app: the window, the frame loop on the run clock, the GPU frame
// ge:keywords app main frame-loop window vsync present run-clock frame-pace fall-line
// ge:keywords camera-key camera-ladder player by-hand bindings rebind rumble input-log events
// ge:keywords drop-down-console tilde overlay front-door pause-page shell screenshot f12
// ge:skill platform gpu render audio input
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/synth.hpp"
#include "camera/to_view.hpp"
#include "capture/build_info.hpp"
#include "capture/live.hpp"
#include "capture/screenshot.hpp"
#include "console/cfg.hpp"
#include "console/view.hpp"
#include "core/num_text.hpp"
#include "core/output.hpp"
#include "fall_line/app/frame.hpp"
#include "fall_line/app/menus.hpp"
#include "fall_line/app/sky_type.hpp"
#include "fall_line/app/views.hpp"
#include "fall_line/camera/machines.hpp"
#include "fall_line/camera/rungs.hpp"
#include "fall_line/camera/subject.hpp"
#include "fall_line/camera/world.hpp"
#include "fall_line/cfg/cvars.hpp"
#include "fall_line/controls/bindings.hpp"
#include "fall_line/controls/by_hand.hpp"
#include "fall_line/controls/rebinding.hpp"
#include "fall_line/controls/script.hpp"
#include "fall_line/sim/map_cache.hpp"
#include "fall_line/sim/play.hpp"
#include "fall_line/sim/sky.hpp"
#include "fall_line/sim/state.hpp"
#include "fall_line/sound/bank.hpp"
#include "fall_line/sound/mix.hpp"
#include "fall_line/sound/route.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/readback_ring.hpp"
#include "gpu/surface.hpp"
#include "input/event_log.hpp"
#include "input/state.hpp"
#include "loop/run_clock.hpp"
#include "platform/audio.hpp"
#include "platform/devices.hpp"
#include "platform/window.hpp"
#include "play/inputs.hpp"
#include "play/session_flags.hpp"
#include "play/window_output.hpp"
#include "render/debug_views.hpp"
#include "render/gpu_debug.hpp"
#include "save/store.hpp"
#include "ui/console.hpp"
#include "ui/console_keys.hpp"
#include "ui/draw.hpp"

namespace {

namespace out = ge::core::output;

struct Args {
  long frames = 0;                     // 0: until quit
  std::vector<std::string> sets;       // the --flags as console commands
  std::vector<std::string> plus_args;  // the command line from the first `+` word on
  int rivals = 0;
  bool bot = false;           // the game's bot skis
  std::string bindings;       // the player's file ("" its place in the prefs directory)
  std::string inputs;         // where the run's log goes ("" its place in the prefs directory)
  std::string events;         // a scripted session to play in place of the devices
  std::string record_events;  // where the session's device events go ("" nowhere)
  std::string capture;        // where the window's capture goes ("" none): .webm, .mp4 or .mkv
  bool play = false;          // straight onto the run, no front door
};

// The device's thread renders the synth (everything reaches it through the synth's ring) and,
// while the window is captured, hands the capture what it rendered.
struct Pull {
  ge::audio::Synth* synth = nullptr;
  ge::capture::Live* capture = nullptr;
};

void pull(float* out, int frames, void* user) {
  const auto* p = static_cast<Pull*>(user);
  p->synth->render(out, frames);
  if (p->capture) p->capture->audio(out, frames, ge::platform::now_ns());
}

// How long the buses take to fade in or out, s.
constexpr float kFaderGlide = 0.3f;

// The menus' presses from the keyboard: arrows or W and S move, A and D change, Enter or Space
// press, Escape goes back.
ge::ui::MenuInput menu_input(const ge::platform::InputSnapshot& in) {
  using ge::platform::Key;
  ge::ui::MenuInput m;
  m.up = in.tapped(Key::up) || in.tapped(Key::w);
  m.down = in.tapped(Key::down) || in.tapped(Key::s);
  m.left = in.tapped(Key::left) || in.tapped(Key::a);
  m.right = in.tapped(Key::right) || in.tapped(Key::d);
  m.accept = in.tapped(Key::enter) || in.tapped(Key::space);
  m.back = in.tapped(Key::escape);
  return m;
}

bool read_file(const std::string& path, std::string& text) {
  std::ifstream file(path, std::ios::binary);
  if (!file) return false;
  std::ostringstream all;
  all << file.rdbuf();
  text = all.str();
  return true;
}

bool write_file(const std::string& path, const std::string& text) {
  const std::filesystem::path p(path);
  std::error_code ec;
  if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file << text;
  return static_cast<bool>(file);
}

// A frame come back from the readbacks handed to the capture, the buffers swapped, not copied.
void hand_in(ge::capture::Live& capture, ge::gpu::Image& img, ge::lab::Picture& handed,
             int64_t ms) {
  handed.width = static_cast<int>(img.width);
  handed.height = static_cast<int>(img.height);
  handed.rgba.swap(img.rgba);
  capture.picture(handed, ms);  // kept on a drop, handed back a spare otherwise
  img.rgba.swap(handed.rgba);
}

bool parse(int argc, char** argv, Args& a) {
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    // The console's commands: a `+` starts each, and the first needs none (`exec race.cfg`).
    if (!a.plus_args.empty() || (!arg.empty() && arg[0] != '-')) {
      a.plus_args.emplace_back(arg);
    } else if (arg.rfind("--frames=", 0) == 0) {
      a.frames = std::strtol(argv[i] + 9, nullptr, 10);
    } else if (arg.rfind("--size=", 0) == 0) {
      const std::string_view wh = arg.substr(7);
      const size_t x = wh.find('x');
      if (x == std::string_view::npos) return false;
      a.sets.push_back("vid_width " + std::string(wh.substr(0, x)));
      a.sets.push_back("vid_height " + std::string(wh.substr(x + 1)));
    } else if (arg == "--no-vsync") {
      a.sets.emplace_back("vid_vsync 0");
    } else if (arg.rfind("--seed=", 0) == 0) {
      a.sets.push_back("sv_seed " + std::string(arg.substr(7)));
    } else if (arg.rfind("--view=", 0) == 0) {
      a.sets.push_back("cl_view " + std::string(arg.substr(7)));
    } else if (arg.rfind("--hour=", 0) == 0) {
      a.sets.push_back("sv_hour " + std::string(arg.substr(7)));
    } else if (arg == "--mute") {
      a.sets.emplace_back("s_mute 1");
    } else if (arg.rfind("--rivals=", 0) == 0) {
      a.rivals = static_cast<int>(std::strtol(argv[i] + 9, nullptr, 10));
    } else if (arg == "--bot") {
      a.bot = true;
    } else if (arg.rfind("--bindings=", 0) == 0) {
      a.bindings = std::string(arg.substr(11));
    } else if (arg.rfind("--inputs=", 0) == 0) {
      a.inputs = std::string(arg.substr(9));
    } else if (arg.rfind("--events=", 0) == 0) {
      a.events = std::string(arg.substr(9));
    } else if (arg.rfind("--record-events=", 0) == 0) {
      a.record_events = std::string(arg.substr(16));
    } else if (arg.rfind("--capture=", 0) == 0) {
      a.capture = std::string(arg.substr(10));
    } else if (arg == "--play") {
      a.play = true;
    } else {
      return false;
    }
  }
  return true;
}

}  // namespace

static int run_main(int argc, char** argv) {
  // The flags every game takes (play/session_flags.hpp): -config and -logfile, off first; every
  // line on the terminal, and in the log file too when one is named.
  ge::play::SessionFlags flags;
  std::string session_error;
  if (!ge::play::take_session_flags(argc, argv, flags, session_error)) {
    ge::play::attach_window_output("", session_error);
    out::error("fall_line: the command line was refused: " + session_error +
               "; next: -config <file> and -logfile <file> each take a file");
    return 2;
  }
  if (!ge::play::apply_session_flags(flags, nullptr, session_error))
    out::error("fall_line: the log file was not opened, the terminal only: " + session_error +
               "; next: name a file in a folder you can write");
  Args args;
  if (!parse(argc, argv, args)) {
    out::error(
        "fall_line: unknown flag. Usage: fall_line [-config <file>] [-logfile <file>] [--frames=N] "
        "[--size=WxH] [--no-vsync] "
        "[--seed=N] [--rivals=N] "
        "[--view=tips|helmet|chase|far|high|orbit|start|piste|lookback|vista|aerial] "
        "[--hour=H] [--mute] [--bot] [--bindings=PATH] [--inputs=PATH] [--events=PATH] "
        "[--record-events=PATH] [--capture=PATH.webm|.mp4|.mkv] [--play] [+<command> ...]; next: "
        "rerun with those flags only.");
    return 2;
  }
  // The settings: the cfgs, the --flags, the command line, then every latched value applied.
  ge::console::Console console;
  if (!flags.config.empty()) console.set_config_file(flags.config);
  // The drop-down console over the run (its con_ cvars before the cfgs set them): every line the
  // console prints is kept in its scrollback and printed to the terminal too.
  ge::console::ConsoleView con_view(console);
  console.set_sink([&con_view](std::string_view line) {
    con_view.add(ge::console::LineKind::output, line);
    out::status("console: " + std::string(line));
  });
  fall_line::cfg::Settings set;
  fall_line::cfg::add_cvars(console, set);
  // F12 or the console's `screenshot` (before the + lines, so `+screenshot` takes the first
  // frame): the frame shown written to the per-user folder's screenshots/ off this thread.
  ge::capture::Screenshots shots(
      ge::platform::prefs_dir("gameengine2", "fall_line") + "screenshots", "fall_line",
      &set.screenshot);  // scr_format, scr_quality, scr_chroma (cfg/cvars.hpp)
  ge::capture::add_screenshot_command(console, shots, "<the per-user folder>/screenshots/");
  int32_t speeds = 0;  // r_speeds: what the frames cost, once a second (render/debug_views.hpp)
  ge::render::SpeedsWatch speeds_watch;
  ge::render::add_speeds_cvar(console.cvars(), speeds);
  for (const std::string& cmd : args.sets) console.append(cmd);
  ge::console::start(console, ge::console::client_order(console), args.plus_args);
  console.cvars().apply_latched();
  auto window =
      ge::platform::open_window({.title = "Fall Line", .width = set.width, .height = set.height});
  if (!window) return 1;
  auto device = ge::gpu::create_device();
  if (!device) return 1;
  ge::gpu::Surface surface;
  if (!surface.create(*device, window->native())) return 1;
  int w = 0, h = 0;
  window->pixel_size(w, h);
  surface.configure(*device, static_cast<uint32_t>(w), static_cast<uint32_t>(h), set.vsync);

  // The player's bindings and the run they ski, on the play contract's race map for the seed.
  const std::string prefs = ge::platform::prefs_dir("gameengine2", "fall_line");
  const std::string bindings_path = !args.bindings.empty() ? args.bindings : prefs + "bindings.txt";
  const std::string inputs_path =
      !args.inputs.empty()
          ? args.inputs
          : prefs + "runs/fall_line-" + ge::core::num::to_string(set.seed) + ".inputs";
  ge::input::ActionMap map = fall_line::controls::default_map();
  std::string error;
  if (!fall_line::controls::load_player_map(bindings_path, map, error))
    out::error("fall_line: the player's bindings did not read, so the defaults stand: " + error +
               "; see docs/input.md");
  // The maps a run opens on, kept in the player's folder: the second load of a mountain reads it.
  ge::save::DirDisk cache_disk(prefs + "cache");
  ge::save::ContentCache content_cache(cache_disk, "fall_line");
  fall_line::sim::use_content_cache(&content_cache);
  // The player's saves (docs/saves.md § Fall Line's saves in the game): numbered slots, the quick
  // slot and a ring of autosaves, in the player's folder; the menus offer them once it opens.
  ge::save::DirDisk save_disk(prefs + "saves");
  ge::save::StoreSpec save_spec;
  save_spec.game = fall_line::sim::kGame.name;
  save_spec.autosave_spacing_s = 180;
  ge::save::Store saves(save_disk, save_spec);
  const bool saves_open = saves.open();
  if (!saves_open)
    out::error("fall_line: the saves did not open, so the menus offer none: " + saves.problem() +
               "; see docs/saves.md");
  std::unique_ptr<fall_line::controls::HandRun> hand =
      fall_line::controls::open_hand_run(set.seed, args.rivals, std::move(map), error);
  if (!hand) {
    out::error("fall_line: the run on seed " + ge::core::num::to_string(set.seed) +
               " did not open: " + error + "; next: pass another --seed or fix the bindings");
    return 2;
  }
  // A sky the sv_ cvars picked is the run's as well as the picture's: the run reopened on the map
  // under it (sim/sky.hpp), which only this window's run knows.
  const bool sky_picked =
      set.sky != "map" || set.fall >= 0 || set.fog >= 0 || set.air >= 0 || set.air_from >= 0;
  if (sky_picked) {
    ge::mountain::mapgen::Level built = *fall_line::controls::hand_state(*hand).level;
    if (const std::string problem = fall_line::sim::server_sky(set, built); !problem.empty())
      out::error("fall_line: the run's sky was not picked as set (see docs/console.md): " +
                 problem);
    hand = fall_line::controls::open_hand_run(
        set.seed, args.rivals, std::move(hand->map), error,
        std::make_shared<const ge::mountain::mapgen::Level>(std::move(built)));
    if (!hand) {
      out::error("fall_line: the run under the picked sky did not open: " + error +
                 "; next: set sv_weather map, or see docs/console.md");
      return 2;
    }
  }
  hand->pilot = args.bot;
  if (h > 0) fall_line::controls::hand_screen(*hand, static_cast<float>(w) / static_cast<float>(h));
  ge::input::EventLog script;
  if (!args.events.empty()) {
    std::string text;
    if (!read_file(args.events, text) || !ge::input::read_events(text, script, error)) {
      out::error("fall_line: the session " + args.events + " does not read" +
                 (error.empty() ? "" : ": " + error) +
                 "; next: record one with --record-events=PATH, or see docs/input.md");
      return 2;
    }
  }
  // The map outlives each run on it: a new run from the top (PLAY, or the bot's behind the front
  // door) reopens on the same one.
  const std::shared_ptr<const ge::mountain::mapgen::Level> level_ptr =
      fall_line::controls::hand_state(*hand).level;
  const ge::mountain::mapgen::Level& level = *level_ptr;
  ge::render::FrameView view;
  if (const std::string problem = fall_line::app::sky_style_of(set, view.style); !problem.empty())
    out::error("fall_line: the run's sky type was not picked as set (see docs/console.md): " +
               problem);
  if (const std::string problem = fall_line::app::moon_set_of(set, view.moons); !problem.empty())
    out::error("fall_line: the run's moons were not picked as set (see docs/console.md): " +
               problem);
  fall_line::app::day_view(level, set.hour, view);
  // A rung of the camera ladder follows the run; any other name is a still view of the map.
  fall_line::camera::Rung rung = fall_line::camera::Rung::chase;
  const bool follow = fall_line::camera::rung_named(set.view, rung);
  if (!follow && !fall_line::app::make_view(level, set.view, view)) {
    out::error("fall_line: no view named '" + set.view +
               "'; next: set cl_view to a rung in games/fall_line/camera/rungs.hpp or a rig in "
               "games/fall_line/app/views.hpp.");
    return 2;
  }
  auto frame = fall_line::app::create_frame(*device, level, static_cast<uint32_t>(w),
                                            static_cast<uint32_t>(h), surface.format(),
                                            fall_line::app::frame_options(set));
  if (!frame) return 1;
  fall_line::app::show_village(*device, *frame, fall_line::controls::hand_state(*hand).village);
  // The picture's settings (every r_ cvar, r_quality's ladder among them), watched by their
  // revisions: a change is put on the live frame (frame.hpp's set_picture).
  std::vector<const ge::console::Cvar*> picture_cvars;
  for (const ge::console::Cvar* c : console.cvars().sorted())
    if (c->name.rfind("r_", 0) == 0) picture_cvars.push_back(c);
  const auto picture_revision = [&] {
    uint32_t sum = 0;
    for (const ge::console::Cvar* c : picture_cvars) sum += c->revision;
    return sum;
  };
  uint32_t picture_rev = picture_revision();

  // The shell (menus.hpp): the front door first, its bot skiing behind it, unless the run is
  // asked for at once. The options start from their cvars.
  fall_line::app::Shell shell = fall_line::app::make_shell(
      {.rung = rung, .sound = !set.mute, .volume = static_cast<double>(set.volume) * 100},
      "seed " + ge::core::num::to_string(set.seed));
  if (args.play || args.bot || !script.frames.empty()) shell.mode = fall_line::app::Mode::run;
  hand->pilot = args.bot || shell.mode == fall_line::app::Mode::front;
  // Whether the run up is PLAY's, and the last one the player left for the front door: the log
  // written at the end is the player's latest; the bot's runs behind the front door are not.
  bool player_ran = shell.mode == fall_line::app::Mode::run;
  std::optional<ge::play::InputLog> left;
  if (saves_open)
    fall_line::app::set_saves(shell, fall_line::app::rows_of_store(saves, hand->setup_text));
  const std::string save_title = "Seed " + ge::core::num::to_string(set.seed);
  const auto unix_now = [] {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count());
  };

  // The run's sound. The synth outlives the device that pulls it (declared first).
  ge::audio::Synth synth;
  fall_line::sound::RunSound sound = fall_line::sound::make_run_sound();
  sound.thunder = set.thunder;
  fall_line::sound::Faders faders;
  faders.master = set.volume;
  faders.wind = set.wind;
  faders.effects = set.effects;
  faders.on = !set.mute;
  fall_line::sound::apply_mix(synth, faders, 0);
  // The capture, opened before the device so the tap is there from the first pull.
  ge::capture::Live capture;
  ge::gpu::ReadbackRing capture_ring(4);
  ge::gpu::Image captured;
  ge::lab::Picture handed;
  if (!args.capture.empty()) {
    ge::capture::LiveOptions o;
    o.file = args.capture;
    o.width = w;
    o.height = h;
    o.sound = !set.mute;
    const std::filesystem::path ext = std::filesystem::path(args.capture).extension();
    o.codec = ext == ".mkv" ? "" : ext == ".mp4" ? "auto" : "av1";
    if (!capture.open(o, ge::platform::now_ns(), error)) {
      out::error("fall_line: cannot capture to " + args.capture + ": " + error +
                 "; next: pass --capture=<a writable .webm, .mp4 or .mkv path>");
      return 2;
    }
    out::status("fall_line: capturing the window to " + args.capture +
                (capture.encoder().empty() ? "" : " (" + capture.encoder() + ")"));
  }
  ge::render::GpuDebug gpu_debug;  // gpustats and gpudebug (render/gpu_debug.hpp)
  ge::render::WindowShots shot_copy(gpu_debug.shot);  // screenshot's and gpudebug's frames
  Pull puller{&synth, capture.is_open() ? &capture : nullptr};
  std::unique_ptr<ge::platform::AudioOut> speaker;
  if (!set.mute) {
    speaker = ge::platform::open_audio({.rate = 48000, .pull = pull, .user = &puller});
    if (!speaker) {
      out::status("fall_line: no audio device; running silent.");
    } else {
      out::status(std::string("fall_line: audio on '") + speaker->driver() + "'");
    }
  }

  // Every device the player holds, read in the window's pump (none with a scripted session).
  ge::platform::DevicesPtr devices;
  if (script.frames.empty()) {
    devices = ge::platform::open_devices();
    if (!devices) return 1;
  }
  ge::input::Queue queue;
  ge::input::InputState held;
  ge::input::EventLog session;
  fall_line::controls::Rebinding rebinding;
  // The console at the keyboard: while it is down the run reads no keys (an idle state).
  ge::ui::ConsoleKeys con_keys;
  con_keys.paste = [] { return ge::platform::clipboard_text(); };  // Command-V in the console
  const ge::input::InputState idle;
  bool text_on = false;
  ge::ui::DrawList overlay;
  uint32_t out_w = static_cast<uint32_t>(w), out_h = static_cast<uint32_t>(h);

  ge::loop::RunClock clock = ge::loop::create_run_clock(120);
  ge::platform::InputSnapshot input;
  uint64_t last = ge::platform::now_ns();
  const uint64_t first = last;
  long presented = 0;
  long steps = 0;
  size_t scripted = 0;          // the next frame of the scripted session
  int64_t script_due = 0;       // the steps its frames have been granted
  uint64_t script_last_ns = 0;  // its last frame's time
  std::vector<ge::skier::SkierState> skiers;
  skiers.reserve(fall_line::controls::hand_state(*hand).racers.size());
  // gpudebug's notes: the run, the skier and the camera, as an agent needs them to find the spot.
  ge::render::add_gpu_debug(console, gpu_debug, device.get(), [&] {
    char line[200];
    std::snprintf(line, sizeof line, "fall_line, seed %s, run time %.2f s",
                  ge::core::num::to_string(set.seed).c_str(), view.time_s);
    std::vector<std::string> n = {"# where", line};
    if (!skiers.empty()) {
      const ge::skier::SkierState& s = skiers[0];
      std::snprintf(line, sizeof line,
                    "skier at (%.2f %.2f %.2f) m (y up), heading %.1f degrees, %.1f m/s", s.x, s.y,
                    s.z, s.heading * 180 / 3.14159265358979323846, s.speed);
      n.push_back(line);
    }
    std::snprintf(
        line, sizeof line, "camera %s: eye (%.2f %.2f %.2f) m, heading %.1f, pitch %.1f degrees",
        set.view.c_str(), view.eye[0], view.eye[1], view.eye[2],
        view.heading * 180 / 3.14159265358979323846, view.pitch * 180 / 3.14159265358979323846);
    n.push_back(line);
    n.push_back("# look");
    std::snprintf(line, sizeof line, "window %dx%d px, sv_hour %s", w, h,
                  set.hour < 0 ? "-1 (the map's own hour)" : std::to_string(set.hour).c_str());
    n.push_back(line);
    return n;
  });
  gpu_debug.shot.build = ge::capture::build_info_line(ge::capture::build_info());
  gpu_debug.shot.to_clipboard = ge::platform::set_clipboard_png;
  bool heard_out = false;
  bool fresh = true;  // the next frame starts the figures settled and cuts the camera
  // The run's camera: the ladder kept warm, walked by the camera key (camera/rungs.hpp), and
  // each machine's own while he rides it (machines.hpp).
  ge::skier::World skier_world = fall_line::controls::hand_state(*hand).world();
  ge::camera::World camera_world = fall_line::camera::camera_world(skier_world);
  fall_line::camera::RideCamera camera = fall_line::camera::make_ride_camera(rung, 1);
  // A new run from the top on the same map: PLAY's (the player's), or the bot's behind the front
  // door once he is down.
  auto new_run = [&](bool pilot) {
    fall_line::sound::run_sound_silence(sound, synth);
    std::unique_ptr<fall_line::controls::HandRun> next = fall_line::controls::open_hand_run(
        set.seed, args.rivals, std::move(hand->map), error, level_ptr);
    if (!next) {
      out::error("fall_line: a new run on seed " + ge::core::num::to_string(set.seed) +
                 " did not open: " + error + "; next: restart the app");
      return false;
    }
    hand = std::move(next);
    hand->pilot = pilot;
    if (out_h > 0)
      fall_line::controls::hand_screen(*hand,
                                       static_cast<float>(out_w) / static_cast<float>(out_h));
    skier_world = fall_line::controls::hand_state(*hand).world();
    camera_world = fall_line::camera::camera_world(skier_world);
    camera = fall_line::camera::make_ride_camera(shell.settings.rung, 1);
    fall_line::app::forget_tracks(*frame);
    fall_line::app::cut(*frame);
    heard_out = false;
    fresh = true;
    return true;
  };
  double last_frame_s = 0;
  while (args.frames == 0 || presented < args.frames) {
    // The frame's input: the window's and every device's events, or the session's next frame.
    queue.clear();
    double wall = 0;
    const uint64_t now = ge::platform::now_ns();
    uint64_t frame_ns = now - first;  // the frame's time: the felt's clock and the session's
    int scripted_steps = 0;           // a scripted frame's steps, by its time (script.hpp)
    if (!script.frames.empty()) {
      ge::platform::poll_input(*window, input);
      const size_t at = scripted++;
      if (at < script.frames.size()) {
        queue = script.frames[at].q;
        frame_ns = script.frames[at].t_ns;
      } else {  // past the session's end: nothing new held, the run skis on to its end
        frame_ns = script.frames.back().t_ns +
                   fall_line::controls::frame_time(static_cast<int64_t>(at) -
                                                   static_cast<int64_t>(script.frames.size()) + 1);
      }
      wall = static_cast<double>(frame_ns - script_last_ns) * 1e-9;
      const int64_t due = fall_line::controls::steps_due(frame_ns);
      scripted_steps = static_cast<int>(due - script_due);
      script_due = due;
      script_last_ns = frame_ns;
    } else {
      ge::platform::poll_input(*window, input, *devices, queue);
      wall = static_cast<double>(now - last) * 1e-9;
    }
    last = now;
    ge::input::update(held, queue);
    if (!args.record_events.empty()) session.add(frame_ns, queue);
    ge::ui::feed_console(console, con_view, queue, con_keys);
    if (con_view.open() != text_on) {
      text_on = con_view.open();
      ge::platform::set_text_input(*window, text_on);
    }
    const ge::input::InputState& played = con_keys.held ? idle : held;
    if (input.quit) break;
    const bool paused = shell.mode == fall_line::app::Mode::pause;
    // A scripted session is a batch: the window closes once it is played and the run is done.
    if (!script.frames.empty() && scripted > script.frames.size() &&
        !fall_line::controls::hand_playing(*hand)) {
      break;
    }
    if (input.focus_lost && script.frames.empty()) {
      ge::loop::pause(clock);
      fall_line::sound::Faders hush = faders;
      hush.on = false;
      fall_line::sound::apply_mix(synth, hush, kFaderGlide);
    }
    if (input.focus_gained && script.frames.empty()) {
      if (!paused && !rebinding.active) ge::loop::resume(clock);
      fall_line::sound::apply_mix(synth, faders, kFaderGlide);
    }
    if (input.resized) {
      surface.configure(*device, static_cast<uint32_t>(input.width_px),
                        static_cast<uint32_t>(input.height_px), set.vsync);
      fall_line::app::resize(*device, *frame, static_cast<uint32_t>(input.width_px),
                             static_cast<uint32_t>(input.height_px));
      out_w = static_cast<uint32_t>(input.width_px);
      out_h = static_cast<uint32_t>(input.height_px);
      if (input.height_px > 0) {
        fall_line::controls::hand_screen(
            *hand, static_cast<float>(input.width_px) / static_cast<float>(input.height_px));
      }
    }
    if (const uint32_t rev = picture_revision(); rev != picture_rev) {
      picture_rev = rev;
      const fall_line::app::PictureChange change =
          fall_line::app::set_picture(*device, *frame, fall_line::app::frame_options(set));
      if (!change.later.empty()) {
        out::status("fall_line: " + change.later +
                    " take effect at the next start (each is a pipeline of its own, made at the "
                    "load); the rest of the picture changed now");
      }
    }

    // The actions; the rebinding walk holds the run while it asks.
    const double felt_s = static_cast<double>(frame_ns) * 1e-9;
    fall_line::controls::hand_frame(*hand, played, wall, felt_s);
    std::string said;
    if (rebinding.active) {
      const auto at = fall_line::controls::poll_rebinding(rebinding, played, hand->map, said);
      if (!said.empty()) out::status("fall_line: " + said);
      if (at == fall_line::controls::RebindStep::done ||
          at == fall_line::controls::RebindStep::stopped) {
        if (fall_line::controls::save_player_map(bindings_path, hand->map, error)) {
          out::status("fall_line: the bindings are saved to " + bindings_path);
        } else {
          out::error("fall_line: the rebinding was not saved: " + error + "; see docs/input.md");
        }
        ge::loop::resume(clock);
      }
    } else if (shell.mode == fall_line::app::Mode::run &&
               fall_line::controls::hand_pressed(*hand, "rebind")) {
      fall_line::controls::begin_rebinding(rebinding, played, hand->map, said);
      out::status("fall_line: " + said);
      ge::loop::pause(clock);
    }
    if (!rebinding.active && fall_line::controls::hand_pressed(*hand, "screenshot"))
      shots.request();

    // The shell: the menu up takes the presses (on the run, Escape pauses it); not while the
    // rebinding walk asks for a key or the console has the keyboard.
    const fall_line::app::ShellStep asked =
        rebinding.active || con_keys.held ? fall_line::app::ShellStep{}
                                          : fall_line::app::step_shell(shell, menu_input(input));
    if (asked.quit) break;
    if (asked.play) {
      if (!new_run(args.bot)) return 1;
      player_ran = true;
    }
    if (asked.pause) {
      ge::loop::pause(clock);
      fall_line::sound::run_sound_silence(sound, synth);
    }
    if (asked.resume) ge::loop::resume(clock);
    if (asked.to_front) {
      ge::loop::resume(clock);
      // A run loaded from a save logs from the save on, which plays back from no start: not kept.
      left.reset();
      if (hand->loaded_at < 0) left = fall_line::controls::hand_log(*hand);
      if (!new_run(true)) return 1;
      player_ran = false;
    }
    if (!asked.save.empty()) {
      std::vector<uint8_t> file;
      error.clear();
      if (fall_line::controls::hand_save(*hand, save_title, unix_now(), file, error) &&
          saves.write(asked.save, file)) {
        fall_line::app::set_saves(shell, fall_line::app::rows_of_store(saves, hand->setup_text));
        out::status("fall_line: the run is saved into " + fall_line::app::slot_name(asked.save));
      } else {
        out::error("fall_line: the run was not saved: " +
                   (error.empty() ? saves.problem() : error) + "; see docs/saves.md");
      }
    }
    if (!asked.load.empty()) {
      std::vector<uint8_t> file;
      error.clear();
      if (!new_run(args.bot)) return 1;
      if (saves.read(asked.load, file) && fall_line::controls::hand_load(*hand, file, error)) {
        out::status("fall_line: " + fall_line::app::slot_name(asked.load) + " is loaded");
      } else {
        out::error("fall_line: " + fall_line::app::slot_name(asked.load) +
                   " did not load, so the run starts from the top: " +
                   (error.empty() ? saves.problem() : error) + "; see docs/saves.md");
      }
      ge::loop::resume(clock);
      player_ran = true;
    }
    if (asked.settings_changed) {
      faders.on = shell.settings.sound;
      faders.master = static_cast<float>(shell.settings.volume / 100);
      fall_line::sound::apply_mix(synth, faders, kFaderGlide);
      fall_line::camera::set_lens(camera, fall_line::controls::hand_state(*hand),
                                  fall_line::camera::rung_name(shell.settings.rung));
    }
    switch (asked.cue) {
      case fall_line::app::MenuCue::focus:
        fall_line::sound::play_menu(synth, fall_line::sound::kMenuFocus);
        break;
      case fall_line::app::MenuCue::press:
        fall_line::sound::play_menu(synth, fall_line::sound::kMenuPress);
        break;
      case fall_line::app::MenuCue::page:
        fall_line::sound::play_menu(synth, fall_line::sound::kMenuPage);
        break;
      case fall_line::app::MenuCue::none:
        break;
    }

    // The run clock grants a live frame its steps; a scripted frame's are due by its time.
    const int granted = script.frames.empty() ? ge::loop::frame(clock, wall) : scripted_steps;
    steps += granted;
    for (int k = 0; k < granted && fall_line::controls::hand_playing(*hand); ++k) {
      fall_line::controls::hand_step(*hand, played, felt_s);
      fall_line::sound::run_sound_step(sound, synth, fall_line::controls::hand_state(*hand));
    }
    // The autosave ring: the player's run as it stands, every few minutes of play.
    const double play_s = static_cast<double>(hand->steps) / fall_line::sim::kGame.hz;
    if (saves_open && player_ran && shell.mode == fall_line::app::Mode::run && granted > 0 &&
        fall_line::controls::hand_playing(*hand) && play_s >= save_spec.autosave_spacing_s &&
        saves.autosave_due(play_s)) {
      std::vector<uint8_t> file;
      error.clear();
      if (fall_line::controls::hand_save(*hand, save_title, unix_now(), file, error) &&
          saves.autosave(file, play_s)) {
        fall_line::app::set_saves(shell, fall_line::app::rows_of_store(saves, hand->setup_text));
      } else {
        out::error("fall_line: the autosave was not written: " +
                   (error.empty() ? saves.problem() : error) + "; see docs/saves.md");
      }
    }
    if (devices) ge::platform::play_feedback(*devices, hand->felt, held, felt_s);
    const fall_line::sim::GameState& state = fall_line::controls::hand_state(*hand);
    const bool playing = fall_line::controls::hand_playing(*hand);
    if (!playing && !heard_out) {
      fall_line::sound::run_sound_silence(sound, synth);  // the finish rings on, the bed goes
      heard_out = true;
    } else if (granted > 0 && playing) {
      fall_line::sound::run_sound_frame(sound, synth, state, static_cast<float>(granted) / 120.0f);
    }
    // Behind the front door the bot skis the map again from the top once he is down.
    if (shell.mode == fall_line::app::Mode::front && !playing && !new_run(true)) return 1;
    const fall_line::sim::GameState& shown = fall_line::controls::hand_state(*hand);

    wgpu::TextureView target = surface.acquire(*device);
    if (!target) continue;
    view.time_s = static_cast<double>(now - first) * 1e-9;
    const double hour = fall_line::sim::sky_hour(set, level, view.time_s);
    if (set.sky_rate > 0) fall_line::app::sky_view(level, hour, view);
    view.frame = static_cast<uint64_t>(presented);
    skiers.clear();
    for (const auto& racer : shown.racers) skiers.push_back(racer.skier);
    std::optional<std::array<double, 3>> subject;
    if (follow && !skiers.empty()) {
      if (shell.mode == fall_line::app::Mode::run &&
          fall_line::controls::hand_pressed(*hand, "camera") && !rebinding.active) {
        fall_line::camera::next_lens(camera);
        if (camera.ride == fall_line::camera::Ride::skis)
          shell.settings.rung = fall_line::camera::rung_of(camera.skis.cam);
      }
      fall_line::camera::apply_ride_cvars(set.camera, camera);
      const double dt = fresh ? 1.0 / 60 : view.time_s - last_frame_s;
      ge::camera::to_frame_view(
          fall_line::camera::frame_ride(camera, shown, skier_world, camera_world, dt), view);
      const ge::camera::Vec3 p = fall_line::camera::framed_point(skiers[0]);
      subject = std::array<double, 3>{p.x, p.y, p.z};
    }
    // The menu up over the picture (draw_shell begins the list), its animation on the wall clock
    // so it moves while paused; then the console over it: down, its panel; up, its notify lines
    // (ui/console.hpp).
    fall_line::app::draw_shell(shell, overlay, static_cast<int>(out_w), static_cast<int>(out_h),
                               fresh ? 0 : view.time_s - last_frame_s, view.time_s);
    last_frame_s = view.time_s;
    con_view.frame(wall);
    if (!gpu_debug.shot.hiding()) ge::ui::draw_console(overlay, con_view, {}, nullptr, view.time_s);
    // The figures' lags run over the steps this frame took; a new run starts them settled.
    fall_line::app::draw(*device, *frame, view,
                         {.skiers = skiers,
                          .dt = static_cast<double>(granted) / 120.0,
                          .settle = fresh,
                          .subject = subject,
                          .overlay = &overlay,
                          .run_time = shown.t,
                          .hour = hour},
                         target);
    fresh = false;
    if (capture.is_open()) {
      // The frame copied once it is drawn and stamped as it is shown; the copies that have
      // come back are handed to the capture's worker.
      capture_ring.capture(*device, surface.frame_target(),
                           static_cast<uint64_t>(capture.stamp(ge::platform::now_ns())));
      capture_ring.poll(*device, captured, [&](ge::gpu::Image& img, uint64_t ms) {
        hand_in(capture, img, handed, static_cast<int64_t>(ms));
      });
    }
    ge::render::gpu_watch_frame(gpu_debug.watch, frame->recorder.stats, wall, console);
    ge::render::speeds_frame(speeds_watch, speeds, frame->recorder.stats, wall, console);
    shot_copy.frame(*device, surface.frame_target(), shots, console);
    surface.present();
    ++presented;
  }
  if (capture.is_open()) {
    capture_ring.drain(*device, captured, [&](ge::gpu::Image& img, uint64_t ms) {
      hand_in(capture, img, handed, static_cast<int64_t>(ms));
    });
    speaker.reset();  // the tap stops with the device
    const int64_t ring_dropped = capture_ring.dropped();
    if (capture.close(error)) {
      const ge::capture::LiveStats st = capture.stats();
      char line[240];
      std::snprintf(line, sizeof line,
                    "fall_line: the capture is written to %s: %lld frames, %.1f s of sound, "
                    "%lld frames dropped by the readbacks and %lld by the encoder, %.1f MB",
                    args.capture.c_str(), static_cast<long long>(st.pictures),
                    static_cast<double>(st.audio_frames) / 48000.0,
                    static_cast<long long>(ring_dropped), static_cast<long long>(st.dropped),
                    static_cast<double>(st.bytes) / 1e6);
      out::status(line);
    } else {
      out::error("fall_line: the capture to " + args.capture + " failed: " + error +
                 "; next: check the disk, or capture to .mkv to rule the encoder out");
    }
  }

  // The run as its input log (the player's latest; none when no run was played from the front
  // door), and the session as its device events.
  if (player_ran && hand->loaded_at >= 0) {
    out::status("fall_line: the run was loaded from a save, so its input log is not written");
    player_ran = false;
  }
  const bool any_played = player_ran || left.has_value();
  const ge::play::InputLog log =
      player_ran || !left ? fall_line::controls::hand_log(*hand) : *std::move(left);
  if (!any_played) {
    out::status("fall_line: no run was played from the front door, so none is written");
  } else if (write_file(inputs_path, ge::play::to_text(log))) {
    out::status("fall_line: the run is written to " + inputs_path + " (" +
                std::to_string(log.steps()) + " steps, digest " +
                ge::play::hex64(log.digest.value_or(0)) +
                (player_ran && hand->run->over() ? ", finished" : "") +
                (sky_picked ? "); under a picked sky, which `ge replay` does not rebuild"
                            : "); play it back with `ge replay " + inputs_path + "`"));
  } else {
    out::error("fall_line: cannot write the run to " + inputs_path +
               "; pass --inputs=<a writable path>");
  }
  if (!args.record_events.empty()) {
    if (write_file(args.record_events, ge::input::write_events(session))) {
      out::status("fall_line: the session's device events are written to " + args.record_events);
    } else {
      out::error("fall_line: cannot write the session to " + args.record_events +
                 "; next: pass --record-events=<a writable path>");
    }
  }
  const double seconds = static_cast<double>(ge::platform::now_ns() - first) * 1e-9;
  char line[160];
  std::snprintf(line, sizeof line,
                "fall_line: %ld frames in %.2f s (%.1f ms a frame), %ld steps, %u GPU errors",
                presented, seconds,
                presented ? seconds * 1e3 / static_cast<double>(presented) : 0.0, steps,
                device->errors.load());
  out::status(line);
  return device->errors.load() == 0 && !device->lost.load() ? 0 : 1;
}

// What nothing else caught ends the program here, with a line that says so, rather than in
// std::terminate's bare abort.
static int guarded_main(int argc, char** argv) {
  try {
    return run_main(argc, argv);
  } catch (const std::exception& e) {
    std::fprintf(stderr,
                 "fall_line: stopped by an uncaught exception: %s. This is a bug: run the same "
                 "command under lldb or gdb with a breakpoint on __cxa_throw to see where it "
                 "was thrown.\n",
                 e.what());
  } catch (...) {
    std::fprintf(stderr,
                 "fall_line: stopped by an uncaught exception that is not a std::exception. This "
                 "is a bug: run the same command under lldb or gdb with a breakpoint on "
                 "__cxa_throw to see where it was thrown.\n");
  }
  return 1;
}

// The platform's app runs the game (inside the system's app on iOS: engine/platform/window.hpp).
int main(int argc, char** argv) { return ge::platform::run_app(argc, argv, guarded_main); }
