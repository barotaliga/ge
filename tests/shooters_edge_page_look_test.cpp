// Classic graphics on a hub's page (client/window/page_look.hpp): switched on and off as it runs,
// and a config copied from the game changes the page's picture by that one switch alone.
//
// ge:summary Tests of a hub page's look: classic graphics on, off, and nothing else of a config
// ge:keywords web page look vid_classic classic-graphics hub
// ge:skill net testing
#include "check.hpp"
#include "shooters_edge/client/window/page_look.hpp"
#include "shooters_edge/client/world/reload_watch.hpp"

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;
namespace look = ge::classic::look;

TEST(classic_graphics_come_on_and_go_off_while_the_page_runs) {
  hud::Hud h = hud::make_hud();
  cl::PageSettings set(h);
  shooters_edge::view::ViewSettings held;
  look::Picture modern;
  modern.wall_texels = 12345;  // the page's own room
  cl::PageLook page(modern);
  set.run("r_bloom 0\nr_textures_upscale 0\nsensitivity 4");
  CHECK(!page.step(set, h, held) && !page.classic());
  CHECK(!cl::world_reads_differ(modern, page.picture, true));
  const look::Picture* kept = &page.picture;  // what a world drawn in it holds
  set.run("vid_classic 1");
  CHECK(page.step(set, h, held));
  CHECK(!page.step(set, h, held));
  CHECK(&page.picture == kept && look::look_of(page.picture) == look::Look::classic);
  CHECK(!page.picture.ce.textures && !page.picture.ce.models && page.picture.wall_texels == 12345);
  CHECK(h.classic_picture && held.classic && !held.shots);
  CHECK(cl::world_reads_differ(modern, page.picture, false));
  set.run("vid_classic 0");
  CHECK(page.step(set, h, held) && !page.classic() && !h.classic_picture && !held.classic);
  CHECK(!cl::world_reads_differ(modern, page.picture, true));
}

TEST(the_quality_slider_writes_the_games_own_levels) {
  hud::Hud h = hud::make_hud();
  cl::PageSettings set(h);
  shooters_edge::view::ViewSettings held;
  const look::Picture shipped;
  cl::PageLook page(shipped);
  CHECK(!page.step(set, h, held));
  CHECK(page.picture.render_scale == 1 && page.picture.scale_smooth == 1);  // level 9
  set.run("r_quality 10");
  CHECK(!page.step(set, h, held));  // drawn by the next frame, the world as it is
  CHECK(page.picture.scale_smooth == 3);
  set.run("r_quality 2");
  page.step(set, h, held);
  CHECK(page.picture.render_scale == 0.5 && !page.picture.ce.bloom && !page.classic());
  set.run("r_quality 0");
  CHECK(page.step(set, h, held) && page.classic());
  CHECK(look::render_step(page.picture) == 1);
  set.run("r_quality 9");
  CHECK(page.step(set, h, held) && !page.classic());
  CHECK(!cl::world_reads_differ(shipped, page.picture, true));
}

TEST(the_dead_and_their_pieces_go_and_come_back_while_the_page_runs) {
  hud::Hud h = hud::make_hud();
  cl::PageSettings set(h);
  shooters_edge::view::ViewSettings held;
  cl::PageLook page{look::Picture{}};
  page.step(set, h, held);
  CHECK(!page.picture.dead_body_filter && !page.picture.gib_filter);
  set.run("cl_deadbodyfilter \"1\"\ncl_gibfilter \"1\"");
  CHECK(!page.step(set, h, held));  // drawn by the next frame, the world as it is
  CHECK(page.picture.dead_body_filter && page.picture.gib_filter);
  set.run("vid_classic 1");  // another picture, the same dead
  page.step(set, h, held);
  CHECK(page.picture.dead_body_filter && page.picture.gib_filter);
  set.run("cl_deadbodyfilter 0\ncl_gibfilter 0");
  page.step(set, h, held);
  CHECK(!page.picture.dead_body_filter && !page.picture.gib_filter);
}

TEST(the_modern_blood_goes_and_comes_back_while_the_page_runs) {
  hud::Hud h = hud::make_hud();
  cl::PageSettings set(h);
  shooters_edge::view::ViewSettings held;
  cl::PageLook page{look::Picture{}};
  page.step(set, h, held);
  CHECK(page.picture.ce.blood);
  set.run("r_blood \"0\"");
  CHECK(!page.step(set, h, held));  // drawn by the next frame, the world as it is
  CHECK(!page.picture.ce.blood && page.picture.ce.hits);
  set.run("r_quality 3");  // another picture, still none
  page.step(set, h, held);
  CHECK(!page.picture.ce.blood);
  set.run("vid_classic 1\nr_blood 1");  // the classic look has the game's own alone
  page.step(set, h, held);
  CHECK(!page.picture.ce.blood);
  set.run("vid_classic 0\nr_blood 1");
  page.step(set, h, held);
  CHECK(page.picture.ce.blood);
}
