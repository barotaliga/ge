// A creature's own hands: swings laid as linked nodes (render/swipe.hpp), wind-ups that swell and
// let go (render/gather.hpp), tethers kept a moment after they let go (render/tether.hpp).
//
// ge:summary Tests of swings' nodes, wind-ups' power and tethers' staging
// ge:keywords test render swipe gather tether looks nodes linked power staging
// ge:skill render
#include "render/swipe.hpp"

#include <vector>

#include "check.hpp"
#include "render/gather.hpp"
#include "render/tether.hpp"

namespace r = ge::render;

TEST(a_swing_is_linked_node_to_node_and_breaks_after_a_pause) {
  r::Swipes s;
  s.events.ring.resize(16);
  const uint32_t a = r::begin_swipe(s, *r::swipe_look("swipe.blade"), 1);
  const uint32_t b = r::begin_swipe(s, *r::swipe_look("swipe.claws"), 2);
  r::SwipeNode n;
  for (int i = 0; i < 3; ++i) {
    n.t_s = 5 + 0.05 * i;
    n.tip[0] = i;
    r::lay_swipe(s, a, n);
    r::lay_swipe(s, b, n);
  }
  CHECK(s.events.added == 6);
  CHECK(s.events.ring[0].prev == r::kNoSwipeNode && s.events.ring[1].prev == r::kNoSwipeNode);
  CHECK(s.events.ring[2].prev == 0 && s.events.ring[5].prev == 3);
  CHECK(s.events.ring[4].along == 2);
  n.t_s = 6;
  r::lay_swipe(s, a, n);
  CHECK(s.events.ring[6].prev == r::kNoSwipeNode && s.events.ring[6].along == 0);
  // Too many begun since: a swing's place is another's now.
  for (uint32_t i = 0; i < r::kSwipeSwings; ++i) r::begin_swipe(s, *r::swipe_look("swipe.saw"), i);
  r::lay_swipe(s, a, n);
  CHECK(s.events.added == 7);
}

TEST(a_wind_up_swells_all_the_way_then_flashes_and_is_gone) {
  float last = 0;
  for (int i = 1; i <= 20; ++i) {
    const float p = r::gather_power(0.05f * static_cast<float>(i), 1);
    CHECK(p > last && p <= 1);
    last = p;
  }
  CHECK(r::gather_power(0, 1) == 0);
  CHECK(r::gather_power(1 + 0.2f * r::kGatherLetGo, 1) > 0.95f);
  CHECK(r::gather_power(1 + r::kGatherLetGo, 1) == 0);
  for (const r::GatherLook& l : r::gather_looks()) {
    CHECK(r::gather_look(l.id) == &l);
    CHECK(l.motes <= static_cast<float>(r::kGatherMotes) && l.drawn_s > 0);
  }
}

TEST(wind_ups_and_tethers_are_staged_from_the_eye_and_dropped_when_over) {
  r::FrameView view;
  view.eye[0] = 10;
  r::Gathers g;
  g.capacity = 4;
  std::vector<r::Gather> all(3);
  for (r::Gather& x : all) {
    x.look = r::gather_look("gather.storm");
    x.a[0] = 11;
    x.age_s = 0.3f;
  }
  all[1].age_s = 0.7f;  // let go and out
  all[2].look = nullptr;
  r::stage_gathers(g, all, view);
  CHECK(g.count == 1 && g.staged[0].a[0] == 1);

  r::Tethers t;
  t.capacity = 1;
  std::vector<r::Tether> held(3);
  for (r::Tether& x : held) x.look = r::tether_look("tether.tongue");
  held[0].gone_s = r::kTetherLetGo;
  held[1].from[0] = 12;
  r::stage_tethers(t, held, view);
  CHECK(t.count == 1 && t.dropped == 1 && t.staged[0].from[0] == 2);
  for (const r::TetherLook& l : r::tether_looks()) {
    CHECK(r::tether_look(l.id) == &l && r::goo_kind(l.goo) != nullptr);
    CHECK(l.radius_m > 0 && l.pulses_m > 0 && l.reach_s > 0);
  }
}
