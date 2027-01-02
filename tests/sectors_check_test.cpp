// The check of a form (kits/sectors/check.hpp): a whole level has no faults; each broken number is
// told by its record, each odd room by its place.
//
// ge:summary Tests the form's check: broken numbers, open outlines, odd rooms, joined rooms
// ge:keywords test sectors check fault broken outline open joined-rooms self-referencing
// ge:skill sectors testing
#include "sectors/check.hpp"

#include <string_view>

#include "check.hpp"
#include "sectors/sample.hpp"

namespace sc = ge::sectors;
using sc::FaultKind;

namespace {

// Whether the form has just this fault, told with these words and a next step.
bool only(const sc::Form& form, FaultKind kind, std::string_view words) {
  const std::vector<sc::Fault> faults = sc::check_form(form);
  return faults.size() == 1 && faults[0].kind == kind &&
         faults[0].what.find(words) != std::string::npos &&
         faults[0].what.find("next: ") != std::string::npos;
}

}  // namespace

TEST(a_whole_level_has_no_faults) {
  CHECK(sc::check_form(sc::sample_form()).empty());
  CHECK(!sc::is_broken(sc::check_form(sc::Form{})));
}

TEST(a_broken_number_is_told_by_its_record) {
  const sc::Form whole = sc::sample_form();
  sc::Form f = whole;
  f.lines[2].to = 99;
  CHECK(only(f, FaultKind::broken, "line 2: names corner 99 of "));
  CHECK(sc::is_broken(sc::check_form(f)));
  f = whole;
  f.lines[0].front = -1;
  CHECK(only(f, FaultKind::broken, "line 0: names side -1 of "));
  f = whole;
  f.lines[0].flags |= sc::kTwoSided;
  CHECK(only(f, FaultKind::broken, "line 0: is flagged two-sided"));
  f = whole;
  f.sides[1].lower = 50;
  CHECK(only(f, FaultKind::broken, "side 1: names picture 50 of 6"));
  f = whole;
  f.rooms[3].ceiling.picture = -2;
  CHECK(only(f, FaultKind::broken, "room 3: names picture -2 of 6"));
  f = whole;
  f.sky = 6;
  CHECK(only(f, FaultKind::broken, "the sky is picture 6 of 6"));
}

TEST(joined_rooms_name_each_other) {
  sc::Form f = sc::sample_form();
  f.rooms[0].above = 3;
  CHECK(only(f, FaultKind::broken, "room 0: is joined to room 3, which is not joined back"));
  f.rooms[3].below = 0;
  CHECK(sc::check_form(f).empty());
  f.rooms[1].below = 1;
  CHECK(only(f, FaultKind::broken, "room 1: is joined to itself"));
  f.rooms[1].below = 4;
  CHECK(only(f, FaultKind::broken, "room 1: names room 4 of 4"));
}

TEST(odd_rooms_are_told_and_not_broken) {
  const sc::Form whole = sc::sample_form();
  sc::Form f = whole;
  f.lines.erase(f.lines.begin());  // the hall's west wall is gone
  CHECK(only(f, FaultKind::open_outline,
             "room 0: its outline is open at 2 places, the first at 0 0"));
  CHECK(!sc::is_broken(sc::check_form(f)));
  f = whole;
  f.rooms.emplace_back();
  CHECK(only(f, FaultKind::no_lines, "room 4: no line"));
  f = whole;
  f.rooms[2].ceiling.height = ge::core::fixed_of(-8, ge::core::Over::wrap);
  CHECK(
      only(f, FaultKind::ceiling_under_floor, "room 2: its ceiling at -8 is under its floor at 0"));
  f = whole;
  f.lines.push_back(f.lines[0]);
  f.lines.back().to = f.lines.back().from;
  CHECK(only(f, FaultKind::no_length, "both its ends are at 0 0"));
  f = whole;
  f.corners.push_back(f.corners[0]);  // one place held twice is still one place
  f.lines[0].from = int(f.corners.size()) - 1;
  CHECK(sc::check_form(f).empty());
}

TEST(a_room_on_both_sides_of_a_line) {
  sc::Form f = sc::sample_form();
  sc::Line inner = f.lines[3];  // two-sided, hall and lift
  inner.back = int(f.sides.size());
  f.sides.push_back(f.sides[size_t(inner.front)]);
  f.lines.push_back(inner);
  CHECK(only(f, FaultKind::same_room_twice, "room 0 is on both its sides"));
}
