// How the lent enemies decide (rtcw_lent_minds.hpp).
//
// ge:summary The minds of the enemies this game lends the others under classic remix
// ge:keywords rtcw lent-minds lent-monsters cr_monsters burst reload cover shield leap flinch
// ge:skill classic shooter bots
// ge:test tests/rtcw_lent_monsters_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_lent_minds.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_sight.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

using gc::LentChoice;
using gc::LentDo;
using gc::LentHarm;
using gc::LentMemory;
using gc::LentMonster;
using gc::LentRoll;
using gc::LentSense;
using A = gc::RtcwCastAttribute;
using C = gc::RtcwCastCharacter;
using Note = RtcwLentNote;

constexpr int kHardest = 3;
constexpr float kSecondMs = 1000;

constexpr std::array<RtcwLentWay, 11> kWays{{
    {"ai_soldier", C::kSoldier, gc::kRtcwWeaponMp40, 0.3f, 4, 5, 1, 5},
    {"ai_officer", C::kSoldier, gc::kRtcwWeaponLuger, 0.5f, 1, 3},
    {"ai_sniper", C::kSoldier, gc::kRtcwWeaponSniperrifle, 1, 1, 0, -1, 0, 700},
    {"ai_eliteguard", C::kEliteGuard, gc::kRtcwWeaponSten, 0.5f, 4, 5, 1, 5},
    {"ai_blackguard", C::kBlackGuard, gc::kRtcwWeaponFg42, 0.3f, 5, 6, 1, 5},
    {"ai_venom", C::kVenom, 0, 0.3f, 12, 10},
    {"ai_zombie", C::kZombie, 0, 0, 1, 0, 3, 6},
    {"ai_warzombie", C::kWarriorZombie, 0, 0, 1, 0, kRtcwLentShield, 7},
    {"ai_loper", C::kLoper, 0, 0, 1, 0, 1, 3.5f},
    {"ai_protosoldier", C::kProtosoldier, gc::kRtcwWeaponVenom, 0.5f, 16, 14, 1, 7},
    {"ai_supersoldier", C::kSuperSoldier, gc::kRtcwWeaponVenom, 0.8f, 16, 14, 1, 7},
}};

const RtcwLentWay& way_of(const LentMonster& k) {
  static constexpr RtcwLentWay kNone{};
  const RtcwLentWay* w = rtcw_lent_way(k.name);
  return w != nullptr ? *w : kNone;
}
float trait(const RtcwLentWay& w, A a) {
  return gc::rtcw_cast_row(w.character).attributes[static_cast<size_t>(a)];
}
float easier(int16_t skill) {  // 1 at the easiest, 0 at the hardest
  return 1 - static_cast<float>(std::clamp<int>(skill, 0, kHardest)) / kHardest;
}

LentChoice does(LentDo what, float for_s) { return {.what = what, .for_s = for_s}; }
LentChoice shifts(const LentRoll& roll, float for_s) {
  LentChoice c = does(LentDo::aside, for_s);
  c.side = roll.next() < 0.5f ? int16_t(-1) : int16_t(1);
  return c;
}
LentChoice takes(int attack, int shots = 0) {
  return {.what = LentDo::attack, .attack = int16_t(attack), .shots = int16_t(shots)};
}

// What a blast of its own does to him: less at the easier skills.
float blast_share(int16_t skill) {
  constexpr int32_t kWhole = 1000;
  return static_cast<float>(gc::rtcw_sp_eased(kWhole, gc::kRtcwDeathRocketSplash, skill)) / kWhole;
}

// The hits that did not show, worked off since it last thought.
void works_off(const RtcwLentWay& w, const LentSense& s, LentMemory& m) {
  constexpr float kLeast = 7.5f, kBySkill = 10;
  float& hurt = rtcw_lent_note(m, Note::kHurt);
  float& at = rtcw_lent_note(m, Note::kHurtWorked);
  const float a_second = float(1 + s.skill) * (kLeast + kBySkill * trait(w, A::kAttackSkill));
  hurt = std::max(0.0f, hurt - a_second * std::max(0.0f, s.time - at));
  at = s.time;
}

// How long it has had him in view, as a share of what steadies its aim whole.
float aim_held(const LentSense& s, LentMemory& m) {
  constexpr float kSteadyS = 0.5f, kSteadyBySkillS = 3.5f;
  float& since = rtcw_lent_note(m, Note::kSeen);
  if (!s.sees) {
    since = 0;
    return 0;
  }
  if (since <= 0) since = s.time;
  return std::clamp((s.time - since) / (kSteadyS + kSteadyBySkillS * easier(s.skill)), 0.0f, 1.0f);
}

bool second_ready(const LentMonster& k, const RtcwLentWay& w, const LentSense& s, LentMemory& m) {
  return w.second >= 0 && s.time >= rtcw_lent_note(m, Note::kSecond) &&
         gc::lent_can(k, s, w.second);
}
LentChoice takes_second(const RtcwLentWay& w, const LentSense& s, LentMemory& m) {
  rtcw_lent_note(m, Note::kSecond) = s.time + w.second_every_s;
  return takes(w.second);
}

// A burst of its gun, aimed as well as it can by now.
LentChoice bursts(const RtcwLentWay& w, LentMemory& m, const LentRoll& roll, float held, int most) {
  const int rounds = w.burst + int(roll.next() * float(w.burst_by + 1));
  LentChoice c = takes(0, std::clamp(rounds, 1, std::max(most, 1)));
  c.spread = rtcw_lent_aim(w.weapon, w.accuracy, held);
  rtcw_lent_note(m, Note::kSpent) += float(c.shots);
  return c;
}

// Its nerve: how much of its health is left, how sure of itself it is by nature, and less for hits
// it took lately. Under `kHides` it wants cover.
constexpr float kHides = 0.4f;
float nerve(const RtcwLentWay& w, const LentSense& s) {
  constexpr float kHitsWeigh = 2, kHurtHides = 0.8f;
  const float left = s.full > 0 ? s.health / s.full : 1;
  const float bold = trait(w, A::kAggression);
  return bold + (1 - bold) * left * kHurtHides - kHitsWeigh * (1 - bold) * s.hurt / s.full;
}

LentChoice looks_for_him(const LentSense& s, float waits_s) {
  // Lost for a moment: it keeps its aim where he went, then goes after him.
  return does(s.unseen_s < waits_s ? LentDo::hold : LentDo::hunt, 0.4f);
}

}  // namespace

const RtcwLentWay* rtcw_lent_way(std::string_view name) {
  const auto at = std::ranges::find(kWays, name, &RtcwLentWay::name);
  return at != kWays.end() ? &*at : nullptr;
}

float rtcw_lent_aim(int32_t weapon, float accuracy, float held) {
  constexpr float kSwing = 0.4f;  // an accuracy's change by how long he is in view
  const float sure = std::clamp(accuracy + kSwing * (held - 0.5f), 0.0f, 1.0f);
  const gc::RtcwGun* gun = gc::rtcw_sp_gun(weapon);
  const float own = gun != nullptr ? gun->stray * gc::rtcw_sp_cast_shake(sure) : 0;
  const float his = gc::kRtcwCastStray * (1 - sure);
  return std::sqrt(own * own + his * his) / gc::kRtcwShotReach;
}

LentChoice rtcw_lent_gunman(const LentMonster& k, const LentSense& s, LentMemory& m,
                            const LentRoll& roll) {
  constexpr float kWaitsS = 1.2f, kSecondLuck = 0.35f, kShiftLuck = 0.35f, kLongWay = 900;
  const RtcwLentWay& w = way_of(k);
  works_off(w, s, m);
  const float held = aim_held(s, m);
  const gc::RtcwSpWeapon& gun = gc::rtcw_sp_weapon(w.weapon);
  float &spent = rtcw_lent_note(m, Note::kSpent), &loaded = rtcw_lent_note(m, Note::kLoaded);
  if (spent >= float(gun.clip_most)) {
    spent = 0;
    loaded = s.time + float(gun.reload_ms) / kSecondMs;
  }
  if (s.time < loaded) {  // changing its clip, out of sight if there is a place
    const float left = loaded - s.time;
    return does(s.sees && !s.blocked && !s.arrived ? LentDo::hide : LentDo::hold, left);
  }
  if (!s.sees) return looks_for_him(s, kWaitsS);
  if (s.awake_s < trait(w, A::kReactionTime)) return does(LentDo::hold, 0.1f);
  if (s.hurt > 0 && !s.blocked && nerve(w, s) < kHides) return does(LentDo::hide, 2.5f);
  if (w.keeps_off > 0 && s.dist < w.keeps_off / 2 && !s.blocked) return does(LentDo::back, 0.5f);
  if (second_ready(k, w, s, m) && roll.next() < kSecondLuck) {
    LentChoice c = takes_second(w, s, m);
    if (k.attacks[size_t(w.second)].splash > 0) c.harm = blast_share(s.skill);
    return c;
  }
  if (!s.clear) return shifts(roll, 0.4f);
  if (gc::lent_can(k, s, 0)) {
    const bool pauses = s.last_attack == 0 && s.rested_s < 0.15f && roll.next() < kShiftLuck;
    if (pauses && w.keeps_off <= 0) {
      return s.dist > kLongWay ? does(LentDo::hunt, 0.8f) : shifts(roll, 0.6f);
    }
    return bursts(w, m, roll, held, gun.clip_most - int(spent));
  }
  return does(s.turned > 45 ? LentDo::hold : LentDo::hunt, 0.2f);
}

LentChoice rtcw_lent_burner(const LentMonster& k, const LentSense& s, LentMemory& m,
                            const LentRoll& roll) {
  const RtcwLentWay& w = way_of(k);
  works_off(w, s, m);
  if (!s.sees || s.awake_s < trait(w, A::kReactionTime)) return looks_for_him(s, 0.5f);
  if (gc::lent_can(k, s, 0)) return takes(0, w.burst + int(roll.next() * float(w.burst_by + 1)));
  return does(LentDo::hunt, 0.3f);
}

LentChoice rtcw_lent_giant(const LentMonster& k, const LentSense& s, LentMemory& m,
                           const LentRoll& roll) {
  constexpr float kRocketLuck = 0.5f;
  constexpr int kTesla = 2;
  const RtcwLentWay& w = way_of(k);
  works_off(w, s, m);
  const float held = aim_held(s, m);
  if (!s.sees) return looks_for_him(s, 0.8f);
  if (s.awake_s < trait(w, A::kReactionTime)) return does(LentDo::hold, 0.1f);
  if (second_ready(k, w, s, m) && roll.next() < kRocketLuck) {
    LentChoice c = takes_second(w, s, m);
    c.harm = blast_share(s.skill);
    return c;
  }
  if (gc::lent_can(k, s, kTesla)) return takes(kTesla);
  if (gc::lent_can(k, s, 0)) return bursts(w, m, roll, held, w.burst + w.burst_by);
  return does(LentDo::hunt, 0.3f);
}

LentChoice rtcw_lent_dead(const LentMonster& k, const LentSense& s, LentMemory& m,
                          const LentRoll& roll) {
  constexpr float kSpiritEach = 330;  // one more spirit for each of these he is off
  const RtcwLentWay& w = way_of(k);
  works_off(w, s, m);
  if (!s.sees) return does(LentDo::hunt, 0.5f);
  const bool warrior = w.character == C::kWarriorZombie;
  int swings[3];
  int n = 0;
  for (int i = 0; i < 3; ++i)
    if (gc::lent_can(k, s, i)) swings[n++] = i;
  if (n > 0) return takes(swings[std::min(n - 1, int(roll.next() * float(n)))]);
  if (second_ready(k, w, s, m)) {
    LentChoice c = takes_second(w, s, m);
    c.shots = warrior ? int16_t(2 + int(roll.next() * 3)) : int16_t(1 + int(s.dist / kSpiritEach));
    c.shots = std::min(c.shots, k.attacks[size_t(w.second)].shots);
    return c;
  }
  return does(LentDo::hunt, 0.2f);
}

LentChoice rtcw_lent_loper(const LentMonster& k, const LentSense& s, LentMemory& m,
                           const LentRoll& roll) {
  constexpr float kLeapAgainS = 4.5f;
  constexpr int kLeap = 0;
  const RtcwLentWay& w = way_of(k);
  works_off(w, s, m);
  if (!s.sees) return does(LentDo::hunt, 0.3f);
  float& leaps_at = rtcw_lent_note(m, Note::kLoaded);
  if (s.time >= leaps_at && gc::lent_can(k, s, kLeap)) {
    leaps_at = s.time + kLeapAgainS;
    return takes(kLeap);
  }
  if (second_ready(k, w, s, m)) return takes_second(w, s, m);
  if (s.dist < k.attacks[size_t(w.second)].reach) return shifts(roll, 0.5f);
  return does(LentDo::hunt, 0.2f);
}

bool rtcw_lent_notices(const LentMonster& k, const gc::LentGlance& g, const LentRoll&) {
  constexpr float kShotHeard = 1000;  // most guns' own
  const RtcwLentWay& w = way_of(k);
  if (g.fired &&
      g.dist < kShotHeard * trait(w, g.clear ? A::kHearingScale : A::kHearingScaleNotPvs))
    return true;
  const RtcwSightMood mood{.fov = trait(w, A::kFov), .state = gc::rtcw_cast_row(w.character).state};
  return g.clear && g.dist < trait(w, A::kAlertness) && g.turned <= rtcw_sight_width(mood) / 2;
}

gc::LentTaken rtcw_lent_struck(const LentMonster& k, const gc::LentBlow& b, LentMemory& m,
                               const LentRoll&) {
  constexpr float kShowsOver = 25, kShieldCovers = 60;
  const RtcwLentWay& w = way_of(k);
  const uint32_t marks = gc::rtcw_cast_row(w.character).flags;
  gc::LentTaken t{.flinches = false};
  const bool spared = (b.harm == LentHarm::fire && (marks & gc::kRtcwCastFlameProof) != 0) ||
                      (b.harm == LentHarm::arc && (marks & gc::kRtcwCastTeslaProof) != 0) ||
                      (b.harm == LentHarm::blade && gc::rtcw_sp_blade_proof(w.character)) ||
                      (b.harm == LentHarm::shot && w.character == C::kWarriorZombie &&
                       b.doing_attack == kRtcwLentShield && b.turned < kShieldCovers);
  if (spared) {
    t.share = 0;
    return t;
  }
  float& hurt = rtcw_lent_note(m, Note::kHurt);
  hurt += b.points;
  if (hurt > kShowsOver * trait(w, A::kPainThresholdScale) && b.may_flinch) {
    hurt = 0;
    t.flinches = true;
  }
  return t;
}

}  // namespace shooters_edge::server
