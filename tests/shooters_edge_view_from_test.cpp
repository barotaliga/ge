// The window's view tools (client/view/view_from.hpp): `viewfrom` prints the view as the r_viewfrom
// line that draws it again, and r_viewfrom puts that place in the view.
//
// ge:summary Tests: viewfrom's line, and r_viewfrom drawing the world from it
// ge:keywords test viewfrom r_viewfrom view-from camera
// ge:skill shooter testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/client/view/view_from.hpp"

namespace cl = shooters_edge::client;

TEST(viewfrom_prints_the_line_r_viewfrom_draws_again) {
  ge::console::Console con;
  cl::ViewFrom v;
  cl::add_view_from(con, v);
  ge::render::FrameView view;
  view.eye[0] = 5.12, view.eye[1] = -0.45, view.eye[2] = 23.6;
  view.heading = 0.5, view.pitch = -0.25;
  cl::apply_view_from(v, view, "q1 start");  // r_viewfrom unset: the eye as it was
  CHECK(view.eye[0] == 5.12 && view.heading == 0.5);
  con.execute("viewfrom");
  con.run();
  const std::string line = con.output().back();
  CHECK(line.starts_with("r_viewfrom \"5.12 -0.45 23.60 28.6 -14.3\"") &&
        line.ends_with("// q1 start"));
  // The line pasted: the world drawn from there, whatever the player's eye.
  con.execute(line);
  con.run();
  ge::render::FrameView other;
  cl::apply_view_from(v, other, "q1 start");
  CHECK(std::fabs(other.eye[2] - 23.6) < 1e-9 && std::fabs(other.heading - 0.5) < 1e-3 &&
        std::fabs(other.pitch + 0.25) < 1e-3);
  ge::render::FrameView player;  // while playing on a server, the player's own eye it stays
  player.eye[0] = 2;
  cl::apply_view_from(v, player, "q1 start", true);
  CHECK(player.eye[0] == 2);
  con.clear_output();
  con.execute("r_viewfrom 0");  // a ruleset's word for the player's eye: no complaint
  con.run();
  CHECK(con.output().empty());
  con.execute("r_viewfrom \"\"");
  con.run();
  ge::render::FrameView mine;
  mine.eye[0] = 1;
  cl::apply_view_from(v, mine, "q1 start");
  CHECK(mine.eye[0] == 1);
}

TEST(getpos_prints_setpos_the_labs_views_and_r_viewfrom) {
  ge::console::Console con;
  cl::ViewFrom v;
  cl::add_view_from(con, v);
  ge::render::FrameView view;
  // dm6's red armour, eye 22 units over the origin 1736 -344 120, looking 30 degrees down
  // south-west (yaw 210).
  view.eye[0] = 1736 * 0.025, view.eye[1] = (120 + 22) * 0.025, view.eye[2] = -344 * 0.025;
  view.heading = (90 - 210) * 3.14159265358979323846 / 180;
  view.pitch = -30 * 3.14159265358979323846 / 180;
  cl::apply_view_from(v, view, "q1 dm6");
  con.execute("getpos");
  con.run();
  const auto& out = con.output();
  CHECK(out.size() >= 3);
  const size_t n = out.size();
  CHECK(out[n - 3] == "setpos 43.40 3.55 -8.60 -120.0 -30.0 // q1 dm6");
  CHECK(out[n - 2] == "--views=1736,-344,120,210,30");
  CHECK(out[n - 1].starts_with("r_viewfrom \"43.40 3.55 -8.60 -120.0 -30.0\""));
  // With a clipboard (the window's), the same three lines go onto it and it says so.
  std::string copied;
  v.copy = [&copied](std::string_view text) {
    copied = text;
    return true;
  };
  con.execute("getpos");
  con.run();
  CHECK(copied.starts_with(
      "setpos 43.40 3.55 -8.60 -120.0 -30.0 // q1 dm6\n--views=1736,-344,120,210,30\n"));
  CHECK(con.output().back() == "getpos: copied to the clipboard.");
}
