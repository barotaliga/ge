// The 2D switch and the graph along the bottom, every classic game's (screen_2d.hpp).
//
// ge:summary The classic layer's scr_draw2d and frame-time graph cvars, the graph fed and drawn
// ge:keywords scr_draw2d r_drawhud scr_timegraph r_timegraph scr_debuggraph scr_greeting
// ge:skill ui console
// ge:test tests/shooters_edge_screen_2d_test.cpp
#include "shooters_edge/client/hud/screen_2d.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/hud/crosshair.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

void add_screen_2d_cvars(con::Cvars& v, Screen2D& s) {
  v.bind({.name = "scr_draw2d",
          .fallback = "2",
          .flags = con::kArchive,
          .help = "What is drawn over the view: the status bar, the scoreboard, the messages.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 3,
          .values = "0: nothing (for screenshots); 1: all but the status bar; 2: everything (the "
                    "default); 3: everything but the scoreboard and the help computer",
          .related = "viewsize"},
         &s.draw2d);
  v.bind({.name = "scr_timegraph",
          .fallback = "0",
          .help = "Whether each frame's time is drawn as a column along the bottom of the screen.",
          .kind = con::CvarKind::boolean,
          .values = "0: not drawn (the default); 1: a column a frame, a unit tall a millisecond",
          .related = "scr_netgraph"},
         &s.time_graph);
  v.bind({.name = "scr_debuggraph",
          .fallback = "0",
          .help = "Whether the graph along the bottom of the screen is drawn.",
          .kind = con::CvarKind::boolean,
          .values = "0: only with scr_timegraph (the default); 1: always"},
         &s.debug_graph);
  ge::classic::classic_mode(
      v.bind({.name = "scr_greeting",
              .fallback = "0",
              .flags = con::kArchive,
              .help = "Whether a server you join shows its name and its greeting while its level "
                      "loads.",
              .kind = con::CvarKind::boolean,
              .values = "0: not shown (the default); 1: shown over the loading page",
              .related = "scr_draw2d"},
             &s.greeting),
      "0");
  v.add_synonym("r_timegraph", "scr_timegraph");  // Quake's spelling of the same graph
  // QuakeWorld's switch for the whole 2D: its 1 (the default) is everything, our 2.
  v.add_mapped_synonym("r_drawhud", "scr_draw2d", {{"0", "0"}, {"1", "2"}});
}

bool draw_screen_graph(ge::ui::DrawList& dl, ScreenGraph& g, const Screen2D* s, double now,
                       int width, int height, int scale, float alpha) {
  const bool on = s != nullptr && (s->time_graph || s->debug_graph) && s->draw2d != 0;
  if (s != nullptr && s->time_graph && g.at >= 0 && now > g.at)
    ge::hud::bottom_graph_add(*g.graph, static_cast<float>((now - g.at) * 1000),
                              ge::ui::hex(0xe0e0e0));
  g.at = s != nullptr && s->time_graph ? now : -1;
  if (!on || scale <= 0) return false;
  ge::hud::BottomGraphLook look;
  look.height = static_cast<float>(s->graph_height);
  look.scale = static_cast<float>(s->graph_scale);
  look.shift = static_cast<float>(s->graph_shift);
  look.alpha = alpha;
  const int whole_w = width / scale * scale, whole_h = height / scale * scale;
  ge::hud::draw_bottom_graph(dl, *g.graph, static_cast<float>(whole_w), static_cast<float>(whole_h),
                             static_cast<float>(scale), look);
  return true;
}

std::vector<ge::hud::Placed> draw_hud_2d(ge::ui::DrawList& dl, ge::hud::Layout& layout,
                                         const ge::hud::Frame& f, const ge::hud::Style& st,
                                         const Screen2D& s) {
  if (s.draw2d == 0) return {};
  if (s.draw2d != 1) return layout.draw(dl, f, st);
  std::vector<bool> shown(layout.size());  // all but the crosshair hidden for this draw
  for (size_t i = 0; i < layout.size(); ++i) {
    shown[i] = layout[i].place.show;
    if (layout[i].id != "crosshair") layout[i].place.show = false;
  }
  std::vector<ge::hud::Placed> placed = layout.draw(dl, f, st);
  for (size_t i = 0; i < layout.size(); ++i) layout[i].place.show = shown[i];
  return placed;
}

ViewRect view_rect(int width, int height, int percent) {
  if (percent >= 100) return {0, 0, width, height};
  const int p = std::max(percent, 1);
  const int w = width * p / 100, h = height * p / 100;
  return {(width - w) / 2, (height - h) / 2, w, h};
}

ViewRect view_rect(int width, int height, int percent, const ViewRect& box) {
  const int left = std::clamp(box.x, 0, width), top = std::clamp(box.y, 0, height);
  const int right = std::clamp(box.x + box.w, left, width);
  const int bottom = std::clamp(box.y + box.h, top, height);
  if (right > left && bottom > top) return {left, top, right - left, bottom - top};
  return view_rect(width, height, percent);
}

bool draw_view_border(ge::ui::DrawList& dl, const ge::ui::Image* tile, float tile_w, float tile_h,
                      const ViewRect& view, int width, int height, bool nearest) {
  if (width <= 0 || height <= 0 || (view.w >= width && view.h >= height)) return false;
  if (tile == nullptr || tile->width <= 0 || tile->height <= 0 || tile_w <= 0 || tile_h <= 0)
    return false;
  // The picture's texels a screen pixel.
  const float across = static_cast<float>(tile->width) / tile_w;
  const float down = static_cast<float>(tile->height) / tile_h;
  // One band of the border, a box a tile, each cut to the band.
  const auto band = [&](int left, int top, int right, int bottom) {
    const auto x0 = static_cast<float>(left), y0 = static_cast<float>(top);
    const auto x1 = static_cast<float>(right), y1 = static_cast<float>(bottom);
    for (int row = static_cast<int>(y0 / tile_h); static_cast<float>(row) * tile_h < y1; ++row)
      for (int col = static_cast<int>(x0 / tile_w); static_cast<float>(col) * tile_w < x1; ++col) {
        const float tx = static_cast<float>(col) * tile_w, ty = static_cast<float>(row) * tile_h;
        const float ax = std::max(tx, x0), ay = std::max(ty, y0);
        const float w = std::min(tx + tile_w, x1) - ax, h = std::min(ty + tile_h, y1) - ay;
        if (w <= 0 || h <= 0) continue;
        ge::ui::Box b;
        b.fill = ge::ui::solid({1, 1, 1, 1});
        b.rect = {ax, ay, w, h};
        b.image = tile;
        b.uv = {(ax - tx) * across, (ay - ty) * down, w * across, h * down};
        b.nearest = nearest;
        b.feather = 0;
        dl.box(b);
      }
  };
  const int right = view.x + view.w, bottom = view.y + view.h;
  band(0, 0, width, view.y);
  band(0, bottom, width, height);
  band(0, view.y, view.x, bottom);
  band(right, view.y, width, bottom);
  return true;
}

int screen_scale(int width, int height, int setting) {
  if (setting > 0) return std::min(setting, 10);
  // A window's short side: 2 from 720 lines (1280 across a tall one), 4 from 2160 (3840).
  const bool wide = width >= height;
  const int side = wide ? height : width;
  return side >= (wide ? 2160 : 3840) ? 4 : side >= (wide ? 720 : 1280) ? 2 : 1;
}

void draw_classic_centre(ge::ui::DrawList& dl, const shooters_edge::hud::Hud& hud,
                         const ge::console::ConsoleView& view,
                         const ge::classic::ClassicConsole& look, const Screen2D& s, double now) {
  if (!hud.console_centre || hud.centre.empty() || now >= hud.centre_until || s.draw2d == 0) return;
  std::string cut;  // 40 letters a line, as the classic games kept them
  for (size_t at = 0; at <= hud.centre.size();) {
    size_t end = hud.centre.find('\n', at);
    if (end == std::string::npos) end = hud.centre.size();
    cut.append(hud.centre, at, std::min<size_t>(end - at, 40));
    if (end < hud.centre.size()) cut += '\n';
    at = end + 1;
  }
  ge::classic::draw_game_centre(dl, view, look, cut);
}

const ge::hud::CrosshairSettings* shown_crosshair(shooters_edge::hud::Hud& hud) {
  const int cross = hud.layout.find("crosshair");
  return cross >= 0 && hud.layout[static_cast<size_t>(cross)].place.show ? &hud.crosshair : nullptr;
}

namespace {

// The classic look's letters lie on its bars as the game drew them: with no shadow under them.
ge::hud::Style without_shadow(const shooters_edge::hud::Hud& hud, ge::hud::Style look) {
  if (hud.look == shooters_edge::hud::look_name(shooters_edge::hud::Look::classic))
    look.shadow.a = 0;
  return look;
}

// The picked crosshair style (r_crosshair) where the layout has just placed its element.
void draw_hud_crosshair(ge::ui::DrawList& dl, const shooters_edge::hud::Hud& hud, int width,
                        int height) {
  const int cross = hud.layout.find("crosshair");
  if (cross < 0) return;
  const ge::hud::Element& e = hud.layout[static_cast<size_t>(cross)];
  if (!e.shown || !shooters_edge::hud::styled_crosshair(e.content)) return;
  shooters_edge::hud::draw_placed_crosshair(dl, hud.crosshair, e.content.color, e.drawn, width,
                                            height);
}

}  // namespace

bool tint_whole_screen(ge::ui::DrawList& dl, const double rgba[4], int width, int height) {
  if (rgba[3] <= 0) return false;
  dl.rect({0, 0, static_cast<float>(width), static_cast<float>(height)},
          {static_cast<float>(rgba[0]), static_cast<float>(rgba[1]), static_cast<float>(rgba[2]),
           static_cast<float>(rgba[3])});
  return true;
}

float draw_status_2d(ge::ui::DrawList& dl, shooters_edge::hud::Hud& hud,
                     const shooters_edge::hud::Status& status,
                     const shooters_edge::hud::HudArt& art, const ge::hud::Style& look,
                     const Screen2D& s, ScreenGraph& graph, double now, int width, int height) {
  shooters_edge::hud::fill_hud(hud, status, art);
  const ge::hud::Frame f = hud.layout.frame(width, height, shooters_edge::hud::hud_style());
  const size_t under = dl.size();
  const std::vector<ge::hud::Placed> placed =
      draw_hud_2d(dl, hud.layout, f, without_shadow(hud, look), s);
  const float inset = hud_inset(placed, height);
  draw_hud_crosshair(dl, hud, width, height);
  // Quake's cl_sbar_fill: the tiles beside the bars, sized by where they were drawn, put under the
  // HUD (scr_draw2d 1 and 0 draw no bar, so none).
  const size_t fill = dl.size();
  if (shooters_edge::hud::draw_bar_fill(dl, hud, art, width, height)) dl.sink(fill, under);
  draw_screen_graph(dl, graph, &s, now, width, height, screen_scale(width, height));
  return inset;
}

bool draw_status_over(ge::ui::DrawList& dl, shooters_edge::hud::Hud& hud, const WornOver* over,
                      const Screen2D& s, int width, int height) {
  if (over == nullptr || over->items != "q1" || over->status == nullptr || over->art == nullptr)
    return false;
  shooters_edge::hud::fill_hud(hud, *over->status, *over->art);
  shooters_edge::hud::keep_bars_only(hud);
  const ge::hud::Frame f = hud.layout.frame(width, height, shooters_edge::hud::hud_style());
  draw_hud_2d(dl, hud.layout, f, without_shadow(hud, shooters_edge::hud::hud_style(*over->art)), s);
  return true;
}

}  // namespace shooters_edge::client
