// Another game's weapons as this game fires them (rtcw_worn_arms.hpp).
//
// ge:summary The rows of Quake's, Quake II's and Quake III Arena's weapons by the part they play
// ge:keywords rtcw classic-remix sv_wear worn-arms weapon-rows part-played
// ge:skill classic shooter
// ge:test tests/rtcw_worn_arms_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"

#include <array>
#include <cstddef>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#endif
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#endif

namespace ge::classic {

namespace {

// The part a weapon plays, whichever release numbers it.
enum Part : uint8_t {
  kNoPart,
  kBlade,
  kPistol,
  kSmallGun,
  kRifle,
  kParatrooper,
  kVenom,
  kGrenade,
  kRocket,
  kArc,
  kGreat,
  kPartCount,
};

struct Plays {
  int32_t weapon;
  Part part;
};
constexpr Plays kSingle[] = {
    {kRtcwWeaponKnife, kBlade},
    {kRtcwWeaponLuger, kPistol},
    {kRtcwWeaponSilencer, kPistol},
    {kRtcwWeaponColt, kPistol},
    {kRtcwWeaponAkimbo, kPistol},
    {kRtcwWeaponMp40, kSmallGun},
    {kRtcwWeaponThompson, kSmallGun},
    {kRtcwWeaponSten, kSmallGun},
    {kRtcwWeaponMauser, kRifle},
    {kRtcwWeaponGarand, kRifle},
    {kRtcwWeaponSniperrifle, kRifle},
    {kRtcwWeaponSnooperscope, kRifle},
    {kRtcwWeaponFg42, kParatrooper},
    {kRtcwWeaponFg42scope, kParatrooper},
    {kRtcwWeaponVenom, kVenom},
    {kRtcwWeaponGrenadeLauncher, kGrenade},
    {kRtcwWeaponGrenadePineapple, kGrenade},
    {kRtcwWeaponPanzerfaust, kRocket},
    {kRtcwWeaponTesla, kGreat},
    {kRtcwWeaponFlamethrower, kArc},
};
constexpr Plays kMulti[] = {
    {kRtcwMpWeaponKnife, kBlade},
    {kRtcwMpWeaponLuger, kPistol},
    {kRtcwMpWeaponSilencer, kPistol},
    {kRtcwMpWeaponColt, kPistol},
    {kRtcwMpWeaponAkimbo, kPistol},
    {kRtcwMpWeaponMp40, kSmallGun},
    {kRtcwMpWeaponThompson, kSmallGun},
    {kRtcwMpWeaponSten, kSmallGun},
    {kRtcwMpWeaponMauser, kRifle},
    {kRtcwMpWeaponGarand, kRifle},
    {kRtcwMpWeaponSniperrifle, kRifle},
    {kRtcwMpWeaponSnooperscope, kRifle},
    {kRtcwMpWeaponFg42, kParatrooper},
    {kRtcwMpWeaponFg42scope, kParatrooper},
    {kRtcwMpWeaponVenom, kVenom},
    {kRtcwMpWeaponGrenadeLauncher, kGrenade},
    {kRtcwMpWeaponGrenadePineapple, kGrenade},
    {kRtcwMpWeaponPanzerfaust, kRocket},
    {kRtcwMpWeaponTesla, kGreat},
    {kRtcwMpWeaponFlamethrower, kArc},
};

using Arms = std::array<RtcwWornArm, kPartCount>;

#if SE_BUILT_Q1 || SE_BUILT_Q2
constexpr int32_t whole(float v) {  // the nearest, for what is never below 0
  const float up = v + 0.5f;
  return static_cast<int32_t>(up);
}
constexpr int32_t ms(float seconds) { return whole(seconds * 1000); }
#endif

#if SE_BUILT_Q1 || SE_BUILT_Q2 || SE_BUILT_Q3
// What flies straight, and bursts only if `bursting` says so.
constexpr RtcwCharge straight(float speed) {
  RtcwCharge c;
  c.thrown = false;
  c.inert = true;
  c.speed = speed;
  return c;
}
// A blast of `points`, each unit away taking `fades` of them (0: evenly down to nothing).
constexpr RtcwCharge bursting(RtcwCharge c, int32_t points, float reach, float fades) {
  c.name = c.thrown ? "grenade" : "rocket";
  c.inert = points <= 0;
  c.blast = points;
  c.reach = reach;
  c.fades = fades;
  return c;
}
constexpr RtcwCharge lobbed(float speed) {
  RtcwCharge c;
  c.thrown = c.touchy = true;
  c.speed = speed;
  return c;
}
#endif

#if SE_BUILT_Q1 || SE_BUILT_Q2
constexpr float kHalfAUnit = 0.5f;  // of a point, lost for each unit from a blast's middle
#endif

#if SE_BUILT_Q1
// The rounds and the time each takes, in the order of `Q1ArmId`: the arsenal's rows, which sit
// above this layer, hold the same, and the test compares them.
struct QuakePace {
  int32_t cost, gap_ms;
};
constexpr QuakePace kQuakePaces[kQ1ArmCount] = {{0, 500}, {1, 500}, {2, 700}, {1, 100},
                                                {2, 100}, {1, 600}, {1, 800}, {1, 100}};
constexpr RtcwWornArm of_quake(Q1ArmId id, std::string_view name) {
  const QuakePace pace = kQuakePaces[static_cast<size_t>(id)];
  RtcwWornArm a;
  a.name = name;
  a.of = RtcwWornOf::kQuake;
  a.number = static_cast<int32_t>(id);
  a.gap_ms = pace.gap_ms;
  a.cost = pace.cost;
  a.damage = whole(kQ1ArmDamage[static_cast<size_t>(id)]);
  return a;
}
constexpr RtcwWornArm quake_pellets(Q1ArmId id, std::string_view name, int32_t lines, float across,
                                    float up) {
  RtcwWornArm a = of_quake(id, name);
  a.lines = lines;
  a.across = across;
  a.up = up;
  a.reach = kQ1PelletReach;
  return a;
}
constexpr RtcwWornArm quake_sent(Q1ArmId id, std::string_view name, const RtcwCharge& charge,
                                 float life_s) {
  RtcwWornArm a = of_quake(id, name);
  a.shot = RtcwWornShot::kSent;
  a.charge = charge;
  a.strike = a.damage;
  a.burns_ms = ms(life_s);
  return a;
}
constexpr Arms quake() {
  constexpr float kPastPoints = 40;  // a blast reaches this much further than its points
  Arms all;
  RtcwWornArm& axe = all[kBlade] = of_quake(Q1ArmId::axe, "axe");
  axe.shot = RtcwWornShot::kCut;
  axe.reach = kQ1AxeReach;
  axe.waits_ms = ms(kQ1AxeDelay);
  all[kPistol] =
      quake_pellets(Q1ArmId::shotgun, "shotgun", kQ1ShotgunPellets, kQ1ShotgunAcross, kQ1ShotgunUp);
  all[kSmallGun] = quake_pellets(Q1ArmId::super_shotgun, "super shotgun", kQ1SuperPellets,
                                 kQ1SuperAcross, kQ1SuperUp);
  all[kRifle] = all[kParatrooper] =
      quake_sent(Q1ArmId::nailgun, "nailgun", straight(kQ1SpikeSpeed), kQ1SpikeLife);
  all[kVenom] =
      quake_sent(Q1ArmId::super_nailgun, "super nailgun", straight(kQ1SpikeSpeed), kQ1SpikeLife);
  RtcwWornArm& grenade = all[kGrenade] =
      quake_sent(Q1ArmId::grenade_launcher, "grenade launcher",
                 bursting(lobbed(kQ1GrenadeSpeed), whole(kQ1GrenadeSplash),
                          kQ1GrenadeSplash + kPastPoints, kHalfAUnit),
                 kQ1GrenadeFuse);
  // It does nothing by touching but burst there.
  grenade.strike = grenade.charge.blast;
  grenade.lift = kQ1GrenadeLift;
  grenade.scatter = kQ1GrenadeScatter;
  RtcwWornArm& rocket = all[kRocket] =
      quake_sent(Q1ArmId::rocket_launcher, "rocket launcher",
                 bursting(straight(kQ1RocketSpeed), whole(kQ1RocketSplash),
                          kQ1RocketSplash + kPastPoints, kHalfAUnit),
                 kQ1RocketLife);
  rocket.luck = whole(kQ1RocketHitExtra);
  RtcwWornArm& arc = all[kArc] = of_quake(Q1ArmId::lightning, "lightning gun");
  arc.reach = kQ1BeamReach;
  arc.let_go = whole(kQ1DischargePerCell);
  all[kGreat] = arc;
  return all;
}
#endif

#if SE_BUILT_Q2
constexpr RtcwWornArm of_quake2(Q2ArmId id, std::string_view name, bool match) {
  constexpr int32_t kFrameMs = 100;
  const Q2Arm& own = q2_arm(id);
  RtcwWornArm a;
  a.name = name;
  a.of = RtcwWornOf::kQuake2;
  a.number = static_cast<int32_t>(id);
  a.gap_ms = own.held != Q2Held::once
                 ? kFrameMs
                 : kFrameMs * (own.frames.last_fire - own.frames.last_activate + 1);
  a.cost = own.per_shot;
  if (own.held != Q2Held::once) a.run = static_cast<int32_t>(id);
  // The press starts the fire run; most weapons fire on its first frame.
  else
    a.waits_ms = kFrameMs * (own.frames.fire_from - own.frames.last_activate - 1);
  // A frame of the raise and one to be ready; a frame of the put-away.
  a.up_ms = kFrameMs * (own.frames.last_activate + 1);
  a.down_ms = kFrameMs * (own.frames.last_deactivate - own.frames.last_idle);
  a.damage = match ? own.damage_dm : own.damage_sp;
  a.reach = kQ2ShotRange;
  return a;
}
constexpr void strays2(RtcwWornArm& a, int32_t lines, float across, float up) {
  a.lines = lines;
  a.across = across / kQ2ShotRange;
  a.up = up / kQ2ShotRange;
}
constexpr void sends2(RtcwWornArm& a, const RtcwCharge& charge, float life_s) {
  a.shot = RtcwWornShot::kSent;
  a.charge = charge;
  a.strike = a.damage;
  a.burns_ms = ms(life_s);
}
constexpr Arms quake2(bool match) {
  constexpr float kBallLife = 20, kBallSweeps = 1000;  // seconds, and units about where it bursts
  Arms all;
  sends2(all[kBlade] = of_quake2(Q2ArmId::blaster, "blaster", match), straight(kQ2BoltSpeed),
         kQ2BoltLife);
  strays2(all[kPistol] = of_quake2(Q2ArmId::shotgun, "shotgun", match), kQ2ShotgunPellets,
          kQ2ShotgunSpreadH, kQ2ShotgunSpreadV);
  strays2(all[kSmallGun] = of_quake2(Q2ArmId::machinegun, "machinegun", match), 1, kQ2BulletSpreadH,
          kQ2BulletSpreadV);
  all[kRifle] = of_quake2(Q2ArmId::railgun, "railgun", match);
  RtcwWornArm& wide = all[kParatrooper] = of_quake2(Q2ArmId::super_shotgun, "super shotgun", match);
  strays2(wide, 2 * kQ2SuperHalfPellets, kQ2SuperSpreadH, kQ2SuperSpreadV);
  wide.apart = kQ2SuperTurn;
  // Three rounds go in each tenth of a second once it is up to speed; its run says how many do.
  constexpr int32_t kAtSpeed = 3;
  RtcwWornArm& chain = all[kVenom] = of_quake2(Q2ArmId::chaingun, "chaingun", match);
  strays2(chain, kAtSpeed, kQ2BulletSpreadH, kQ2BulletSpreadV);
  chain.cost *= kAtSpeed;
  RtcwWornArm& grenade = all[kGrenade] =
      of_quake2(Q2ArmId::grenade_launcher, "grenade launcher", match);
  sends2(grenade, bursting(lobbed(kQ2GrenadeSpeed), grenade.damage, kQ2GrenadeRadius, kHalfAUnit),
         kQ2GrenadeFuse);
  grenade.lift = kQ2GrenadeLift;
  grenade.scatter = kQ2GrenadeScatter;
  RtcwWornArm& rocket = all[kRocket] =
      of_quake2(Q2ArmId::rocket_launcher, "rocket launcher", match);
  sends2(rocket, bursting(straight(kQ2RocketSpeed), kQ2RocketSplash, kQ2RocketRadius, kHalfAUnit),
         kQ2RocketLife);
  rocket.luck = kQ2RocketExtra;
  sends2(all[kArc] = of_quake2(Q2ArmId::hyperblaster, "hyperblaster", match),
         straight(kQ2BoltSpeed), kQ2BoltLife);
  // Its ball bursts for one number where it meets a wall or a body, whichever rules are played.
  RtcwWornArm& great = all[kGreat] = of_quake2(Q2ArmId::bfg, "bfg10k", match);
  RtcwCharge ball = bursting(straight(kQ2BfgSpeed), kQ2BfgSplash, kQ2BfgRadius, kHalfAUnit);
  ball.rays = match ? kQ2BfgLaserDm : kQ2BfgLaserSp;
  ball.rays_reach = kQ2BfgLaserReach;
  ball.sweeps = great.damage;
  ball.sweeps_reach = kBallSweeps;
  sends2(great, ball, kBallLife);
  great.strike = kQ2BfgSplash;
  return all;
}
#endif

#if SE_BUILT_Q3
constexpr RtcwWornArm of_arena(int32_t weapon, std::string_view name, bool match) {
  constexpr float kStep = 16;  // a line's end moves by this many of its spread at the most
  const Q3Arm& own = q3_arm(weapon);
  RtcwWornArm a;
  a.name = name;
  a.of = RtcwWornOf::kQuake3;
  a.number = weapon;
  a.gap_ms = own.refire_ms;
  a.cost = weapon == kQ3Gauntlet ? 0 : 1;
  a.damage = match ? own.damage_team : own.damage;  // a match is one of teams
  a.reach = own.reach;
  if (own.reach > 0) a.across = a.up = own.spread * kStep / own.reach;
  if (own.shot == Q3Shot::melee) a.shot = RtcwWornShot::kCut;
  if (own.shot == Q3Shot::pellets) a.lines = kQ3PelletCount;
  if (own.shot != Q3Shot::missile) return a;
  const Q3Missile flies = q3_missile(weapon);
  a.shot = RtcwWornShot::kSent;
  a.charge = bursting(flies.falls ? lobbed(flies.speed) : straight(flies.speed), flies.blast,
                      static_cast<float>(flies.radius), 0);
  if (weapon == kQ3PlasmaGun) a.charge.name = {};  // nobody runs from a drop of it
  a.strike = flies.damage;
  a.loft = flies.falls ? kQ3GrenadeLoft : 0;
  a.burns_ms = flies.life_ms;
  return a;
}
constexpr Arms arena(bool match) {
  Arms all;
  all[kBlade] = of_arena(kQ3Gauntlet, "gauntlet", match);
  all[kPistol] = all[kSmallGun] = of_arena(kQ3Machinegun, "machinegun", match);
  all[kRifle] = of_arena(kQ3Railgun, "railgun", match);
  all[kParatrooper] = of_arena(kQ3Shotgun, "shotgun", match);
  all[kVenom] = of_arena(kQ3PlasmaGun, "plasma gun", match);
  all[kGrenade] = of_arena(kQ3GrenadeLauncher, "grenade launcher", match);
  all[kRocket] = of_arena(kQ3RocketLauncher, "rocket launcher", match);
  all[kArc] = of_arena(kQ3LightningGun, "lightning gun", match);
  all[kGreat] = of_arena(kQ3Bfg, "bfg10k", match);
  return all;
}
#endif

}  // namespace

struct RtcwWorn {
  std::string_view id;
  RtcwRelease release = RtcwRelease::kSingle;
  // By the release's weapon number, each with its own charge, which carries that number.
  std::array<RtcwWornArm, kRtcwMpWeaponCount> arms;
};

namespace {

constexpr size_t kMostWorn = 6;
struct AllWorn {
  std::array<RtcwWorn, kMostWorn> worn;
  size_t count = 0;

  template <size_t N>
  void add(std::string_view id, RtcwRelease release, const Plays (&plays)[N], const Arms& arms) {
    const bool single = release == RtcwRelease::kSingle;
    RtcwWorn& w = worn[count++];
    w.id = id;
    w.release = release;
    for (const Plays& p : plays) {
      RtcwWornArm& a = w.arms[static_cast<size_t>(p.weapon)] = arms[p.part];
      a.charge.weapon = p.weapon;
      // Whoever it kills was killed by what was in the hands.
      a.charge.strike_death = a.charge.burst_death =
          single ? rtcw_sp_weapon(p.weapon).death : rtcw_mp_weapon(p.weapon).death;
      const RtcwCharge* own = single ? rtcw_sp_charge(p.weapon) : rtcw_mp_charge(p.weapon);
      if (own != nullptr) a.charge.burst_death = own->burst_death;
    }
  }

  AllWorn() {
    [[maybe_unused]] const auto both = [this](std::string_view id, const Arms& single,
                                              const Arms& match) {
      add(id, RtcwRelease::kSingle, kSingle, single);
      add(id, RtcwRelease::kMulti, kMulti, match);
    };
#if SE_BUILT_Q1
    both("q1", quake(), quake());
#endif
#if SE_BUILT_Q2
    both("q2", quake2(false), quake2(true));
#endif
#if SE_BUILT_Q3
    both("q3", arena(false), arena(true));
#endif
  }
};

const AllWorn& all_worn() {
  static const AllWorn all;
  return all;
}

}  // namespace

const RtcwWorn* rtcw_worn(std::string_view id, RtcwRelease release) {
  if (id.empty()) return nullptr;
  for (const RtcwWorn& w : all_worn().worn)
    if (w.id == id && w.release == release) return &w;
  return nullptr;
}

std::string_view rtcw_worn_id(const RtcwWorn& worn) { return worn.id; }

const RtcwWornArm* rtcw_worn_arm(const RtcwWorn* worn, int32_t weapon) {
  if (worn == nullptr || weapon <= 0 || weapon >= kRtcwMpWeaponCount) return nullptr;
  const RtcwWornArm& a = worn->arms[static_cast<size_t>(weapon)];
  return a.gap_ms > 0 ? &a : nullptr;
}

int32_t rtcw_worn_charge_number(const RtcwCharge* charge) {
  int32_t number = kRtcwWornCharges;
  for (const RtcwWorn& w : all_worn().worn)
    for (const RtcwWornArm& a : w.arms) {
      if (&a.charge == charge) return number;
      ++number;
    }
  return 0;
}

const RtcwCharge* rtcw_worn_charge(int32_t number) {
  const int32_t place = number - kRtcwWornCharges;
  if (place < 0 || place >= static_cast<int32_t>(kMostWorn) * kRtcwMpWeaponCount) return nullptr;
  const RtcwWorn& w = all_worn().worn[static_cast<size_t>(place / kRtcwMpWeaponCount)];
  const RtcwWornArm& a = w.arms[static_cast<size_t>(place % kRtcwMpWeaponCount)];
  return a.shot == RtcwWornShot::kSent && a.gap_ms > 0 ? &a.charge : nullptr;
}

}  // namespace ge::classic
