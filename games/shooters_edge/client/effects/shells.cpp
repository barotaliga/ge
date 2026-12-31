// The guns' spent shells: the games' tables and the throw (shells.hpp).
//
// ge:summary The guns' spent shells: the games' ejecting guns, the throw, the case angles
// ge:keywords shells spent-case eject throw_case step_cases held_cases case-sound
// ge:skill shooter enhance
// ge:test tests/shooters_edge_shells_test.cpp
#include "shooters_edge/client/effects/shells.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "bsp/map.hpp"
#include "core/prng.hpp"
#include "detail/surfaces.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

namespace {

namespace gd = ge::detail;

struct HeldRow {
  std::string_view model;
  const Ejection* e;
};
constexpr HeldRow kHeld[] = {
    // Quake's.
    {"progs/v_shot.mdl", &kPump},
    {"progs/v_shot2.mdl", &kBreak},
    // Quake II's.
    {"models/weapons/v_shotg/tris.md2", &kQ2Pump},
    {"models/weapons/v_shotg2/tris.md2", &kQ2Break},
    {"models/weapons/v_machn/tris.md2", &kBrass},
    {"models/weapons/v_chain/tris.md2", &kBrass2},
};

// Our own held weapons' (view/weapons.hpp), by name.
constexpr HeldRow kOwnHeld[] = {
    {"shotgun", &kPump},         {"double_shotgun", &kBreak}, {"pistol", &kPistolBrass},
    {"machine_gun", &kBrass},    {"minigun", &kMinigunBrass}, {"heavy_pistol", &kPistolBrass},
    {"submachine_gun", &kBrass}, {"silent_gun", &kBrass},     {"automatic_rifle", &kBrass},
    {"scoped_rifle", &kBrass},   {"night_rifle", &kBrass},
};

void cross3(const double a[3], const double b[3], double out[3]) {
  out[0] = a[1] * b[2] - a[2] * b[1];
  out[1] = a[2] * b[0] - a[0] * b[2];
  out[2] = a[0] * b[1] - a[1] * b[0];
}

}  // namespace

const Ejection* held_ejection(std::string_view model) {
  for (const HeldRow& r : kHeld)
    if (r.model == model) return r.e;
  return nullptr;
}

const Ejection* own_ejection(std::string_view name) {
  for (const HeldRow& r : kOwnHeld)
    if (r.model == name) return r.e;
  return nullptr;
}

const Ejection* q1_player_ejection(std::string_view frame) {
  // The shotguns' firing frames (the super shotgun's are the same: one hull for either).
  return frame.starts_with("shotatt") ? &kPump : nullptr;
}

const Ejection* q1_monster_ejection(std::string_view model) {
  return model == "progs/soldier.mdl" ? &kMonsterPump : nullptr;
}

const Ejection* flash_ejection(int value, bool monster) {
  for (const ClientModule* m : client_modules())
    if (m->flash_ejection != nullptr) return m->flash_ejection(value, monster);
  return nullptr;
}

void case_port(const Ejection& e, const double at[3], const double fwd[3], const double up[3],
               double out[3]) {
  double right[3];
  cross3(up, fwd, right);
  const double u = ge::bsp::kUnitM;
  for (int k = 0; k < 3; ++k)
    out[k] = at[k] - fwd[k] * e.back_u * u + right[k] * e.right_u * u - up[k] * e.down_u * u;
}

void throw_case(Cases& c, const Ejection& e, const double port[3], const double fwd[3],
                const double up_in[3], const double carry[3], double now_s) {
  ge::core::Rng rng = ge::core::make_rng(c.seed);
  c.seed = c.seed * 1664525u + 1013904223u;
  // The gun's top square to its way.
  const double d = up_in[0] * fwd[0] + up_in[1] * fwd[1] + up_in[2] * fwd[2];
  double up[3] = {up_in[0] - fwd[0] * d, up_in[1] - fwd[1] * d, up_in[2] - fwd[2] * d};
  const double n = std::sqrt(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
  if (n < 1e-9) {
    up[0] = 0;
    up[1] = 1;
    up[2] = 0;
  } else {
    for (double& v : up) v /= n;
  }
  double right[3];
  cross3(up, fwd, right);
  const double r = e.right_mps * ge::core::range(rng, 0.8, 1.2);
  const double u = e.up_mps * ge::core::range(rng, 0.7, 1.3);
  const double b = e.back_mps * ge::core::range(rng, 0.6, 1.4);
  // Flicked out sideways: end over end about the gun's top, and tipping a little.
  const double turns = ge::core::range(rng, 12, 30);
  const double over = ge::core::chance(rng, 0.5) ? turns : -turns;
  const double tip = ge::core::range(rng, -6, 6);
  const ge::classic::CasingSize size = ge::classic::casing_size(e.casing);
  ThrownCase out;
  out.casing = e.casing;
  ge::render::CasingThrow& t = out.flight;
  for (int k = 0; k < 3; ++k) {
    t.at[k] = port[k];
    t.vel[k] = right[k] * r + up[k] * u - fwd[k] * b + carry[k];
    t.way[k] = fwd[k];
    t.spin[k] = up[k] * over + right[k] * tip;
  }
  t.born_s = now_s;
  t.life_s = kCaseLieS;
  t.scale = float(size.length_u * ge::bsp::kUnitM);  // over the look's length: fly_cases
  t.seed = c.seed;
  c.thrown.push_back(out);
}

void owe_cases(Cases& c, const Ejection& e, const double port[3], const double fwd[3],
               const double up[3], bool held, double now_s) {
  for (int i = 0; i < e.count; ++i) {
    DueCase d;
    d.due = now_s + e.delay_s + double(e.gap_s) * i;
    d.e = &e;
    d.held = held;
    for (int k = 0; k < 3; ++k) {
      d.port[k] = port[k];
      d.fwd[k] = fwd[k];
      d.up[k] = up[k];
    }
    if (c.due.size() < kCasesOwed) c.due.push_back(d);
  }
}

ge::shooter::Vec3f angles_of_turn(const ge::core::Quat& q) {
  // Where the turn sends each axis. As Ry(a) Rz(b) Rx(c), its first axis lands on
  // (cos a cos b, sin b, -sin a cos b), and the other two hold c in their y: a model's yaw is -a,
  // its pitch b, its roll -c.
  const ge::core::Vec3 ahead = ge::core::rotate(q, {1, 0, 0});
  const ge::core::Vec3 up = ge::core::rotate(q, {0, 1, 0});
  const ge::core::Vec3 side = ge::core::rotate(q, {0, 0, 1});
  const double deg = 180 / ge::core::kPi;
  const double a = std::atan2(-ahead.z, ahead.x);
  const double b = std::asin(std::clamp(ahead.y, -1.0, 1.0));
  const double c = std::atan2(-side.y, up.y);
  return {float(b * deg), float(-a * deg), float(-c * deg)};
}

const char* case_sound_name(Casing c, gd::SurfaceClass on, int variant) {
  static const std::vector<std::string> names = [] {
    std::vector<std::string> v;
    for (int k = 0; k < ge::classic::kCasings; ++k)
      for (int s = 0; s < gd::kSurfaceClasses; ++s)
        for (int n = 0; n < ge::classic::kCasingVariants; ++n)
          v.push_back(ge::classic::casing_sound_name(static_cast<Casing>(k),
                                                     static_cast<gd::SurfaceClass>(s), n));
    return v;
  }();
  const size_t at = (size_t(c) * gd::kSurfaceClasses + size_t(on)) * ge::classic::kCasingVariants +
                    size_t(std::abs(variant) % ge::classic::kCasingVariants);
  return names[std::min(at, names.size() - 1)].c_str();
}

}  // namespace shooters_edge::client
