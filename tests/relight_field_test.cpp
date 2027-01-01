// engine/relight: a room with one lamp and a wall across half of it. A point in the open reads the
// lamp's own irradiance, one behind the wall none of it, and across the shadow's edge the share the
// tiles store is the share of the lamp's disc rays find; every tile that names a lamp whole sees it
// whole. The field is the same to the byte whatever the worker count. With a lightmap to keep to,
// the light comes out at its brightness. A body in the open names the lamp and one behind the wall
// does not, and a body carried toward another light arrives there. Lamps the map names wrongly come
// out of its lightmap as they were. Round a gentle bend the narrow faces share what the mood gave
// them; a flat wall and a square corner keep theirs. A solve told to stop comes back at once with
// nothing.
//
// ge:summary Tests for the light field: open, behind a wall, the edge, the mood, learning, bodies
// ge:keywords test relight light-field build_field field_light shadow-edge penumbra mood light_body
// ge:keywords kin lampshade cutout fence stop
// ge:keywords cancel carry_body learn_lamps share_round_bends determinism workers
// ge:skill render testing
#include "relight/field.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <vector>

#include "bake/trace.hpp"
#include "check.hpp"
#include "core/libm/libm.hpp"
#include "relight/bend.hpp"
#include "relight/body.hpp"
#include "relight/lattice.hpp"
#include "relight/store.hpp"

namespace {

namespace b = ge::bake;
namespace rl = ge::relight;

bool near(double got, double want, double off) { return std::fabs(got - want) <= off; }

// A quad p, p+a, p+a+b, p+b, facing a x b.
void quad(b::Scene& s, const float p[3], const float a[3], const float c[3]) {
  const auto at = static_cast<uint32_t>(s.positions.size() / 3);
  const float shares[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  for (const auto& w : shares)
    for (int k = 0; k < 3; k++) s.positions.push_back(p[k] + a[k] * w[0] + c[k] * w[1]);
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
  s.tri_material.insert(s.tri_material.end(), 2, 0);
  s.tri_chart.insert(s.tri_chart.end(), 2, b::kNoChart);
}

// A floor 8 m square and its ceiling, and a wall 1.2 m high, one face each way, at x = 1: the
// lamp's shadow ends across the floor near x = 2.5.
b::Scene room() {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  const float lo[3] = {-4, 0, -4}, x[3] = {8, 0, 0}, z[3] = {0, 0, 8};
  quad(s, lo, z, x);
  const float top[3] = {-4, 4, -4};
  quad(s, top, x, z);
  const float foot[3] = {1, 0, -4}, up[3] = {0, 1.2f, 0};
  quad(s, foot, up, z);
  const float back[3] = {1.1f, 0, -4};
  quad(s, back, z, up);
  b::Light l;
  l.pos[0] = -1;
  l.pos[1] = 3;
  l.colour[0] = 8;
  l.colour[1] = 6;
  l.colour[2] = 4;
  l.radius = 0.15;
  l.core = 0.15;
  l.reach = 20;
  s.lights.push_back(l);
  return s;
}

// A floor bent like a U: a square 1.28 m a side at the origin, a strip along its foot and a long
// arm far from it, one sheet with open places between.
b::Scene bent_floor() {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  const float at[3] = {0, 0, 0}, x[3] = {1.28f, 0, 0}, z[3] = {0, 0, 1.28f};
  const float foot[3] = {0, 0, -1.28f}, wide[3] = {6.4f, 0, 0};
  const float far[3] = {5.12f, 0, 0}, deep[3] = {0, 0, 6.4f};
  quad(s, at, z, x);
  quad(s, foot, z, wide);
  quad(s, far, deep, x);
  return s;
}

rl::Spec lamps_alone() {
  rl::Spec spec;
  spec.mood = 0;
  return spec;
}

// The floor's triangle under (x, z).
uint32_t floor_under(const b::Bvh& tree, double x, double z) {
  b::Ray ray;
  ray.o[0] = static_cast<float>(x);
  ray.o[1] = 0.5f;
  ray.o[2] = static_cast<float>(z);
  ray.d[0] = ray.d[2] = 0;
  ray.d[1] = -1;
  ray.t_max = 2;
  return b::closest_hit(tree, ray).tri;
}

// The irradiance on the floor from the lamp alone: the field with it on, less the field with it
// off.
double lamp_part(const rl::Field& f, const b::Scene& s, const b::Bvh& tree, double x, double z) {
  const double p[3] = {x, 0, z};
  const float on = 1, off = 0;
  float a[3], c[3];
  const uint32_t tri = floor_under(tree, x, z);
  rl::field_light(f, s, tri, p, &on, a);
  rl::field_light(f, s, tri, p, &off, c);
  return double{a[0]} - double{c[0]};
}

// The share of the lamp's disc rays from the floor reach.
double share_by_rays(const b::Scene& s, const b::Bvh& tree, double x, double z) {
  const b::Light& l = s.lights[0];
  double to[3] = {l.pos[0] - x, l.pos[1], l.pos[2] - z};
  const double d = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
  for (double& t : to) t /= d;
  const double len = std::sqrt(to[1] * to[1] + to[0] * to[0]);
  const double u[3] = {to[1] / len, -to[0] / len, 0};
  const double v[3] = {to[1] * u[2] - to[2] * u[1], to[2] * u[0] - to[0] * u[2],
                       to[0] * u[1] - to[1] * u[0]};
  int seen = 0;
  constexpr int kAll = 400;
  for (int i = 0; i < kAll; i++) {
    const double r = l.radius * std::sqrt((i + 0.5) / kAll), a = i * 2.399963229728653;
    b::Ray ray;
    ray.o[0] = static_cast<float>(x);
    ray.o[1] = 0.001f;
    ray.o[2] = static_cast<float>(z);
    for (int k = 0; k < 3; k++)
      ray.d[k] = static_cast<float>(
          l.pos[k] + (u[k] * ge::core::libm::cos(a) + v[k] * ge::core::libm::sin(a)) * r -
          double{ray.o[k]});
    ray.t_min = 0;
    ray.t_max = 1;
    seen += b::closest_hit(tree, ray).hit() ? 0 : 1;
  }
  return seen / static_cast<double>(kAll);
}

}  // namespace

TEST(the_open_floor_reads_the_lamp_and_the_wall_hides_it) {
  const b::Scene s = room();
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  for (const double z : {-2.0, 0.0, 1.5}) {
    const double x = -2, dx = s.lights[0].pos[0] - x, dz = s.lights[0].pos[2] - z;
    const double d = std::sqrt(dx * dx + 9 + dz * dz);
    const double want = 8 * rl::lamp_fall(s.lights[0], d) * 3 / d;
    CHECK(near(lamp_part(f, s, tree, x, z), want, want * 0.01));
  }
  CHECK(near(lamp_part(f, s, tree, 2, 0), 0.0, 1e-6));
  // The shade is not black: the room's bounce reaches it.
  float e[3];
  const double p[3] = {2, 0, 0};
  rl::field_light(f, s, floor_under(tree, 2, 0), p, nullptr, e);
  CHECK(e[0] > 0.02f);
  CHECK(e[0] > e[2]);  // in the lamp's colour
}

TEST(the_edge_holds_the_share_of_the_lamp_seen) {
  const b::Scene s = room();
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  double worst = 0, sum = 0;
  int n = 0, partial = 0;
  for (int i = 0; i < 25; i++) {
    for (int j = 0; j < 20; j++) {
      const double x = 1.2 + i * 0.11, z = -3.5 + j * 0.37;
      const double dx = s.lights[0].pos[0] - x, dz = s.lights[0].pos[2] - z;
      const double d = std::sqrt(dx * dx + 9 + dz * dz);
      const double whole = 8 * rl::lamp_fall(s.lights[0], d) * 3 / d;
      const double want = share_by_rays(s, tree, x, z);
      const double got = lamp_part(f, s, tree, x, z) / whole;
      partial += want > 0.02 && want < 0.98 ? 1 : 0;
      worst = std::max(worst, std::fabs(got - want));
      sum += std::fabs(got - want);
      n++;
    }
  }
  CHECK(n > 400);
  CHECK(partial > 10);
  CHECK(sum / n < 0.02);
  CHECK(worst < 0.4);
}

// The wall a fence of bars 0.5 m wide and as far apart, 0.1 m from face to face: the floor behind
// it is lit in stripes, bright and dark, and all of it by half as much as with no wall. Only its
// picture is thin, so the fence throws bars and no board's shade.
TEST(a_fence_throws_the_shadow_of_its_bars) {
  b::Scene s = room();
  for (size_t v = 0; v < s.positions.size(); v += 3) {
    s.uvs.push_back(s.positions[v + 2]);
    s.uvs.push_back(s.positions[v + 1]);
  }
  s.holes.push_back({2, 1, {1, 0}, 0.5f});
  s.tri_holes.assign(s.triangles(), b::kNoHoles);
  for (size_t t = 4; t < 8; t++) s.tri_holes[t] = 0;
  s.lights[0].radius = 0.02;
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  double sum = 0, off = 0;
  int n = 0, dark = 0, bright = 0;
  for (int step = -40; step < 40; ++step) {
    const double z = 0.05 * step;
    const double x = 1.6, dx = s.lights[0].pos[0] - x, dz = s.lights[0].pos[2] - z;
    const double d = std::sqrt(dx * dx + 9 + dz * dz);
    const double whole = 8 * rl::lamp_fall(s.lights[0], d) * 3 / d;
    const double got = lamp_part(f, s, tree, x, z) / whole;
    off += std::fabs(got - share_by_rays(s, tree, x, z));
    dark += got < 0.05 ? 1 : 0;
    bright += got > 0.95 ? 1 : 0;
    sum += got;
    n++;
  }
  CHECK(dark > n / 5);
  CHECK(bright > n / 5);
  CHECK(near(sum / n, 0.45, 0.1));
  CHECK(off / n < 0.08);
}

TEST(the_same_field_whatever_the_workers) {
  const b::Scene s = room();
  rl::Spec one = lamps_alone(), four = lamps_alone();
  one.workers = 1;
  four.workers = 4;
  const rl::Field a = rl::build_field(s, one), c = rl::build_field(s, four);
  CHECK(a.tiles.size() == c.tiles.size());
  CHECK(a.pages == c.pages);
  CHECK(a.rest == c.rest);
  CHECK(a.lean == c.lean);
  CHECK(a.links.size() == c.links.size());
  bool same = true;
  for (size_t i = 0; i < a.links.size() && i < c.links.size(); i++)
    same = same && a.links[i].tile == c.links[i].tile && a.links[i].weight == c.links[i].weight;
  CHECK(same);
}

// A flag nobody sets changes no bit; one set at any moment leaves the whole field or none, never a
// part; and one set in the middle of a solve of minutes ends it at once.
TEST(a_solve_told_to_stop_leaves_an_empty_field) {
  using Clock = std::chrono::steady_clock;
  const b::Scene s = room();
  std::atomic<bool> stop{false};
  rl::Spec spec;
  spec.learn = 0.03;
  spec.mood = 1;
  const rl::MoodSample mood = [](uint32_t, const double[3], float rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 0.5f;
    return true;
  };
  const Clock::time_point begun = Clock::now();
  const std::vector<uint8_t> whole = rl::write_field(rl::build_field(s, spec, mood));
  const Clock::duration takes = Clock::now() - begun;
  const std::vector<uint8_t> none = rl::write_field(rl::Field{});
  spec.stop = &stop;
  CHECK(rl::write_field(rl::build_field(s, spec, mood)) == whole);

  // The field, and how long after the flag it came.
  Clock::duration after{};
  const auto told_after = [&](Clock::duration wait) {
    stop = false;
    Clock::time_point told;
    std::thread later([&] {
      std::this_thread::sleep_for(wait);
      told = Clock::now();
      stop = true;
    });
    rl::Field f = rl::build_field(s, spec, mood);
    const Clock::time_point back = Clock::now();
    later.join();
    after = back - told;
    return f;
  };
  constexpr int kMoments = 12;
  for (int i = 0; i < kMoments; i++) {
    const std::vector<uint8_t> got = rl::write_field(told_after(takes * i / kMoments));
    CHECK(got == whole || got == none);
  }
  CHECK(rl::write_field(rl::build_field(s, spec, mood)) == none);  // still set

  spec.gather = 1000000;  // rays a corner: minutes of them
  CHECK(told_after(takes + std::chrono::milliseconds(100)).tiles.empty());
  CHECK(after < std::chrono::seconds(5));
}

TEST(a_map_with_a_mood_keeps_its_brightness) {
  const b::Scene s = room();
  const b::Bvh tree = b::build_bvh(s);
  rl::Spec spec;
  spec.mood = 1;
  const rl::Field f = rl::build_field(s, spec, [](uint32_t, const double[3], float rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 0.5f;
    return true;
  });
  double sum = 0;
  int n = 0;
  for (int i = 0; i < 6; i++) {
    for (int j = 0; j < 13; j++) {
      const double x = -3 + i * 0.5, z = -3 + j * 0.5;
      const double p[3] = {x, 0, z};
      float e[3];
      rl::field_light(f, s, floor_under(tree, x, z), p, nullptr, e);
      sum += 0.3 * double{e[0]} + 0.59 * double{e[1]} + 0.11 * double{e[2]};
      n++;
    }
  }
  CHECK(near(sum / n, 0.5, 0.08));
}

// A lamp 2.99 m over the one place its lightmap has bright, dark all round: a reach of 3 m explains
// that best, and at the very end of its light only a lamp many thousand times too strong does.
// Nothing measured sees it so, and it gives what the map said.
TEST(a_lamp_learnt_at_the_end_of_its_reach_is_not_a_glare) {
  b::Scene s = room();
  b::Light& lamp = s.lights[0];
  lamp.pos[0] = -0.96;
  lamp.pos[1] = 2.99;
  lamp.pos[2] = 0.96;
  lamp.reach = 4;
  for (double& c : lamp.colour) c = 2;
  rl::Spec spec = lamps_alone();
  spec.learn = 0.03;
  const rl::Field f = rl::build_field(s, spec, [](uint32_t, const double p[3], float rgb[3]) {
    if (p[1] > 0.01) return false;
    const double x = p[0] + 0.96, z = p[2] - 0.96;
    rgb[0] = rgb[1] = rgb[2] = x * x + z * z < 1 ? 0.5f : 0.0f;
    return true;
  });
  const b::Light got = rl::field_lamp(f, s.lights, 0);
  for (const double c : got.colour) CHECK(near(c, 2, 0.001));
  CHECK(near(got.reach, 4, 0.001));
}

// The lightmap covers only the floor's far end, and the lamp is as strong as that light there
// needs: the ceiling a hand over it, which no lightmap covers, would be 54 times as bright as the
// floor ever is. The tiles learnt from are 1.9 m wide and held at their middles: 8 times there.
TEST(a_face_without_a_lightmap_is_not_burnt_out) {
  b::Scene s = room();
  s.lights[0].pos[1] = 3.75;
  rl::Spec spec = lamps_alone();
  spec.learn = 0.03;
  double most = 0;
  spec.workers = 1;
  const rl::Field f = rl::build_field(s, spec, [&](uint32_t, const double p[3], float rgb[3]) {
    if (p[1] > 0.01 || p[2] < 3) return false;
    const double x = p[0] + 1, d2 = x * x + 3.75 * 3.75 + p[2] * p[2];
    const double e = 20 * 3.75 / (d2 * std::sqrt(d2));  // a bulb of 20 there
    most = std::max(most, e);
    rgb[0] = rgb[1] = rgb[2] = static_cast<float>(e);
    return true;
  });
  const b::Light lamp = rl::field_lamp(f, s.lights, 0);
  const double over = lamp.colour[1] * rl::lamp_fall(lamp, 0.25);
  CHECK(over > most);
  CHECK(over < 25 * most);
}

// Two lamps of other colours than the map says, seen through the lightmap they made: worked back
// out of it, each has its own again and the light on the floor is what it was.
TEST(lamps_learn_what_they_are_from_the_lightmap) {
  b::Scene truth = room();
  truth.lights.push_back(truth.lights[0]);
  truth.lights[1].pos[0] = 3;
  const double colours[2][3] = {{8, 6, 4}, {1, 3, 9}};
  for (size_t l = 0; l < 2; l++)
    for (size_t k = 0; k < 3; k++) truth.lights[l].colour[k] = colours[l][k];
  const b::Bvh tree = b::build_bvh(truth);
  const rl::Field was = rl::build_field(truth, lamps_alone());

  b::Scene said = truth;
  for (b::Light& l : said.lights)
    for (double& c : l.colour) c = 2;
  rl::Spec spec = lamps_alone();
  spec.learn = 0.03;
  const rl::Field f =
      rl::build_field(said, spec, [&](uint32_t tri, const double at[3], float rgb[3]) {
        rl::field_light(was, truth, tri, at, nullptr, rgb);
        return true;
      });

  CHECK(f.learnt.lamps.size() == 2);
  for (size_t l = 0; l < 2; l++) {
    const b::Light lamp = rl::field_lamp(f, said.lights, l);
    for (size_t k = 0; k < 3; k++) CHECK(near(lamp.colour[k], colours[l][k], 1.0));
  }
  double off = 0;
  int n = 0;
  for (int i = 0; i < 14; i++) {
    for (int j = 0; j < 13; j++) {
      const double x = -3 + i * 0.5, z = -3 + j * 0.5;
      const double p[3] = {x, 0, z};
      float got[3], want[3];
      rl::field_light(f, said, floor_under(tree, x, z), p, nullptr, got);
      rl::field_light(was, truth, floor_under(tree, x, z), p, nullptr, want);
      off += std::fabs(got[1] - want[1]) / (want[1] + 0.02);
      n++;
    }
  }
  CHECK(off / n < 0.15);
}

// A lampshade the map names a lamp a face of, six in a ring 0.3 m wide, beside one other lamp: the
// lightmap cannot tell them apart, so they are learnt as one, each with its said share of one
// colour, and none is a glare. A lamp of another hue among them is not theirs.
TEST(the_faces_of_a_lampshade_are_learnt_as_one_lamp) {
  b::Scene truth = room();
  const b::Light one = truth.lights[0];
  truth.lights.clear();
  for (int i = 0; i < 6; i++) {
    b::Light l = one;
    const double a = i * 1.0471975511965976;
    l.pos[0] += 0.15 * ge::core::libm::cos(a);
    l.pos[2] += 0.15 * ge::core::libm::sin(a);
    for (double& c : l.colour) c /= 6;
    truth.lights.push_back(l);
  }
  truth.lights.push_back(one);
  truth.lights[6].pos[0] = 3;
  const rl::Field was = rl::build_field(truth, lamps_alone());

  b::Scene said = truth;
  for (size_t l = 0; l < said.lights.size(); l++)
    for (double& c : said.lights[l].colour) c = l == 2 ? 0.2 : 0.4;
  const rl::Kin kin = rl::find_kin(said.lights);
  CHECK(kin.count == 2);
  CHECK(kin.of[0] == kin.of[5] && kin.of[0] != kin.of[6]);
  rl::Spec spec = lamps_alone();
  spec.learn = 0.03;
  const rl::Field f =
      rl::build_field(said, spec, [&](uint32_t tri, const double at[3], float rgb[3]) {
        rl::field_light(was, truth, tri, at, nullptr, rgb);
        return true;
      });
  double sum[3] = {0, 0, 0};
  const b::Light first = rl::field_lamp(f, said.lights, 0);
  for (size_t l = 0; l < 6; l++) {
    const b::Light lamp = rl::field_lamp(f, said.lights, l);
    for (size_t k = 0; k < 3; k++) {
      sum[k] += lamp.colour[k];
      CHECK(near(lamp.colour[k], first.colour[k] * (l == 2 ? 0.5 : 1), 0.01));
    }
  }
  for (size_t k = 0; k < 3; k++) CHECK(near(sum[k], one.colour[k], 1.0));

  said.lights[3].colour[2] = 4;
  CHECK(rl::find_kin(said.lights).of[3] != kin.of[0]);
}

// A wall of narrow faces, each `turn` radians on from the one before, 0.3 m wide with a corner at
// each end of three rows. Face f's corners are nodes 6f to 6f+5, the far end's the odd ones.
std::vector<rl::Node> bent_wall(int faces, double turn) {
  std::vector<rl::Node> out;
  double x = 0, z = 0;
  for (int f = 0; f < faces; f++) {
    const double c = ge::core::libm::cos(turn * f), s = ge::core::libm::sin(turn * f);
    for (int row = 0; row < 3; row++)
      for (const double along : {0.0, 0.3}) {
        rl::Node n{};
        n.p[0] = static_cast<float>(x + c * along);
        n.p[1] = static_cast<float>(row) * 0.64f;
        n.p[2] = static_cast<float>(z + s * along);
        n.n[0] = static_cast<float>(-s);
        n.n[2] = static_cast<float>(c);
        out.push_back(n);
      }
    x += c * 0.3;
    z += s * 0.3;
  }
  return out;
}

TEST(a_gentle_bend_shares_its_mood_and_a_corner_does_not) {
  // Every other face was given twice its neighbour's light. The jump at the edge between faces f
  // and f+1, at the middle row:
  const auto jump = [](double turn, size_t workers) {
    const std::vector<rl::Node> wall = bent_wall(8, turn);
    std::vector<float> gain(wall.size());
    std::vector<std::array<float, 3>> left(wall.size());
    for (size_t i = 0; i < wall.size(); i++) {
      gain[i] = i / 6 % 2 ? 1.0f : 2.0f;
      left[i] = {gain[i], 0, gain[i]};
    }
    rl::share_round_bends(wall, 1.0, workers, nullptr, gain, left);
    double most = 0;
    for (size_t f = 0; f + 1 < 8; f++) {
      most = std::max(most, std::fabs(double{gain[f * 6 + 3]} - gain[f * 6 + 8]));
      CHECK(near(left[f * 6 + 3][0], gain[f * 6 + 3], 1e-5));
    }
    return most;
  };
  CHECK(jump(0.2, 1) < 0.1);  // round a pipe: one light
  CHECK_BITS(jump(0.2, 1), jump(0.2, 4));
  CHECK_BITS(jump(0, 1), 1.0);          // a flat wall keeps what each part was given
  CHECK_BITS(jump(1.5707963, 1), 1.0);  // so does a square corner
}

TEST(a_body_is_lit_by_the_lamps_it_sees) {
  const b::Scene s = room();
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  const double open[3] = {-2, 0.9, 0}, hidden[3] = {1.8, 0.25, 0};
  const rl::BodyLight a = rl::light_body(f, s, tree, open, 0.9, {}, {});
  CHECK(a.lamp[0] == 0);
  CHECK(a.seen[0][0] == 1 && a.seen[0][1] == 1 && a.seen[0][2] == 1);
  CHECK(a.lamp[1] == rl::kNoLamp);
  const rl::BodyLight c = rl::light_body(f, s, tree, hidden, 0.25, {}, {});
  CHECK(c.lamp[0] == rl::kNoLamp);
  CHECK(c.cube[2][0] > 0);  // the ceiling's bounce, from above
  // Carried from one to the other: the lamp fades, and is let go.
  rl::BodyLight shown = a;
  rl::carry_body(shown, c, 0.5f);
  CHECK(shown.lamp[0] == 0);
  CHECK(near(shown.seen[0][1], 0.5, 1e-6));
  for (int i = 0; i < 20; i++) rl::carry_body(shown, c, 0.5f);
  CHECK(shown.lamp[0] == rl::kNoLamp);
  CHECK(near(shown.cube[2][0], c.cube[2][0], 1e-4));
}

// The flash at a player's own gun gives him far more than a blast across the room does; on the
// floor behind him the blast is no little thing, so he keeps it and throws its shadow.
TEST(a_flash_at_hand_does_not_put_out_a_blast) {
  const b::Scene s = room();
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  const double at[3] = {-2, 0.9, 0};
  std::vector<b::Light> guests(2);
  for (b::Light& l : guests)
    for (double& c : l.colour) c = 12;
  guests[0].pos[0] = -1.35, guests[0].pos[1] = 0.9;
  guests[1].pos[0] = -2, guests[1].pos[1] = 0.9, guests[1].pos[2] = -2.9;
  for (double& c : guests[1].colour) c *= 1.2;
  const auto still = static_cast<uint16_t>(s.lights.size());
  const rl::BodyLight l = rl::light_body(f, s, tree, at, 0.9, {}, guests);
  const auto names = [&](uint16_t who) {
    return std::find(std::begin(l.lamp), std::end(l.lamp), who) != std::end(l.lamp);
  };
  CHECK(names(still));
  CHECK(names(static_cast<uint16_t>(still + 1)));
}

// Among more bright lamps than a figure has places for, the rocket that goes by is named.
TEST(a_rocket_going_by_has_a_place_among_the_torches) {
  b::Scene s = room();
  s.lights.clear();
  for (const double x : {-0.5, -3.5, -0.5, -3.5, -0.5, -3.5}) {
    b::Light torch;
    torch.pos[0] = x;
    torch.pos[1] = 1.5;
    torch.pos[2] = -0.8 + 0.4 * static_cast<double>(s.lights.size() - s.lights.size() % 2);
    for (double& c : torch.colour) c = 12;
    s.lights.push_back(torch);
  }
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  const double at[3] = {-2, 0.9, 0};
  b::Light rocket;
  rocket.pos[0] = -2, rocket.pos[1] = 1.2, rocket.pos[2] = -2.5;
  for (double& c : rocket.colour) c = 8;
  const rl::BodyLight l = rl::light_body(f, s, tree, at, 0.9, {}, std::vector<b::Light>{rocket});
  CHECK(std::find(std::begin(l.lamp), std::end(l.lamp), 6) != std::end(l.lamp));
  CHECK(std::find(std::begin(l.lamp), std::end(l.lamp), rl::kNoLamp) == std::end(l.lamp));
}

// Asked again and again with a memory, a figure at rest is lit as one asked once for all of it; one
// that has jumped is so at once, and a guest is seen the first time it is there.
TEST(a_body_with_a_memory_is_lit_the_same) {
  const b::Scene s = room();
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  const double open[3] = {-2, 0.9, 0}, hidden[3] = {1.8, 0.25, 0};
  auto apart = [](const rl::BodyLight& x, const rl::BodyLight& y) {
    double most = 0;
    for (int w = 0; w < 6; w++)
      for (int k = 0; k < 3; k++)
        most = std::max(most, std::fabs(double{x.cube[w][k]} - double{y.cube[w][k]}));
    for (int l = 0; l < rl::kBodyLamps; l++) {
      if (x.lamp[l] != y.lamp[l]) most = 1e9;
      for (int h = 0; h < 3; h++)
        most = std::max(most, std::fabs(double{x.seen[l][h]} - double{y.seen[l][h]}));
    }
    return most;
  };
  const rl::BodyLight once = rl::light_body(f, s, tree, open, 0.9, {}, {});
  rl::BodyMemory memory;
  for (int i = 0; i < 9; i++)
    CHECK(apart(rl::light_body(f, s, tree, open, 0.9, {}, {}, {}, &memory), once) < 1e-5);
  const rl::BodyLight there = rl::light_body(f, s, tree, hidden, 0.25, {}, {});
  CHECK(apart(rl::light_body(f, s, tree, hidden, 0.25, {}, {}, {}, &memory), there) < 1e-5);
  b::Light flash = s.lights[0];
  for (int k = 0; k < 3; k++) flash.pos[k] = hidden[k];
  flash.pos[1] += 1;
  const std::vector<b::Light> guests = {flash};
  const rl::BodyLight lit = rl::light_body(f, s, tree, hidden, 0.25, {}, guests, {}, &memory);
  CHECK(lit.lamp[0] == s.lights.size());
  CHECK(lit.seen[0][1] == 1);
}

// The live bounce (render/relight.hpp) adds to the corners' light what it adds to the rest, so the
// rest must be the corners' light times what is stored beside it, crevices and their corners too.
TEST(the_rest_is_the_corners_light_by_the_openness) {
  const rl::Field f = rl::build_field(room(), lamps_alone());
  constexpr int kSide = rl::kRestPoints;
  double worst = 0, most_open = 0;
  for (size_t t = 0; t < f.tiles.size(); t++) {
    for (int k = 0; k < kSide * kSide; k++) {
      const int col = k % kSide, row = k / kSide;
      const double x = col / (kSide - 1.0), y = row / (kSide - 1.0);
      const double share[4] = {(1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y};
      double light = 0;
      for (int c = 0; c < 4; c++) light += double{f.nodes[f.tiles[t].node[c]].light[1]} * share[c];
      const size_t at = t * kSide * kSide + static_cast<size_t>(k);
      const double open = f.lean[at * 4 + 3] / 127.0 * double{rl::kOpenMost};
      worst = std::max(worst, std::fabs(double{f.rest[at * 3 + 1]} - light * open));
      most_open = std::max(most_open, open);
    }
  }
  CHECK(most_open > 1.05);
  CHECK(worst < 0.01);
}

// Two triangles of one flat wall whose planes round to either side of a step are still one wall:
// one sheet, one lattice, no seam.
TEST(a_flat_wall_is_one_sheet_wherever_its_plane_rounds) {
  b::Scene s = room();
  const size_t before = rl::build_field(s, lamps_alone()).sheets.size();
  // A plane at 2.001 m is half a step from two whole ones: one triangle a hair before it, its
  // neighbour a hair behind.
  const float foot[3] = {-3, 0, 2.001f}, x[3] = {2, 0, 0}, up[3] = {0, 2, 0};
  quad(s, foot, x, up);
  const size_t corner = s.positions.size() - 12;
  s.positions[corner + 5] += 0.0002f;
  s.positions[corner + 11] += 0.0002f;
  const rl::Field f = rl::build_field(s, lamps_alone());
  const size_t last = s.triangles() - 1;
  CHECK(f.tri_sheet[last] != rl::kNone);
  CHECK(f.tri_sheet[last] == f.tri_sheet[last - 1]);
  CHECK(f.sheets.size() == before + 1);
}

// A slope whose corners were kept in whole steps: its parts lie on planes a third of a degree
// apart, share corners, and are one sheet. A bend of three degrees is two.
TEST(a_wall_with_rounded_corners_is_one_sheet_and_a_bend_is_two) {
  b::Scene s = room();
  const size_t before = rl::build_field(s, lamps_alone()).sheets.size();
  const auto slope = [&](std::vector<float> corners) {
    const auto at = static_cast<uint32_t>(s.positions.size() / 3);
    s.positions.insert(s.positions.end(), corners.begin(), corners.end());
    for (const uint32_t i : {4u, 0u, 3u, 3u, 0u, 1u, 3u, 1u, 2u}) s.indices.push_back(at + i);
    s.tri_material.insert(s.tri_material.end(), 3, 0);
    s.tri_chart.insert(s.tri_chart.end(), 3, b::kNoChart);
  };
  slope({-3.05f, 1.1f, -2, -3.15f, 0, -0.3f, 3.4f, 0, -0.3f, 3.4f, 0.066f, -0.4f, 3.4f, 1.1f, -2});
  rl::Field f = rl::build_field(s, lamps_alone());
  CHECK(f.sheets.size() == before + 1);
  CHECK(f.tri_sheet[s.triangles() - 1] == f.tri_sheet[s.triangles() - 3]);
  slope({-3, 1, 1, -3, 1, 2, 3, 0.95f, 3, 3, 1, 2, 3, 1, 1});
  f = rl::build_field(s, lamps_alone());
  CHECK(f.tri_sheet[s.triangles() - 1] != f.tri_sheet[s.triangles() - 3]);
}

// A map closed by faces of its own sky has nothing past them: a ray that meets no face went out
// through a crack, and must not bring the sky's colour to the foot of a wall. With no such face the
// open is sky.
TEST(only_a_face_of_sky_shows_it_where_there_is_one) {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  const float lo[3] = {-2, 0, -2}, x[3] = {4, 0, 0}, z[3] = {0, 0, 4};
  quad(s, lo, z, x);
  s.sky[0] = 1;
  const double p[3] = {0.5, 0, 0.5};
  float e[3];
  rl::field_light(rl::build_field(s, lamps_alone()), s, 1, p, nullptr, e);
  CHECK(near(e[0], 1, 0.05));
  // The same floor, and a window of sky far under it that it cannot see.
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, true});
  const float under[3] = {-2, -9, -2};
  quad(s, under, z, x);
  s.tri_material[2] = s.tri_material[3] = 1;
  rl::field_light(rl::build_field(s, lamps_alone()), s, 1, p, nullptr, e);
  CHECK(e[0] < 1e-6f);
}

// A lamp with a wide near limit glows as a ball: the wall it hangs on is lit well past the spot
// behind it, a small lamp's is not, and a face turned away stays dark.
TEST(a_wide_lamp_lights_the_wall_it_hangs_on) {
  b::Light small, wide;
  small.radius = wide.radius = 0.1;
  wide.core = 2.6;
  CHECK(near(rl::lamp_turn(small, 0.2, 1.0), 0.22, 0.01));
  CHECK(rl::lamp_turn(wide, 0.2, 1.0) > 0.5);
  CHECK(near(rl::lamp_turn(wide, 1, 1), 1, 1e-9));
  CHECK(near(rl::lamp_turn(wide, 10, 20), 0.5, 0.02));
  CHECK(rl::lamp_turn(wide, -0.1, 1) == 0);
}

// A floor that runs on under a block is lit up to the block's foot: its points inside take the
// light of those in the open, and no dark line runs along the seam.
TEST(a_face_that_runs_under_a_block_is_lit_to_the_seam) {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  const float lo[3] = {-3, 0, -3}, x[3] = {6, 0, 0}, z[3] = {0, 0, 6}, up[3] = {0, 1, 0};
  quad(s, lo, z, x);
  // A block from x = 0.37 on, 1 m high.
  const float front[3] = {0.37f, 0, -3}, end[3] = {2.8f, 0, -3}, top[3] = {0.37f, 1, -3},
              side[3] = {0.37f, 0, 3}, wide[3] = {2.43f, 0, 0};
  quad(s, front, z, up);
  quad(s, end, up, z);
  quad(s, top, z, wide);
  quad(s, front, up, wide);
  quad(s, side, wide, up);
  s.sky[0] = 1;
  const rl::Field f = rl::build_field(s, lamps_alone());
  const double seam[3] = {0.36, 0, 0}, beside[3] = {0.2, 0, 0};
  float at[3], near_it[3];
  const b::Bvh tree = b::build_bvh(s);
  rl::field_light(f, s, floor_under(tree, seam[0], 0), seam, nullptr, at);
  rl::field_light(f, s, floor_under(tree, beside[0], 0), beside, nullptr, near_it);
  CHECK(near_it[0] > 0.3f);
  CHECK(at[0] > near_it[0] * 0.75f);
}

// A lamp behind a wall lights nothing before it: not the floor's points on the wall's foot, where
// the wall stands on a line of the lattice, nor by the part of a wide lamp that reaches under the
// floor, where no wall is asked for.
TEST(a_wide_lamp_behind_a_wall_does_not_leak_past_its_foot) {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  const float foot[3] = {0, 0, -8}, x[3] = {3.2f, 0, 0}, z[3] = {0, 0, 16}, up[3] = {0, 4, 0};
  quad(s, foot, z, x);
  quad(s, foot, up, z);
  b::Light l;
  l.pos[0] = -2;
  l.pos[1] = 0.5;
  l.radius = 1;
  l.reach = 20;
  for (double& c : l.colour) c = 8;
  s.lights.push_back(l);
  const rl::Field f = rl::build_field(s, lamps_alone());
  size_t floor = 0, reached = 0;
  for (const rl::Tile& t : f.tiles) {
    if (f.sheets[t.sheet].n[1] < 0.5) continue;
    floor++;
    reached += t.named > 0 ? 1 : 0;
  }
  CHECK(floor > 0);
  CHECK(reached == 0);
}

// A door that stands open to light (Scene::tri_open): its face is lit as any wall's, the floor
// behind it as if it were not there. A lid flush with the floor shares its tiles.
TEST(a_face_that_stops_no_light_takes_it_and_shades_nothing) {
  const auto at = [](const b::Scene& s, const rl::Field& f, uint32_t tri, double x, double y) {
    const double p[3] = {x, y, 0.5};
    float out[3];
    rl::field_light(f, s, tri, p, nullptr, out);
    return out[0];
  };
  const b::Scene bare = room();
  const rl::Field plain = rl::build_field(bare, lamps_alone());

  b::Scene door = room();
  const float foot[3] = {0.4f, 0, -4}, up[3] = {0, 3.9f, 0}, z[3] = {0, 0, 8};
  const auto face = static_cast<uint32_t>(door.triangles());
  quad(door, foot, z, up);
  door.tri_open.assign(door.triangles(), 0);
  door.tri_open[face] = door.tri_open[face + 1] = 1;
  const rl::Field lit = rl::build_field(door, lamps_alone());
  const uint32_t floor = floor_under(b::build_bvh(bare), 3.5, 0.5);
  CHECK(at(bare, plain, floor, 3.5, 0) > 0.1f);
  CHECK(near(at(door, lit, floor, 3.5, 0), at(bare, plain, floor, 3.5, 0), 1e-4));
  CHECK(std::max(at(door, lit, face, 0.4, 2), at(door, lit, face + 1, 0.4, 2)) > 0.5f);
  door.tri_open.clear();
  CHECK(at(door, rl::build_field(door, lamps_alone()), floor, 3.5, 0) < 0.01f);

  // The floor's first metre is the lid: where it meets the rest nothing shows.
  b::Scene lid = room();
  for (size_t v = 0; v < 4; v++) lid.positions[v * 3] = std::max(lid.positions[v * 3], -3.0f);
  const float lo[3] = {-4, 0, -4}, wide[3] = {1, 0, 0};
  const auto top = static_cast<uint32_t>(lid.triangles());
  quad(lid, lo, z, wide);
  lid.tri_open.assign(lid.triangles(), 0);
  lid.tri_open[top] = lid.tri_open[top + 1] = 1;
  const rl::Field over = rl::build_field(lid, lamps_alone());
  CHECK(over.tri_sheet[top] == over.tri_sheet[0]);
  CHECK(at(lid, over, 0, -2.999, 0) > 0.5f);
  CHECK(near(at(lid, over, top, -3.001, 0), at(lid, over, 0, -2.999, 0), 5e-3));
}

// A pixel on a face's rim is asked at its middle, which may lie a hair past the rim and so past the
// face's last tile: it is lit as the rim is.
TEST(a_hair_past_a_face_reads_its_last_tile) {
  // The square is two tiles of 64 cm a side, whose edge is the face's own, and the sheet goes on
  // past the rim.
  b::Scene s = bent_floor();
  s.sky[0] = 1;
  const rl::Field f = rl::build_field(s, lamps_alone());
  const double off[4][3] = {
      {1.2801, 0, 0.5}, {0.5, 0, 1.2801}, {1.2801, 0, 1.2801}, {-1e-4, 0, 0.5}};
  for (const auto& p : off) {
    float out[3];
    rl::field_light(f, s, 0, p, nullptr, out);
    CHECK(out[0] > 0.5f);
  }
}

// Where no face covers a sheet's place, the table a shader reads names the nearest tile of the same
// sheet and says it is lent: a face drawn on a sheet that isn't its own is lit, never black.
TEST(a_place_no_face_covers_is_lent_the_nearest_tile) {
  const b::Scene s = bent_floor();
  const rl::Field f = rl::build_field(s, lamps_alone());
  CHECK(f.sheets.size() == 1u);
  const std::vector<uint32_t> lent = rl::lent_table(f);
  CHECK(lent.size() == f.table.size());
  const auto w = static_cast<int32_t>(f.sheets[0].w), h = static_cast<int32_t>(f.sheets[0].h);
  const auto entry = [&](int32_t i, int32_t k) {
    return static_cast<uint32_t>(k) * f.sheets[0].w + static_cast<uint32_t>(i);
  };
  int empty = 0;
  for (int32_t y = 0; y < h; y++) {
    for (int32_t i = 0; i < w; i++) {
      const uint32_t named = lent[entry(i, y)];
      if (f.table[entry(i, y)] != rl::kNone) {
        CHECK(named == f.table[entry(i, y)]);
        continue;
      }
      empty++;
      CHECK(named != rl::kNone && (named & rl::kLent) != 0);
      const rl::Tile& t = f.tiles[named & ~rl::kLent];
      const int32_t steps = std::abs(t.x - f.sheets[0].tx - i) + std::abs(t.y - f.sheets[0].ty - y);
      int32_t nearest = w + h;
      for (int32_t v = 0; v < h; v++)
        for (int32_t u = 0; u < w; u++)
          if (f.table[entry(u, v)] != rl::kNone)
            nearest = std::min(nearest, std::abs(u - i) + std::abs(v - y));
      CHECK(steps == nearest);
    }
  }
  CHECK(empty > 0);
}

// A stair's riser stands in the plane of a wall of the cellar below, a floor's thickness over it
// and on the same tile of the grid: each is a sheet of its own, and the cellar's light stays there.
TEST(faces_of_one_plane_that_do_not_touch_share_no_light) {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  const float wall[3] = {0, -2, 0}, x[3] = {2, 0, 0}, up[3] = {0, 2, 0};
  const float riser[3] = {0, 0.2f, 0}, step[3] = {0, 0.2f, 0};
  quad(s, wall, x, up);
  quad(s, riser, x, step);
  quad(s, riser, x, step);  // the same face twice, as a map's detail may be: still one sheet
  rl::Spec spec;
  spec.mood = 1;
  const rl::Field f = rl::build_field(s, spec, [](uint32_t tri, const double[3], float rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = tri < 2 ? 1.0f : 0.01f;
    return true;
  });
  CHECK(f.sheets.size() == 2u);
  CHECK(f.tri_sheet[0] == f.tri_sheet[1]);
  CHECK(f.tri_sheet[2] == f.tri_sheet[5]);
  CHECK(f.tri_sheet[0] != f.tri_sheet[2]);
  float low[3], high[3];
  const double in_wall[3] = {1, -0.1, 0}, in_riser[3] = {1, 0.3, 0};
  rl::field_light(f, s, 0, in_wall, nullptr, low);
  rl::field_light(f, s, 2, in_riser, nullptr, high);
  CHECK(low[0] > 0.8f);
  CHECK(high[0] < 0.05f);
}

namespace {

// Light from the sky's low pieces toward +x alone.
b::SkyDome lit_from_x(float amount) {
  b::SkyDome d;
  for (int ring = 0; ring < b::kDomeRings; ring++)
    d.light[static_cast<size_t>(ring) * b::kDomeAround] = {amount, amount / 2, amount / 4};
  return d;
}

}  // namespace

// A floor with nothing over it is lit by each piece's share; a wall by the pieces it faces.
TEST(the_sky_lights_by_its_pieces) {
  b::Scene s;
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, false});
  const float lo[3] = {-2, 0, -2}, x[3] = {4, 0, 0}, z[3] = {0, 0, 4};
  quad(s, lo, z, x);
  s.dome.emplace();
  double want = 0;
  for (int p = 0; p < b::kDomePieces; p++) {
    const float c = 0.2f + 0.1f * static_cast<float>(p % 5);
    s.dome->light[static_cast<size_t>(p)] = {c, 0, 0};
    want += double{c} * b::dome_level_share(p);
  }
  const double p[3] = {0.5, 0, 0.5};
  float e[3];
  rl::field_light(rl::build_field(s, lamps_alone()), s, 1, p, nullptr, e);
  CHECK_MSG(near(e[0], want, 0.04 * want), std::to_string(e[0]) + " for " + std::to_string(want));
  // Two walls back to back, under light from +x: the one that faces it is lit, the other not.
  const float foot[3] = {0, 0, -2}, up[3] = {0, 3, 0};
  b::Scene w;
  w.materials = s.materials;
  quad(w, foot, up, z);  // faces +x
  const float back[3] = {-0.1f, 0, -2};
  quad(w, back, z, up);
  w.dome = lit_from_x(1);
  const rl::Field f = rl::build_field(w, lamps_alone());
  const double front_at[3] = {0, 1.5, 0.3}, back_at[3] = {-0.1, 1.5, 0.3};
  float front[3], behind[3];
  rl::field_light(f, w, 0, front_at, nullptr, front);
  rl::field_light(f, w, 2, back_at, nullptr, behind);
  CHECK_MSG(front[0] > 0.1f && behind[0] < 1e-4f,
            std::to_string(front[0]) + " " + std::to_string(behind[0]));
}

// Somebody in the open is lit from the side the sky is bright on; the sky as it is NOW says so,
// whatever it was when the field was built.
TEST(a_body_is_lit_from_every_side_by_the_sky) {
  b::Scene s;
  s.materials.push_back({{0.3f, 0.3f, 0.3f}, {0, 0, 0}, false});
  const float lo[3] = {-6, 0, -6}, x[3] = {12, 0, 0}, z[3] = {0, 0, 12};
  quad(s, lo, z, x);
  s.dome.emplace();
  for (auto& c : s.dome->light) c = {1, 1, 1};
  const b::Bvh tree = b::build_bvh(s);
  const rl::Field f = rl::build_field(s, lamps_alone());
  const double at[3] = {0, 0.9, 0};
  const rl::BodyLight even = rl::light_body(f, s, tree, at, 0.9, {}, {});
  // Up sees the whole sky; a side half of it, and the floor it lights, whose paint `fill` makes
  // 0.9.
  CHECK_MSG(near(even.cube[2][0], 1, 0.12), std::to_string(even.cube[2][0]));
  for (const int side : {0, 1, 4, 5})
    CHECK_MSG(near(even.cube[side][0], 0.95, 0.08), std::to_string(even.cube[side][0]));
  const b::SkyDome late = lit_from_x(2);
  const rl::BodyLight turned = rl::light_body(f, s, tree, at, 0.9, {}, {}, {.sky = &late});
  CHECK_MSG(turned.cube[0][0] > turned.cube[1][0] + 0.2f,
            std::to_string(turned.cube[0][0]) + " " + std::to_string(turned.cube[1][0]));
}

// A map as bright as its lightmap says is so where its lamps light it; what the sky lights is not
// dimmed to a lightmap that knew no such sky.
TEST(the_mood_does_not_put_the_sky_out) {
  b::Scene s = room();
  // The ceiling a face of sky.
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, true});
  s.tri_material[2] = s.tri_material[3] = 1;
  s.lights[0].colour[0] = s.lights[0].colour[1] = s.lights[0].colour[2] = 0.01;
  s.dome.emplace();
  for (auto& c : s.dome->light) c = {1, 1, 1};
  rl::Spec spec;
  spec.mood = 1;
  const rl::MoodSample dim = [](uint32_t, const double[3], float rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 0.05f;
    return true;
  };
  const b::Bvh tree = b::build_bvh(s);
  const double p[3] = {-2, 0, 0.3};
  const uint32_t tri = floor_under(tree, p[0], p[2]);
  float free[3], held[3];
  rl::field_light(rl::build_field(s, lamps_alone()), s, tri, p, nullptr, free);
  rl::field_light(rl::build_field(s, spec, dim), s, tri, p, nullptr, held);
  CHECK(free[0] > 0.3f);
  CHECK_MSG(held[0] > 0.8f * free[0], std::to_string(held[0]) + " of " + std::to_string(free[0]));
}

// The lamps are held between the map's paint and somewhat past it: what they leave darker takes
// what it lacks from the paint, what they light many times brighter is turned down, and a sky's
// light is never the paint's.
TEST(the_lamps_are_held_near_the_paint) {
  b::Scene s = room();
  float bright = 0.5f;
  const rl::MoodSample paint = [&](uint32_t, const double[3], float rgb[3]) {
    rgb[0] = bright;
    rgb[1] = bright * 0.8f;
    rgb[2] = bright * 0.6f;
    return true;
  };
  const b::Bvh tree = b::build_bvh(s);
  const double p[3] = {-2, 0, 0.3};
  const uint32_t tri = floor_under(tree, p[0], p[2]);
  float free[3], black[3], lit[3];
  rl::field_light(rl::build_field(s, lamps_alone()), s, tri, p, nullptr, free);
  // Painted near what the lamps give: theirs to keep, less the bounce of what is held elsewhere.
  bright = free[0] * 0.8f;
  rl::field_light(rl::build_field(s, lamps_alone(), paint), s, tri, p, nullptr, lit);
  CHECK_MSG(near(lit[0], free[0], 0.1 * free[0]),
            std::to_string(lit[0]) + " of " + std::to_string(free[0]));
  // Painted near black: most of their light goes, and not all.
  bright = 0.02f;
  rl::field_light(rl::build_field(s, lamps_alone(), paint), s, tri, p, nullptr, lit);
  CHECK_MSG(lit[0] < 0.3f * free[0] && lit[0] > bright,
            std::to_string(lit[0]) + " of " + std::to_string(free[0]));
  bright = 0.5f;
  for (double& c : s.lights[0].colour) c = 0.05;
  rl::field_light(rl::build_field(s, lamps_alone()), s, tri, p, nullptr, black);
  rl::field_light(rl::build_field(s, lamps_alone(), paint), s, tri, p, nullptr, lit);
  CHECK(black[0] < 0.05f);
  CHECK_MSG(near(lit[0], 0.5, 0.06) && near(lit[1], 0.4, 0.05) && near(lit[2], 0.3, 0.04),
            std::to_string(lit[0]) + " " + std::to_string(lit[1]) + " " + std::to_string(lit[2]));
  // Its ceiling the sky, and the sky dark: a night the paint knew nothing of.
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, true});
  s.tri_material[2] = s.tri_material[3] = 1;
  s.dome.emplace();
  for (auto& c : s.dome->light) c = {0.01f, 0.01f, 0.01f};
  rl::field_light(rl::build_field(s, lamps_alone(), paint), s, tri, p, nullptr, lit);
  CHECK_MSG(lit[0] < 0.1f, std::to_string(lit[0]));
}

TEST(a_lamp_is_as_big_as_its_way_to_the_wall_and_shares_a_flames_hue) {
  b::Scene s = room();                                      // its lamp 1 m under the ceiling
  CHECK(near(rl::find_fixtures(s)[0].radius, 0.15, 1e-6));  // its size is its own word
  s.lights[0].core = 2;
  CHECK(near(rl::find_fixtures(s)[0].radius, 1, 1e-5));
  s.lights[0].core = 0.6;
  CHECK(near(rl::find_fixtures(s)[0].radius, 0.6, 1e-5));
  // A spot is a beam: a wide near limit makes it no bigger, in its highlight or on a grazed face.
  b::Light beam = s.lights[0];
  const double wide = rl::lamp_turn(beam, 0.01, 2);
  beam.kind = b::LightKind::spot;
  b::Scene lit = s;
  lit.lights[0] = beam;
  CHECK(near(rl::find_fixtures(lit)[0].radius, 0.15, 1e-6));
  CHECK(rl::lamp_turn(beam, 0.01, 2) == (0.01 + beam.radius) / (2 + beam.radius));
  beam.radius = 0.05;
  CHECK(rl::lamp_turn(beam, 0.01, 2) < 0.5 * wide);
  // A plain lamp set into a flame, and one well beside it.
  b::Light plain = s.lights[0];
  for (double& c : plain.colour) c = 5;
  plain.pos[0] += 0.1;
  s.lights.push_back(plain);
  plain.pos[0] += 2;
  s.lights.push_back(plain);
  const std::vector<rl::Fixture> f = rl::find_fixtures(s);
  CHECK(near(f[0].colour[0], 8, 1e-5) && near(f[2].colour[2], 5, 1e-5));
  CHECK(near(f[1].colour[2] / f[1].colour[0], 0.5, 1e-5));
  CHECK(near(0.2126 * f[1].colour[0] + 0.7152 * f[1].colour[1] + 0.0722 * f[1].colour[2], 5, 1e-4));
  // The field keeps them, through its file too.
  const rl::Field field = rl::build_field(s, lamps_alone());
  CHECK(near(rl::field_lamp(field, s.lights, 1).colour[2], f[1].colour[2], 1e-6));
}
