// The 2D switch and the graph along the bottom every classic game shares
// (client/hud/screen_2d.hpp): the cvars and Quake's spelling, the graph fed by the real time, the
// HUD drawn as scr_draw2d asks, and the values kept when another game is loaded.
//
// ge:summary Tests the shared scr_draw2d and scr_timegraph cvars, the graph and the HUD's 2D switch
// ge:keywords view_rect view_box viewsize draw_view_border
// ge:keywords tint_whole_screen
// ge:keywords scr_draw2d scr_timegraph r_timegraph scr_debuggraph draw_hud_2d
// ge:skill ui
#include "shooters_edge/client/hud/screen_2d.hpp"

#include <string>

#include "check.hpp"
#include "console/console.hpp"

namespace cl = shooters_edge::client;

TEST(the_cvars_are_registered_with_their_defaults_and_quakes_spelling) {
  ge::console::Console c;
  cl::Screen2D s;
  s.draw2d = 0;
  cl::add_screen_2d_cvars(c.cvars(), s);
  CHECK(s.draw2d == 2 && !s.time_graph && !s.debug_graph && s.graph_height == 32);
  c.execute("scr_draw2d 3; r_timegraph 1");
  CHECK(s.draw2d == 3 && s.time_graph);
  // The graph's size is fixed.
  CHECK(c.cvars().find("scr_debuggraph_height") == nullptr);
  c.execute("scr_draw2d 9");  // past its top: held to 3
  CHECK(s.draw2d == 3);
  c.execute("r_drawhud 0");  // QuakeWorld's switch: 0 nothing, 1 everything (our 2)
  CHECK(s.draw2d == 0);
  c.execute("r_drawhud 1");
  CHECK(s.draw2d == 2);
}

TEST(the_graph_takes_each_frames_time_and_draws_only_while_asked) {
  cl::Screen2D s;
  cl::ScreenGraph g;
  ge::ui::DrawList dl;
  s.time_graph = true;
  for (const double now : {1.0, 1.010, 1.050}) {  // frames of 10 and 40 ms
    dl.begin(640, 480);
    CHECK(cl::draw_screen_graph(dl, g, &s, now, 640, 480, 2));
  }
  CHECK_MSG(dl.cmds().size() == 2, std::to_string(dl.cmds().size()));
  const ge::ui::Rect newest = dl.cmds()[0].box.rect;
  CHECK(newest.x == 638 && newest.w == 2 && newest.h == 64 && newest.y == 416);  // 40 ms: 32 high
  s.draw2d = 0;  // nothing over the view: the graph too, though it is still fed
  dl.begin(640, 480);
  CHECK(!cl::draw_screen_graph(dl, g, &s, 1.060, 640, 480, 2));
  CHECK(dl.cmds().empty());
  CHECK(!cl::draw_screen_graph(dl, g, nullptr, 2, 640, 480, 2));  // no settings: off
}

TEST(the_hud_is_drawn_as_scr_draw2d_asks) {
  ge::hud::Layout l;
  for (const char* id : {"health", "crosshair"}) {
    const int i = l.add({.id = id, .kind = ge::hud::Kind::readout});
    l.content(i).on = true;
    l.content(i).value = "100";
  }
  const ge::hud::Style st;
  ge::ui::DrawList dl;
  const auto placed = [&](int draw2d) {
    dl.begin(640, 480);
    std::string names;
    for (const ge::hud::Placed& p :
         cl::draw_hud_2d(dl, l, l.frame(640, 480, st), st, cl::Screen2D{.draw2d = draw2d}))
      names += std::string(p.name) + " ";
    return names;
  };
  CHECK_MSG(placed(2) == "health crosshair ", placed(2));
  CHECK(placed(3) == "health crosshair ");
  CHECK_MSG(placed(1) == "crosshair ", placed(1));  // all but the status bar
  CHECK(placed(0).empty());
  CHECK(l[0].place.show);  // the player's own choice kept
  CHECK(cl::shows_scores({.draw2d = 2}) && cl::shows_scores({.draw2d = 1}));
  CHECK(!cl::shows_scores({.draw2d = 0}) && !cl::shows_scores({.draw2d = 3}));
}

TEST(the_view_goes_in_the_part_of_the_screen_a_page_asks_for_and_else_in_viewsizes) {
  const cl::ViewRect all = cl::view_rect(800, 600, 100, {});
  CHECK(all.x == 0 && all.y == 0 && all.w == 800 && all.h == 600);
  const cl::ViewRect half = cl::view_rect(800, 600, 50, {});
  CHECK(half.w == all.w / 2 && half.x == half.w / 2 && half.h == all.h / 2);
  // A page's own part is taken over viewsize, as it stands.
  const cl::ViewRect page{35, 61, 333, 222};
  const cl::ViewRect asked = cl::view_rect(800, 600, 50, page);
  CHECK(asked.x == page.x && asked.y == page.y && asked.w == page.w && asked.h == page.h);
  // Held inside the screen: what hangs over an edge is cut off.
  const cl::ViewRect cut = cl::view_rect(800, 600, 100, {-page.x, 600 - page.y, page.w, page.h});
  CHECK(cut.x == 0 && cut.w == page.w - page.x && cut.y + cut.h == all.h && cut.h == page.y);
  // Wholly outside it: none asked for.
  const cl::ViewRect lost = cl::view_rect(800, 600, 100, {801, 0, page.w, page.h});
  CHECK(lost.x == 0 && lost.w == all.w && lost.h == all.h);
}

TEST(the_border_round_a_smaller_view_is_tiled_once_and_never_over_it) {
  constexpr int kWide = 200, kHigh = 150;
  const cl::ViewRect view = cl::view_rect(kWide, kHigh, 40);
  // The picture has two texels a pixel of its 64 pixel tile.
  const ge::ui::Image tile = ge::ui::make_image(128, 128, {1, 1, 1, 1});
  ge::ui::DrawList dl;
  dl.begin(kWide, kHigh);
  CHECK(!cl::draw_view_border(dl, nullptr, 64, 64, view, kWide, kHigh));
  CHECK(!cl::draw_view_border(dl, &tile, 64, 64, cl::view_rect(kWide, kHigh, 100), kWide, kHigh));
  CHECK(dl.cmds().empty());
  CHECK(cl::draw_view_border(dl, &tile, 64, 64, view, kWide, kHigh));
  float area = 0;
  for (const auto& cmd : dl.cmds()) {
    const ge::ui::Box& b = cmd.box;
    area += b.rect.w * b.rect.h;
    CHECK(b.rect.x >= float(view.x + view.w) || b.rect.x + b.rect.w <= float(view.x) ||
          b.rect.y >= float(view.y + view.h) || b.rect.y + b.rect.h <= float(view.y));
    // Every tile starts from the screen's corner, whatever band it is cut to.
    const int col = int(b.rect.x) / 64, row = int(b.rect.y) / 64;
    CHECK(b.uv.x == (b.rect.x - float(col * 64)) * 2 && b.uv.y == (b.rect.y - float(row * 64)) * 2);
    CHECK(b.uv.x + b.uv.w <= 128 && b.uv.y + b.uv.h <= 128);
  }
  CHECK_MSG(area == float(kWide * kHigh - view.w * view.h), std::to_string(area));
}

TEST(the_whole_screens_tint_is_laid_last_over_the_bars_and_only_when_there_is_one) {
  ge::ui::DrawList dl;
  dl.begin(640, 480);
  dl.rect({0, 456, 320, 24}, {1, 1, 1, 1});  // a bar
  const double none[4] = {1, 0, 0, 0}, quad[4] = {0, 0, 1, 0.25};
  CHECK(!cl::tint_whole_screen(dl, none, 640, 480) && dl.size() == 1);
  CHECK(cl::tint_whole_screen(dl, quad, 640, 480) && dl.size() == 2);
  const ge::ui::Rect all = dl.cmds()[1].box.rect;
  CHECK(all.x == 0 && all.y == 0 && all.w == 640 && all.h == 480);
}
