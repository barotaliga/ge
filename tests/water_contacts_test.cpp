// engine/water/contacts.hpp: a thing is `entered` on its first frame alone and soaks while it
// stays, is `left` the frame after its last, goes in anew into another body or after a jump of the
// clock, and an event with no id is new every time and never leaves.
//
// ge:summary Tests for the things touching a liquid: entering, soaking, leaving, events, the bite
// ge:keywords test water contacts enter leave soaked event acid bite
// ge:skill water testing
#include "water/contacts.hpp"

#include "check.hpp"

using namespace ge::water;

TEST(a_thing_goes_in_soaks_and_leaves) {
  Contacts c;
  CHECK(note_contact(c, {.id = 7, .body = 0}, 1.0).entered);
  const Contact& second = note_contact(c, {.id = 7, .body = 0}, 1.1);
  CHECK(!second.entered);
  CHECK(second.soaked > 0.0999 && second.soaked < 0.1001);
  CHECK(contacts_at(c, 1.1).size() == 1);
  CHECK(c.left.empty());
  // A frame with no note of it: it left, once.
  CHECK(contacts_at(c, 1.2).empty());
  CHECK(c.left.size() == 1 && c.left[0].id == 7);
  CHECK(contacts_at(c, 1.3).empty() && c.left.empty());
  CHECK(note_contact(c, {.id = 7, .body = 0}, 1.4).entered);
}

TEST(the_same_id_twice_in_a_frame_is_one_contact) {
  Contacts c;
  note_contact(c, {.id = 3, .body = 0, .x = 1}, 2);
  note_contact(c, {.id = 3, .body = 0, .x = 2}, 2);
  CHECK(contacts_at(c, 2).size() == 1);
  CHECK(contacts_at(c, 2)[0].x == 2);
}

TEST(another_body_or_a_jumped_clock_is_going_in_again) {
  Contacts c;
  note_contact(c, {.id = 1, .body = 0}, 5);
  CHECK(note_contact(c, {.id = 1, .body = 2}, 5.1).entered);
  contacts_at(c, 5.1);
  CHECK(c.left.size() == 1 && c.left[0].body == 0);
  CHECK(note_contact(c, {.id = 1, .body = 2}, 9).entered);    // a gap
  CHECK(note_contact(c, {.id = 1, .body = 2}, 0.5).entered);  // a level begun again
  contacts_at(c, 0.5);
  CHECK(c.left.empty());
}

TEST(a_thing_already_lying_there_does_not_go_in_again) {
  Contacts c;
  const Contact& first = note_contact(c, {.id = 7, .body = 0, .soaked = 20}, 5);
  CHECK(!first.entered && first.soaked == 20);
  const Contact& next = note_contact(c, {.id = 7, .body = 0}, 5.5);
  CHECK(!next.entered && next.soaked == 20.5);
  // Known, but in another liquid: that is going in, whatever it says it soaked.
  const Contact& moved = note_contact(c, {.id = 7, .body = 1, .soaked = 20}, 6);
  CHECK(moved.entered && moved.soaked == 0);
  // An event has no past.
  CHECK(note_contact(c, {.soaked = 3}, 6).entered);
}

TEST(an_event_is_new_each_time_and_never_leaves) {
  Contacts c;
  CHECK(note_contact(c, {.push = 1}, 1).entered);
  CHECK(note_contact(c, {.push = 1}, 1).entered);
  CHECK(contacts_at(c, 1).size() == 2);
  CHECK(note_contact(c, {.push = 1}, 1.1).entered);
  contacts_at(c, 1.1);
  CHECK(c.left.empty());
}

TEST(an_acid_bites_flesh_hard_and_stone_hardly) {
  CHECK(acid_bite(Matter::flesh).stain > acid_bite(Matter::metal).stain);
  CHECK(acid_bite(Matter::metal).reaction > acid_bite(Matter::stone).reaction);
  CHECK(acid_bite(Matter::energy).stain == 0);
  CHECK(bite_after(0) == 1);
  CHECK(bite_after(1) < 1 && bite_after(1) > bite_after(3));
  CHECK(bite_after(60) > 0.99 * kBiteHeld && bite_after(60) < 1.01 * kBiteHeld);
}
