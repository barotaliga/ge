// The check of a form's numbers and of its rooms' outlines (check.hpp).
//
// ge:summary Finds a form's broken numbers, open outlines and odd rooms
// ge:keywords check form fault outline balance corner place
// ge:skill sectors
// ge:test tests/sectors_check_test.cpp
#include "sectors/check.hpp"

#include <algorithm>
#include <utility>

namespace ge::sectors {

namespace {

using Faults = std::vector<Fault>;

std::string place(const Corner& c) { return core::to_string(c.x) + " " + core::to_string(c.y); }

// The numbers of one kind of record, each held to the list it points into.
class Numbers {
 public:
  Numbers(Faults& faults, const char* each) : faults_(faults), each_(each) {}
  void begin(size_t record) { record_ = record; }
  void inside(int value, size_t count, const char* what) {
    if (value >= 0 && size_t(value) < count) return;
    fail(std::string("names ") + what + " " + std::to_string(value) + " of " +
         std::to_string(count));
  }
  void inside_or_none(int value, size_t count, const char* what) {
    if (value != kNone) inside(value, count, what);
  }
  void fail(const std::string& what) {
    faults_.push_back({FaultKind::broken, std::string(each_) + " " + std::to_string(record_) +
                                              ": " + what +
                                              ". next: mend the reader that filled the form"});
  }

 private:
  Faults& faults_;
  const char* each_;
  size_t record_ = 0;
};

void check_lines(const Form& form, Faults& faults) {
  Numbers n(faults, "line");
  for (size_t i = 0; i < form.lines.size(); i++) {
    const Line& l = form.lines[i];
    n.begin(i);
    n.inside(l.from, form.corners.size(), "corner");
    n.inside(l.to, form.corners.size(), "corner");
    n.inside(l.front, form.sides.size(), "side");
    n.inside_or_none(l.back, form.sides.size(), "side");
    if (l.back == kNone && (l.flags & kTwoSided) != 0)
      n.fail("is flagged two-sided and has no back side");
  }
}

void check_sides(const Form& form, Faults& faults) {
  Numbers n(faults, "side");
  for (size_t i = 0; i < form.sides.size(); i++) {
    const Side& s = form.sides[i];
    n.begin(i);
    n.inside(s.room, form.rooms.size(), "room");
    for (const int picture : {s.upper, s.lower, s.middle})
      n.inside(picture, form.pictures.size(), "picture");
  }
}

void check_rooms(const Form& form, Faults& faults) {
  Numbers n(faults, "room");
  const size_t rooms = form.rooms.size();
  // A joined room names this one back.
  const auto joined = [&](int room, int other, int Room::*back) {
    n.inside_or_none(other, rooms, "room");
    if (other < 0 || size_t(other) >= rooms) return;
    if (other == room) {
      n.fail("is joined to itself");
    } else if (form.rooms[size_t(other)].*back != room) {
      n.fail("is joined to room " + std::to_string(other) + ", which is not joined back");
    }
  };
  for (size_t i = 0; i < rooms; i++) {
    const Room& r = form.rooms[i];
    n.begin(i);
    n.inside(r.floor.picture, form.pictures.size(), "picture");
    n.inside(r.ceiling.picture, form.pictures.size(), "picture");
    joined(int(i), r.below, &Room::above);
    joined(int(i), r.above, &Room::below);
  }
  if (form.sky < 0 || size_t(form.sky) >= form.pictures.size()) {
    faults.push_back({FaultKind::broken, "the sky is picture " + std::to_string(form.sky) + " of " +
                                             std::to_string(form.pictures.size()) +
                                             ". next: mend the reader that filled the form"});
  }
}

// One end of a wall of a room: +1 where the wall leaves it, -1 where it arrives.
struct End {
  Corner at;
  int way = 0;
};

bool before(const End& a, const End& b) {
  return std::pair(a.at.x.raw, a.at.y.raw) < std::pair(b.at.x.raw, b.at.y.raw);
}

// An outline is closed when as many walls leave each place as arrive there, the room always on
// their right hand. Corners are told by their place: a level may hold one twice.
void check_outline(const std::string& room, std::vector<End>& ends, Faults& faults) {
  std::stable_sort(ends.begin(), ends.end(), before);
  size_t open = 0;
  Corner first;
  for (size_t i = 0; i < ends.size();) {
    int balance = 0;
    size_t j = i;
    for (; j < ends.size() && !before(ends[i], ends[j]); j++) balance += ends[j].way;
    if (balance != 0 && open++ == 0) first = ends[i].at;
    i = j;
  }
  if (open == 0) return;
  faults.push_back({FaultKind::open_outline,
                    room + ": its outline is open at " + std::to_string(open) +
                        " places, the first at " + place(first) +
                        ". next: close it there, or leave it to whoever mends outlines"});
}

// The lines' own faults, and every room's wall ends.
std::vector<std::vector<End>> check_runs(const Form& form, Faults& faults) {
  std::vector<std::vector<End>> ends(form.rooms.size());
  const auto wall = [&](int room, const Corner& from, const Corner& to) {
    ends[size_t(room)].push_back({from, 1});
    ends[size_t(room)].push_back({to, -1});
  };
  for (size_t i = 0; i < form.lines.size(); i++) {
    const Line& l = form.lines[i];
    const std::string name = "line " + std::to_string(i);
    const Corner &a = form.corners[size_t(l.from)], &b = form.corners[size_t(l.to)];
    if (a.x == b.x && a.y == b.y) {
      faults.push_back({FaultKind::no_length, name + ": both its ends are at " + place(a) +
                                                  ". next: nothing, it draws nothing"});
    }
    const int front = form.sides[size_t(l.front)].room;
    wall(front, a, b);
    if (l.back == kNone) continue;
    const int back = form.sides[size_t(l.back)].room;
    wall(back, b, a);
    if (back == front) {
      faults.push_back({FaultKind::same_room_twice,
                        name + ": room " + std::to_string(front) +
                            " is on both its sides. next: nothing, if it only carries a picture"});
    }
  }
  return ends;
}

void check_shape(const Form& form, Faults& faults) {
  std::vector<std::vector<End>> ends = check_runs(form, faults);
  for (size_t i = 0; i < form.rooms.size(); i++) {
    const Room& r = form.rooms[i];
    const std::string name = "room " + std::to_string(i);
    if (ends[i].empty()) {
      faults.push_back({FaultKind::no_lines,
                        name + ": no line has it on a side. next: nothing, nobody can be in it"});
    }
    if (r.ceiling.height < r.floor.height) {
      faults.push_back({FaultKind::ceiling_under_floor,
                        name + ": its ceiling at " + core::to_string(r.ceiling.height) +
                            " is under its floor at " + core::to_string(r.floor.height) +
                            ". next: take it as shut"});
    }
    check_outline(name, ends[i], faults);
  }
}

}  // namespace

std::vector<Fault> check_form(const Form& form) {
  Faults faults;
  check_lines(form, faults);
  check_sides(form, faults);
  check_rooms(form, faults);
  if (faults.empty()) check_shape(form, faults);
  return faults;
}

bool is_broken(std::span<const Fault> faults) {
  return std::any_of(faults.begin(), faults.end(),
                     [](const Fault& f) { return f.kind == FaultKind::broken; });
}

}  // namespace ge::sectors
