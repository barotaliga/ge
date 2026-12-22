// The things touching a liquid, kept frame to frame.
//
// ge:summary Contacts kept frame to frame: entered, soaked and left by id, and what an acid does
// ge:keywords contacts liquid enter leave soaked acid bite matter
// ge:skill water
// ge:test tests/water_contacts_test.cpp
#include "water/contacts.hpp"

#include <algorithm>
#include <utility>

#include "core/libm/libm.hpp"

namespace ge::water {

namespace {

// The contact of `list` with `id`, or null (0 is nobody's).
Contact* by_id(std::vector<Contact>& list, uint64_t id) {
  if (id == 0) return nullptr;
  const auto it =
      std::find_if(list.begin(), list.end(), [&](const Contact& c) { return c.id == id; });
  return it == list.end() ? nullptr : &*it;
}

void turn_to(Contacts& c, double t) {
  if (t == c.t) return;
  std::swap(c.last, c.now);
  c.now.clear();
  c.left.clear();
  if (t < c.t || t - c.t > kContactGap) c.last.clear();
  c.t = t;
}

}  // namespace

const Contact& note_contact(Contacts& contacts, Contact c, double t) {
  turn_to(contacts, t);
  const Contact* before = by_id(contacts.last, c.id);
  // Into another body of liquid is going in again.
  const bool stayed = before && before->body == c.body;
  c.t = t;
  // One first seen that the game says has lain here a while (`soaked` handed in) did not just go
  // in.
  const bool lay_here = !before && c.id != 0 && c.soaked > 0;
  c.entered = !stayed && !lay_here;
  if (stayed) c.soaked = before->soaked + (t - before->t);
  if (c.entered) c.soaked = 0;
  if (Contact* again = by_id(contacts.now, c.id)) return *again = c;
  contacts.now.push_back(c);
  return contacts.now.back();
}

std::span<const Contact> contacts_at(Contacts& contacts, double t) {
  turn_to(contacts, t);
  contacts.left.clear();
  for (const Contact& c : contacts.last) {
    if (c.id == 0) continue;
    const Contact* still = by_id(contacts.now, c.id);
    if (!still || still->body != c.body) contacts.left.push_back(c);
  }
  return contacts.now;
}

Bite acid_bite(Matter matter) {
  switch (matter) {
    case Matter::flesh:
      return {1, 1, 1, 1};
    case Matter::metal:
      return {0.55, 0.6, 0.12, 0.7};
    case Matter::stone:
      return {0.2, 0.3, 0, 0.2};
    case Matter::energy:
      return {1.6, 0.5, 0, 1.2};
  }
  return {};
}

double bite_after(double soaked) {
  return kBiteHeld + (1 - kBiteHeld) * core::libm::exp(-std::max(soaked, 0.0) / kBiteFall);
}

}  // namespace ge::water
