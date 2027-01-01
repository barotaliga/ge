// The look of a hub's page (page_look.hpp).
//
// ge:summary Classic graphics on a hub's page: the switch run on a console of the look's own
// ge:keywords web page look vid_classic classic_picture hold add_picture_cvars
// ge:skill net render
// ge:test tests/shooters_edge_page_look_test.cpp
#include "shooters_edge/client/window/page_look.hpp"

#include <string_view>

#include "console/console.hpp"
#include "shooters_edge/menu/quality.hpp"

namespace shooters_edge::client {

look::Picture classic_picture(const look::Picture& modern, view::ViewSettings* held) {
  look::Picture out = modern;
  view::ViewSettings hand;
  ge::console::Console con;
  con.set_sink([](std::string_view) {});
  look::add_picture_cvars(con, out);
  view::add_view_cvars(con.cvars(), hand);
  menu::add_classic(con);
  con.execute("vid_classic 1");
  hand.classic = true;
  hand.lerp = out.lerp_models;
  if (held != nullptr) *held = hand;
  return out;
}

bool PageLook::step(const PageSettings& set, hud::Hud& hud, view::ViewSettings& held) {
  const bool wanted = set.classic();
  const bool changed = wanted != picture.classic;
  if (changed) {
    held = {};
    picture = wanted ? classic_picture(modern_, &held) : modern_;
  }
  hud.classic_picture = wanted;
  held.classic_lift = view::classic_gun_lift(hud.viewsize);
  return changed;
}

}  // namespace shooters_edge::client
