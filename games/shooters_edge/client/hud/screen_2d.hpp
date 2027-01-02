// THE 2D SWITCH AND THE GRAPH ALONG THE BOTTOM, EVERY CLASSIC GAME'S: what is drawn over the view
// (`scr_draw2d`: 0 nothing, for screenshots; 1 all but the status bar; 2 everything; 3 all but the
// scoreboard and the help computer) and the frame-time graph (`scr_timegraph`: each frame's time a
// column along the bottom of the screen, a unit tall a millisecond, held to 32 units;
// `scr_debuggraph` the graph drawn
// though nothing feeds it). Registered once in the classic layer (client/window/cvar_layers.cpp),
// so a value set in one game holds in the next; Quake's `r_timegraph` is a synonym of
// `scr_timegraph`, QuakeWorld's `r_drawhud` of `scr_draw2d` with its values mapped (0 to 0, 1 to
// 2). Quake II's bar (games/q2/client/q2_bar.cpp) and every other game's HUD (`draw_hud_2d`) honour
// the same switch.
//
// ge:summary The 2D switch and the frame-time graph every classic game shares, their cvars and draw
// ge:keywords scr_draw2d r_drawhud scr_timegraph r_timegraph scr_debuggraph
// ge:keywords bottom-graph hud-switch screenshot frame-time viewsize view_rect view_box
// ge:keywords tint_whole_screen palette-tint quad-tint draw_view_border backtile tiled-border
// ge:keywords screen_scale scr_scale centre-print centerprint console-letters
// ge:skill ui console
// ge:test tests/shooters_edge_screen_2d_test.cpp
#pragma once

#include <memory>
#include <vector>

#include "console/cvar.hpp"
#include "console/view.hpp"
#include "hud/bottom_graph.hpp"
#include "hud/layout.hpp"
#include "shooters_edge/classic/console_look.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::server {
struct BspMap;
}

namespace shooters_edge::client {

struct JoinedRecord;
struct WornOver;

struct Screen2D {
  int draw2d = 2;  // scr_draw2d: 0 nothing, 1 all but the status bar, 2 all, 3 no scoreboard
  // scr_timegraph each frame's time in ms; scr_debuggraph the graph drawn though nothing feeds it;
  // its height, units a millisecond and lift are fixed.
  bool time_graph = false, debug_graph = false;
  // scr_greeting: a joined server's name and greeting over a loading page with no picture of its
  // game's (join_greeting.hpp); off until asked for, and never in classic mode.
  bool greeting = false;
  static constexpr int graph_height = 32;
  static constexpr double graph_scale = 1, graph_shift = 0;
  // The world of the frame watched, kept up to date by the window (null: none read): a game's
  // screen asks it whether a line of sight is clear.
  const server::BspMap* world = nullptr;
  // The recording of a game joined (listen_record.hpp; null: none can be made): a game's screen
  // that names it while it is written asks it for the file and its size.
  const JoinedRecord* joined_record = nullptr;
};

// scr_draw2d, scr_greeting, scr_timegraph and scr_debuggraph bound to `s` (which must outlive `v`),
// with Quake's spelling r_timegraph and QuakeWorld's r_drawhud.
void add_screen_2d_cvars(ge::console::Cvars& v, Screen2D& s);

// The graph's samples and the time the last one was taken at (-1: none yet).
struct ScreenGraph {
  std::unique_ptr<ge::hud::BottomGraph> graph = std::make_unique<ge::hud::BottomGraph>();
  double at = -1;
};

// The graph along the bottom of a `width` x `height` screen drawn `scale` times over, fed this
// frame's time from the real time `now` (s) while scr_timegraph is on; drawn while scr_timegraph or
// scr_debuggraph is and scr_draw2d is not 0. Returns whether it drew. `s` null: the defaults (off).
bool draw_screen_graph(ge::ui::DrawList& dl, ScreenGraph& g, const Screen2D* s, double now,
                       int width, int height, int scale, float alpha = 1);

// The HUD's layout drawn as scr_draw2d asks: 0 none of it, 1 the crosshair alone, 2 and 3 all
// of it (3 leaves out the scoreboard, which `shows_scores` answers). Returns what was placed.
std::vector<ge::hud::Placed> draw_hud_2d(ge::ui::DrawList& dl, ge::hud::Layout& layout,
                                         const ge::hud::Frame& f, const ge::hud::Style& st,
                                         const Screen2D& s);
// THE HUD IN EVERY MODE (a map played here, a server joined, a demo or TV): ours filled from
// `status` in `art` and drawn as scr_draw2d asks in the look `look`, then the frame-time graph
// (scr_timegraph), with Quake's tiles beside the classic bars under it (hud::draw_bar_fill,
// cl_sbar_fill). Returns how far up from the bottom it reaches, px (demo_playback.hpp's
// hud_inset).
float draw_status_2d(ge::ui::DrawList& dl, shooters_edge::hud::Hud& hud,
                     const shooters_edge::hud::Status& status,
                     const shooters_edge::hud::HudArt& art, const ge::hud::Style& look,
                     const Screen2D& s, ScreenGraph& graph, double now, int width, int height);
// After a layout's draw on a `width` x `height` screen: the picked crosshair style (r_crosshair)
// where the draw just placed the crosshair; nothing while it is a picture, which the layout drew.
void draw_hud_crosshair(ge::ui::DrawList& dl, const shooters_edge::hud::Hud& hud, int width,
                        int height);
// The classic status bar over another game's own HUD, when `over` (GameScreen::worn_over's answer;
// null: none) is Quake's things: ours in its place, in the look the player set. Returns whether it
// was drawn, for the view over the bars.
bool draw_status_over(ge::ui::DrawList& dl, shooters_edge::hud::Hud& hud, const WornOver* over,
                      const Screen2D& s, int width, int height);
// THE WHOLE SCREEN'S TINT, a colour (sRGB, 0..1) and its share: the software renderers tinted by
// their palette, so a power, a blow or the water round the eye coloured the bars and the letters
// with the view. The world's drawing lays it over the 2D under `vid_ref soft` (world_draw.cpp),
// last in the list. Returns whether there was any.
bool tint_whole_screen(ge::ui::DrawList& dl, const double rgba[4], int width, int height);
// The classic look's centre print (Hud::console_centre), as the classic games printed it: each
// line cut at 40 letters and drawn in the console's own letters and size, a third of the way
// down, crisp (ge::classic::draw_game_centre). Nothing while the HUD's look is another (its table's
// element prints it), the message's time is up, or scr_draw2d is 0.
void draw_classic_centre(ge::ui::DrawList& dl, const shooters_edge::hud::Hud& hud,
                         const ge::console::ConsoleView& view,
                         const ge::classic::ClassicConsole& look, const Screen2D& s, double now);
// The crosshair as set while the HUD's layout shows it, for a game's own bar to draw in every mode;
// null: hidden.
const ge::hud::CrosshairSettings* shown_crosshair(shooters_edge::hud::Hud& hud);
// Whether the scoreboard may be drawn: scr_draw2d 1 and 2.
inline bool shows_scores(const Screen2D& s) { return s.draw2d == 1 || s.draw2d == 2; }

// viewsize's rectangle of a `width` x `height` screen: `percent` of each, centred (100 and over:
// all of it). The world is drawn in it and a game's border round it.
struct ViewRect {
  int x = 0, y = 0, w = 0, h = 0;
};
ViewRect view_rect(int width, int height, int percent);
// The same with a part of the screen asked for (GameScreen::view_box): `box` held inside the
// screen, or `percent`'s rectangle where `box` is empty or wholly outside.
ViewRect view_rect(int width, int height, int percent, const ViewRect& box);
// The border round a smaller view: the `width` x `height` screen less `view`, tiled with `tile`, a
// tile `tile_w` x `tile_h` pixels, counted from the screen's top left. Nothing where the view fills
// the screen, or the picture is null or empty; true when it drew.
bool draw_view_border(ge::ui::DrawList& dl, const ge::ui::Image* tile, float tile_w, float tile_h,
                      const ViewRect& view, int width, int height, bool nearest = false);

// The whole number every 2D element is drawn larger by on a `width` x `height` window: `setting`
// (a game's scr_scale) 1..10 as given, past 10 held to it; 0 by the window: by the height on a
// wide window (4 from 2160 px, 2 from 720, else 1), by the width on a tall one (3840 and 1280).
// Twice from 720 lines, so a 1280 x 720 window's 2D reads at the size a 640 x 480 screen gave it.
int screen_scale(int width, int height, int setting = 0);

}  // namespace shooters_edge::client
