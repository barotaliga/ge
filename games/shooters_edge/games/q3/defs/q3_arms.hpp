// QUAKE III ARENA'S WEAPONS, AS ANY RULES FIRE THEM: the game's weapons as rows of numbers and
// the steps a shot is made of, in one place, so Quake III Arena's own rules, the client's
// prediction of its own shots and another game's rules wearing these weapons (classic remix) fire
// the same weapons by the same code. Header-only and plain; every operation is a 32-bit float one
// in the order written, so a client that works a spread out from a seed lands its pellets where
// the server's land.
//
// - **A weapon** (`Q3Arm`, `q3_arm`): how its shot is made, the weapon clock a shot adds (the
//   move runs the clock, haste shortens it), a hit's damage (and the machinegun's lesser one in
//   team deathmatch), how far a line reaches, its spread, and how a kill by it is told.
// - **A missile** (`Q3Missile`, `q3_missile`): its speed, its hit's damage, its blast and the
//   blast's radius, how long it lives, whether it falls and bounces.
// - **Where a shot starts** (`q3_muzzle`): the shooter's place raised to the eye and moved 14
//   units along the view, cut to whole units.
// - **The lines**: the gauntlet reaches 32 units, the lightning 768, the rail 8192 through up to
//   four bodies, a bullet and a pellet 131072. A bullet's end (`q3_bullet_end`) is thrown round
//   the aim by the game's own random numbers (`Q3Rand`); the shotgun's eleven pellets
//   (`q3_pellet_ends`) by a seed of 0 to 255 the shot's event carries, from the aim alone, so
//   every client draws the same pattern. An end a client is told is cut to whole units toward
//   the shooter (`q3_snap_towards`), never into the wall it hit.
// - **A missile launched** (`q3_launch`): from the muzzle along the aim (a grenade's aim lifted
//   by 0.2 first; `q3_throw` is the same without the lift), its rate cut to whole units, already
//   50 ms on its way. **Bounced**
//   (`q3_bounce`): turned in the plane it hit; a grenade keeps 0.65 of its speed and comes to
//   rest on a floor once slower than 40.
// - **The damage power** multiplies a shot's damage and blast by 3 (`kQ3QuadFactor`).
// - **Team Arena's weapons** (`kQ3TeamArenaArms`, numbered after the base game's): the nailgun
//   throws 15 nails a shot round the aim, each at a speed of its own; the proximity launcher a
//   mine (aim lifted by 0.2) that sticks where it lands, arms two seconds later and bursts by
//   whoever comes near; the chaingun is a fast bullet with a wide spread. Their means of death
//   come after the base game's, told on Team Arena's wire before the grapple's.
//
// What a hit does to the one it lands on is the body's (q3_body.hpp).
//
// ge:summary Quake III Arena's weapons as any rules fire them: rows, muzzle, spreads, missiles
// ge:keywords q3 q3-arms weapons weapon-rows refire weapon-clock damage spread pellets shotgun
// ge:keywords machinegun railgun rail-hits lightning gauntlet plasma bfg rocket grenade bounce
// ge:keywords missile launch muzzle snap-towards quad-factor means-of-death q3_arm q3_missile
// ge:keywords remix-weapons real-weapons seed pattern q3_rand q3_throw q3_launch
// ge:skill classic shooter
// ge:test tests/classic_q3_arms_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <array>
#include <cstdint>
#include <string_view>

#include "core/libm/libm.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace ge::classic {

// How a death is told: the number an obituary carries.
enum Q3Means : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3MeansUnknown = 0,
  kQ3MeansShotgun,
  kQ3MeansGauntlet,
  kQ3MeansMachinegun,
  kQ3MeansGrenade,
  kQ3MeansGrenadeSplash,
  kQ3MeansRocket,
  kQ3MeansRocketSplash,
  kQ3MeansPlasma,
  kQ3MeansPlasmaSplash,
  kQ3MeansRailgun,
  kQ3MeansLightning,
  kQ3MeansBfg,
  kQ3MeansBfgSplash,
  kQ3MeansWater,
  kQ3MeansSlime,
  kQ3MeansLava,
  kQ3MeansCrush,
  kQ3MeansTelefrag,
  kQ3MeansFalling,
  kQ3MeansSuicide,
  kQ3MeansTargetLaser,
  kQ3MeansTriggerHurt,
  kQ3MeansGrapple,
  // Team Arena's (told before the grapple on its wire: `q3_means_told`).
  kQ3MeansNail,
  kQ3MeansChaingun,
  kQ3MeansProximityMine,
  kQ3MeansKamikaze,
  kQ3MeansJuiced,
  kQ3MeansCount,
};

// The number a means is told to clients by: Team Arena's table puts its five before the grapple.
inline constexpr int32_t q3_means_told(int32_t means, bool team_arena) {
  if (!team_arena || means < kQ3MeansGrapple || means >= kQ3MeansCount) return means;
  return means == kQ3MeansGrapple ? kQ3MeansJuiced : means - 1;
}

// How a weapon's shot is made.
enum class Q3Shot : uint8_t {
  none,
  melee,    // a short line that hits what stands in it, while the attack is held
  bullet,   // one line thrown round the aim
  pellets,  // eleven lines in a seeded pattern
  missile,  // a thing launched on a trajectory
  beam,     // a line that hurts what it ends on
  rail,     // a line through bodies until something solid
  hook,     // the grapple's hook
  nails,    // Team Arena's nailgun: a spread of nails at speeds of their own
  mine,     // Team Arena's proximity launcher: a mine that sticks where it lands
};

struct Q3Arm {
  std::string_view name;  // as the item table names its pickup
  Q3Shot shot = Q3Shot::none;
  int32_t refire_ms = 0;    // the weapon clock a shot adds
  int32_t damage = 0;       // a hit's (a pellet's, a missile's own hit)
  int32_t damage_team = 0;  // the same in team deathmatch
  float reach = 0;          // a line's length, units
  float spread = 0;         // a line's throw; the end moves by up to 16 × this at `reach`
  Q3Means means = kQ3MeansUnknown;
};

// A missile's numbers. Its blast hurts by `blast` at its middle, less by the distance, to nothing
// at `radius`; the one it hits takes `damage` and none of the blast.
struct Q3Missile {
  float speed = 0;  // units a second
  int32_t damage = 0;
  int32_t blast = 0;
  int32_t radius = 0;
  int32_t life_ms = 0;   // it goes off by itself after this
  bool falls = false;    // a gravity trajectory, else a straight one
  bool bounces = false;  // off what takes no damage, keeping `kQ3BounceKeep` of its speed
  Q3Means means = kQ3MeansUnknown;
  Q3Means blast_means = kQ3MeansUnknown;
};

inline constexpr float kQ3LineReach = 8192 * 16;  // a bullet's and a pellet's
inline constexpr float kQ3RailReach = 8192;
inline constexpr float kQ3LightningReach = 768;
inline constexpr float kQ3GauntletReach = 32;
inline constexpr float kQ3BulletSpread = 200;
inline constexpr float kQ3PelletSpread = 700;
inline constexpr int kQ3PelletCount = 11;
inline constexpr int kQ3RailMaxHits = 4;  // bodies a rail passes through
// A rail's trail starts this far to the right of the muzzle and below it, nearer the drawn gun.
inline constexpr float kQ3RailTrailBeside = 4, kQ3RailTrailBelow = -1;
inline constexpr int kQ3LineMaxPasses = 10;         // tries a bullet's or a beam's line is given
inline constexpr float kQ3MuzzleForward = 14;       // the shot's start along the view from the eye
inline constexpr int32_t kQ3MissilePrestepMs = 50;  // a missile is this long on its way at once
inline constexpr float kQ3GrenadeLoft = 0.2f;  // added to a grenade's aim's z before it is thrown
inline constexpr float kQ3BounceKeep = 0.65f;
inline constexpr float kQ3BounceRestSlope = 0.2f;  // a plane's z above this is a floor to rest on
inline constexpr float kQ3BounceRestSpeed = 40;
inline constexpr float kQ3ShotEventReach = 4096;  // the aim a shotgun's event carries, × this
inline constexpr int32_t kQ3QuadFactor = 3;    // the damage power's multiplier (a server setting)
inline constexpr float kQ3HasteRefire = 1.3f;  // haste divides a weapon's clock by this
inline constexpr float kQ3ScoutRefire =
    1.5f;  // Team Arena's scout: its clock, and its speed times this

inline constexpr std::array<Q3Arm, kQ3WeaponCount> kQ3Arms = {{
    {},
    {"Gauntlet", Q3Shot::melee, 400, 50, 50, kQ3GauntletReach, 0, kQ3MeansGauntlet},
    {"Machinegun", Q3Shot::bullet, 100, 7, 5, kQ3LineReach, kQ3BulletSpread, kQ3MeansMachinegun},
    {"Shotgun", Q3Shot::pellets, 1000, 10, 10, kQ3LineReach, kQ3PelletSpread, kQ3MeansShotgun},
    {"Grenade Launcher", Q3Shot::missile, 800, 100, 100, 0, 0, kQ3MeansGrenade},
    {"Rocket Launcher", Q3Shot::missile, 800, 100, 100, 0, 0, kQ3MeansRocket},
    {"Lightning Gun", Q3Shot::beam, 50, 8, 8, kQ3LightningReach, 0, kQ3MeansLightning},
    {"Railgun", Q3Shot::rail, 1500, 100, 100, kQ3RailReach, 0, kQ3MeansRailgun},
    {"Plasma Gun", Q3Shot::missile, 100, 20, 20, 0, 0, kQ3MeansPlasma},
    {"BFG10K", Q3Shot::missile, 200, 100, 100, 0, 0, kQ3MeansBfg},
    {"Grappling Hook", Q3Shot::hook, 400, 0, 0, 0, 0, kQ3MeansGrapple},
}};

// Team Arena's weapons, numbered on from the base game's.
inline constexpr std::array<Q3Arm, kQ3TeamArenaWeaponCount - kQ3WeaponCount> kQ3TeamArenaArms = {{
    {"Nailgun", Q3Shot::nails, 1000, 20, 20, 0, 0, kQ3MeansNail},
    {"Prox Launcher", Q3Shot::mine, 800, 0, 0, 0, 0, kQ3MeansProximityMine},
    {"Chaingun", Q3Shot::bullet, 30, 7, 7, kQ3LineReach, 600, kQ3MeansChaingun},
}};
inline constexpr int kQ3NailCount = 15;
inline constexpr float kQ3NailSpread = 500;
inline constexpr float kQ3NailSpeedLeast = 555, kQ3NailSpeedMore = 1800;  // least + up to more
inline constexpr float kQ3MineLoft = 0.2f;     // added to a mine's aim's z before it is thrown
inline constexpr int32_t kQ3MineArmMs = 2000;  // a mine stuck somewhere arms after this
inline constexpr int32_t kQ3MineFuseMs = 500;  // a mine set off bursts after this
inline constexpr int32_t kQ3MineOnPlayerMs = 10000;  // a mine on a player bursts after this
inline constexpr float kQ3MineBox = 4;               // a stuck mine's half size
inline constexpr float kQ3MineChainGrowth = 1.5f;    // a second mine on a player widens the first

// The row of `weapon` (a Q3Weapon, Team Arena's included); the empty row for a number that is
// none.
inline constexpr const Q3Arm& q3_arm(int32_t weapon) {
  if (weapon >= kQ3WeaponCount && weapon < kQ3TeamArenaWeaponCount)
    return kQ3TeamArenaArms[static_cast<size_t>(weapon - kQ3WeaponCount)];
  return kQ3Arms[weapon > 0 && weapon < kQ3WeaponCount ? static_cast<size_t>(weapon) : 0];
}

// The missile `weapon` launches; a row of zeros for a weapon that launches none.
inline constexpr Q3Missile q3_missile(int32_t weapon) {
  switch (weapon) {
    case kQ3GrenadeLauncher:
      return {700, 100, 100, 150, 2500, true, true, kQ3MeansGrenade, kQ3MeansGrenadeSplash};
    case kQ3RocketLauncher:
      return {900, 100, 100, 120, 15000, false, false, kQ3MeansRocket, kQ3MeansRocketSplash};
    case kQ3PlasmaGun:
      return {2000, 20, 15, 20, 10000, false, false, kQ3MeansPlasma, kQ3MeansPlasmaSplash};
    case kQ3Bfg:
      return {2000, 100, 100, 120, 10000, false, false, kQ3MeansBfg, kQ3MeansBfgSplash};
    case kQ3GrapplingHook:
      return {800, 0, 0, 0, 10000, false, false, kQ3MeansGrapple, kQ3MeansGrapple};
    case kQ3Nailgun:  // each nail's speed is its own (kQ3NailSpeedLeast and more)
      return {kQ3NailSpeedLeast, 20, 0, 0, 10000, false, false, kQ3MeansNail, kQ3MeansNail};
    case kQ3ProxLauncher:
      return {700, 0, 100, 150, 3000, true, false, kQ3MeansProximityMine, kQ3MeansProximityMine};
    default:
      return {};
  }
}

// The weapon clock a shot of `weapon` adds, ms; `haste` is the power that shortens it. A number
// that is no weapon takes the gauntlet's clock.
inline constexpr int32_t q3_refire_ms(int32_t weapon, bool haste = false) {
  const int32_t add = weapon > 0 && weapon < kQ3TeamArenaWeaponCount
                          ? q3_arm(weapon).refire_ms
                          : kQ3Arms[kQ3Gauntlet].refire_ms;
  return haste ? static_cast<int32_t>(static_cast<float>(add) / kQ3HasteRefire) : add;
}

// A whole number toward zero, as the game cuts a place it sends.
inline constexpr float q3_whole(float v) { return static_cast<float>(static_cast<int32_t>(v)); }
inline constexpr ge::shooter::Vec3f q3_whole(ge::shooter::Vec3f v) {
  return {q3_whole(v.x), q3_whole(v.y), q3_whole(v.z)};
}

// `v` cut to whole units, each one toward `to` rather than toward zero: an end cut so never
// lands inside the wall it stopped at.
inline constexpr ge::shooter::Vec3f q3_snap_towards(ge::shooter::Vec3f v, ge::shooter::Vec3f to) {
  ge::shooter::Vec3f out;
  for (int i = 0; i < 3; ++i) {
    const auto whole = static_cast<float>(static_cast<int32_t>(v[i]));
    out[i] = to[i] <= v[i] ? whole : whole + 1;
  }
  return out;
}

// Where a shot starts: `place` (the shooter's place as other players are told it) raised by the
// view height, 14 units along `forward`, cut to whole units.
inline ge::shooter::Vec3f q3_muzzle(ge::shooter::Vec3f place, int32_t view_height,
                                    ge::shooter::Vec3f forward) {
  place.z += static_cast<float>(view_height);
  return q3_whole(ge::shooter::mad(place, kQ3MuzzleForward, forward));
}

// The game's own random numbers: one stream a game, stepped by every draw in the rules.
struct Q3Rand {
  int32_t seed = 0;

  // 0 to 32767.
  constexpr int32_t next() {
    seed = static_cast<int32_t>(69069u * static_cast<uint32_t>(seed) + 1u);
    return seed & 0x7fff;
  }
  // 0 to 1.
  constexpr float unit() { return static_cast<float>(next() & 0x7fff) / 32767.0f; }
  // -1 to 1.
  constexpr float spread() { return 2.0f * (unit() - 0.5f); }
};

// A seeded stream of its own, for a pattern two machines must agree on: -1 to 1 a draw.
inline constexpr float q3_seeded_spread(int32_t& seed) {
  seed = static_cast<int32_t>(69069u * static_cast<uint32_t>(seed) + 1u);
  const float unit = static_cast<float>(seed & 0xffff) / 65536.0f;
  return 2.0f * (unit - 0.5f);
}

// A bullet's end: `kQ3LineReach` along the aim, thrown round it by three draws of `rand`: a turn
// about the aim, then how far up and how far aside along it. `q3_bullet_thrown` takes the turn's
// sine and cosine, for a caller that has its own.
inline ge::shooter::Vec3f q3_bullet_thrown(ge::shooter::Vec3f muzzle,
                                           const ge::shooter::ViewAxes& aim, float spread,
                                           float turn_sin, float turn_cos, Q3Rand& rand) {
  using ge::shooter::mad;
  const float u = turn_sin * rand.spread() * spread * 16;
  const float r = turn_cos * rand.spread() * spread * 16;
  ge::shooter::Vec3f end = mad(muzzle, kQ3LineReach, aim.forward);
  end = mad(end, r, aim.right);
  return mad(end, u, aim.up);
}
inline ge::shooter::Vec3f q3_bullet_end(ge::shooter::Vec3f muzzle, const ge::shooter::ViewAxes& aim,
                                        float spread, Q3Rand& rand) {
  const auto turn = static_cast<double>(rand.unit() * 3.14159265358979323846f * 2.0f);
  return q3_bullet_thrown(muzzle, aim, spread, static_cast<float>(core::libm::sin(turn)),
                          static_cast<float>(core::libm::cos(turn)), rand);
}

// A unit vector at right angles to the unit vector `v`: the axis `v` leans on least, laid into
// `v`'s plane.
inline ge::shooter::Vec3f q3_perpendicular(ge::shooter::Vec3f v) {
  int pos = 0;
  float least = 1.0f;
  for (int i = 0; i < 3; ++i) {
    const float mag = v[i] < 0 ? -v[i] : v[i];
    if (mag < least) {
      pos = i;
      least = mag;
    }
  }
  ge::shooter::Vec3f axis;
  axis[pos] = 1.0f;
  const float inv = 1.0f / ge::shooter::dot(v, v);
  const float d = ge::shooter::dot(v, axis) * inv;
  const ge::shooter::Vec3f n = v * inv;
  ge::shooter::Vec3f out = {axis.x - d * n.x, axis.y - d * n.y, axis.z - d * n.z};
  ge::shooter::normalize(out);
  return out;
}

// What a shotgun's event carries of the aim: `forward × kQ3ShotEventReach`, cut to whole units.
inline ge::shooter::Vec3f q3_shot_event_aim(ge::shooter::Vec3f forward) {
  return q3_whole(forward * kQ3ShotEventReach);
}

// The shotgun's pellets' ends from the event's `origin`, its aim (`q3_shot_event_aim`) and its
// seed: the server's hits and every client's marks.
inline std::array<ge::shooter::Vec3f, kQ3PelletCount> q3_pellet_ends(ge::shooter::Vec3f origin,
                                                                     ge::shooter::Vec3f event_aim,
                                                                     int32_t seed) {
  using ge::shooter::mad;
  ge::shooter::Vec3f forward = event_aim;
  ge::shooter::normalize(forward);
  const ge::shooter::Vec3f right = q3_perpendicular(forward);
  const ge::shooter::Vec3f up = ge::shooter::cross(forward, right);
  std::array<ge::shooter::Vec3f, kQ3PelletCount> ends;
  for (ge::shooter::Vec3f& end : ends) {
    const float r = q3_seeded_spread(seed) * kQ3PelletSpread * 16;
    const float u = q3_seeded_spread(seed) * kQ3PelletSpread * 16;
    end = mad(origin, kQ3LineReach, forward);
    end = mad(end, r, right);
    end = mad(end, u, up);
  }
  return ends;
}

// `weapon`'s missile thrown at `now_ms` from `from` along `aim` just as given (a map's shooter
// throws one so): its trajectory. A weapon that launches none gives a stationary one.
inline Q3Trajectory q3_throw(int32_t weapon, ge::shooter::Vec3f from, ge::shooter::Vec3f aim,
                             int32_t now_ms) {
  const Q3Missile m = q3_missile(weapon);
  Q3Trajectory tr{};
  tr.base[0] = from.x, tr.base[1] = from.y, tr.base[2] = from.z;
  if (m.speed == 0) return tr;
  ge::shooter::normalize(aim);
  const ge::shooter::Vec3f rate = q3_whole(aim * m.speed);
  tr.kind = m.falls ? kQ3TrGravity : kQ3TrLinear;
  tr.time = now_ms - kQ3MissilePrestepMs;
  tr.delta[0] = rate.x, tr.delta[1] = rate.y, tr.delta[2] = rate.z;
  return tr;
}

// `weapon`'s missile launched by a player at `now_ms` from `muzzle` along `aim`: a grenade's aim
// is lifted first, then it is thrown.
inline Q3Trajectory q3_launch(int32_t weapon, ge::shooter::Vec3f muzzle, ge::shooter::Vec3f aim,
                              int32_t now_ms) {
  if (weapon == kQ3GrenadeLauncher && q3_missile(weapon).speed != 0) {
    aim.z += kQ3GrenadeLoft;
    ge::shooter::normalize(aim);
  }
  return q3_throw(weapon, muzzle, aim, now_ms);
}

// A missile bounced off a plane: `tr` turned in the plane at `hit_ms` (the moment within the
// frame it touched), restarted at `now_ms` one unit off the plane from `place` (where the frame's
// trace stopped it). A missile that keeps only part of its speed (`part`) comes to rest at
// `place` on a floor once slower than `kQ3BounceRestSpeed`.
inline Q3Trajectory q3_bounce(const Q3Trajectory& tr, int32_t hit_ms, int32_t now_ms,
                              ge::shooter::Vec3f place, ge::shooter::Vec3f normal, bool part) {
  using ge::shooter::dot;
  const ge::shooter::Vec3f velocity = q3_rate_at(tr, hit_ms);
  const float along = dot(velocity, normal);
  ge::shooter::Vec3f rate = ge::shooter::mad(velocity, -2 * along, normal);
  Q3Trajectory out = tr;
  if (part) {
    rate = rate * kQ3BounceKeep;
    if (normal.z > kQ3BounceRestSlope && ge::shooter::length(rate) < kQ3BounceRestSpeed) {
      out.kind = kQ3TrStationary;
      out.time = 0;
      out.duration = 0;
      out.base[0] = place.x, out.base[1] = place.y, out.base[2] = place.z;
      out.delta[0] = out.delta[1] = out.delta[2] = 0;
      return out;
    }
  }
  place = place + normal;
  out.base[0] = place.x, out.base[1] = place.y, out.base[2] = place.z;
  out.delta[0] = rate.x, out.delta[1] = rate.y, out.delta[2] = rate.z;
  out.time = now_ms;
  return out;
}

// ANOTHER GAME'S BOUNCE, for its grenade fired in these slots (classic remix): the part along the
// plane's normal comes back `rebound` times over less once (1.5: half of it back out), and on a
// floor (a normal's z above `floor`) it rests once slower than `rest`: its speed up the floor's
// normal (`rest_up`) or its whole speed.
struct Q3OtherBounce {
  float rebound = 1.5f;
  float floor = 0.7f;
  float rest = 60;
  bool rest_up = false;
};
inline Q3Trajectory q3_other_bounce(const Q3Trajectory& tr, int32_t hit_ms, int32_t now_ms,
                                    ge::shooter::Vec3f place, ge::shooter::Vec3f normal,
                                    const Q3OtherBounce& rule) {
  using ge::shooter::dot;
  const ge::shooter::Vec3f velocity = q3_rate_at(tr, hit_ms);
  const ge::shooter::Vec3f rate =
      ge::shooter::mad(velocity, -rule.rebound * dot(velocity, normal), normal);
  Q3Trajectory out = tr;
  const float left = rule.rest_up ? rate.z : ge::shooter::length(rate);
  if (normal.z > rule.floor && left < rule.rest) {
    out.kind = kQ3TrStationary;
    out.time = 0;
    out.duration = 0;
    out.base[0] = place.x, out.base[1] = place.y, out.base[2] = place.z;
    out.delta[0] = out.delta[1] = out.delta[2] = 0;
    return out;
  }
  place = place + normal;
  out.base[0] = place.x, out.base[1] = place.y, out.base[2] = place.z;
  out.delta[0] = rate.x, out.delta[1] = rate.y, out.delta[2] = rate.z;
  out.time = now_ms;
  return out;
}

// The moment within a frame a missile touched: the frame ran from `before_ms` to `now_ms` and its
// trace stopped at `fraction`.
inline constexpr int32_t q3_hit_ms(int32_t before_ms, int32_t now_ms, float fraction) {
  return static_cast<int32_t>(static_cast<float>(before_ms) +
                              static_cast<float>(now_ms - before_ms) * fraction);
}

}  // namespace ge::classic
