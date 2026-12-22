// The 2D switch and the graph along the bottom every classic game shares (client/screen_2d.hpp):
// the cvars and Quake's spelling, the graph fed by the real time, the HUD drawn as scr_draw2d
// asks, and the values kept when another game is loaded.
//
// ge:summary Tests the shared scr_draw2d and scr_timegraph cvars, the graph and the HUD's 2D switch
// ge:keywords view_rect view_box viewsize
// ge:keywords scr_draw2d scr_timegraph r_timegraph scr_debuggraph draw_hud_2d
// ge:skill ui
#include "shooters_edge/client/screen_2d.hpp"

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
