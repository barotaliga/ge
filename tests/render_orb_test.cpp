// The energy balls (render/orb.hpp): every look named once and sane; balls staged from the eye,
// one with no look or not yet born left out, those past the reserve dropped and counted.
//
// ge:summary Tests of the energy balls: the looks, staging from the eye, drops counted
// ge:keywords test render orb orbs looks staging dropped reserve
// ge:skill render
#include "render/orb.hpp"

#include <vector>

#include "check.hpp"

namespace r = ge::render;

TEST(every_orb_look_is_named_once_and_sane) {
  for (const r::OrbLook& l : r::orb_looks()) {
    CHECK(r::orb_look(l.id) == &l);
    CHECK(l.radius_m > 0 && l.radius_m < 1 && l.long_by >= 1 && l.grow_s > 0);
    CHECK(l.heart > 0 && l.heart < 1 && l.veins >= 0 && l.veins <= 1);
    CHECK(l.heart_keys > l.body_keys);  // white-hot within, coloured without
  }
  CHECK(r::orb_look("orb.none") == nullptr);
}

TEST(orbs_are_staged_from_the_eye_and_counted_past_the_reserve) {
  r::Orbs o;
  o.capacity = 2;
  o.staged.reserve(2);
  r::FrameView view;
  view.eye[0] = 100;
  view.eye[1] = 2;
  view.eye[2] = -50;
  std::vector<r::Orb> balls(5);
  for (r::Orb& b : balls) {
    b.look = r::orb_look("orb.plasma");
    b.at[0] = 101;
    b.at[1] = 2;
    b.at[2] = -48;
  }
  balls[0].look = nullptr;
  balls[1].age_s = -0.1f;
  r::stage_orbs(o, balls, view);
  CHECK(o.count == 2 && o.dropped == 1);
  CHECK(o.staged[0].at[0] == 1 && o.staged[0].at[1] == 0 && o.staged[0].at[2] == 2);
  r::stage_orbs(o, {}, view);
  CHECK(o.count == 0 && o.dropped == 0);
}
