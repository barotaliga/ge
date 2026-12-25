// Quake's and Quake II's monsters in the place of this game's enemies (rtcw_worn_casts.hpp).
//
// ge:summary Which older game's monster stands for which character, its row and how it decides
// ge:keywords rtcw classic-remix sv_monsters worn-casts guest-table guest-attacks stand-in
// ge:skill classic shooter
// ge:test tests/rtcw_worn_casts_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_worn_casts.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_monster_kinds.hpp"
#include "shooters_edge/q1/defs/q1_monster_mind.hpp"
#include "shooters_edge/q1/defs/q1_muzzles.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_arms.hpp"
#include "shooters_edge/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/q2/defs/q2_monster_mind.hpp"
#include "shooters_edge/q2/defs/q2_monster_pain_rules.hpp"
#include "shooters_edge/q2/defs/q2_monster_poses.hpp"
#include "shooters_edge/q2/defs/q2_muzzles.hpp"
#endif

namespace ge::classic {

namespace {

using Who = RtcwCastCharacter;

// Who stands for whom: the first row that fits. `weapon` narrows a row to one gun, or is 0.
struct Stands {
  std::string_view game;
  std::string_view guest;
  Who character;
  int32_t weapon = 0;
};
constexpr Stands kStands[] = {
    {"q1", "monster_army", Who::kSoldier},
    {"q1", "monster_enforcer", Who::kEliteGuard},
    {"q1", "monster_hell_knight", Who::kBlackGuard},
    {"q1", "monster_ogre", Who::kVenom},
    {"q1", "monster_army", Who::kFrogman},
    {"q1", "monster_zombie", Who::kZombie},
    {"q1", "monster_knight", Who::kWarriorZombie},
    {"q1", "monster_demon1", Who::kLoper},
    {"q1", "monster_shambler", Who::kProtosoldier},
    {"q1", "monster_shambler", Who::kSuperSoldier},
    {"q2", "monster_soldier_light", Who::kSoldier, kRtcwWeaponLuger},
    {"q2", "monster_soldier", Who::kSoldier, kRtcwWeaponMauser},
    {"q2", "monster_soldier", Who::kSoldier, kRtcwWeaponSniperrifle},
    {"q2", "monster_soldier_ss", Who::kSoldier},
    {"q2", "monster_soldier_light", Who::kFrogman},
    {"q2", "monster_infantry", Who::kEliteGuard},
    {"q2", "monster_gunner", Who::kBlackGuard},
    {"q2", "monster_chick", Who::kVenom},
    {"q2", "monster_soldier_light", Who::kZombie},
    {"q2", "monster_parasite", Who::kWarriorZombie},
    {"q2", "monster_mutant", Who::kLoper},
    {"q2", "monster_gladiator", Who::kProtosoldier},
    {"q2", "monster_tank", Who::kSuperSoldier},
};

using Guests = std::vector<RtcwGuest>;

#if SE_BUILT_Q2

namespace ro = roster;

// What the rosters leave to their own games: what is heard and what flies, by the attack's number.
struct Voiced {
  std::string_view guest, cry, shot, model;
  int32_t attack;
  int32_t flash = 0;  // Quake II's place for the gun (q2_muzzles.hpp)
};
constexpr std::string_view kBolt = "models/objects/laser/tris.md2";
constexpr std::string_view kGrenade = "models/objects/grenade/tris.md2";
constexpr std::string_view kRocket = "models/objects/rocket/tris.md2";
constexpr Voiced kVoiced[] = {
    {"monster_army", "", "soldier/sattck1.wav", "", 2},
    {"monster_enforcer", "", "enforcer/enfire.wav", "progs/laser.mdl", 2},
    {"monster_hell_knight", "hknight/slash1.wav", "", "", 0},
    {"monster_hell_knight", "", "hknight/attack1.wav", "progs/k_spike.mdl", 2},
    {"monster_ogre", "ogre/ogsawatk.wav", "", "", 0},
    {"monster_ogre", "", "weapons/grenade.wav", "progs/grenade.mdl", 2},
    {"monster_zombie", "", "zombie/z_shot1.wav", "progs/zom_gib.mdl", 2},
    {"monster_knight", "knight/sword1.wav", "", "", 0},
    {"monster_demon1", "", "demon/dhit2.wav", "", 0},
    {"monster_demon1", "demon/djump.wav", "", "", 2},
    {"monster_shambler", "shambler/melee1.wav", "shambler/smack.wav", "", 0},
    {"monster_shambler", "shambler/sattck1.wav", "shambler/sboom.wav", "", 2},
    {"monster_soldier_light", "", "soldier/solatck2.wav", kBolt, 2, 39},
    {"monster_soldier", "", "soldier/solatck1.wav", "", 2, 41},
    {"monster_soldier_ss", "", "soldier/solatck3.wav", "", 2, 43},
    {"monster_infantry", "", "infantry/melee2.wav", "", 0},
    {"monster_infantry", "infantry/infatck3.wav", "infantry/infatck1.wav", "", 2, 26},
    {"monster_gunner", "gunner/gunatck1.wav", "gunner/gunatck2.wav", "", 2, 45},
    {"monster_gunner", "", "gunner/gunatck3.wav", kGrenade, 3, 53},
    {"monster_chick", "", "chick/chkatck3.wav", "", 0},
    {"monster_chick", "chick/chkatck1.wav", "chick/chkatck2.wav", kRocket, 2, 57},
    {"monster_parasite", "parasite/paratck1.wav", "", "", 2},
    {"monster_mutant", "", "mutant/mutatck2.wav", "", 0},
    {"monster_mutant", "mutant/mutsght1.wav", "", "", 2},
    {"monster_gladiator", "gladiator/melee1.wav", "gladiator/melee2.wav", "", 0},
    {"monster_gladiator", "", "gladiator/railgun.wav", "", 2, 61},
    {"monster_tank", "", "tank/tnkatck3.wav", kBolt, 2, 1},
    {"monster_tank", "", "tank/tnkatck1.wav", kRocket, 3, 23},
    {"monster_tank", "", "tank/tnkatk2a.wav", "", 4, 4},
};

constexpr std::string_view text(const char* t) { return t == nullptr ? "" : t; }
constexpr int32_t whole(float v) {  // the nearest, for what is never below 0
  const float up = v + 0.5f;
  return static_cast<int32_t>(up);
}
constexpr int32_t ms(float seconds) { return whole(seconds * 1000); }

constexpr int32_t kFrameMs = 100;
constexpr float kFar = 8192;  // the rosters give a spread at this distance

// It bursts, marks and kills as what this game's `weapon` sends does.
void goes_as(RtcwCharge& c, int32_t weapon) {
  c.weapon = weapon;
  if (const RtcwCharge* own = rtcw_sp_charge(weapon); own != nullptr)
    c.burst_death = own->burst_death, c.strike_death = own->strike_death;
  if (c.strike_death == kRtcwDeathUnknown) c.strike_death = c.burst_death;
}

RtcwCharge charge_of(const ro::Attack& a, bool quake) {
  constexpr float kHalfAUnit = 0.5f, kPast = 40, kRocketPast = 20;
  RtcwCharge c;
  c.speed = a.speed;
  c.fades = kHalfAUnit;
  c.weapon = kRtcwWeaponLuger;
  c.strike_death = c.burst_death = kRtcwDeathMachinegun;
  const auto blast = static_cast<float>(a.damage);
  switch (a.fire) {
    case ro::Fire::grenade:
      c.touchy = true;
      if (quake && a.damage < 20) {  // the walking dead's own flesh: it only strikes
        c.inert = true;
        break;
      }
      goes_as(c, kRtcwWeaponGrenadeLauncher);
      c.name = "grenade";
      c.blast = a.damage;
      c.reach = blast + kPast;
      break;
    case ro::Fire::rockets:
      goes_as(c, kRtcwWeaponPanzerfaust);
      c.name = "rocket";
      c.thrown = false;
      c.blast = a.damage;
      c.reach = blast + kRocketPast;
      break;
    default:  // a bolt
      c.thrown = false;
      c.inert = true;
      break;
  }
  return c;
}

// How what the rosters name strikes; what is not here does nothing of its own.
struct Strikes {
  ro::Fire fire;
  RtcwGuestHit hit;
};
constexpr Strikes kStrikes[] = {
    {ro::Fire::club, RtcwGuestHit::kBlow},    {ro::Fire::leap, RtcwGuestHit::kLeap},
    {ro::Fire::bolt, RtcwGuestHit::kSent},    {ro::Fire::grenade, RtcwGuestHit::kSent},
    {ro::Fire::rockets, RtcwGuestHit::kSent}, {ro::Fire::pellets, RtcwGuestHit::kLines},
    {ro::Fire::burst, RtcwGuestHit::kLines},  {ro::Fire::guns, RtcwGuestHit::kLines},
    {ro::Fire::rail, RtcwGuestHit::kLines},   {ro::Fire::zap, RtcwGuestHit::kLines},
    {ro::Fire::drain, RtcwGuestHit::kLines},
};

// Its blows or shots in a loop of `loop` seconds.
constexpr int32_t shots_in(float loop, float every) {
  if (every <= 0) return 1;
  constexpr float kBarely = 0.99f;  // what falls on the loop's end itself is not in it
  return std::max(1, static_cast<int32_t>(loop / every + kBarely));
}

RtcwGuestAttack attack_of(const ro::Attack& a, bool quake) {
  RtcwGuestAttack to;
  if (const auto* how = std::ranges::find(kStrikes, a.fire, &Strikes::fire);
      how != std::end(kStrikes))
    to.hit = how->hit;
  if (to.hit == RtcwGuestHit::kNone) return to;
  to.least = a.damage, to.most = std::max(a.damage, a.damage_max);
  to.kick = a.kick;
  to.lines = a.fire == ro::Fire::pellets ? a.count : 1;
  to.aim_across = a.aim_h / kFar, to.aim_up = a.aim_v / kFar;
  to.across = a.h / kFar, to.up = a.v / kFar;
  to.windup_ms = ms(a.windup), to.recover_ms = ms(a.recover);
  to.pierces = a.fire == ro::Fire::rail && !quake;
  to.bolt = a.fire == ro::Fire::rail && quake;
  if (a.every > 0) {
    to.every_ms = ms(a.every);
    to.shots_least = to.shots_most = a.shots > 0 ? a.shots : shots_in(a.loop, a.every);
    to.loop_ms = ms(a.loop);
    if (a.again_loop > 0) to.again_shots = shots_in(a.again_loop, a.every);
  } else if (a.fire == ro::Fire::burst) {
    to.every_ms = kFrameMs;
    to.shots_least = whole(a.burst_min * 10), to.shots_most = whole(a.burst_max * 10);
  }
  if (a.fire == ro::Fire::drain) {
    // its tongue: a bite each of its frames while it holds
    constexpr float kTongue = 256;
    constexpr int32_t kHolds = 10;
    to.reach = kTongue;
    to.bolt = true;
    to.least = to.most = a.damage_max;
    to.every_ms = kFrameMs;
    to.shots_least = to.shots_most = kHolds;
    to.muzzle = {kQ2ParasiteMouth.ahead, kQ2ParasiteMouth.right, kQ2ParasiteMouth.up};
  }
  to.again = a.again, to.again_most = a.again_max, to.again_skill = a.again_skill;
  to.closest = a.closest;
  to.lead_s = a.lead;
  to.early_ms = ms(a.remember);
  to.follow = a.follow;
  if (to.hit == RtcwGuestHit::kSent) to.charge = charge_of(a, quake);
  if (a.fire == ro::Fire::grenade) to.lift = kQ2GrenadeLift;  // both games throw them so
  if (a.fire == ro::Fire::leap) {
    to.charge.speed = a.speed;
    to.lift = a.rise;
  }
  return to;
}

RtcwGuestRun run_of(const SqSpan& s) {
  if (s.none()) return {};
  return {s.first, s.last};
}

// What Quake keeps for its own monsters over the shared row.
void quakes_own([[maybe_unused]] RtcwGuest& g) {
#if SE_BUILT_Q1
  const Q1MonsterKind* own = q1_monster(g.name);
  if (own == nullptr) return;
  std::copy(own->sight.begin(), own->sight.end(), g.sights.begin());
  g.gibbed = own->gib_noise;
  const Q1ShotPlace gun = q1_muzzle(g.name);
  if (gun.known)
    for (int32_t i = kRtcwGuestBlows; i < kRtcwGuestAttacks; ++i)
      g.attacks[static_cast<size_t>(i)].muzzle = {gun.at.ahead, gun.at.right, gun.at.up};
  if (g.name != "monster_zombie") return;
  // It has no death of its own: it goes down as it does in Quake and does not get up again.
  g.falls[0] = {162, 172};
  g.rises = {173, 191};
  g.deaths[0] = "zombie/z_fall.wav";
#endif
}

RtcwGuest guest_of(std::string_view game, std::string_view name) {
  RtcwGuest g;
  const int row = ro::kind_named(name, Q2Pack::base);
  if (row < 0) return g;
  const ro::Kind& k = ro::kKinds[static_cast<size_t>(row)];
  const bool quake = game == "q1";
  g.name = name, g.game = game, g.model = text(k.model);
  g.sights[0] = text(k.sight), g.pains[0] = text(k.pain), g.deaths[0] = text(k.death);
  g.health = k.health, g.gib = k.gib, g.skin = k.skin;
  g.walk = k.walk, g.run = k.run;
  g.floor = k.mins.z;
  for (size_t i = 0; i < 2; ++i) g.attacks[i] = attack_of(k.melee[i], quake);
  for (size_t i = 0; i < 3; ++i) g.attacks[2 + i] = attack_of(k.missile[i], quake);
  for (const Voiced& v : kVoiced) {
    if (v.guest != name) continue;
    RtcwGuestAttack& a = g.attacks[static_cast<size_t>(v.attack)];
    a.cry = v.cry, a.shot = v.shot, a.model = v.model;
    if (v.flash == 0) continue;
    const Q2Muzzle at = q2_muzzle(v.flash);
    a.muzzle = {at.ahead, at.right, at.up};
  }
  for (const SqMonsterPoses& p : kSqMonsterPoses) {
    if (name != p.classname) continue;
    g.stand = run_of(p.stand), g.walks = run_of(p.walk), g.runs = run_of(p.run);
    for (size_t i = 0; i < g.attacks.size(); ++i) {
      g.attacks[i].run = run_of(p.attack[i][0]);
      g.attacks[i].held = p.hold[i];
    }
    for (size_t i = 0; i < g.flinches.size(); ++i) g.flinches[i] = run_of(p.pain[i]);
    for (size_t i = 0; i < g.falls.size(); ++i) g.falls[i] = run_of(p.death[i]);
  }
  if (quake) quakes_own(g);
  return g;
}

Guests all_guests() {
  Guests all(1);  // 0 is none
  for (const Stands& s : kStands) {
    if (std::ranges::any_of(all, [&](const RtcwGuest& g) { return g.name == s.guest; })) continue;
    RtcwGuest g = guest_of(s.game, s.guest);
    if (g.health > 0) all.push_back(g);
  }
  return all;
}

const ro::Kind& kind_of(const RtcwGuest& g) {
  return ro::kKinds[static_cast<size_t>(std::max(0, ro::kind_named(g.name, Q2Pack::base)))];
}

int32_t refire_ms(double roll) {
  constexpr double kMostMs = q2_mind::kRefire * 1000;
  return static_cast<int32_t>(roll * kMostMs);
}

// Quake II's choice.
int32_t picks_q2(const RtcwGuest& g, const RtcwGuestView& v, core::Rng& dice, int32_t& wait_ms) {
  const ro::Kind& k = kind_of(g);
  const auto roll = [&dice] { return core::next(dice); };
  const q2_mind::Range range = q2_mind::range_of(v.away);
  const bool has_blow = g.attacks[0].hit != RtcwGuestHit::kNone;
  if (range == q2_mind::Range::melee && has_blow) {
    if (!v.faces || q2_mind::blow_skipped(k.test, v.skill, roll)) return -1;
    return q2_mind::pick_blow(k, roll);
  }
  if (k.test == ro::Test::mutant)
    return v.faces && q2_mind::leap_test(v.feet, v.top, v.his_feet, v.his_height, v.ground, roll)
               ? kRtcwGuestBlows
               : -1;
  if (q2_mind::ranged_count(k) == 0 || !v.ready || !v.faces || range == q2_mind::Range::far)
    return -1;
  if (roll() >= q2_mind::attack_chance(k.test, false, range, v.skill)) return -1;
  const int32_t pick = q2_mind::pick_ranged(k, v.away, roll);
  const RtcwGuestAttack& a = g.attacks[static_cast<size_t>(pick)];
  if (a.reach > 0 && v.away > a.reach) return -1;
  wait_ms = refire_ms(roll());
  return v.away < a.closest ? -1 : pick;
}

#endif  // SE_BUILT_Q2

#if SE_BUILT_Q1 && SE_BUILT_Q2

// Quake's.
int32_t picks_q1(const RtcwGuest& g, const RtcwGuestView& v, core::Rng& dice, int32_t& wait_ms) {
  namespace mind = shooters_edge::server::q1_mind;
  const auto roll = [&dice] { return static_cast<float>(core::next(dice)); };
  const mind::Range range = mind::range_of(v.eyes);
  switch (mind::test_of(g.name)) {
    case mind::Test::fiend: {
      if (range == mind::Range::melee) return 0;
      const float rise = std::abs(v.his_feet - v.feet);
      if (!v.ready || !mind::leaps(mind::kFiendLeap, rise, v.away)) return -1;
      wait_ms = ms(mind::kFiendLeap.refire);
      return kRtcwGuestBlows;
    }
    case mind::Test::knight:
      return v.away <= mind::kKnightReach ? 0 : -1;
    case mind::Test::death_knight:
      if (v.away <= mind::kKnightReach) return 0;
      break;
    default:
      break;
  }
  const bool knight = mind::test_of(g.name) == mind::Test::death_knight;
  mind::Shot shot;
  shot.range = range;
  shot.has_melee = !knight && g.attacks[0].hit != RtcwGuestHit::kNone;
  shot.has_missile = g.attacks[kRtcwGuestBlows].hit != RtcwGuestHit::kNone;
  shot.ready = v.ready && v.faces;
  const mind::Act act = mind::check_attack(shot, roll);
  if (act == mind::Act::none) return -1;
  if (act == mind::Act::melee) return 0;
  wait_ms = ms(mind::kRefire * roll());
  return kRtcwGuestBlows;
}

RtcwGuestFlinch flinches_q1(const RtcwGuest& g, int32_t health, int32_t skill, core::Rng& dice) {
  namespace mind = shooters_edge::server::q1_mind;
  const auto roll = [&dice] { return static_cast<float>(core::next(dice)); };
  RtcwGuestFlinch to;
  const mind::Pain own = mind::pain_of(g.name);
  to.cry = g.pains[0];
  to.wait_ms = ms(skill >= 3 ? mind::kPainEveryHard : own.wait);
  if (mind::shrugs(g.name, static_cast<float>(health), roll)) return to;
  to.run = g.flinches[0];
  to.held_ms = whole(own.frames) * kFrameMs;
  if (to.held_ms == 0) to.run = {};
  return to;
}

#endif  // SE_BUILT_Q1 && SE_BUILT_Q2

#if SE_BUILT_Q2

RtcwGuestFlinch flinches_q2(const RtcwGuest& g, int32_t damage, int32_t skill, core::Rng& dice) {
  const auto roll = [&dice] { return core::next(dice); };
  const PainChoice c = q2_pain::pain(g.name, damage, skill, 0, 0, 0, false, false, roll);
  RtcwGuestFlinch to;
  to.cry = text(c.sound);
  to.run = run_of(c.run);
  if (to.run.set()) to.held_ms = to.run.count() * kFrameMs;
  const double wait = skill >= 3 ? q2_mind::kPainEveryHard : q2_mind::kPainEvery;
  to.wait_ms = c.spent ? static_cast<int32_t>(wait * 1000) : 0;
  return to;
}

#else

Guests all_guests() { return Guests(1); }

#endif  // SE_BUILT_Q2

const Guests& guests() {
  static const Guests all = all_guests();
  return all;
}

}  // namespace

int32_t rtcw_guest_count() { return static_cast<int32_t>(guests().size()) - 1; }

const RtcwGuest& rtcw_guest(int32_t guest) {
  const Guests& all = guests();
  return all[guest > 0 && guest < static_cast<int32_t>(all.size()) ? static_cast<size_t>(guest)
                                                                   : 0];
}

int32_t rtcw_guest_named(std::string_view name) {
  for (int32_t i = 1; i <= rtcw_guest_count(); ++i)
    if (rtcw_guest(i).name == name) return i;
  return 0;
}

int32_t rtcw_guest_for(std::string_view game, RtcwCastCharacter character, int32_t weapon) {
  for (const Stands& s : kStands)
    if (s.game == game && s.character == character && (s.weapon == 0 || s.weapon == weapon))
      return rtcw_guest_named(s.guest);
  return 0;
}

int32_t rtcw_guest_picks(int32_t guest, const RtcwGuestView& view,
                         [[maybe_unused]] ge::core::Rng& dice, [[maybe_unused]] int32_t& wait_ms) {
  const RtcwGuest& g = rtcw_guest(guest);
  if (g.health <= 0 || !view.clear) return -1;
#if SE_BUILT_Q1 && SE_BUILT_Q2
  if (g.game == "q1") return picks_q1(g, view, dice, wait_ms);
#endif
#if SE_BUILT_Q2
  return picks_q2(g, view, dice, wait_ms);
#else
  return -1;
#endif
}

bool rtcw_guest_goes_on(int32_t guest, int32_t attack, [[maybe_unused]] int32_t loops,
                        [[maybe_unused]] const RtcwGuestView& view,
                        [[maybe_unused]] ge::core::Rng& dice) {
  const RtcwGuest& g = rtcw_guest(guest);
  if (g.health <= 0 || attack < 0 || attack >= kRtcwGuestAttacks) return false;
#if SE_BUILT_Q2
  const ro::Kind& k = kind_of(g);
  const bool blow = attack < kRtcwGuestBlows;
  q2_mind::Loop now;
  now.loops = loops;
  now.skill = view.skill;
  now.foe_alive = true;
  now.blow = blow;
  now.range = q2_mind::range_of(view.away);
  now.mutant = k.test == ro::Test::mutant;
  now.clear = view.clear;
  const ro::Attack& a = blow ? k.melee[attack] : k.missile[attack - kRtcwGuestBlows];
  return q2_mind::goes_on(a, now, [&dice] { return core::next(dice); });
#else
  return false;
#endif
}

RtcwGuestFlinch rtcw_guest_flinches(int32_t guest, [[maybe_unused]] int32_t damage,
                                    [[maybe_unused]] int32_t health, [[maybe_unused]] int32_t skill,
                                    [[maybe_unused]] ge::core::Rng& dice) {
  const RtcwGuest& g = rtcw_guest(guest);
  if (g.health <= 0) return {};
#if SE_BUILT_Q1 && SE_BUILT_Q2
  if (g.game == "q1") return flinches_q1(g, health, skill, dice);
#endif
#if SE_BUILT_Q2
  return flinches_q2(g, damage, skill, dice);
#else
  return {};
#endif
}

const RtcwGuestAttack* rtcw_guest_sender(int32_t damage_flags) {
  const int32_t place = damage_flags - kRtcwGuestMissile;
  if (place < kRtcwGuestAttacks || place >= (rtcw_guest_count() + 1) * kRtcwGuestAttacks)
    return nullptr;
  const RtcwGuestAttack& a =
      rtcw_guest(place / kRtcwGuestAttacks).attacks[static_cast<size_t>(place % kRtcwGuestAttacks)];
  return a.hit == RtcwGuestHit::kSent ? &a : nullptr;
}

int32_t rtcw_guest_charge_number(const RtcwCharge* charge) {
  for (int32_t i = 1; i <= rtcw_guest_count(); ++i)
    for (int32_t a = 0; a < kRtcwGuestAttacks; ++a)
      if (&rtcw_guest(i).attacks[static_cast<size_t>(a)].charge == charge)
        return kRtcwGuestCharges + i * kRtcwGuestAttacks + a;
  return 0;
}

const RtcwCharge* rtcw_guest_charge(int32_t number) {
  const RtcwGuestAttack* a = rtcw_guest_sender(number - kRtcwGuestCharges + kRtcwGuestMissile);
  return a != nullptr ? &a->charge : nullptr;
}

}  // namespace ge::classic
