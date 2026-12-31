// Quake II's weapons and damage as data (q2_combat.hpp).
//
// ge:summary Quake II's weapons: the hand's step through its frames, the best weapon, armour
// ge:keywords q2 weapons hand-step fire-frame held-fire best-weapon armour-save knockback
// ge:skill shooter
// ge:test tests/shooters_edge_q2_combat_test.cpp
#include "shooters_edge/games/q2/server/q2_combat.hpp"

#include "shooters_edge/games/q2/server/q2_arena_arms.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_flash.hpp"
#include "shooters_edge/games/q2/server/q2_gz.hpp"
#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_own_arms.hpp"
#include "shooters_edge/games/q2/server/q2_quake_arms.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q2/defs/q2_hook.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

const SqWeaponRow& row_of(int w) { return kSqWeapons[w]; }

int ammo_of(const SqBody& b, SqAmmo a) { return b.ammo[static_cast<int>(a)]; }

// The hand grenade's and the trap's step through 1..15 (q2_combat.hpp states it); ammo taken at
// the throw (a trap's even with infinite ammo).
SqStep grenade_step(SqHand& h, SqBody& body, bool attack, double now, bool infinite) {
  SqStep out;
  constexpr double kEps = 1e-6;
  const bool trap = h.weapon == int(SqWeapon::trap);
  if (h.frame < 11 || (h.frame > 11 && h.frame < 15)) {
    h.frame++;
    return out;
  }
  if (h.frame == 15) {  // waits for the fuse to end
    if (now + kEps >= h.fuse_at) {
      h.fuse_at = 0;
      h.state = SqHandState::ready;
      h.frame = 16;
    }
    return out;
  }
  if (h.fuse_at == 0) {
    h.fuse_at = now + kSqGrenadeFuse;
    out.lit = true;
  }
  const bool spent = now + kEps >= h.fuse_at;
  if (attack && !spent) return out;  // cooked in the hand
  out.shots = 1;
  out.fuse_left = spent ? 0 : h.fuse_at - now;
  out.throw_speed = spent ? 0
                          : std::clamp(kSqThrowLeast + float(3 - out.fuse_left) *
                                                           (kSqThrowMost - kSqThrowLeast) / 3,
                                       kSqThrowLeast, kSqThrowMost);
  if (!infinite || trap) body.ammo[static_cast<int>(row_of(h.weapon).ammo)] -= 1;
  if (trap) h.fuse_at = now + 1;  // frame 15 waits a second after the throw
  h.frame = 12;
  return out;
}

}  // namespace

bool sq_holds(const SqBody& body, int w) {
  if (w < 0 || w >= kSqWeaponCount) return false;
  if (kSqWeapons[w].arsenal != body.worn) return false;  // the worn game's alone, else never
  if (kSqWeapons[w].item == nullptr) return body.worn != SqArsenal::own || body.blaster;
  static const std::array<int, kSqWeaponCount> rows = [] {  // each weapon's item, looked up once
    std::array<int, kSqWeaponCount> r{};
    for (int i = 0; i < kSqWeaponCount; i++)
      r[size_t(i)] = kSqWeapons[i].item ? sq_item(kSqWeapons[i].item, kSqWeapons[i].pack) : -1;
    return r;
  }();
  const int item = rows[size_t(w)];
  if (item >= 0 && kSqItems[item].kind == SqKind::ammo)  // the hand grenade: held while stocked
    return ammo_of(body, kSqItems[item].ammo) > 0;
  return item >= 0 && body.counts[item] > 0;
}

bool sq_can_fire(const SqBody& body, int w) {
  if (!sq_holds(body, w)) return false;
  const SqWeaponRow& r = kSqWeapons[w];
  const SqLentArm* lent = sq_lent_arm(body.lent, w);
  const int cost = lent != nullptr ? lent->row->cost : sq_own_cost(w, body.ours);
  return cost == 0 || ammo_of(body, r.ammo) >= cost;
}

int sq_best_weapon(const SqBody& body) {
  if (body.worn == SqArsenal::arena) return arena_best_weapon(body);
  if (body.worn ==
      SqArsenal::quake) {  // Quake's choice: the lightning gun down to the axe, the launchers never
    constexpr SqWeapon kOrder[] = {SqWeapon::q1_lightning, SqWeapon::q1_super_nailgun,
                                   SqWeapon::q1_super_shotgun, SqWeapon::q1_nailgun,
                                   SqWeapon::q1_shotgun};
    for (SqWeapon w : kOrder)
      if (sq_can_fire(body, int(w))) return int(w);
    return int(SqWeapon::q1_axe);
  }
  if (body.max_ammo[static_cast<int>(SqAmmo::flechettes)] > 0) return gz_best_weapon(body);
  constexpr SqWeapon kOrder[] = {SqWeapon::railgun,    SqWeapon::hyperblaster,  SqWeapon::chaingun,
                                 SqWeapon::machinegun, SqWeapon::super_shotgun, SqWeapon::shotgun};
  for (SqWeapon w : kOrder)
    if (sq_can_fire(body, int(w))) return int(w);
  return int(SqWeapon::blaster);
}

void sq_hand_hasten(SqHand& h, int mode) {
  if (mode <= 0) return;
  const SqWeaponRow& r = row_of(h.weapon);
  if (h.state == SqHandState::ready && h.pending >= 0 && h.pending != h.weapon) {
    h.state = SqHandState::dropping;
    h.frame = r.last_deactivate;  // lowered: this step swaps
  } else if (h.state == SqHandState::dropping) {
    h.frame = r.last_deactivate;
  } else if (mode >= 2 && h.state == SqHandState::activating) {
    h.frame = r.last_activate;  // raised: this step makes it ready
  }
}

bool sq_choose(SqHand& hand, const SqBody& body, int w) {
  if (!sq_holds(body, w)) return false;
  if (w == hand.weapon && hand.pending < 0) return false;
  hand.pending = w == hand.weapon ? -1 : w;
  return hand.pending >= 0;
}

bool sq_hook_hand(SqHand& hand, bool attack) {
  if (hand.weapon != int(SqWeapon::grapple) || hand.state != SqHandState::firing) return false;
  const SqWeaponRow& row = kSqWeapons[hand.weapon];
  if (attack) return hand.frame >= row.last_fire;
  hand.state = SqHandState::ready;
  hand.frame = row.last_fire + 1;
  return true;
}

SqStep sq_hand_step(SqHand& h, SqBody& body, bool attack, double now, bool infinite, int swap,
                    uint32_t idle_draw) {
  swap = swap > 1 ? swap : 1;
  SqStep out;
  const SqWeaponRow& r = row_of(h.weapon);
  const ge::classic::Q2ArmFrames runs = sq_worn_runs(h.weapon, body.ours, body.lent);
  const int cost = sq_own_cost(h.weapon, body.ours);
  const bool feeds =
      !infinite || h.weapon == int(SqWeapon::trap) || h.weapon == int(SqWeapon::disruptor);
  const ge::classic::Q2HandAsk ask{.attack = attack,
                                   .loaded = !feeds || sq_can_fire(body, h.weapon),
                                   .lower = h.pending >= 0 && h.pending != h.weapon,
                                   .swap = swap,
                                   .draw = idle_draw};
  switch (ge::classic::q2_hand_turn(runs, sq_pauses(h.weapon), h, ask)) {
    case ge::classic::Q2HandTurn::waits:
      return out;
    case ge::classic::Q2HandTurn::lowered:
      h.weapon = h.pending >= 0 ? h.pending : h.weapon;
      h.pending = -1;
      ge::classic::q2_hand_take(h);
      out.changed = true;
      return out;
    case ge::classic::Q2HandTurn::empty: {
      if (now >= h.click_at + 1) {
        out.click = true;
        h.click_at = now;
      }
      const int best = sq_best_weapon(body);
      if (best != h.weapon) h.pending = best;
      return out;
    }
    case ge::classic::Q2HandTurn::fires:
      break;
  }
  if (const SqLentArm* lent = sq_lent_arm(body.lent, h.weapon)) {
    sq_lent_step(*lent, h, body, attack, infinite, out);
    return out;
  }
  if (r.pack == gc::Q2Pack::ground_zero) return gz_hand_fire(h, body, attack, now, infinite);
  if (sq_thrown(h.weapon)) return grenade_step(h, body, attack, now, infinite);
  const int have = infinite || cost == 0 ? 1 << 20 : ammo_of(body, r.ammo) / cost;
  const bool again = attack && (infinite || sq_can_fire(body, h.weapon));
  const ge::classic::Q2Firing f = ge::classic::q2_firing_step(runs, sq_held_fire(h.weapon), h.frame,
                                                              h.held_shots, attack, have, again);
  if (f.done) {
    h.state = SqHandState::ready;
    return out;
  }
  // Ours: a step that fires is one shot of our row, all its barrels in it.
  out.shots = body.ours && sq_own_arm(h.weapon) != nullptr ? std::min(f.shots, 1) : f.shots;
  // The phalanx's mag slug goes with a pull's second ball (its frame then 9).
  if (out.shots > 0 && !infinite && cost > 0 &&
      (h.weapon != int(SqWeapon::phalanx) || h.frame == 9))
    body.ammo[static_cast<int>(r.ammo)] -= out.shots * cost;
  return out;
}

int sq_hand_sound(int weapon, int was, bool was_firing, const SqHand& after) {
  if (after.weapon != weapon || (after.frame == was && was_firing)) return -1;
  if (weapon < ge::classic::kQ2ArmCount)  // the base game's: the shared hand's (q2_arms.hpp)
    return ge::classic::q2_arm_sound(static_cast<ge::classic::Q2ArmId>(weapon), was, was_firing,
                                     after.frame, after.state == SqHandState::firing);
  switch (static_cast<SqWeapon>(weapon)) {
    case SqWeapon::trap:  // The Reckoning's trap cocked
      return after.frame == 5 ? 4 : -1;
    default:
      return -1;
  }
}

const char* sq_hand_loop(const SqHand& h) {
  const auto w = static_cast<SqWeapon>(h.weapon);
  const bool firing = h.state == SqHandState::firing;
  if (w == SqWeapon::railgun) return "weapons/rg_hum.wav";
  if (w == SqWeapon::bfg) return "weapons/bfg_hum.wav";
  if (w == SqWeapon::hyperblaster && firing) return "weapons/hyprbl1a.wav";
  if (w == SqWeapon::chaingun && firing) return "weapons/chngnl1a.wav";
  if (w == SqWeapon::hand_grenade && h.fuse_at > 0 && h.frame == 11)
    return "weapons/hgrenc1b.wav";  // lit and still in the hand
  if (w == SqWeapon::trap && h.fuse_at > 0 && h.frame == 11) return "weapons/traploop.wav";
  if (w == SqWeapon::phalanx) return "weapons/phaloop.wav";
  return nullptr;
}

namespace {

// THE MUZZLE FLASH EACH WEAPON SENDS: the wire's number for it. The chaingun's and the phalanx's
// depend on the shots and are worked out below.
struct WeaponFlash {
  SqWeapon weapon;
  int8_t flash;
};
constexpr WeaponFlash kWeaponFlashes[] = {
    {SqWeapon::blaster, 0},     {SqWeapon::machinegun, 1},      {SqWeapon::shotgun, 2},
    {SqWeapon::railgun, 6},     {SqWeapon::rocket_launcher, 7}, {SqWeapon::grenade_launcher, 8},
    {SqWeapon::bfg, 12},        {SqWeapon::super_shotgun, 13},  {SqWeapon::hyperblaster, 14},
    {SqWeapon::ion_ripper, 16},
};
constexpr int kChaingunFlash = 3;  // three in a row: one, two or three barrels' worth
constexpr int kPhalanxFlash = 18;  // ball one's only

}  // namespace

int sq_flash_value(int w, int shots) {
  const auto weapon = static_cast<SqWeapon>(w);
  if (weapon == SqWeapon::chaingun) return kChaingunFlash + std::clamp(shots, 1, 3) - 1;
  if (weapon == SqWeapon::phalanx) return shots > 0 ? kPhalanxFlash : -1;
  for (const WeaponFlash& row : kWeaponFlashes)
    if (row.weapon == weapon) return row.flash;
  return -1;
}

bool sq_flash_plays(int value, const char* sample) {
  const Q2Flash* f = q2_player_flash(value);
  if (f == nullptr || f->sounds[0].name == nullptr || sample == nullptr) return false;
  const std::string_view shot = f->sounds[0].name, own = sample;
  const size_t wild = shot.find('%');
  return wild == std::string_view::npos ? shot == own : own.substr(0, wild) == shot.substr(0, wild);
}

int sq_armour_save(SqBody& body, int damage, bool energy) {
  if (body.armour == SqArmour::none || body.armour_count <= 0 || damage <= 0) return 0;
  const SqArmourRow& a = kSqArmours[static_cast<int>(body.armour)];
  const float share = body.lent != nullptr ? sq_lent_share(body)
                      : body.ours          ? gc::kOwnArmourShare  // ours: one share of any blow
                      : energy && body.worn != SqArsenal::quake
                          ? a.energy
                          : a.normal;  // Quake's knows no energy
  const float exact = share * float(damage);
  int saved = static_cast<int>(exact);
  if (float(saved) < exact) saved++;  // rounded up
  saved = std::min(saved, body.armour_count);
  body.armour_count -= saved;
  if (body.armour_count == 0) body.armour = SqArmour::none;
  return saved;
}

float sq_knockback(int knockback, float mass, bool self) {
  if (knockback <= 0) return 0;
  return ge::classic::q2_push(knockback, mass, self);
}

namespace {

// The pronoun a `gender` setting names: f or F first (or one that holds "crakhor") her, m or M
// his, anything else its; `self` the reflexive (herself, himself, itself).
std::string pronoun(const std::string& gender, bool self) {
  const char c = gender.empty() ? 0 : gender[0];
  const char* base = gender.find("crakhor") != std::string::npos || c == 'f' || c == 'F' ? "her"
                     : c == 'm' || c == 'M'                                              ? "him"
                                                                                         : "it";
  if (self) return std::string(base) + "self";
  return std::string(base) == "him" ? "his" : std::string(base) == "it" ? "its" : base;
}

}  // namespace

std::string sq_obituary(const std::string& victim, const std::string& killer, bool self, int weapon,
                        int how, const std::string& gender, bool* by_killer) {
  if (by_killer != nullptr) *by_killer = false;
  // The world's causes first, whoever dealt the blow.
  const char* world = nullptr;
  switch (weapon) {
    case kSqByFall:
      world = "cratered";
      break;
    case kSqByCrush:
      world = "was squished";
      break;
    case kSqByWater:
      world = "sank like a rock";
      break;
    case kSqBySlime:
      world = "melted";
      break;
    case kSqByLava:
      world = "does a back flip into the lava";
      break;
    case kSqByExplosion:
    case kSqByBarrel:
      world = "blew up";
      break;
    case kSqByLaser:
      world = "saw the light";
      break;
    case kSqByGotta:
      world = "that's gotta hurt";
      break;
    case kSqByHurt:
      world = "was in the wrong place";
      break;
    case kSqByExit:
      world = "found a way out";
      break;
    default:
      break;
  }
  if (world != nullptr) return victim + " " + world + ".";
  if (const std::string_view lent = lent_obituary(weapon); !lent.empty())
    return victim + " " + std::string(lent) + ".";
  if (self) {
    const bool blast = how == kSqHowBlast;
    std::string words = "killed " + pronoun(gender, true);
    if (weapon < 0)
      words = "suicides";
    else if (weapon == kSqByHeldGrenade)
      words = "tried to put the pin back in";
    else if (blast &&
             (weapon == int(SqWeapon::grenade_launcher) || weapon == int(SqWeapon::hand_grenade)))
      words = "tripped on " + pronoun(gender, false) + " own grenade";
    else if (blast && (weapon == int(SqWeapon::rocket_launcher) ||
                       weapon == int(SqWeapon::q1_rocket_launcher) ||
                       weapon == int(SqWeapon::q1_grenade_launcher) ||
                       weapon == int(SqWeapon::q3_rocket_launcher) ||
                       weapon == int(SqWeapon::q3_grenade_launcher)))
      words = "blew " + pronoun(gender, true) + " up";
    else if (weapon == int(SqWeapon::bfg) && (blast || how == kSqHowDirect))
      words = "should have used a smaller gun";
    else if (weapon == int(SqWeapon::trap))
      words = "sucked into his own trap";  // one word for every gender
    return victim + " " + words + ".";
  }
  if (killer.empty()) return victim + " died.";
  const char* words = nullptr;
  const char* tail = "";
  const bool blast = how == kSqHowBlast;
  if (weapon >= 0 && weapon < ge::classic::kQ2ArmCount &&
      weapon != int(SqWeapon::bfg)) {  // the base game's (shooters_edge/games/q2/defs/q2_arms.hpp)
    const ge::classic::Q2ArmWords w =
        ge::classic::q2_arm_words(static_cast<ge::classic::Q2ArmId>(weapon), blast);
    words = w.words, tail = w.tail;
  }
  if (sq_quake_weapon(weapon)) {  // Quake's (q2_quake_arms.hpp)
    const SqQuakeWords w = sq_quake_words(weapon);
    words = w.words, tail = w.tail;
  }
  if (sq_arena_weapon(weapon)) {  // Quake III Arena's (q2_arena_arms.hpp)
    const SqQuakeWords w = sq_arena_words(weapon, blast);
    words = w.words, tail = w.tail;
  }
  switch (weapon) {
    case int(SqWeapon::bfg):
      if (how == kSqHowLaser)
        words = "saw the pretty lights from", tail = "'s BFG";
      else if (how == kSqHowBurst)
        words = "couldn't hide from", tail = "'s BFG";
      else
        words = "was disintegrated by", tail = "'s BFG blast";
      break;
    case kSqByHeldGrenade:
      words = "feels", tail = "'s pain";
      break;
    case int(SqWeapon::ion_ripper):
      words = "ripped to shreds by", tail = "'s ripper gun";
      break;
    case int(SqWeapon::phalanx):
      words = "was evaporated by";
      break;
    case int(SqWeapon::trap):
      words = "caught in trap by";
      break;
    case kSqByTelefrag:
      words = "tried to invade", tail = "'s personal space";
      break;
    // Ground Zero's (q2_gz.hpp).
    case int(SqWeapon::chainfist):
      words = "was shredded by", tail = "'s ripsaw";
      break;
    case int(SqWeapon::etf_rifle):
      words = "was perforated by";
      break;
    case int(SqWeapon::plasma_beam):
      words = "was scorched by", tail = "'s plasma beam";
      break;
    case int(SqWeapon::tesla):
      words = "was enlightened by", tail = "'s tesla mine";
      break;
    case int(SqWeapon::prox_launcher):
      words = "got too close to", tail = "'s proximity mine";
      break;
    case int(SqWeapon::grapple):
      words = gc::kQ2HookKills, tail = gc::kQ2HookKillsTail;
      break;
    case kSqByAmBomb:
      words = "was nuked by", tail = "'s antimatter bomb";
      break;
    case kSqByVengeance:
      words = "was purged by", tail = "'s vengeance sphere";
      break;
    case kSqByDefender:
      words = "had a blast with", tail = "'s defender sphere";
      break;
    case kSqByHunter:
      words = "was killed like a dog by", tail = "'s hunter sphere";
      break;
    case kSqByDoppleVengeance:
      words = "was purged by", tail = "'s doppleganger";
      break;
    case kSqByDoppleHunter:
      words = "was hunted down by", tail = "'s doppleganger";
      break;
    case int(SqWeapon::disruptor):
      words = "was annihilated by", tail = "'s disruptor";
      break;
    default:
      break;
  }
  if (words == nullptr) return victim + " died.";
  if (by_killer != nullptr) *by_killer = true;
  return victim + " " + words + " " + killer + tail;
}

float sq_enter_box(sh::Vec3f from, sh::Vec3f to, sh::Vec3f lo, sh::Vec3f hi) {
  const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
  const float l[3] = {lo.x, lo.y, lo.z}, h[3] = {hi.x, hi.y, hi.z};
  float t0 = 0, t1 = 1;
  for (int k = 0; k < 3; k++) {
    const float d = b[k] - a[k];
    if (d == 0) {
      if (a[k] < l[k] || a[k] > h[k]) return -1;
      continue;
    }
    float near = (l[k] - a[k]) / d, far = (h[k] - a[k]) / d;
    if (near > far) std::swap(near, far);
    t0 = std::max(t0, near);
    t1 = std::min(t1, far);
    if (t0 > t1) return -1;
  }
  return t0;
}

}  // namespace shooters_edge::server
