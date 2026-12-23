// Seeking lightning (engine/particles/seeking_bolt.hpp) in a room that is a box: foes given a bolt
// each, nearest first, and passed over when far, aside or hidden; walls found and held; what makes
// a bolt let go; the ground and spot probes; the line's bends, its dice, its forks and widths.
//
// ge:summary Tests: seeking bolts' foes, walls held and let go, probes, bends, forks, widths
// ge:keywords test particles lightning tesla seeking-bolt mark probe creep fork bend writhe knobs
// ge:skill render testing
#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "particles/seeking_bolt.hpp"

namespace pt = ge::particles;

namespace {

bool near(double got, double want, double within) { return std::abs(got - want) <= within; }

// A room 8 m each way from the middle, and a screen across it at x = `screen` (99: none).
struct Room {
  double half = 8;
  double screen = 99;
  pt::SeekHit operator()(const double from[3], const double to[3]) const {
    pt::SeekHit h;
    auto face = [&](int axis, double at, double normal) {
      const double d = to[axis] - from[axis];
      if (d * normal >= 0) return;
      const double t = (at - from[axis]) / d;
      if (t < 0 || t >= h.fraction) return;
      h.fraction = t;
      for (int k = 0; k < 3; ++k) h.normal[k] = k == axis ? normal : 0;
    };
    for (int k = 0; k < 3; ++k) {
      face(k, half, -1);
      face(k, -half, 1);
    }
    face(0, screen, -1);
    return h;
  }
};

pt::SeekSource gun(std::span<const pt::SeekFoe> foes = {}) {
  pt::SeekSource s;
  s.aim[0] = 1;
  s.aim[2] = 0;
  s.foes = foes;
  return s;
}

int count(const pt::Seeker& s, pt::MarkKind kind) {
  return static_cast<int>(std::count_if(s.marks.begin(), s.marks.end(),
                                        [&](const pt::BoltMark& m) { return m.kind == kind; }));
}

double off_line(const pt::BoltPoint& p) { return std::hypot(p.at[1], p.at[2]); }

}  // namespace

TEST(each_foe_in_sight_gets_one_bolt_the_nearest_first) {
  const pt::SeekFoe foes[] = {{7, {6, 0, 0}},     // the farther
                              {8, {3, 0, 1}},     // the nearer
                              {9, {-3, 0, 0}},    // behind
                              {10, {1, 0, 3}},    // too far aside
                              {11, {30, 0, 0}}};  // out of reach
  pt::Seeker s = pt::make_seeker(5);
  pt::SeekLaw law;
  pt::seek_bolts(law, gun(foes), Room{40}, 0, s);
  CHECK(s.marks[0].kind == pt::MarkKind::foe && s.marks[0].foe == 8 && s.marks[0].fresh);
  CHECK(s.marks[1].kind == pt::MarkKind::foe && s.marks[1].foe == 7);
  CHECK(count(s, pt::MarkKind::foe) == 2);
  CHECK(std::abs(s.marks[0].at[0] - 3) <= law.scatter);
  // More foes than bolts: the nearest have them.
  law.bolts = 1;
  pt::Seeker one = pt::make_seeker(5);
  pt::seek_bolts(law, gun(foes), Room{40}, 0, one);
  CHECK(one.marks[0].foe == 8 && one.marks[1].kind == pt::MarkKind::none);
  // All of them on whoever is there, when asked.
  law.bolts = 4;
  law.share_foes = 1;
  pt::Seeker all = pt::make_seeker(5);
  pt::seek_bolts(law, gun(foes), Room{40}, 0, all);
  CHECK(count(all, pt::MarkKind::foe) == 4 && all.marks[2].foe == 8);
}

TEST(a_foe_behind_a_screen_is_not_found_and_one_that_goes_is_let_go) {
  const pt::SeekFoe foe{3, {5, 0, 0}};
  pt::Seeker s = pt::make_seeker(1);
  const pt::SeekLaw law;
  pt::seek_bolts(law, gun({&foe, 1}), Room{8, 4}, 0, s);
  CHECK(count(s, pt::MarkKind::foe) == 0 && count(s, pt::MarkKind::wall) == 4);
  pt::seek_bolts(law, gun({&foe, 1}), Room{}, 0.1, s);  // the screen is gone; not looked yet
  CHECK(count(s, pt::MarkKind::foe) == 0);
  pt::seek_bolts(law, gun({&foe, 1}), Room{}, 0.25, s);
  CHECK(s.marks[0].kind == pt::MarkKind::foe);
  pt::seek_bolts(law, gun(), Room{}, 0.26, s);  // dead: let go that frame, a wall at once
  CHECK(count(s, pt::MarkKind::foe) == 0 && s.marks[0].kind == pt::MarkKind::wall);
}

TEST(a_wall_is_held_for_its_stay_and_let_go_off_the_aim_or_cut_off) {
  const pt::SeekLaw law;
  pt::Seeker s = pt::make_seeker(9);
  pt::seek_bolts(law, gun(), Room{}, 0, s);
  const pt::Seeker start = s;
  CHECK(count(s, pt::MarkKind::wall) == 4 && s.marks[0].fresh);
  for (const auto& m : start.marks) {
    if (m.kind == pt::MarkKind::none) continue;
    const double far = std::max({std::abs(m.at[0]), std::abs(m.at[1]), std::abs(m.at[2])});
    CHECK(near(far, 8, 1e-9));
    CHECK(m.until_s >= law.stay_least_s && m.until_s <= law.stay_most_s);
  }
  pt::seek_bolts(law, gun(), Room{}, 0.4, s);
  for (size_t i = 0; i < 4; ++i) {
    CHECK(!s.marks[i].fresh && s.marks[i].serial == 1);
    for (int k = 0; k < 3; ++k) CHECK(s.marks[i].at[k] == start.marks[i].at[k]);
  }
  pt::Seeker later = s;
  pt::seek_bolts(law, gun(), Room{}, 1.6, later);
  for (size_t i = 0; i < 4; ++i) CHECK(later.marks[i].serial == 2);
  pt::Seeker turned = s;
  pt::SeekSource away = gun();
  away.aim[0] = -1;
  pt::seek_bolts(law, away, Room{}, 0.41, turned);
  for (size_t i = 0; i < 4; ++i) CHECK(turned.marks[i].serial == 2 && turned.marks[i].at[0] < 0);
  pt::Seeker cut = s;
  pt::seek_bolts(law, gun(), Room{8, 2}, 0.61, cut);
  for (size_t i = 0; i < 4; ++i) CHECK(cut.marks[i].serial == 2 && cut.marks[i].at[0] <= 2 + 1e-9);
}

TEST(nothing_in_reach_leaves_a_gun_with_no_bolt) {
  pt::Seeker s = pt::make_seeker(2);
  pt::seek_bolts({}, gun(), Room{50}, 0, s);
  CHECK(count(s, pt::MarkKind::none) == pt::kMaxBolts);
}

TEST(a_creatures_bolts_find_the_ground_about_it) {
  pt::SeekLaw law;
  law.probe = pt::BoltProbe::below;
  law.probe_reach = 3;
  pt::SeekSource s = gun();
  s.bearer[1] = -7;  // its body 1 m over the floor
  pt::Seeker k = pt::make_seeker(4);
  pt::seek_bolts(law, s, Room{}, 0, k);
  CHECK(count(k, pt::MarkKind::wall) == 4);
  for (int i = 0; i < 4; ++i) {
    const auto& m = k.marks[static_cast<size_t>(i)];
    CHECK(near(m.at[1], -8, 1e-9));
    CHECK(m.normal[1] == 1 && std::abs(m.at[0]) <= 3 && std::abs(m.at[2]) <= 3);
  }
}

TEST(a_machines_bolts_go_round_its_spot_end_in_the_air_and_creep_along_a_wall) {
  pt::SeekLaw law;
  law.probe = pt::BoltProbe::around;
  law.probe_reach = 1;
  law.creep = 0.5f;
  pt::SeekSource s = gun();
  s.spot[0] = 4;
  pt::Seeker air = pt::make_seeker(4);
  pt::seek_bolts(law, s, Room{}, 0, air);
  CHECK(count(air, pt::MarkKind::air) == 4);
  for (int i = 0; i < 4; ++i) {
    const auto& at = air.marks[static_cast<size_t>(i)].at;
    CHECK(near(std::hypot(at[0] - 4, at[1], at[2]), 1, 1e-9));
  }
  s.spot[0] = 12;  // past the wall
  pt::Seeker wall = pt::make_seeker(4);
  pt::seek_bolts(law, s, Room{}, 0, wall);
  const pt::BoltMark first = wall.marks[0];
  CHECK(first.kind == pt::MarkKind::wall);
  CHECK(near(first.at[0], 8, 1e-9));
  pt::seek_bolts(law, s, Room{}, first.until_s * 0.999, wall);
  const pt::BoltMark& last = wall.marks[0];
  CHECK(near(last.at[0], 8, 1e-9));
  const double crept = std::hypot(last.at[1] - first.at[1], last.at[2] - first.at[2]);
  CHECK(crept > 0.2 && crept <= 0.5);
}

TEST(a_bolt_keeps_its_bends_on_one_mark_and_writhes_slowly) {
  const double from[3] = {0, 0, 0}, to[3] = {8, 0, 0}, eye[3] = {0, 0, 0};
  pt::BoltLook look;
  pt::BoltDrawn a, b, c, other;
  pt::draw_bolt(look, from, to, true, 77, 0, eye, a);
  pt::draw_bolt(look, from, to, true, 77, 0, eye, b);
  pt::draw_bolt(look, from, to, true, 77, 0.016, eye, c);
  pt::draw_bolt(look, from, to, true, 78, 0, eye, other);
  CHECK(a.strands.size() == 1 && a.points.size() == 12);
  CHECK(off_line(a.points.front()) == 0 && off_line(a.points.back()) == 0);
  CHECK(a.points.back().at[0] == 8);
  double moved = 0, differs = 0;
  for (size_t i = 0; i < a.points.size(); ++i) {
    CHECK(a.points[i].at[1] == b.points[i].at[1] && a.points[i].strength == 1);
    moved = std::max(moved, std::abs(a.points[i].at[1] - c.points[i].at[1]));
    differs = std::max(differs, std::abs(a.points[i].at[1] - other.points[i].at[1]));
    if (i == 0 || i == 11) continue;
    const double length = 8.0 / 11, kick = i >= 8 ? look.kick_end : look.kick;
    CHECK(off_line(a.points[i]) >= 0.86 * kick * length);
    CHECK(off_line(a.points[i]) <= 1.74 * kick * length);
  }
  CHECK(moved > 0 && moved < 0.02);
  CHECK(differs > 0.05);
  pt::BoltDrawn short_one;
  const double near[3] = {0.5, 0, 0};
  pt::draw_bolt(look, from, near, true, 77, 0, eye, short_one);
  CHECK(short_one.points.size() == 4);  // no length under 0.2 m
}

TEST(only_a_fading_bolt_forks_and_a_fork_starts_on_it) {
  const double from[3] = {0, 0, 0}, to[3] = {8, 0, 0}, eye[3] = {0, 0, 0};
  const pt::BoltLook look;
  int forks = 0;
  for (uint32_t dice = 0; dice < 40; ++dice) {
    pt::BoltDrawn d;
    pt::draw_bolt(look, from, to, false, dice, 0, eye, d);
    const pt::BoltStrand trunk = d.strands[0];
    CHECK(d.points.front().strength == 1 && d.points[trunk.count - 1].strength == 0);
    CHECK(d.points.front().width > d.points[trunk.count - 1].width);
    CHECK(d.strands.size() <= 3);
    for (size_t i = 1; i < d.strands.size(); ++i, ++forks) {
      const pt::BoltPoint& root = d.points[d.strands[i].first];
      bool on_it = false;
      for (uint32_t k = 0; k < trunk.count; ++k) on_it |= d.points[k].at[1] == root.at[1];
      CHECK(on_it && d.strands[i].fork && root.at[0] >= 8 * 0.4 - 1e-9);
      CHECK(root.strength > 0 &&
            d.points[d.strands[i].first + d.strands[i].count - 1].strength == 0);
    }
  }
  CHECK(forks > 30);
}

TEST(a_bolt_widens_with_the_eyes_distance_when_asked) {
  const double from[3] = {0, 0, 0}, to[3] = {8, 0, 0}, eye[3] = {0, 0, 0};
  pt::BoltLook look;
  look.width_far = 4;
  look.width_least = 0.2f;
  pt::BoltDrawn d;
  pt::draw_bolt(look, from, to, true, 1, 0, eye, d);
  CHECK(near(d.points.front().width, 0.2, 1e-6));  // half of 0.3, held at the least
  CHECK(near(d.points.back().width, 0.45, 1e-6));
}

TEST(a_seek_knob_is_set_by_name_and_held_in_its_ends) {
  pt::SeekLaw law;
  pt::BoltLook look;
  CHECK(pt::set_seek_knob(law, look, "reach", 20) && law.reach == 20);
  CHECK(pt::set_seek_knob(law, look, "forks", 99) && look.forks == 8);
  CHECK(!pt::set_seek_knob(law, look, "range", 1));
}
