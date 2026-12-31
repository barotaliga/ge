// Quake II's view and 2D settings (q2_view.hpp).
//
// ge:summary Quake II's field of view as shown and its view and 2D cvars
// ge:keywords q2 fov cl_adjustfov uf scr_scale scr_draw2d cl_kickangles
// ge:keywords scr_demobar
// ge:skill shooter ui camera
// ge:test tests/shooters_edge_q2_view_test.cpp
#include "shooters_edge/games/q2/client/q2_view.hpp"

#include <algorithm>
#include <cstdlib>

#include "camera/first_person.hpp"
#include "camera/pose.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

namespace {

constexpr double kClassicAspect = 4.0 / 3.0;
constexpr int kOwnFov = 4;        // uf: the player's own field of view in a recording
constexpr int kRecordedFov = 32;  // uf: the recorded one, always

}  // namespace

double q2_own_fov(double own) { return own < 1 ? 90 : std::min(own, 160.0); }

double q2_shown_fov(double sent, double own, bool recording, int uf_flags) {
  const double mine = q2_own_fov(own);
  if (sent <= 0) return mine;
  if (!recording) return sent;
  if ((uf_flags & kOwnFov) != 0) return mine;
  if ((uf_flags & kRecordedFov) != 0) return sent;
  return sent >= 90 ? mine : sent;
}

double q2_demo_fov_y(const DemoState& ds, double own, bool recording, const Q2Screen& s,
                     const RulesView& view, int width, int height) {
  if (ds.format != DemoFormat::q2) return ge::camera::FirstPersonRow{}.fov_y;
  const int uf = static_cast<int>(std::strtol(s.uf.c_str(), nullptr, 10));
  const double aspect = height > 0 ? static_cast<double>(width) / height : kClassicAspect;
  return rules_fov_y(q2_shown_fov(ds.fov, own, recording, uf), view.adjust_fov != 0, aspect);
}

void add_q2_screen_cvars(con::Cvars& v, Q2Screen& s, RulesView& view) {
  s.bilerp_pics = 1;  // its large pictures smoothed when drawn larger, the icons and digits sharp
  v.bind(
      {.name = "scr_scale",
       .fallback = "0",
       .flags = con::kArchive,
       .help = "How many times larger the status bar, the scoreboard and the messages are drawn.",
       .kind = con::CvarKind::integer,
       .min = 0,
       .max = 10,
       .values = "0: by the window's size (the default); 1..10: that many times",
       .related = "ui_scale"},
      &s.scale);
  v.bind({.name = "viewsize",
          .fallback = "100",
          .flags = con::kArchive,
          .help = "How much of the screen the view of the world fills, the border round it "
                  "tiled.",
          .kind = con::CvarKind::integer,
          .min = 40,
          .max = 100,
          .values = "40..100: that share of the screen's width and height, centred (100 the "
                    "default: all of it)",
          .overlap = con::Overlap::own,
          .related = "sizeup sizedown"},
         &s.viewsize);
  v.bind({.name = "scr_demobar",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "The bar along the bottom while a demo plays, with how far it has got.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: the bar with the share played (the default); 2: also the time; 0: none",
          .related = "demo_bar"},
         &s.demo_bar);
  v.bind({.name = "scr_showturtle",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Words at the lower left when a frame from the server came with a problem.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: the frame's own problems (the default); 2: also the packets held back; "
                    "0: none",
          .related = "showturtle"},
         &s.turtle);
  v.bind({.name = "cl_adjustfov",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether a wide screen keeps the view's height and sees more at the sides.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1,
          .values = "1: the same height, more at the sides (the default); 0: the same angle across",
          .related = "fov"},
         &view.adjust_fov);
  v.bind(
      {.name = "uf",
       .fallback = "",
       .flags = con::kArchive,
       .help = "Flags: 4 shows your own field of view in recordings, 32 always the recorded one.",
       .kind = con::CvarKind::text,
       .values = "\"\": your own unless the recording zooms (the default); 4: always your "
                 "own; 32: always the recorded one",
       .related = "fov"},
      &s.uf);
  v.bind({.name = "cl_kickangles",
          .fallback = "1",
          .flags = con::kArchive | con::kCheat,
          .help = "Whether the view is kicked when you fire or are hit.",
          .kind = con::CvarKind::boolean,
          .values = "1: kicked (the default); 0: steady, only while the server allows cheats",
          .related = "v_kickpitch"},
         &view.kick_angles);
}

}  // namespace shooters_edge::client
