// Thrown fire as it looks (engine/particles/thrown_fire.hpp): which parts carry the pilot and the
// jet, held and let go; the jet's strength along it; a billow's film, size and place; neighbours
// joined and those behind one another left out; what happens at the eye; the light's hearts; knobs.
//
// ge:summary Tests: thrown fire's strips, billows, joining, crowding, the eye, hearts, knobs
// ge:keywords test particles flamethrower thrown-fire strip billow joining crowding hearts knobs
// ge:skill render testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "particles/thrown_fire.hpp"

namespace pt = ge::particles;

namespace {

bool near(double got, double want, double within) { return std::abs(got - want) <= within; }

// A steady stream along +x: a part every 10 ms, 20 m/s slowing, swelling to 3 m, 1 s of life.
std::vector<pt::FirePart> stream(int count, float newest_s = 0) {
  std::vector<pt::FirePart> v;
  for (int i = 0; i < count; ++i) {
    pt::FirePart p;
    p.age_s = newest_s + 0.01f * static_cast<float>(i);
    p.at[0] = 20 * p.age_s - 5 * p.age_s * p.age_s;
    p.way[0] = 1;
    p.way[2] = 0;
    p.size = 0.03f + 3 * p.age_s;
    p.burnt = p.age_s;
    v.push_back(p);
  }
  return v;
}

constexpr pt::FireEye kBeside{{8, 0, -30}, {0, 0, 1}};

const pt::FireStrip* strip_of(const pt::FireDrawn& d, pt::FireStripKind kind) {
  for (const pt::FireStrip& s : d.strips)
    if (s.kind == kind) return &s;
  return nullptr;
}

}  // namespace

TEST(a_held_stream_has_a_pilot_a_jet_and_billows_past_them) {
  const auto parts = stream(100);
  pt::FireLook look;
  pt::FireDrawn d;
  pt::draw_fire(look, parts, kBeside, -1, d);
  const pt::FireStrip* pilot = strip_of(d, pt::FireStripKind::pilot);
  const pt::FireStrip* jet = strip_of(d, pt::FireStripKind::jet);
  CHECK(pilot != nullptr && jet != nullptr && pilot->count >= 2 && jet->count > pilot->count);
  if (!pilot || !jet) return;
  const auto& first = d.points[jet->first];
  const auto& last = d.points[jet->first + jet->count - 1];
  CHECK(first.at[0] == 0 && first.strength == 0 && first.along == 0);
  CHECK(last.at[0] > 5.5 && last.at[0] < 6.0);  // the part 0.31 s old
  CHECK(near(last.along, last.at[0], 1e-4));
  float whole = 0;
  for (uint32_t i = 0; i < jet->count; ++i) {
    const auto& p = d.points[jet->first + i];
    whole = std::max(whole, p.strength);
    CHECK(p.width <= look.jet_most);
  }
  CHECK(whole == 1);
  CHECK(!d.billows.empty() && d.billows.size() < parts.size());
  for (const pt::FireBillow& b : d.billows) CHECK(b.at[0] >= 20 * 0.05 - 0.02);
}

TEST(let_go_the_strips_fade_and_the_billows_burn_on) {
  const auto parts = stream(60);
  pt::FireLook look;
  pt::FireDrawn held, fading, gone;
  pt::draw_fire(look, parts, kBeside, -1, held);
  pt::draw_fire(look, parts, kBeside, look.let_go_s / 2, fading);
  pt::draw_fire(look, parts, kBeside, look.let_go_s, gone);
  CHECK(fading.strips.size() == 2 && gone.strips.empty());
  CHECK(near(fading.points[1].strength, 0.5, 1e-5));  // the pilot's
  CHECK(!gone.billows.empty());
  look.let_go_s = 0;
  pt::clear_fire(fading);
  pt::draw_fire(look, parts, kBeside, 0, fading);
  CHECK(fading.strips.empty());
}

TEST(a_strip_is_timed_from_the_newest_part) {
  // Two parts leave the nozzle 50 ms apart: the jet still starts at the newest.
  const auto parts = stream(60, 0.04f);
  pt::FireDrawn d;
  pt::draw_fire({}, parts, kBeside, -1, d);
  const pt::FireStrip* jet = strip_of(d, pt::FireStripKind::jet);
  CHECK(jet != nullptr && d.points[jet->first].strength == 0);
  CHECK(jet != nullptr && d.points[jet->first + jet->count - 1].at[0] > 6.3);
}

TEST(a_billow_runs_through_its_film_and_keeps_its_least_size) {
  pt::FirePart p;
  p.at[2] = 20;
  p.age_s = 0.5f;
  p.burnt = 0.4f;
  p.size = 0.1f;
  pt::FireLook look;
  look.billow_ratio = 2;
  look.jet_s = 0;
  look.pilot_s = 0;
  const pt::FireEye eye;
  pt::FireDrawn d;
  pt::draw_fire(look, {&p, 1}, eye, -1, d);
  CHECK(d.billows.size() == 1);
  CHECK(near(d.billows[0].film, 0.4, 1e-6));  // to its life's end
  CHECK(near(d.billows[0].tall, 0.3, 1e-6));
  CHECK(near(d.billows[0].wide, 0.15, 1e-6));
  look.film_s = 1.05f;  // or to an age
  pt::clear_fire(d);
  pt::draw_fire(look, {&p, 1}, eye, -1, d);
  CHECK(near(d.billows[0].film, 0.45, 1e-5));
  p.resting = true;  // one at rest goes by its life
  pt::clear_fire(d);
  pt::draw_fire(look, {&p, 1}, eye, -1, d);
  CHECK(near(d.billows[0].film, 0.4, 1e-6));
}

TEST(alike_neighbours_join_and_unlike_ones_do_not) {
  std::vector<pt::FirePart> two(2);
  for (auto& p : two) {
    p.age_s = 0.8f;
    p.burnt = 0.8f;
    p.size = 2;
    p.at[2] = 20;
  }
  two[1].age_s = 0.81f;
  two[1].at[0] = 0.3;
  pt::FireLook look;
  look.crowd = 0;
  look.pilot_s = look.jet_s = 0;  // past both: only billows join
  auto joined = [&] {
    pt::FireDrawn d;
    pt::draw_fire(look, two, {}, -1, d);
    CHECK(d.billows.size() + d.joined.size() == 2);
    return d.joined.size() == 1 && d.joined[0] == 0 && d.billows[0].at[0] == 0.3;
  };
  CHECK(joined());
  const auto alike = two;
  two[1].at[0] = 0.6;  // past 0.84 of 2 m times 0.3
  CHECK(!joined());
  two = alike;
  two[1].age_s = 0.86f;
  CHECK(!joined());
  two = alike;
  two[1].size = 3.1f;
  CHECK(!joined());
  two = alike;
  two[1].way[0] = 0.3f;
  two[1].way[2] = 0.954f;
  CHECK(!joined());
}

TEST(seen_end_on_fewer_billows_are_drawn_than_from_the_side) {
  std::vector<pt::FirePart> parts(100);  // 1 m across, one every 5 cm
  for (size_t i = 0; i < parts.size(); ++i) {
    parts[i].at[0] = 0.05 * static_cast<double>(i);
    parts[i].size = 1;
    parts[i].age_s = 1 + 0.01f * static_cast<float>(i);
  }
  pt::FireLook look;
  look.join.reach = 0;
  look.jet_s = 0;
  pt::FireDrawn side, end_on;
  pt::draw_fire(look, parts, kBeside, -1, side);
  pt::draw_fire(look, parts, {{-1, 0.1, 0}, {1, 0, 0}}, -1, end_on);
  CHECK(end_on.crowded > side.crowded);
  CHECK(end_on.billows.size() < side.billows.size());
}

TEST(at_the_eye_a_billow_is_square_faded_and_counted) {
  std::vector<pt::FirePart> parts(9);
  for (size_t i = 0; i < parts.size(); ++i) {
    parts[i].age_s = 0.5f + static_cast<float>(i);
    parts[i].size = 2;
    parts[i].roll = 2.0f;
    parts[i].at[2] = 0.8;
    parts[i].at[0] = static_cast<double>(i);
  }
  parts[8].at[2] = -1;  // behind it
  pt::FireLook look;
  look.crowd = 0;
  look.billow_ratio = 2;
  look.cover_most = 3;
  pt::FireDrawn d;
  pt::draw_fire(look, parts, {}, -1, d);
  CHECK(d.billows.size() == 3);
  for (const pt::FireBillow& b : d.billows) {
    CHECK(b.wide == b.tall);
    CHECK(near(b.roll, 1.5707963, 1e-5));
    CHECK(near(b.strength, 0.5, 1e-5));  // 0.8 m of the 1.6 it fades in
  }
  // The next stream of the frame has no more room; a new frame has.
  pt::draw_fire(look, parts, {}, -1, d);
  CHECK(d.billows.size() == 3);
  pt::clear_fire(d);
  pt::draw_fire(look, parts, {}, -1, d);
  CHECK(d.billows.size() == 3);
}

TEST(hearts_lie_along_the_stream_and_cool_with_it) {
  const auto parts = stream(100);
  pt::FireHeart h[3];
  CHECK(pt::fire_hearts(parts, h) == 3);
  CHECK(h[0].at[0] < h[1].at[0] && h[1].at[0] < h[2].at[0]);
  CHECK(h[0].heat > h[1].heat && h[1].heat > h[2].heat);
  double sizes = 0;
  for (const auto& p : parts) sizes += p.size;
  CHECK(near(h[0].sizes + h[1].sizes + h[2].sizes, sizes, 1e-3));
  CHECK(pt::fire_hearts({}, h) == 0);
}

TEST(a_fire_knob_is_set_by_name_and_held_in_its_ends) {
  pt::FireLook look;
  CHECK(pt::set_fire_knob(look, "jet_s", 0.5f) && look.jet_s == 0.5f);
  CHECK(pt::set_fire_knob(look, "join_cosine", 7) && look.join.cosine == 1);
  CHECK(!pt::set_fire_knob(look, "jets", 1));
}
