// The window's view tools (view_from.hpp).
//
// ge:summary The window's view tools: viewfrom prints where you look from, r_viewfrom draws it
// ge:keywords viewfrom r_viewfrom view-from camera picture screenshot spot repro debug-view
// ge:skill shooter render
// ge:test tests/shooters_edge_view_from_test.cpp
#include "shooters_edge/client/view_from.hpp"

#include <cstdio>
#include <utility>

namespace shooters_edge::client {

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180;
constexpr double kUnitM = 0.025;  // a map unit, m (brush/map.hpp)
constexpr double kEyeUnits = 22;  // a standing player's eye over his origin, units

}  // namespace

void add_view_from(ge::console::Console& con, ViewFrom& v) {
  con.cvars().bind({.name = "r_viewfrom",
                    .help = "The world drawn from this place instead of the player's eye.",
                    .kind = ge::console::CvarKind::text,
                    .values = "\"\": the player's eye (the default); X Y Z HEADING PITCH: metres "
                              "(y up) and degrees, the place a picture is taken from",
                    .related = "viewpos"},
                   &v.asked);
  // A value that names no place draws nothing new: say so, rather than seem to do nothing.
  con.cvars().on_change("r_viewfrom", [&con](const ge::console::Cvar& c) {
    if (!c.value.empty() && !view_from_place(c.value, nullptr))
      con.print(
          "r_viewfrom needs a place to draw the world from: five numbers, X Y Z HEADING "
          "PITCH (type viewfrom to see where you look from now, as such a line). Set it "
          "empty to look through your own eyes again.");
  });
  con.add_command("viewfrom",
                  "viewfrom: Prints the place you look from as an r_viewfrom line, with the game "
                  "and the map after it.",
                  [&v](ge::console::Console& c, const ge::console::Args&) {
                    c.print(view_from_line(v.last, v.place));
                  });
  con.add_command("getpos",
                  "getpos: Prints where you stand and look, ready to paste back as setpos, the "
                  "picture lab's views and r_viewfrom, and copies the lines to the clipboard.",
                  [&v](ge::console::Console& c, const ge::console::Args&) {
                    std::string all;
                    for (const std::string& line : getpos_lines(v.last, v.place)) {
                      c.print(line);
                      all += line + "\n";
                    }
                    if (v.copy && v.copy(all)) c.print("getpos: copied to the clipboard.");
                  });
  con.set_command_related("getpos", "viewfrom setpos viewpos");
}

bool view_from_place(const std::string& text, ge::render::FrameView* view) {
  double x = 0, y = 0, z = 0, heading = 0, pitch = 0;
  if (text.empty() ||
      std::sscanf(text.c_str(), "%lf %lf %lf %lf %lf", &x, &y, &z, &heading, &pitch) != 5)
    return false;
  if (view != nullptr) {
    view->eye[0] = x, view->eye[1] = y, view->eye[2] = z;
    view->heading = heading * kDegree;
    view->pitch = pitch * kDegree;
  }
  return true;
}

void apply_view_from(ViewFrom& v, ge::render::FrameView& view, std::string place) {
  view_from_place(v.asked, &view);
  v.last = view;
  v.place = std::move(place);
}

std::string view_from_line(const ge::render::FrameView& view, const std::string& place) {
  char line[160];
  std::snprintf(line, sizeof line, "r_viewfrom \"%.2f %.2f %.2f %.1f %.1f\"", view.eye[0],
                view.eye[1], view.eye[2], view.heading / kDegree, view.pitch / kDegree);
  return std::string(line) + " // " + place;
}

std::vector<std::string> getpos_lines(const ge::render::FrameView& view, const std::string& place) {
  char set[96], views[128];
  std::snprintf(set, sizeof set, "setpos %.2f %.2f %.2f %.1f %.1f", view.eye[0], view.eye[1],
                view.eye[2], view.heading / kDegree, view.pitch / kDegree);
  // The map's units: x east, y north (the world's z), z up less the eye; yaw from east toward
  // north, pitch positive looking down.
  double yaw = 90 - view.heading / kDegree;
  while (yaw < 0) yaw += 360;
  while (yaw >= 360) yaw -= 360;
  std::snprintf(views, sizeof views, "--views=%.0f,%.0f,%.0f,%.0f,%.0f", view.eye[0] / kUnitM,
                view.eye[2] / kUnitM, view.eye[1] / kUnitM - kEyeUnits, yaw, -view.pitch / kDegree);
  return {std::string(set) + " // " + place, std::string(views), view_from_line(view, place)};
}

}  // namespace shooters_edge::client
