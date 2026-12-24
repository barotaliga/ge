// engine/ragdoll's corpse: whatever kills it, a body comes down, lies on the floor and not in it,
// comes to rest and stays there, its joints closed and inside their ranges the whole way; a blow
// gives the body its push, nothing inside the body adds to it and its energy only ever falls; a
// knee never folds forward; a torn arm keeps its elbow and its wrist; a burst tears more the harder
// it is and tells of every tear once; nobody kneels, sits or slides on; a limb hanging by its skin
// stays; a hand that dies lets go of its rifle. A set of deaths is held bit for bit by
// tests/golden/ragdoll_corpse.txt.
//
// ge:summary Test: the corpse falls, rests, keeps its joints and momentum, tears and hangs; golden
// ge:keywords test ragdoll corpse fall rest energy wobble joint range momentum
// ge:keywords tear burst hang gear golden kneel sit slide squat
// ge:skill assets testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "detail_support.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/corpse.hpp"
#include "ragdoll_support.hpp"

namespace {

namespace gr = ge::ragdoll;
using ge::test::dead;
using ge::test::dummy;
using gr::Vec3;
namespace gd = ge::detail;

constexpr double kDt = 1.0 / 120;

gr::Blow blow_of(gr::Blow::Kind kind, const Vec3& at, const Vec3& push) {
  gr::Blow b;
  b.kind = kind;
  b.at = at;
  b.push = push;
  return b;
}

const std::vector<gr::Blow>& deaths() {
  static const std::vector<gr::Blow> all{
      blow_of(gr::Blow::round, {4, 41, 1}, {-70, 5, 0}),    // the chest, from ahead
      blow_of(gr::Blow::round, {3, 52, 0}, {-60, 5, 5}),    // the head
      blow_of(gr::Blow::shot, {-4, 40, -2}, {110, 10, 0}),  // the back
      blow_of(gr::Blow::round, {1, 14, 4}, {-40, 0, 5}),    // a knee
      blow_of(gr::Blow::blast, {40, 3, 10}, {-450, 160, 0}),
      blow_of(gr::Blow::fall, {0, 0, 0}, {0, 0, 0}),
  };
  return all;
}

// The lowest any ball of the body reaches.
double lowest(const gr::Corpse& c) {
  double low = 1e30;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    const gr::Solid& s = c.body->part[i];
    for (size_t b = 0; b < static_cast<size_t>(s.balls); ++b)
      low = std::min(low, c.part[i].at.p.y + gr::turn_vec(c.part[i].at.q, s.ball[b]).y - s.ball_r);
  }
  return low;
}

Vec3 push_of(const gr::Corpse& c) {
  Vec3 sum{0, 0, 0};
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i)
    sum = gd::mad(sum, c.part[i].v, c.body->part[i].mass);
  return sum;
}

// How far joint `i` is past its range, radians.
double past_range(const gr::Corpse& c, size_t i) {
  double most = 0;
  for (size_t k = 0; k < 3; ++k) {
    const gr::Joint& j = c.joint[i];
    most = std::max({most, c.body->part[i].lo[k] - j.spare_lo[k] - j.angle[k],
                     j.angle[k] - c.body->part[i].hi[k] - j.spare_hi[k]});
  }
  return most;
}

int count(const gr::Corpse& c, gr::Event::Kind kind) {
  int n = 0;
  for (int32_t i = 0; i < c.events_n; ++i) n += c.events[static_cast<size_t>(i)].kind == kind;
  return n;
}

}  // namespace

TEST(every_death_ends_on_the_floor_at_rest_with_its_joints_whole) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  for (size_t d = 0; d < deaths().size(); ++d) {
    const std::string which = "death " + std::to_string(d);
    gr::Corpse c = dead(dummy(), static_cast<int32_t>(4 * d), static_cast<uint32_t>(d + 1));
    gr::strike(c, deaths()[d]);
    // The worst of a step on the way down, where a rocket's blow or the floor may beat the joints
    // for that step, and how it lies in the end, where nothing may be amiss.
    double gap = 0, low = 0, past = 0;
    double rest_at = -1;
    for (int i = 0; i < 10 * 120; ++i) {
      gr::step_corpse(c, world, {}, kDt);
      gap = std::max(gap, ge::test::widest_gap(c));
      if (c.time > 0.5) low = std::min(low, lowest(c));
      for (size_t k = 1; k < static_cast<size_t>(c.parts); ++k)
        if (c.time > 0.5 && !c.joint[k].torn) past = std::max(past, past_range(c, k));
      rest_at = !gr::resting(c) ? -1 : rest_at < 0 ? c.time : rest_at;
    }
    CHECK_MSG(rest_at > 0, which + " is not at rest after 10 s");
    CHECK_MSG(c.part[1].at.p.y < 0.2 * c.height, which + " did not come down");
    CHECK_MSG(gap < 0.05 * c.height, which + ": a joint came " + std::to_string(gap) + " apart");
    CHECK_MSG(low > -0.04 * c.height, which + ": sank " + std::to_string(-low) + " into the floor");
    CHECK_MSG(past < 0.8, which + ": a joint went " + std::to_string(past) + " rad past its range");
    double bent = 0;
    for (size_t k = 1; k < static_cast<size_t>(c.parts); ++k)
      if (!c.joint[k].torn) bent = std::max(bent, past_range(c, k));
    CHECK_MSG(bent < 0.25,
              which + ": lies with a joint " + std::to_string(bent) + " rad past its range");
    {
      const double g = ge::test::widest_gap(c);
      CHECK_MSG(g < 0.005 * c.height,
                which + ": lies with a joint " + std::to_string(g) + " apart");
    }
    CHECK_MSG(lowest(c) > -0.01 * c.height, which + ": lies in the floor");
    // And it stays where it lies.
    const Vec3 lay = c.part[0].at.p;
    for (int i = 0; i < 120; ++i) gr::step_corpse(c, world, {}, kDt);
    CHECK_MSG(gd::length(gd::sub(c.part[0].at.p, lay)) == 0,
              which + " moved after it had come to rest");
  }
}

TEST(a_blow_is_the_bodys_push_and_nothing_inside_it_adds_to_that) {
  gr::CorpseSettings weightless;
  weightless.gravity = {0, 0, 0};
  const gr::World space;
  for (const gr::Blow& b : {deaths()[0], deaths()[2]}) {
    gr::Corpse c = dead(dummy(), 3);
    gr::strike(c, b);
    CHECK_MSG(gd::length(gd::sub(push_of(c), b.push)) < 1e-6 * gd::length(b.push),
              "a blow must give the whole body its push");
    const double before = gr::liveliness(c);
    for (int i = 0; i < 240; ++i) gr::step_corpse(c, space, weightless, kDt);
    CHECK_MSG(gd::length(gd::sub(push_of(c), b.push)) < 0.01 * gd::length(b.push),
              "joints and muscles push both their sides alike");
    CHECK_MSG(gr::liveliness(c) < 1.05 * before, "nothing in a dead body makes it faster");
  }
}

int32_t pose_of(size_t k) {
  return static_cast<int32_t>(k % static_cast<size_t>(dummy().frames()));
}

// Legs are not springs: once the blow is dealt nothing in a body makes energy, on its feet, on the
// way down, on the floor or torn apart. The one push from outside, on a dead man who squats in
// balance, is told by `squats` and may add no more than it takes to tip him.
TEST(a_dead_body_only_ever_loses_energy) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  const gr::CorpseSettings set;
  for (size_t d = 0; d < 2 * deaths().size(); ++d)
    for (uint32_t seed = 1; seed <= 3; ++seed) {
      const gr::Blow& blow = deaths()[d % deaths().size()];
      const bool torn = d >= deaths().size();
      gr::Corpse c = dead(dummy(), pose_of(4 * d + seed), seed);
      if (torn)
        gr::burst(c, blow.at, blow.push, 1.5);
      else
        gr::strike(c, blow);
      double was = gr::energy(c, set.gravity), most = 0, tipped = 0, at = 0;
      for (int i = 0; i < 5 * 120; ++i) {
        gr::step_corpse(c, world, set, kDt);
        const double now = gr::energy(c, set.gravity);
        if (c.squats)
          tipped += std::max(now - was, 0.0);
        else if (now - was > most)
          most = now - was, at = c.time;
        was = now;
      }
      const std::string which = "death " + std::to_string(d) + " seed " + std::to_string(seed);
      CHECK_MSG(most < 0.001, which + ": made " + std::to_string(most) +
                                  " of its weight x height in the step at " + std::to_string(at) +
                                  " s; no correction in small_step may add energy (speeds_after)");
      CHECK_MSG(tipped < 0.03, which + ": tipping it gave it " + std::to_string(tipped));
    }
}

// And what it has left goes at once into the floor: from half a second after he lies on his chest
// or back a limb may still sink or the body roll over, one way, but none swings to and fro. That is
// how far a joint turned in all beyond how far it ended from where it began.
TEST(a_body_that_is_down_does_not_wobble) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  const auto between = [](const gr::Quat& a, const gr::Quat& b) {
    return gd::length(gr::turn_of(ge::core::multiply(b, gr::inverse(a))));
  };
  const auto chest = static_cast<size_t>(dummy().part("chest"));
  for (size_t d = 0; d < deaths().size(); ++d) {
    if (deaths()[d].kind == gr::Blow::blast) continue;  // still tumbling
    for (uint32_t seed = 1; seed <= 3; ++seed) {
      gr::Corpse c = dead(dummy(), pose_of(4 * d + seed), seed);
      gr::strike(c, deaths()[d]);
      const auto n = static_cast<size_t>(c.parts);
      std::vector<gr::Quat> first(n), was(n);
      double lain_s = 0, turned = 0;
      for (int i = 0; i < 5 * 120; ++i) {
        gr::step_corpse(c, world, {}, kDt);
        lain_s = lain_s > 0 || c.touching[chest] ? lain_s + kDt : 0;
        for (size_t k = 1; k < n; ++k) {
          const auto up = static_cast<size_t>(c.body->part[k].parent);
          const gr::Quat now = ge::core::multiply(gr::inverse(c.part[up].at.q), c.part[k].at.q);
          if (lain_s <= 0.5)
            first[k] = now;
          else
            turned += between(was[k], now);
          was[k] = now;
        }
      }
      for (size_t k = 1; k < n; ++k) turned -= between(first[k], was[k]);
      const double each = turned / static_cast<double>(n - 1);
      CHECK_MSG(each < 0.1, "death " + std::to_string(d) + " seed " + std::to_string(seed) +
                                ": its joints swung " + std::to_string(each) +
                                " rad each after he lay");
    }
  }
}

// Whatever he was doing when it hit him, and by however little: he does not kneel first and fall
// later, does not end sitting, and does not slip on over the floor once he is down. A man on all
// fours, taken for a beast, does not either.
TEST(a_dead_body_neither_kneels_nor_sits_nor_slides_on) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  const auto chest = static_cast<size_t>(dummy().part("chest"));
  gr::Physique beast = dummy().hide.physique;
  beast.stands = false;
  const std::vector<gr::Blow> blows{deaths()[0], deaths()[2],
                                    blow_of(gr::Blow::round, {2, 30, 0}, {-7, 0, 1})};  // a nail
  int late = 0, all = 0;
  for (int32_t frame = 0; frame < dummy().frames(); ++frame)
    for (size_t b = 0; b < blows.size(); ++b)
      for (const bool stands : {true, false}) {
        gr::Corpse c = dead(dummy(), frame, static_cast<uint32_t>(all + 1));
        if (!stands) c.body = &beast;
        gr::strike(c, blows[b]);
        std::vector<double> high, fast;
        double slid = 0;
        for (int i = 0; i < 6 * 120; ++i) {
          const Vec3 was = c.part[0].at.p;
          gr::step_corpse(c, world, {}, kDt);
          const Vec3 way = gd::sub(c.part[0].at.p, was);
          if (c.nerves.landed >= 0 && c.time - c.nerves.landed > 0.5)
            slid += std::hypot(way.x, way.z);
          high.push_back(c.part[chest].at.p.y / c.height);
          fast.push_back(gd::length(c.part[chest].v) / c.height);
        }
        // The longest his chest hung still over where it ends.
        double knelt = 0, now = 0;
        for (size_t i = 24; i < high.size(); ++i) {
          now = fast[i] < 0.35 && high[i] > high.back() + 0.12 ? now + kDt : 0;
          knelt = std::max(knelt, now);
        }
        const std::string which = "frame " + std::to_string(frame) + " blow " + std::to_string(b) +
                                  (stands ? "" : " as a beast");
        const Vec3 back = gd::sub(c.part[chest].at.p, c.part[0].at.p);
        CHECK_MSG(slid < 1.5 * c.height, which + ": slid on for " + std::to_string(slid));
        if (stands) CHECK_MSG(back.y < 0.5 * gd::length(back), which + ": ends sitting (topples)");
        late += stands && knelt > 0.5;
        ++all;
      }
  CHECK_MSG(50 * late <= all, std::to_string(late) + " of " + std::to_string(all / 2) +
                                  " knelt for half a second before they fell (topples)");
}

// What hangs over an edge or lies some steps down says nothing of how the trunk lies. A body, whole
// or torn, that falls beside a ledge or on stairs rests as soon as one on a flat floor.
TEST(a_body_over_an_edge_or_on_stairs_lies_still) {
  const double h = dummy().hide.physique.height;
  gr::BoxWorld ledge, stairs;
  ledge.boxes = 1;
  ledge.box[0] = {{-400, 0, -400}, {0, 0.7 * h, 400}};
  stairs.boxes = 6;
  for (size_t s = 0; s < 6; ++s) {
    const auto k = static_cast<double>(s);
    stairs.box[s] = {{-400, k * 0.13 * h, -400}, {(2 - k) * 0.26 * h, (k + 1) * 0.13 * h, 400}};
  }
  const Vec3 on_ledge{0, 0.7 * h, 0}, on_stairs{0, 0.4 * h, 0};
  for (uint32_t t = 0; t < 32; ++t) {
    const bool torn = (t & 1) != 0, steps = (t & 2) != 0;
    const gr::BoxWorld& at = steps ? stairs : ledge;
    const Vec3 lift = steps ? on_stairs : on_ledge;
    const gr::World world = gr::world_of(at);
    std::vector<Vec3> pose = dummy().pose(pose_of(t));
    for (Vec3& v : pose) v = gd::add(v, lift);
    std::array<gr::Placed, gr::kMostParts> now;
    gr::place_parts(dummy().hide, pose, now);
    gr::Corpse c = gr::make_corpse(dummy().hide.physique, now, {}, 0, {0, 0, 0}, t + 1);
    const double way = 2.399 * t;
    const gr::Blow blow = blow_of(gr::Blow::shot, gd::add(lift, {0, 40, 0}),
                                  {90 * std::cos(way), 10, 90 * std::sin(way)});
    if (torn)
      gr::burst(c, blow.at, blow.push, 1.5);
    else
      gr::strike(c, blow);
    while (c.time < 4) gr::step_corpse(c, world, {}, kDt);
    CHECK_MSG(c.asleep[0], "body " + std::to_string(t) + (torn ? ", torn," : "") +
                               (steps ? " on stairs" : " over a ledge") +
                               " still moves after 4 s (what bears it in topples)");
  }
}

TEST(a_torn_arm_keeps_its_elbow_and_falls_by_itself) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  gr::Corpse c = dead(dummy());
  gr::strike(c, deaths()[0]);
  const auto arm = static_cast<size_t>(dummy().part("arm.l"));
  const auto hand = static_cast<size_t>(dummy().part("hand.l"));
  gr::tear(c, static_cast<int32_t>(arm));
  CHECK(c.island[hand] == static_cast<int32_t>(arm) && c.island[arm] != c.island[0]);
  int told = 0;
  for (int i = 0; i < 600; ++i) {
    gr::step_corpse(c, world, {}, kDt);
    told += count(c, gr::Event::tore);
  }
  CHECK_MSG(told == 1, "one tear is told once");
  CHECK_MSG(ge::test::widest_gap(c) < 0.02 * c.height, "the elbow and the wrist still hold");
  CHECK(c.part[arm].at.p.y < 0.1 * c.height);
}

TEST(a_harder_burst_tears_more_and_tells_of_each) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  int last = -1;
  for (const double force : {0.5, 1.6, 3.0, 8.0}) {
    int torn = 0, told = 0;
    for (uint32_t seed = 1; seed <= 6; ++seed) {
      gr::Corpse c = dead(dummy(), 0, seed);
      gr::burst(c, {8, 20, 2}, {-150, 160, 0}, force);
      for (int i = 0; i < 30; ++i) {
        gr::step_corpse(c, world, {}, kDt);
        told += count(c, gr::Event::tore) + count(c, gr::Event::let_go);
      }
      for (size_t k = 1; k < static_cast<size_t>(c.parts); ++k) torn += c.joint[k].torn;
      CHECK(ge::test::widest_gap(c) < 0.03 * c.height);
    }
    CHECK_MSG(told == torn, "every tear is told, once");
    CHECK_MSG(torn > last, "force " + std::to_string(force) + " tore " + std::to_string(torn) +
                               ", the one before " + std::to_string(last));
    last = torn;
  }
  CHECK_MSG(last > 6 * 9, "the hardest leaves little joined");
}

TEST(a_limb_held_by_its_skin_stays_on) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  gr::Corpse c = dead(dummy());
  gr::strike(c, deaths()[2]);
  const auto shin = static_cast<size_t>(dummy().part("shin.r"));
  gr::hang(c, static_cast<int32_t>(shin));
  for (int i = 0; i < 480; ++i) gr::step_corpse(c, world, {}, kDt);
  CHECK(c.joint[shin].hanging && !c.joint[shin].torn);
  CHECK(ge::test::widest_gap(c) < 0.02 * c.height);
}

TEST(a_dead_hand_lets_go_of_its_rifle) {
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  const auto rifle = static_cast<size_t>(dummy().part("rifle"));
  int dropped = 0;
  for (uint32_t seed = 1; seed <= 8; ++seed) {
    gr::Corpse c = dead(dummy(), 0, seed);
    gr::strike(c, deaths()[0]);
    for (int i = 0; i < 360; ++i) gr::step_corpse(c, world, {}, kDt);
    dropped += c.joint[rifle].torn;
  }
  CHECK_MSG(dropped >= 5, "of 8 only " + std::to_string(dropped) + " let go within 3 s");
}

TEST(a_set_of_deaths_is_held_bit_for_bit) {
  gr::BoxWorld steps;
  steps.boxes = 1;
  steps.box[0] = {{-30, 0, -20}, {-14, 12, 20}};
  const gr::World world = gr::world_of(steps);
  std::vector<std::vector<uint64_t>> got;
  for (size_t d = 0; d < deaths().size() + 1; ++d) {
    gr::Corpse c = dead(dummy(), static_cast<int32_t>(3 * d), static_cast<uint32_t>(11 + d));
    if (d < deaths().size())
      gr::strike(c, deaths()[d]);
    else
      gr::burst(c, {8, 20, 2}, {-150, 160, 0}, 2.5);
    std::vector<uint64_t> row;
    for (const double t : {0.25, 1.0, 3.0}) {
      while (c.time < t - 1e-9) gr::step_corpse(c, world, {}, kDt);
      ge::test::BitsHash h;
      for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
        h.add(c.part[i].at.p);
        h.add(c.part[i].at.q.x), h.add(c.part[i].at.q.y);
        h.add(c.part[i].at.q.z), h.add(c.part[i].at.q.w);
      }
      row.push_back(h.h);
    }
    got.push_back(row);
  }
  ge::test::check_golden(
      "tests/golden/ragdoll_corpse.txt", got,
      "per death: the parts' places at 0.25 s, 1 s and 3 s (ragdoll_corpse_test)",
      "rewrite with GE_GOLDEN_WRITE=1 and say why in the PR (skill: assets)");
}
