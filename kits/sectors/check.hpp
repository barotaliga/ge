// A FORM CHECKED: what is wrong with a level's rooms and walls, and where. Two kinds of fault:
//
//   broken   a number points at nothing. Nobody may walk the form: `finish_form` would read past
//            the end of a list
//   odd      (the rest) safe to walk, and no closed plan: a room whose outline is open, a line with
//            the same room on both sides, a line of no length, a room with no lines, a ceiling
//            under its floor. Level makers do these on purpose, so they are told and never refused
//            here
//
// Each fault says which room, line or side, what is the matter and what to do.
//
// ge:summary Checks a form of rooms and walls: broken numbers, and odd rooms told by place
// ge:keywords check form fault broken odd outline open closed self-referencing room-links
// ge:keywords check_form is_broken
// ge:skill sectors
// ge:test tests/sectors_check_test.cpp
#pragma once

#include <span>
#include <string>
#include <vector>

#include "sectors/form.hpp"

namespace ge::sectors {

enum class FaultKind : uint8_t {
  broken,
  open_outline,
  same_room_twice,
  no_length,
  no_lines,
  ceiling_under_floor,
};

struct Fault {
  FaultKind kind = FaultKind::broken;
  std::string what;  // "room 5: ..."
};

// Every fault, in the order of the form's lists. While a number is broken only those are told.
// Needs nothing of `finish_form`.
std::vector<Fault> check_form(const Form& form);

// Whether the form may not be walked.
bool is_broken(std::span<const Fault> faults);

}  // namespace ge::sectors
