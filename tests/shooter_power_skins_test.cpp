// Tests: a frame's powers staged (genres/shooter/app/power_skins.hpp, no device): a body's
// triangles from the eye with outward normals whichever way its file winds them; its rest pose kept
// by its number however it moves after; what is no power, faded out or past the reserves left out;
// a pact's carrier given a head to grow horns on, found under his middle and not at a weapon held
// high; a body cut finer the nearer it is.
//
// ge:summary Tests: powers' bodies staged: winding, rest pose, reserves, the carrier's head, cuts
// ge:keywords test powerup add_power begin_powers rest-pose winding horns head tessellation
// ge:skill shooter render testing
// ge:test tests/shooter_power_skins_test.cpp
#include <algorithm>
#include "shooter/app/power_skins.hpp"

#include <cmath>
#include <vector>

#include "check.hpp"

namespace {

namespace sa = ge::shooter::app;
using ge::shooter::PowerKind;

// A box as triangles, nine floats each; `inward`: wound the other way.
std::vector<float> box(double x, double y, double z, double wide, double high,
                       bool inward = false) {
  std::vector<float> out;
  const auto corner = [&](int c) {
    out.push_back(float(x + wide * ((c & 1) != 0 ? 0.5 : -0.5)));
    out.push_back(float(y + high * ((c & 2) != 0 ? 0.5 : -0.5)));
    out.push_back(float(z + wide * ((c & 4) != 0 ? 0.5 : -0.5)));
  };
  constexpr int kFaces[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4},
                                {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
  for (const auto& f : kFaces)
    for (const int k : {0, 1, 2, 0, 2, 3}) corner(f[inward ? (4 - k) % 4 : k]);
  return out;
}

sa::PowerBody body_of(PowerKind kind, int64_t id = 1) {
  sa::PowerBody b;
  b.id = id;
  b.tint = {kind, {1, 0, 0}, {1, 1, 1}};
  return b;
}

struct Stage {
  sa::PowerSkins skins;
  ge::render::FrameView view;
  explicit Stage(double away) {
    view.eye[0] = view.eye[1] = 0;
    view.eye[2] = away;
    view.time_s = 1;
    sa::begin_powers(skins, view, 720);
  }
};

// The first corner of each staged triangle to its others, crossed, against the way out of `mid`.
bool all_wound_one_way(const sa::PowerSkins& p, const sa::GpuPowerBody& b) {
  int out = 0;
  for (uint32_t t = b.first; t < b.first + b.count; ++t) {
    const size_t c = size_t(t) * 3;
    const float *a = p.verts[c].pos, *u = p.verts[c + 1].pos, *v = p.verts[c + 2].pos;
    const float e[3] = {u[0] - a[0], u[1] - a[1], u[2] - a[2]};
    const float f[3] = {v[0] - a[0], v[1] - a[1], v[2] - a[2]};
    const float n[3] = {e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2],
                        e[0] * f[1] - e[1] * f[0]};
    const float d =
        n[0] * (a[0] - b.centre[0]) + n[1] * (a[1] - b.centre[1]) + n[2] * (a[2] - b.centre[2]);
    out += d > 0 ? 1 : -1;
  }
  return std::abs(out) == int(b.count);
}

TEST(a_body_is_staged_from_the_eye_wound_one_way) {
  Stage s(3);
  const std::vector<float> a = box(0, 1, 0, 0.5, 1), b = box(0, 1, 0, 0.5, 1, true);
  CHECK(sa::add_power(s.skins, body_of(PowerKind::strength, 1), a, a, s.view));
  CHECK(sa::add_power(s.skins, body_of(PowerKind::strength, 2), b, b, s.view));
  CHECK(s.skins.bodies.size() == size_t{2});
  CHECK(s.skins.verts.size() == size_t{72});
  const sa::GpuPowerBody& g = s.skins.bodies[0];
  CHECK(std::abs(g.centre[1] - 1) < 1e-5f && std::abs(g.centre[2] + 3) < 1e-5f);
  CHECK(g.count == 12u);
  CHECK(s.skins.bodies[1].first == 12u);
  CHECK(all_wound_one_way(s.skins, s.skins.bodies[0]) &&
        all_wound_one_way(s.skins, s.skins.bodies[1]));
}

TEST(its_rest_pose_is_the_first_it_was_seen_in) {
  Stage s(3);
  const std::vector<float> stood = box(0, 0, 0, 0.5, 1), bent = box(0, 0, 0, 0.7, 0.6);
  CHECK(sa::add_power(s.skins, body_of(PowerKind::mend), stood, stood, s.view));
  sa::begin_powers(s.skins, s.view, 720);
  CHECK(sa::add_power(s.skins, body_of(PowerKind::mend), bent, bent, s.view));
  CHECK(s.skins.bodies.size() == size_t{1});
  // Drawn as it is, its pieces cut as it was.
  float wide = 0, was = 0;
  for (const sa::GpuPowerVert& v : s.skins.verts) {
    wide = std::max(wide, std::abs(v.pos[0]));
    was = std::max(was, std::abs(v.rest[0]));
  }
  CHECK(std::abs(wide - 0.35f) < 1e-5f && std::abs(was - 0.25f) < 1e-5f);
}

TEST(what_shows_nothing_is_left_out) {
  Stage s(3);
  const std::vector<float> a = box(0, 0, 0, 1, 1);
  sa::PowerBody gone = body_of(PowerKind::veil);
  gone.amount = 0;
  CHECK(!sa::add_power(s.skins, gone, a, a, s.view));
  CHECK(!sa::add_power(s.skins, body_of(PowerKind::none), a, a, s.view));
  CHECK(!sa::add_power(s.skins, body_of(PowerKind::ward), {}, {}, s.view));
  CHECK(s.skins.bodies.empty() && s.skins.dropped == 0);
  for (uint32_t i = 0; i < sa::kMaxPowerBodies; ++i)
    CHECK(sa::add_power(s.skins, body_of(PowerKind::ward, 10 + i), a, a, s.view));
  CHECK(!sa::add_power(s.skins, body_of(PowerKind::ward, 9), a, a, s.view));
  CHECK(s.skins.dropped == 1u);
}

TEST(a_carrier_has_a_head_under_his_middle) {
  Stage s(3);
  // A man 1.4 m tall, and a blade beside him that he holds over his head.
  std::vector<float> man = box(0, 0.7, 0, 0.3, 1.4);
  const std::vector<float> blade = box(0.6, 1.6, 0, 0.1, 0.4);
  man.insert(man.end(), blade.begin(), blade.end());
  sa::PowerBody b = body_of(PowerKind::pact);
  b.worn = b.head = true;
  b.face = 1.5f;
  CHECK(sa::add_power(s.skins, b, man, man, s.view));
  const sa::GpuPowerBody& g = s.skins.bodies[0];
  CHECK(g.face == 1.5f);
  // A corner that two triangles share counts twice, so his middle is near, not dead on.
  CHECK_MSG(std::abs(g.head[0]) < 0.08f && g.head[1] > 1.25f && g.head[1] < 1.4f,
            std::to_string(g.head[0]) + " " + std::to_string(g.head[1]));
  // An item has none, and no weapon in hand.
  CHECK(sa::add_power(s.skins, body_of(PowerKind::pact, 2), man, man, s.view));
  CHECK(s.skins.bodies[1].head[1] < -1e8f);
  b.held = true;
  CHECK(sa::add_power(s.skins, b, man, man, s.view));
  CHECK(s.skins.bodies[2].head[1] < -1e8f);
}

TEST(a_near_body_is_cut_finer_than_a_far_one) {
  Stage near(1.5), far(400);
  const std::vector<float> a = box(0, 0, 0, 1, 1);
  CHECK(sa::add_power(near.skins, body_of(PowerKind::strength), a, a, near.view));
  CHECK(sa::add_power(far.skins, body_of(PowerKind::strength), a, a, far.view));
  CHECK(near.skins.bodies[0].cuts > 2 && near.skins.bodies[0].cuts <= sa::kMaxPowerCuts);
  CHECK(far.skins.bodies[0].cuts == 1u);
}

}  // namespace
