// The look of a hub's page (page_look.hpp).
//
// ge:summary A hub page's quality and classic graphics, defined: run on a console of the look's own
// ge:keywords web page look vid_classic page_picture hold r_quality add_picture_cvars
// ge:skill net render
// ge:test tests/shooters_edge_page_look_test.cpp
#include "shooters_edge/client/window/page_look.hpp"

#include <string>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "shooters_edge/client/world/reload_watch.hpp"

namespace shooters_edge::client {

look::Picture page_picture(const look::Picture& shipped, int quality, bool classic,
                           view::ViewSettings& held) {
  held = {};
  look::Picture out = shipped;
  ge::console::Console con;
  con.set_sink([](std::string_view) {});
  look::add_picture_cvars(con, out);
  view::add_view_cvars(con.cvars(), held);
  menu::add_quality(con);
  // Quality 0 is classic mode too, which the page draws at the picture's own size.
  con.execute(classic ? "vid_classic 1" : "r_quality " + std::to_string(quality));
  held.classic = classic;
  held.lerp = out.lerp_models;
  return out;
}

bool PageLook::step(const PageSettings& set, hud::Hud& hud, view::ViewSettings& held) {
  const bool wanted = set.classic();
  const bool turned = wanted != picture.classic;
  bool again = false;
  if (turned || set.quality() != quality_) {
    quality_ = set.quality();
    look::Picture next = page_picture(shipped_, quality_, wanted, held);
    again = turned || world_reads_differ(picture, next, true);
    picture = std::move(next);
  }
  picture.dead_body_filter = set.bodies_hidden();
  picture.gib_filter = set.gibs_hidden();
  picture.ce.blood = set.blood() && !wanted;
  hud.classic_picture = wanted;
  held.classic_lift = view::classic_gun_lift(hud.viewsize);
  return again;
}

}  // namespace shooters_edge::client
