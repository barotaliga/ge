// ge:summary Shooter's Edge's held weapons: the set's table, the mounts, the loader, the row
// ge:keywords shooters-edge viewmodel weapon_looks weapon_mount load_weapon_models weapon_row
// ge:keywords load_weapon_model weapon_model_path keep-textures
// ge:skill render shooter
// ge:test tests/shooters_edge_view_test.cpp
#include "shooters_edge/view/weapons.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <system_error>

#include "assets/gltf.hpp"
#include "core/math.hpp"
#include "shooters_edge/view/held_run.hpp"
#include "shooters_edge/view/skins.hpp"

namespace shooters_edge::view {

namespace {

// The fires, at the true size: a burst of burning gas at the mouth, over in a few frames (long
// enough to be seen at any frame rate, short enough that the next shot of a fast gun starts clean).
constexpr std::string_view kShotgunFire =
    "life=0.045,length=0.46,width=0.26,heat=2500,glow=0.16,billows=0.4,fray=0.35,flash=0.3,"
    "sparks=7,light_range=5,smoke.smoke=0.15,smoke.radius=0.07";
constexpr std::string_view kDoubleFire =
    "life=0.048,length=0.56,width=0.36,heat=2500,glow=0.16,billows=0.45,fray=0.35,flash=0.36,"
    "prongs=6,sparks=10,light_range=6,smoke.smoke=0.175,smoke.radius=0.08";
constexpr std::string_view kNailgunFire =
    "life=0.04,length=0.24,width=0.12,heat=2600,glow=0.14,flash=0.2,sparks=2,light_range=3.5,"
    "smoke.smoke=0.09,smoke_speed=1.5";
constexpr std::string_view kHeavyNailgunFire =
    "life=0.04,length=0.36,width=0.23,heat=2600,glow=0.16,flash=0.22,prongs=4,sparks=3,"
    "light_range=4,smoke.smoke=0.08,smoke_speed=1.5";
constexpr std::string_view kGrenadeFire =
    "life=0.045,length=0.24,width=0.2,heat=2200,glow=0.16,billows=0.5,flash=0.2,sparks=3,"
    "light_range=3.5,smoke.smoke=0.175";
constexpr std::string_view kRocketFire =
    "life=0.048,length=0.7,width=0.24,heat=2600,glow=0.14,flash=0.3,sparks=8,light_range=6,"
    "smoke.smoke=0.2";
constexpr std::string_view kPistolFire =
    "life=0.04,length=0.30,width=0.16,heat=2500,glow=0.16,fray=0.35,flash=0.22,sparks=4,"
    "light_range=4,smoke.smoke=0.11,smoke_speed=1.5";
constexpr std::string_view kMachineGunFire =
    "life=0.035,length=0.34,width=0.17,heat=2600,glow=0.15,flash=0.22,prongs=4,sparks=3,"
    "light_range=4,smoke.smoke=0.06,smoke_speed=1.5";
constexpr std::string_view kMinigunFire =
    "life=0.035,length=0.42,width=0.24,heat=2600,glow=0.16,flash=0.26,prongs=6,sparks=4,"
    "light_range=4.5,smoke.smoke=0.06,smoke_speed=1.5";
// The two that throw plasma: no powder burns in them, the ball itself is what lights the muzzle.
constexpr std::string_view kPlasmaFire =
    "length=0.03,width=0.03,glow=0,flash=0,sparks=0,light_range=0,smoke.smoke=0.025,"
    "smoke_speed=1.5";
constexpr std::string_view kRoomClearerFire =
    "length=0.03,width=0.03,glow=0,flash=0,sparks=0,light_range=0,smoke.smoke=0.07,"
    "smoke_speed=1.5";
// The railgun: nothing burns in it, its rail is its flash.
constexpr std::string_view kRailgunFire =
    "length=0.03,width=0.03,glow=0,flash=0,sparks=0,light_range=0,smoke.smoke=0.08,"
    "smoke_speed=1.5";

// The mission packs' and Wolfenstein's kinds.
constexpr std::string_view kSlingFire =  // a sling and a coil: nothing burns
    "length=0.03,width=0.03,glow=0,flash=0,sparks=0,light_range=0,smoke.smoke=0,smoke_speed=1.5";
constexpr std::string_view kPulseFire =
    "life=0.05,length=0.22,width=0.24,heat=2300,glow=0.12,flash=0.2,sparks=6,light_range=4.5,"
    "smoke.smoke=0.09,smoke_speed=1.5";
constexpr std::string_view kHeavyPistolFire =
    "life=0.045,length=0.42,width=0.22,heat=2500,glow=0.16,billows=0.4,fray=0.35,flash=0.28,"
    "sparks=6,light_range=5,smoke.smoke=0.13,smoke_speed=1.5";
constexpr std::string_view kSubmachineFire =
    "life=0.035,length=0.28,width=0.2,heat=2600,glow=0.15,flash=0.22,prongs=3,sparks=3,"
    "light_range=4,smoke.smoke=0.06,smoke_speed=1.5";
constexpr std::string_view kSilencedFire =  // what gets out of a silencer: a breath of smoke
    "length=0.03,width=0.03,glow=0,flash=0,sparks=0,light_range=0,smoke.smoke=0.05,"
    "smoke_speed=1.2";
constexpr std::string_view kRifleFire =
    "life=0.038,length=0.44,width=0.18,heat=2600,glow=0.15,flash=0.24,prongs=2,sparks=3,"
    "light_range=4.5,smoke.smoke=0.06,smoke_speed=1.5";
constexpr std::string_view kScopedFire =
    "life=0.045,length=0.56,width=0.2,heat=2500,glow=0.16,fray=0.35,flash=0.28,sparks=4,"
    "light_range=5,smoke.smoke=0.12,smoke_speed=1.5";

// clang-format off
constexpr WeaponLook kLooks[kWeapons] = {
    // name, held length m, offset from the eye (right, up, forward m), kick, refire s, flash s,
    // flash rgb, flash intensity, flash range m, the weapon, held upright, the fire and its knobs
    {"axe",               0.38, {0.12, -0.245, 0.205}, 0.4, 0.5, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::melee, true, "", ""},
    {"shotgun",           0.46, {0.09, -0.12, 0.09}, 1.0, 0.5, 0.1, {1.0f, 0.78f, 0.42f}, 0.35f, 6.0f, Weapon::shotgun, false, "muzzle.shotgun", kShotgunFire},
    {"double_shotgun",    0.46, {0.09, -0.12, 0.11}, 1.6, 0.7, 0.12, {1.0f, 0.78f, 0.42f}, 0.55f, 7.0f, Weapon::double_shotgun, false, "muzzle.shotgun", kDoubleFire},
    {"nailgun",           0.44, {0.10, -0.13, 0.08}, 0.25, 0.1, 0.06, {1.0f, 0.66f, 0.32f}, 0.2f, 4.0f, Weapon::nailgun, false, "muzzle.nailgun", kNailgunFire},
    {"heavy_nailgun",     0.52, {0.09, -0.12, 0.09}, 0.35, 0.1, 0.06, {1.0f, 0.66f, 0.32f}, 0.25f, 5.0f, Weapon::heavy_nailgun, false, "muzzle.nailgun", kHeavyNailgunFire},
    {"grenade_launcher",  0.50, {0.09, -0.13, 0.09}, 1.2, 0.6, 0.1, {1.0f, 0.78f, 0.42f}, 0.3f, 5.0f, Weapon::grenade_launcher, false, "muzzle.grenade", kGrenadeFire},
    {"rocket_launcher",   0.62, {0.10, -0.14, 0.08}, 1.5, 0.8, 0.14, {1.0f, 0.72f, 0.38f}, 0.45f, 7.0f, Weapon::rocket_launcher, false, "muzzle.rocket", kRocketFire},
    {"lightning_gun",     0.52, {0.10, -0.14, 0.08}, 0.15, 0.1, 0.1, {0.62f, 0.76f, 1.0f}, 0.3f, 6.0f, Weapon::beam_gun, false, "", ""},
};
// clang-format on

}  // namespace

// Quake II's held weapons, in its rules' weapon order: drawn at the eye (no mount), so only the
// kick and the shot's light are read; the fire is the model's (classicenhance's classic_fire_of).
// clang-format off
constexpr WeaponLook kQ2Looks[] = {
    {"blaster",          0, {0, 0, 0}, 0.4, 0.5, 0.1, {1.0f, 0.78f, 0.3f}, 0.35f, 5.0f, Weapon(0), false, "", ""},
    {"shotgun",          0, {0, 0, 0}, 1.0, 1.0, 0.1, {1.0f, 0.78f, 0.42f}, 0.35f, 6.0f, Weapon(1), false, "", ""},
    {"super_shotgun",    0, {0, 0, 0}, 1.6, 1.0, 0.12, {1.0f, 0.78f, 0.42f}, 0.55f, 7.0f, Weapon(2), false, "", ""},
    {"machinegun",       0, {0, 0, 0}, 0.3, 0.1, 0.05, {1.0f, 0.7f, 0.35f}, 0.22f, 4.0f, Weapon(3), false, "", ""},
    {"chaingun",         0, {0, 0, 0}, 0.25, 0.1, 0.05, {1.0f, 0.7f, 0.35f}, 0.25f, 4.5f, Weapon(4), false, "", ""},
    {"grenade_launcher", 0, {0, 0, 0}, 1.2, 1.0, 0.1, {1.0f, 0.78f, 0.42f}, 0.3f, 5.0f, Weapon(5), false, "", ""},
    {"rocket_launcher",  0, {0, 0, 0}, 1.5, 0.8, 0.14, {1.0f, 0.72f, 0.38f}, 0.45f, 7.0f, Weapon(6), false, "", ""},
    {"hyperblaster",     0, {0, 0, 0}, 0.2, 0.1, 0.06, {1.0f, 0.78f, 0.3f}, 0.25f, 5.0f, Weapon(7), false, "", ""},
    {"railgun",          0, {0, 0, 0}, 1.4, 1.5, 0.2, {0.45f, 0.6f, 1.0f}, 0.5f, 6.0f, Weapon(8), false, "", ""},
    {"bfg",              0, {0, 0, 0}, 1.8, 1.0, 0.3, {0.4f, 1.0f, 0.4f}, 0.7f, 8.0f, Weapon(9), false, "", ""},
    {"hand_grenade",     0, {0, 0, 0}, 0.5, 1.0, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon(10), false, "", ""},
    // The Reckoning's: the ion ripper's yellow bolt, the phalanx's orange balls, the trap thrown.
    {"ion_ripper",       0, {0, 0, 0}, 0.6, 0.3, 0.08, {1.0f, 0.78f, 0.3f}, 0.3f, 5.0f, Weapon(11), false, "", ""},
    {"phalanx",          0, {0, 0, 0}, 1.0, 1.6, 0.12, {1.0f, 0.6f, 0.25f}, 0.45f, 6.0f, Weapon(12), false, "", ""},
    {"trap",             0, {0, 0, 0}, 0.5, 1.0, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon(13), false, "", ""},
};
// clang-format on

std::span<const WeaponLook> weapon_looks() { return kLooks; }

// clang-format off
constexpr WeaponLook kMoreLooks[] = {
    {"pistol",            0.30, {0.09, -0.11, 0.16}, 0.7, 0.3, 0.08, {1.0f, 0.78f, 0.42f}, 0.25f, 4.5f, Weapon::shotgun, false, "muzzle.nailgun", kPistolFire},
    {"machine_gun",       0.52, {0.09, -0.13, 0.08}, 0.3, 0.1, 0.05, {1.0f, 0.70f, 0.35f}, 0.22f, 4.0f, Weapon::nailgun, false, "muzzle.nailgun", kMachineGunFire},
    {"minigun",           0.44, {0.10, -0.14, 0.08}, 0.25, 0.1, 0.06, {1.0f, 0.70f, 0.35f}, 0.27f, 4.5f, Weapon::nailgun, false, "muzzle.nailgun", kMinigunFire},
    {"plasma_rifle",      0.46, {0.10, -0.13, 0.08}, 0.2, 0.1, 0.06, {0.45f, 0.70f, 1.0f}, 0.25f, 4.5f, Weapon::nailgun, false, "muzzle.nailgun", kPlasmaFire},
    {"railgun",           0.66, {0.09, -0.165, 0.09}, 1.4, 1.5, 0.2, {0.62f, 0.76f, 1.0f}, 0.45f, 6.0f, Weapon::heavy_nailgun, false, "muzzle.nailgun", kRailgunFire},
    {"room_clearer",      0.42, {0.10, -0.14, 0.09}, 1.8, 1.2, 0.3, {0.45f, 0.70f, 1.0f}, 0.7f, 8.0f, Weapon::rocket_launcher, false, "muzzle.rocket", kRoomClearerFire},
    {"hand_grenade",      0.24, {0.12, -0.16, 0.20}, 0.5, 0.9, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::grenade_launcher, false, "", ""},
    {"power_saw",         0.44, {0.10, -0.13, 0.10}, 0.15, 0.1, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::melee, false, "", ""},
};
// clang-format on

std::span<const WeaponLook> more_looks() { return kMoreLooks; }

// clang-format off
constexpr WeaponLook kPackLooks[] = {
    {"mine_launcher",     0.46, {0.10, -0.15, 0.10}, 0.9, 0.6, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::grenade_launcher, false, "muzzle.grenade", kSlingFire},
    {"planted_charge",    0.24, {0.12, -0.14, 0.22}, 0.5, 1.0, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::grenade_launcher, false, "", ""},
    {"ricochet_gun",      0.50, {0.09, -0.13, 0.09}, 0.3, 0.1, 0.06, {1.0f, 0.62f, 0.25f}, 0.25f, 4.5f, Weapon::nailgun, false, "muzzle.nailgun", kSlingFire},
    {"pulse_cannon",      0.46, {0.10, -0.14, 0.09}, 1.6, 0.8, 0.14, {1.0f, 0.55f, 0.85f}, 0.5f, 7.0f, Weapon::rocket_launcher, false, "muzzle.rocket", kPulseFire},
    {"heavy_pistol",      0.34, {0.09, -0.11, 0.16}, 1.2, 0.4, 0.1, {1.0f, 0.78f, 0.42f}, 0.35f, 5.5f, Weapon::shotgun, false, "muzzle.nailgun", kHeavyPistolFire},
    {"submachine_gun",    0.42, {0.09, -0.14, 0.09}, 0.35, 0.1, 0.05, {1.0f, 0.70f, 0.35f}, 0.24f, 4.2f, Weapon::nailgun, false, "muzzle.nailgun", kSubmachineFire},
    {"silent_gun",        0.50, {0.10, -0.15, 0.10}, 0.15, 0.1, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::nailgun, false, "muzzle.nailgun", kSilencedFire},
    {"automatic_rifle",   0.58, {0.09, -0.12, 0.09}, 0.35, 0.1, 0.05, {1.0f, 0.70f, 0.35f}, 0.25f, 4.5f, Weapon::nailgun, false, "muzzle.nailgun", kRifleFire},
    {"scoped_rifle",      0.66, {0.09, -0.155, 0.09}, 1.3, 1.2, 0.1, {1.0f, 0.78f, 0.42f}, 0.35f, 5.5f, Weapon::shotgun, false, "muzzle.nailgun", kScopedFire},
    {"night_rifle",       0.46, {0.10, -0.16, 0.10}, 0.4, 0.4, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::shotgun, false, "muzzle.nailgun", kSilencedFire},
    {"flamethrower",      0.60, {0.10, -0.14, 0.09}, 0.1, 0.1, 0.1, {1.0f, 0.55f, 0.18f}, 0.4f, 6.0f, Weapon::beam_gun, false, "", ""},
    {"iron_grenade",      0.20, {0.12, -0.15, 0.20}, 0.5, 0.9, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::grenade_launcher, false, "", ""},
};
// clang-format on

std::span<const WeaponLook> pack_looks() { return kPackLooks; }

// clang-format off
constexpr WeaponLook kToolLooks[] = {
    {"grapple",           0.34, {0.11, -0.17, 0.10}, 0.8, 0.5, 0.0, {0, 0, 0}, 0.0f, 0.0f, Weapon::grenade_launcher, false, "", ""},
};
// clang-format on

std::span<const WeaponLook> tool_looks() { return kToolLooks; }

const WeaponLook* look_named(std::string_view name) {
  for (std::span<const WeaponLook> looks :
       {weapon_looks(), more_looks(), pack_looks(), tool_looks()})
    for (const WeaponLook& look : looks)
      if (look.name == name) return &look;
  return nullptr;
}

const WeaponLook& q2_weapon_look(int w) {
  return kQ2Looks[w >= 0 && w < static_cast<int>(std::size(kQ2Looks)) ? w : 0];
}

const WeaponLook& weapon_look(Weapon w) {
  // A mission pack's weapon: its kind's. Past those (another game's weapon): the first.
  const int k = static_cast<int>(w);
  if (k >= kWeapons && k < kWeapons + static_cast<int>(std::size(kPackKinds)))
    return kLooks[static_cast<size_t>(kPackKinds[static_cast<size_t>(k - kWeapons)])];
  return kLooks[k < kWeapons ? k : 0];
}

bool weapon_of_impulse(int impulse, Weapon& out) {
  if (impulse < 1 || impulse > kWeapons) return false;
  out = static_cast<Weapon>(impulse - 1);
  return true;
}

vm::Mount weapon_mount(const WeaponLook& look, const float lo[3], const float hi[3]) {
  // Where the hand holds a weapon, as shares of its box: a gun by its stock; one held upright
  // (the head up, its edge along -z) by the bottom of its handle.
  constexpr double kGunGrip[3] = {0.5, 0.3, 0.3}, kUprightGrip[3] = {0.5, 0.0, 0.5};
  vm::Mount m;
  m.bounds_frame = 0;        // the rest pose: a swing or a pump does not move the mount
  m.muzzle_negative = true;  // the kit's barrels point along -z once in the engine's frame
  std::copy_n(look.upright ? kUprightGrip : kGunGrip, 3, m.grip);
  if (!look.upright) {
    m.length_m = look.length_m;
  } else if (const double height = hi[1] - lo[1]; height > 0) {
    m.scale = look.length_m / height;  // scaled to its height
  }
  return m;
}

std::string weapon_model_path(const std::string& dir, const WeaponLook& look) {
  const std::string name(look.name);
  std::string built = dir + "/" + name + "/" + name + ".glb";
  std::error_code ec;
  if (std::filesystem::is_regular_file(built, ec)) return built;
  return dir + "/" + name + ".glb";
}

namespace {

// How far from the fingertips back up the arm all goes with the gun, true metres: the closed hand,
// the wrist and the cuff.
constexpr double kHeldArmM = 0.20;
// The share of the way from the shoulder to that cuff that stays with the shoulder whole: the
// upper arm, whose cut end would show in the picture's corner.
constexpr double kUpperShare = 0.4;
// How far under the shoulder it was built from an arm is drawn, true metres, easing to nothing at
// the cuff: a wide lens (110 across at 4:3) sees the sleeve of the built arm along the bottom of
// the picture and, with the gun to a side, a piece of it alone in the corner.
constexpr double kShoulderDropM = 0.10;

// How firmly each vertex of the arms stays with the body (`HeldModel::anchor`): 1 at the shoulder,
// where the look's offset has it from the grip at the model's origin, easing to 0 at the cuff. The
// gun is 0. `source` is the file `out` was read from, its meshes in the same order.
void anchor_arms(vm::HeldModel& out, const ge::assets::Model& source, const WeaponLook& look) {
  const std::vector<float>& at = out.frames[static_cast<size_t>(out.rest)].positions;
  out.anchor.assign(at.size() / 3, 0.0f);
  for (int side = 0; side < 2; ++side) {
    const std::string_view part = side == 0 ? ".hand_r" : ".hand_l";
    std::vector<uint32_t> arm;
    size_t first = 0;
    for (const ge::assets::Mesh& mesh : source.meshes) {
      if (mesh.name.find(part) != std::string::npos)
        for (size_t i = first; i < first + mesh.indices.size() && i < out.indices.size(); ++i)
          arm.push_back(out.indices[i]);
      first += mesh.indices.size();
    }
    const auto from_shoulder = [&](uint32_t v) {
      double sum = 0;
      for (size_t k = 0; k < 3; ++k) {
        const double d =
            at[size_t{v} * 3 + k] - (kShoulderM[side][k] * kBuiltScale - look.offset_m[k]);
        sum += d * d;
      }
      return std::sqrt(sum);
    };
    double reach = 0;
    for (uint32_t v : arm) reach = std::max(reach, from_shoulder(v));
    reach -= kHeldArmM * kBuiltScale;
    if (!(reach > 0)) continue;
    for (uint32_t v : arm)
      out.anchor[v] =
          static_cast<float>(1 - ge::core::smoothstep(kUpperShare, 1.0, from_shoulder(v) / reach));
  }
  // The shoulder lower in every pose: the hands and the gun stay where they are.
  for (vm::HeldFrame& frame : out.frames)
    for (size_t v = 0; v < out.anchor.size(); ++v)
      frame.positions[v * 3 + 1] -=
          static_cast<float>(kShoulderDropM * kBuiltScale) * out.anchor[v];
}

// A thrower's muzzle: its barrel's mouth and not the hook that stands in it, so the cable leaves
// the gun when the hook has. The front-most of what is where it was once the hook is thrown.
void muzzle_behind_hook(vm::HeldModel& m) {
  constexpr float kStays = 0.01f, kDeep = 0.005f;  // m, as drawn
  const std::vector<float>& home = m.frames[static_cast<size_t>(m.rest)].positions;
  const std::vector<float>& thrown =
      m.frames[static_cast<size_t>(run_end(m, vm::find_held_clip(m, "fire")))].positions;
  std::vector<uint32_t> stays;
  float front = -1e9f;
  for (size_t v = 0; v * 3 + 2 < home.size(); ++v) {
    if (std::abs(thrown[v * 3 + 2] - home[v * 3 + 2]) > kStays) continue;
    stays.push_back(static_cast<uint32_t>(v));
    front = std::max(front, home[v * 3 + 2]);
  }
  std::erase_if(stays, [&](uint32_t v) { return home[size_t{v} * 3 + 2] < front - kDeep; });
  if (!stays.empty()) m.muzzle_vertices = std::move(stays);
}

int most_poses(std::string_view clip) { return clip == "reload" ? kReloadPoses : kFirePoses; }

}  // namespace

bool load_weapon_model(const std::string& path, const WeaponLook& look, vm::HeldModel& out,
                       std::string* error, vm::HeldModel* weapon_only) {
  ge::assets::LoadOptions keep;
  keep.keep_textures = true;
  ge::assets::LoadResult r = ge::assets::load_gltf_file(path, keep);
  if (!r.ok) {
    *error = path + ": " + r.error;
    return false;
  }
  out = held_with_runs(r.model, most_poses);
  // The weapon alone, for the mount's box: the hands and arms holding it (nodes named
  // `<name>.hand...`) reach back toward the eye and are not its length.
  ge::assets::Model bare = r.model;
  std::erase_if(bare.meshes, [](const ge::assets::Mesh& m) {
    return m.name.find(".hand") != std::string::npos;
  });
  const bool hands = bare.meshes.size() != r.model.meshes.size() && !bare.meshes.empty();
  vm::HeldModel weapon = vm::held_from_model(hands ? bare : r.model);
  float lo[3], hi[3];
  vm::held_bounds(weapon, lo, hi, 0);
  vm::Mount mount = weapon_mount(look, lo, hi);
  if (hands) {
    // Built round its hands, at its true size: the same scale for every weapon, held at its origin.
    mount.muzzle_negative = true;
    mount.length_m = 0;
    mount.scale = kBuiltScale;
    mount.grip_at_origin = true;
  }
  vm::fit_mount(out, mount, &weapon);
  if (hands) {
    vm::mark_hands(out, r.model, ".hand");
    if (vm::find_held_clip(out, kCatchClip) >= 0) muzzle_behind_hook(out);
    anchor_arms(out, r.model, look);
  }
  if (weapon_only) {
    vm::HeldModel copy = weapon;
    vm::fit_mount(weapon, mount, &copy);
    *weapon_only = std::move(weapon);
  }
  return true;
}

bool load_weapon_models(const std::string& dir, std::vector<vm::HeldModel>& out,
                        std::string* error) {
  const WeaponLook* looks[kWeapons];
  for (size_t i = 0; i < std::size(looks); ++i) looks[i] = &kLooks[i];
  return load_weapon_models(dir, looks, out, error);
}

bool load_weapon_models(const std::string& dir, std::span<const WeaponLook* const> looks,
                        std::vector<vm::HeldModel>& out, std::string* error) {
  out.clear();
  for (const WeaponLook* look : looks) {
    vm::HeldModel m;
    if (!load_weapon_model(weapon_model_path(dir, *look), *look, m, error)) {
      *error += " (the game could not find its view models)";
      return false;
    }
    out.push_back(std::move(m));
  }
  fit_skins(out);
  return true;
}

vm::PlaceRow weapon_row() {
  vm::PlaceRow r = vm::modern_row();
  r.switch_s = 0.12;
  return r;
}

}  // namespace shooters_edge::view
