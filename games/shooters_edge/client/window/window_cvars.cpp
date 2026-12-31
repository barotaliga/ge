// The window's settings in this game (window_cvars.hpp).
//
// ge:summary The window's console settings: the engine's, scr_levelstats, scr_showpause,
// ge:summary host_framerate
// ge:keywords add_window_cvars scr_levelstats scr_showpause host_framerate slow-motion
// ge:keywords scr_printspeed
// ge:keywords vid_restart showturtle turtle slow-frame
// ge:keywords vid_sidepresent native-presenter side-present open_side_present vid_framegen
// ge:skill platform shooter
#include "shooters_edge/client/window/window_cvars.hpp"

#include "core/output.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/world/world_draw.hpp"

namespace shooters_edge::client {

void add_window_cvars(ge::console::Console& con, WindowCvars& w) {
  {
    ge::console::CvarLayer engine(con.cvars(), kLayerEngine);
    ge::platform::add_window_cvars(con, w);
  }
  ge::console::CvarLayer shell(con.cvars(), kLayerShell);
  con.cvars().bind({.name = "scr_levelstats",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether the scores key in a campaign also shows the level's time, "
                            "secrets and kills, as the intermission draws them.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: the scores alone; 1: the level's figures too (the default)",
                    .related = "+showscores"},
                   &w.level_stats);
  con.cvars().bind({.name = "scr_showpause",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether a paused campaign shows the pause picture.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: no picture; 1: the picture while paused (the default)",
                    .related = "pausable"},
                   &w.show_pause);
  con.cvars().bind({.name = "showturtle",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "Whether the turtle picture shows in the top-left corner while the "
                            "game runs at ten frames a second or fewer.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: never (the default); 1: after three slow frames in a row",
                    .related = "scr_showfps"},
                   &w.show_turtle);
  con.cvars().bind({.name = "host_framerate",
                    .fallback = "0",
                    .help = "Slow or fast motion in a game this window runs: each frame moves the "
                            "game this many seconds instead of the time that passed.",
                    .kind = ge::console::CvarKind::number,
                    .min = 0,
                    .max = 1,
                    .values = "0: the real time (the default); up to 1: seconds a frame",
                    .related = "timedemo"},
                   &w.host_framerate);
  con.cvars().bind({.name = "scr_printspeed",
                    .fallback = "8",
                    .flags = ge::console::kArchive,
                    .help = "How fast the end of an episode types its text out, in characters a "
                            "second.",
                    .kind = ge::console::CvarKind::number,
                    .min = 1,
                    .max = 1000,
                    .values = "1..1000: that many characters a second (8 the default)",
                    .related = "scr_centertime"},
                   &w.print_speed);
  // vid_sidepresent: read at start (the window takes one swap chain for its life), held off by
  // classic mode so r_quality 0 keeps the original's swap chain.
  ge::classic::classic_mode(
      con.cvars().bind({.name = "vid_sidepresent",
                        .fallback = "0",
                        .flags = ge::console::kArchive,
                        .help = "Whether the game shows its frames through the graphics card's "
                                "own Vulkan swap chain instead of the usual one. The graphics "
                                "card makers' low-latency modes (NVIDIA Reflex, AMD Anti-Lag) "
                                "and HDR on Linux need it. Where the card or its driver cannot "
                                "do it, the usual swap chain stays. Takes effect when the game "
                                "starts again.",
                        .kind = ge::console::CvarKind::boolean,
                        .values = "0: the usual swap chain (the default); 1: the Vulkan swap "
                                  "chain where the graphics card has one",
                        .related = "vid_lowlatency"},
                       &w.side_present),
      "0");
  // vid_framegen: the side device and the worlds' format are chosen at start; turned off it stops
  // making frames at once. Held off by classic mode: the original showed every frame it drew.
  ge::classic::classic_mode(
      con.cvars().bind({.name = "vid_framegen",
                        .fallback = "0",
                        .flags = ge::console::kArchive,
                        .help = "Whether the graphics card makes a frame between every two the "
                                "game draws, so motion looks twice as smooth. It is not used with "
                                "HDR. Each drawn frame reaches the screen about half a frame "
                                "later, a small extra input delay. Turning it on, or changing "
                                "who makes the frames, takes effect when the game starts again.",
                        .kind = ge::console::CvarKind::integer,
                        .min = 0,
                        .max = 2,
                        .values = "0: every frame as drawn (the default); 1: a made frame "
                                  "between every two drawn ones, by MetalFX on an Apple graphics "
                                  "chip that has it (macOS 26 or later) and by the game itself "
                                  "elsewhere; 2: always by the game itself",
                        .related = "vid_vsync"},
                       &w.frame_gen),
      "0");
  con.cvars().bind(
      {.name = "vid_framegen_always",
       .fallback = "0",
       .help = "Whether frames are made with vid_framegen even when they would not raise the "
               "number of frames shown, to look at them or to compare who makes them. It is "
               "not saved.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: only while they raise it by a quarter (the default); 1: always",
       .related = "vid_framegen vid_vsync"},
      &w.frame_gen_always);
  // vid_restart: the window applies its video settings the moment they change, so a typed one is
  // refused and says why (a server's stuffed one is dropped quietly).
  con.add_command("vid_restart", "vid_restart: Not needed: video settings take effect at once.",
                  [said = false](ge::console::Console& c, const ge::console::Args& a) mutable {
                    if (a.source != ge::console::Source::local) return;
                    c.print("Manual 'vid_restart' command ignored.");
                    if (said) return;
                    said = true;
                    c.print(
                        "Video settings are applied as soon as you change them, so a video "
                        "restart is never needed.");
                  });
  con.set_command_related("vid_restart", "r_quality");
  // in_restart: the input devices are found as they come and go, so it needs no restart by hand.
  con.add_command("in_restart",
                  "in_restart: Not needed: new input devices are found as they are plugged in.",
                  [](ge::console::Console& c, const ge::console::Args& a) {
                    if (a.source != ge::console::Source::local) return;
                    c.print(
                        "Mice, keyboards and controllers are picked up as they are plugged in, "
                        "so an input restart is never needed.");
                  });
  con.set_command_related("in_restart", "sensitivity");
}

bool open_surface(ge::gpu::Device& device, const ge::platform::Window& window, bool hdr,
                  ge::gpu::Surface& surface) {
  const bool want = hdr && ge::platform::hdr_display(window).on;
  if (want) ge::platform::set_layer_hdr(window, true);
  if (!surface.create(device, window.native(), want)) return false;
  if (want && !surface.hdr()) ge::platform::set_layer_hdr(window, false);
  follow_display_hdr(window, surface);
  return true;
}

std::unique_ptr<ge::gpu::VulkanSide> open_side_present(ge::gpu::Device& device,
                                                       const ge::platform::Window& window, bool on,
                                                       bool classic, bool hdr, bool low_latency,
                                                       ge::gpu::Surface& surface) {
  namespace out = ge::core::output;
  if (!on) return nullptr;
  if (classic) {
    out::info("shooters_edge: vid_sidepresent is off in classic mode (vid_classic 1)");
    return nullptr;
  }
  std::string why;
  std::unique_ptr<ge::gpu::VulkanSide> side = ge::gpu::VulkanSide::open(device, &why);
  if (side) {
    const bool want_hdr = hdr && ge::platform::hdr_display(window).on;
    if (surface.present_by_side(device, *side, window.native(), low_latency, &why, want_hdr)) {
      std::string line = "shooters_edge: frames shown by the Vulkan side device";
      if (const ge::gpu::PresentInfo* info = side->presenter_info(surface.side_presenter())) {
        if (info->reflex) line += ", Reflex on";
        if (info->anti_lag) line += ", Anti-Lag on";
        if (info->colour == ge::gpu::PresentColour::scrgb) line += ", in scRGB";
      }
      out::info(line);
      follow_display_hdr(window, surface);
      return side;
    }
  }
  out::info("shooters_edge: vid_sidepresent 1, but the usual swap chain stays (" + why + ")");
  return nullptr;
}

void follow_display_hdr(const ge::platform::Window& window, ge::gpu::Surface& surface) {
  if (!surface.hdr()) return;
  const ge::platform::HdrDisplay shown = ge::platform::hdr_display(window);
  set_world_hdr(shown.sdr_white, shown.on ? shown.headroom : 1.0);
  surface.set_hdr_white(static_cast<float>(shown.sdr_white));
}

}  // namespace shooters_edge::client
