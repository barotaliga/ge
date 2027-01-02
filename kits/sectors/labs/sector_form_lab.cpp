// LAB `sector-form`: the neutral form of rooms and walls, looked at from above and checked. A
// made-up level (sectors/sample.hpp) is drawn with its heights and lights; then it is played for a
// moment (the door opens, the lift goes down, the hall's light fails) and drawn again, with the
// rooms the news names in a colour of their own; and last it is damaged, and each fault the check
// finds is listed. A real level is checked by the lab of the kit that reads its file.
//
// ge:summary Lab: a made-up level from above, before and after a change, and its faults told
// ge:keywords lab sectors form check change news rooms from-above faults heights
// ge:skill sectors labs
// ge:test tests/sectors_check_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "sectors/change.hpp"
#include "sectors/check.hpp"
#include "sectors/sample.hpp"

namespace {

namespace core = ge::core;
namespace lab = ge::lab;
namespace sc = ge::sectors;
using lab::Picture;
using lab::Rgba;

constexpr Rgba kVoid{18, 20, 26};
constexpr Rgba kWall{240, 236, 224};
constexpr Rgba kOpening{120, 120, 130};
constexpr std::array<const char*, 4> kNames = {"hall", "lift", "door", "yard"};

// Whether a place is in a room: an odd number of its walls lie east of it. A line with the room on
// both sides counts for nothing.
bool in_room(const sc::Form& form, int room, double x, double y) {
  bool in = false;
  for (const int i : sc::room_lines(form, room)) {
    const sc::Line& l = form.lines[size_t(i)];
    if (l.front_room == l.back_room) continue;
    const sc::Corner &a = form.corners[size_t(l.from)], &b = form.corners[size_t(l.to)];
    const double ax = core::to_double(a.x), ay = core::to_double(a.y);
    const double bx = core::to_double(b.x), by = core::to_double(b.y);
    if ((ay > y) == (by > y)) continue;
    if (x < ax + (bx - ax) * (y - ay) / (by - ay)) in = !in;
  }
  return in;
}

// A room's colour: its light, green under the sky, and amber when the news names it.
Rgba room_colour(const sc::Form& form, int room, const std::set<int>& told) {
  const sc::Room& r = form.rooms[size_t(room)];
  const int k = 30 + std::clamp(r.light, 0, 255) / 2;
  const auto part = [&](int of) { return uint8_t(k * of / 100); };
  if (told.contains(room)) return {part(130), part(95), part(40)};
  if (sc::is_sky(form, r.ceiling)) return {part(60), part(110), part(70)};
  return {part(80), part(85), part(100)};
}

Picture from_above(const sc::Form& form, const std::set<int>& told, int longest) {
  constexpr int kEdge = 24;
  sc::Box all = form.lines[0].box;
  for (const sc::Line& l : form.lines) {
    all = {std::min(all.left, l.box.left), std::min(all.bottom, l.box.bottom),
           std::max(all.right, l.box.right), std::max(all.top, l.box.top)};
  }
  const double left = core::to_double(all.left) - kEdge, top = core::to_double(all.top) + kEdge;
  const double wide = core::to_double(all.right) + kEdge - left;
  const double high = top - core::to_double(all.bottom) + kEdge;
  const double scale = longest / std::max(wide, high);
  Picture p = lab::create_picture(int(wide * scale), int(high * scale), kVoid);
  for (int py = 0; py < p.height; py++) {
    for (int px = 0; px < p.width; px++) {
      for (int room = 0; room < int(form.rooms.size()); room++) {
        if (!in_room(form, room, left + (px + 0.5) / scale, top - (py + 0.5) / scale)) continue;
        lab::set_pixel(p, px, py, room_colour(form, room, told));
        break;
      }
    }
  }
  const auto at_x = [&](core::Fixed x) { return (core::to_double(x) - left) * scale; };
  const auto at_y = [&](core::Fixed y) { return (top - core::to_double(y)) * scale; };
  for (const sc::Line& l : form.lines) {
    const sc::Corner &a = form.corners[size_t(l.from)], &b = form.corners[size_t(l.to)];
    lab::draw_line(p, at_x(a.x), at_y(a.y), at_x(b.x), at_y(b.y),
                   l.back == sc::kNone ? kWall : kOpening);
  }
  return p;
}

lab::LabTable heights(const std::string& name, const sc::Form& form) {
  lab::LabTable table{name, {"room", "floor", "ceiling", "light", "walls"}, {}};
  for (size_t i = 0; i < form.rooms.size(); i++) {
    const sc::Room& r = form.rooms[i];
    table.rows.push_back({kNames[i], core::to_string(r.floor.height),
                          core::to_string(r.ceiling.height), std::to_string(r.light),
                          std::to_string(sc::room_lines(form, int(i)).size())});
  }
  return table;
}

core::Fixed units(int n) { return core::fixed_of(n, core::Over::wrap); }

// The level's first wall gone, a side in a room that is not there.
void show_faults(lab::Lab& l, const sc::Form& whole) {
  lab::LabTable table{"faults", {"damage", "told"}, {}};
  const auto add = [&](const char* damage, const sc::Form& form) {
    for (const sc::Fault& f : sc::check_form(form)) table.rows.push_back({damage, f.what});
  };
  sc::Form open = whole;
  open.lines.erase(open.lines.begin());
  add("a wall taken out", open);
  sc::Form lost = whole;
  lost.sides[0].room = 9;
  add("a side in room 9", lost);
  sc::Form crushed = whole;
  crushed.rooms[sc::kDoor].ceiling.height = units(-8);
  add("a ceiling pulled under its floor", crushed);
  l.metric("faults-told", double(table.rows.size()), "count");
  l.table(std::move(table));
}

void run(lab::Lab& l) {
  const int size = int(l.arg_num("size"));
  sc::Form form = sc::sample_form();
  l.metric("faults", double(sc::check_form(form).size()), "count");
  l.table(heights("before", form));
  l.shot({"before",
          "THE LEVEL AS IT WAS FILLED IN",
          "White: walls. Grey: openings. Brighter rooms have more light; green is under the sky.",
          "Every room is filled up to its walls, and the pillar is a hole.",
          {{"rooms", std::to_string(form.rooms.size())}}},
         from_above(form, {}, size));

  sc::Changes changes;
  uint64_t cursor = 0;
  sc::set_height(form, changes, sc::kDoor, sc::Plane::ceiling, units(188));
  sc::set_height(form, changes, sc::kLift, sc::Plane::floor, units(0));
  sc::set_light(form, changes, sc::kHall, 48);
  std::set<int> told;
  for (const sc::Change& c : sc::news_since(changes, &cursor).list) told.insert(c.of);
  l.metric("changes", double(changes.list.size()), "count");
  l.table(heights("after", form));
  l.shot({"after",
          "THE ROOMS THE NEWS NAMES",
          "The door has opened, the lift is down and the hall's light has failed: amber.",
          "The yard alone keeps its colour.",
          {{"changes", std::to_string(changes.list.size())}}},
         from_above(form, told, size));
  show_faults(l, sc::sample_form());
}

const lab::LabSpec kSpec{
    "sector-form",
    lab::LabKind::picture,
    "plugin:sectors",
    "kits/sectors (form, check, change)",
    "sectors",
    "Is a level of rooms and walls whole, does a change reach its readers, and is damage told?",
    {{"size", "960", "the pictures' longer side in pixels"}},
    "--size=320",
    run,
};
GE_LAB(kSpec);

}  // namespace
