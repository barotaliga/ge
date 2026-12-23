// The ring of events aged on the GPU (render/event_ring.hpp): the oldest written over when it is
// full, the over ones let go in order, the clock set back before a float grows coarse.
//
// ge:summary Tests of the event ring: overwriting, retiring in order, the epoch set back
// ge:keywords test render event ring epoch retire overwrite
// ge:skill render
#include "render/event_ring.hpp"

#include <cmath>

#include "check.hpp"

namespace r = ge::render;

namespace {
struct Rec {
  float born = 0;
  int id = 0;
};
bool done(const Rec&, float age) { return age >= 2; }
}  // namespace

TEST(a_full_ring_writes_over_its_oldest) {
  r::EventRing<Rec> e;
  e.ring.resize(4);
  for (int i = 0; i < 6; ++i) r::add_event(e, Rec{0, i}, 10 + 0.1 * i);
  CHECK(e.added == 6 && e.from == 2);
  CHECK(e.ring[0].id == 4 && e.ring[2].id == 2);
  CHECK(std::abs(e.ring[2].born - 0.2f) < 1e-6f);
}

TEST(events_are_let_go_when_they_are_over) {
  r::EventRing<Rec> e;
  e.ring.resize(8);
  for (int i = 0; i < 3; ++i) r::add_event(e, Rec{0, i}, i);
  CHECK(r::age_events(e, 2.5, done) == 2.5f);
  CHECK(e.from == 1 && r::events_live(e));
  r::age_events(e, 9, done);
  CHECK(!r::events_live(e));
}

TEST(the_clock_is_set_back_before_it_grows_coarse) {
  r::EventRing<Rec> e;
  e.ring.resize(8);
  r::add_event(e, Rec{0, 0}, 0);
  r::add_event(e, Rec{0, 1}, 1200);
  e.sent = 2;
  const float now = r::age_events(e, 1200.5, done);
  CHECK(now == 0);
  CHECK(e.from == 1 && r::events_live(e));
  CHECK(std::abs(now - e.ring[1].born - 0.5f) < 1e-3f);
  CHECK(e.sent == 0);  // all of it sent again with its new clock
}
