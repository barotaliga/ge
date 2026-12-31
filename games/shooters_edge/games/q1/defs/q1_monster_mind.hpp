// QUAKE'S MONSTERS' MIND, AS ANY RULES RUN IT: the decisions a Quake monster takes, in one place,
// so the classic campaign's own monsters (rules/campaign_ai.cpp, campaign_monsters*.cpp) and
// Quake's monsters under Quake II's rules (classic remix's `cr_monsters q1`, server/
// q2_monsters.cpp) decide alike: when it sees, when it attacks and how, whom it turns on when hurt.
// Header-only and plain (numbers in, a decision out, random numbers from the caller's draw in the
// order the caller's world draws them), as `q2_monster_mind.hpp` is for Quake II's.
//
// - **Ranges** (eye to eye): melee under 120, near under 500, mid under 1000, else far.
// - **Sight**: never far, never through anything solid; at melee range whichever way it faces;
//   near, in front or a player who fired in the last second; mid, only in front (the cosine above
//   0.3). It hears nothing and follows no trail: once it has an enemy it makes for him.
// - **Attacking**: a clear shot at him first. At melee range its blow when it has one; else, its
//   wait spent and he is not far, a chance a frame: 0.9 at melee range, near 0.2 (0.4 for a kind
//   with no blow), mid 0.05 (0.1), by no skill; after a shot it waits 2 × random s.
// - **Its own tests**: the hound leaps at a foe 80 to 150 away within 32 of its height (1 s
//   between), the fiend 100 to 350 within 64 (2 s); the knight only strikes, within 80; the death
//   knight strikes within 80 and charges within 250 on his level (within 20, 2 s between), else
//   the usual test; the spawn jumps at a foe it sees near; the scrag hunts straight or slides
//   square to him and fires by its own chances (0.9, 0.6, 0.2), a flat 2 s apart. `choose` is the
//   one place that picks between them: each game's rules only answer its questions and act on it.
// - **Hurt by another monster**: it turns on one of another kind (a rifleman on its own too).
// - **Pain**: each kind its wait (most 1 s, the brute 1.5, the shambler 2, the vore 3) and its
//   flinch, both rows of the roster (q1_monster_kinds.hpp); a scrag flinches only when 70 × a
//   draw is within the blow, under Quake II's rules; a shambler above 400 health shrugs off half
//   its blows; at the hardest skill every pain puts the next 5 s off.
//
// ge:summary Quake's monsters' decisions as any rules run them: ranges, sight, attacks, leaps
// ge:keywords q1 monster-mind monster-ai cr_monsters remix real-ai check-attack attack-chance
// ge:keywords sight in-front infighting dog-leap fiend-leap knight-charge q1_check_attack pain
// ge:keywords choose choice which-attack zombie knockdown gets-up ghoul
// ge:keywords pain-wait flinch shambler-shrug scrag-slide flyer slide strafe scrag_check
// ge:skill shooter quakec
// ge:test tests/shooters_edge_q1_monster_mind_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"

namespace shooters_edge::server::q1_mind {

enum class Range : uint8_t { melee, near, mid, far };

inline constexpr float kMelee = 120, kNear = 500, kMid = 1000;
inline constexpr float kInFront = 0.3f;  // the cosine of in front
inline constexpr float kRefire = 2;      // × random s after a shot
inline constexpr float kPainEveryHard = 5;

constexpr Range range_of(float eye_to_eye) {
  if (eye_to_eye < kMelee) return Range::melee;
  if (eye_to_eye < kNear) return Range::near;
  if (eye_to_eye < kMid) return Range::mid;
  return Range::far;
}

// What it knows of a candidate: its range, a clear line to him, whether he fired in the last
// second, whether he is in front of it.
struct Sighting {
  Range range = Range::far;
  bool clear = false, fired = false, ahead = false;
};
constexpr bool sees(const Sighting& s) {
  if (s.range == Range::far || !s.clear) return false;
  if (s.range == Range::near) return s.fired || s.ahead;
  if (s.range == Range::mid) return s.ahead;
  return true;
}

enum class Act : uint8_t { none, melee, missile };

// The usual test with a clear shot at him: `ready` its wait spent.
struct Shot {
  Range range = Range::far;
  bool has_melee = false, has_missile = false, ready = false;
};
constexpr float attack_chance(Range r, bool has_melee) {
  if (r == Range::melee) return 0.9f;
  if (r == Range::near) return has_melee ? 0.2f : 0.4f;
  return has_melee ? 0.05f : 0.1f;
}
// One draw, only when it may fire.
template <class Roll>
Act check_attack(const Shot& s, Roll&& roll) {
  if (s.range == Range::melee && s.has_melee) return Act::melee;
  if (!s.has_missile || !s.ready || s.range == Range::far) return Act::none;
  return roll() < attack_chance(s.range, s.has_melee) ? Act::missile : Act::none;
}

// A leap's reach: the least and most distance (origin to origin), the most height between them,
// and the wait after it.
struct Leap {
  float least, most, rise, refire;
};
inline constexpr Leap kHoundLeap{80, 150, 32, 1};
inline constexpr Leap kFiendLeap{100, 350, 64, 2};
// `rise` the height between them (either way), `dist` the distance.
constexpr bool leaps(const Leap& l, float rise, float dist) {
  return !(rise > l.rise) && !(dist < l.least) && !(dist > l.most);
}

inline constexpr float kKnightReach = 80;   // the knights' blow, origin to origin
inline constexpr float kChargeReach = 250;  // the death knight's charge
inline constexpr float kChargeRise = 20;    // on his level
inline constexpr float kChargeRefire = 2;

// The kinds with a test of their own.
enum class Test : uint8_t { usual, hound, fiend, knight, death_knight, spawn, scrag };
constexpr Test test_of(std::string_view classname) {
  if (classname == "monster_dog") return Test::hound;
  if (classname == "monster_demon1") return Test::fiend;
  if (classname == "monster_knight") return Test::knight;
  if (classname == "monster_hell_knight") return Test::death_knight;
  if (classname == "monster_tarbaby") return Test::spawn;
  if (classname == "monster_wizard") return Test::scrag;
  return Test::usual;
}

// THE SCRAG'S OWN TEST. It hunts straight at him or slides square to him; only this test (its
// wait spent, him in sight) changes which. Out of range or with no clear shot: straight. Else one
// draw: an attack at 0.9 (melee), 0.6 (near), 0.2 (mid); failing it, mid range straight, nearer a
// slide. After its spit (on the spit's last frame) it waits a flat 2 s (none at the hardest skill)
// and slides if he is near and seen, else goes straight. A slide is 8 a frame (straight 16), 90
// degrees from the line to him, its first to the right; only a blocked step turns it about.
enum class Mode : uint8_t { keep, straight, slide };
struct ScragTurn {
  bool attack = false;
  Mode mode = Mode::keep;
};
constexpr float scrag_chance(Range r) {
  return r == Range::melee ? 0.9f : r == Range::near ? 0.6f : r == Range::mid ? 0.2f : 0.0f;
}
template <class Roll>
ScragTurn scrag_check(Range r, bool clear, Roll&& roll) {
  if (r == Range::far || !clear) return {false, Mode::straight};
  if (roll() < scrag_chance(r)) return {true, Mode::keep};
  return {false, r == Range::mid ? Mode::straight : Mode::slide};
}
constexpr Mode scrag_after_spit(Range r, bool seen) {
  return seen && r <= Range::near ? Mode::slide : Mode::straight;
}
// WHICH ATTACK IT TAKES THIS FRAME, every kind's test in one place. The game's rules answer `h`:
//   range() (eye to eye), dist() and rise() (origin to origin; rise either way), ready() (its wait
//   spent), sees() (nothing solid between their eyes), clear(surface) (a shot from eye to eye meets
//   him first; `surface`: one that crosses a water's surface does not count), has_melee(),
//   has_missile() and roll() (0 to 1; drawn only when it may fire).
// Then they do as told: `wait` >= 0 is how long before its next (s), `mode` a scrag's new course.
struct Choice {
  enum class Do : uint8_t { none, blow, leap, charge, missile } act = Do::none;
  float wait = -1;
  Mode mode = Mode::keep;
};
template <class Host>
Choice choose(Test test, Host&& h) {
  using Do = Choice::Do;
  switch (test) {
    case Test::hound:
    case Test::fiend: {
      const bool hound = test == Test::hound;
      if (h.range() == Range::melee && (hound ? h.clear(false) : h.sees())) return {Do::blow};
      const Leap& l = hound ? kHoundLeap : kFiendLeap;
      if (!leaps(l, h.rise(), h.dist()) || !h.ready() || !h.sees()) return {};
      return {Do::leap, l.refire};
    }
    case Test::knight:
      return {h.dist() <= kKnightReach && h.sees() ? Do::blow : Do::none};
    case Test::death_knight:
      if (!h.sees()) return {};
      if (h.dist() <= kKnightReach) return {Do::blow};
      if (!h.ready()) return {};
      if (h.dist() <= kChargeReach && h.rise() <= kChargeRise) return {Do::charge, kChargeRefire};
      break;
    case Test::spawn:
      return {h.range() <= Range::near && h.sees() ? Do::leap : Do::none};
    case Test::scrag: {
      if (!h.sees() || !h.ready()) return {};
      const ScragTurn t = scrag_check(h.range(), h.clear(true), [&] { return h.roll(); });
      return {t.attack ? Do::missile : Do::none, -1, t.mode};
    }
    case Test::usual:
      break;
  }
  if (!h.clear(true)) return {};
  const Shot shot{h.range(), h.has_melee(), h.has_missile(), h.ready()};
  const Act act = check_attack(shot, [&] { return h.roll(); });
  if (act == Act::melee) return {Do::blow};
  if (act == Act::missile) return {Do::missile, kRefire * h.roll()};
  return {};
}

inline constexpr float kScragWait = 2;   // s after its spit, none at the hardest skill
inline constexpr float kScragSlide = 8;  // a slide's step a frame
// A scrag flinches only when 70 × a draw is no more than the blow (taken for a scrag only).
template <class Roll>
bool flinches(std::string_view classname, float damage, Roll&& roll) {
  if (classname != "monster_wizard") return true;
  return !(roll() * 70 > damage);
}

// Hurt by another monster: whether it turns on it.
constexpr bool turns_on(bool other_kind, bool rifleman) { return other_kind || rifleman; }

// Its pain: how long before the next (`wait`, s) and how many frames its flinch holds it (0:
// none, 0.1 s each). A kind with neither feels none.
struct Pain {
  float wait = 0, frames = 0;
};
inline constexpr float kShamblerStrong = 400;  // above this health a shambler may shrug a blow
inline constexpr float kShamblerShrug = 0.5f;  // off, at this chance
constexpr Pain pain_of(std::string_view classname) {
  const ge::classic::Q1MonsterKind* k = ge::classic::q1_monster(classname);
  if (k == nullptr) return {};
  return {k->pain_wait, k->pain_hold};
}

// Whether a blow is shrugged off: a strong shambler's, by one draw (taken for a shambler only).
template <class Roll>
bool shrugs(std::string_view classname, float health, Roll&& roll) {
  if (classname != "monster_shambler") return false;
  const bool strong = health > kShamblerStrong;
  const bool shrug = roll() < kShamblerShrug;  // drawn either way
  return strong && shrug;
}

// THE GHOUL'S KNOCKDOWN. A hit short of its whole health is given back; one of 25 at once knocks it
// down, and so does any it feels (9 and up) while still on its heels from the last (3 s), once that
// one's pain is over. Down, step by step (0.1 s each, from 1): it falls, from the tenth stops
// nothing and takes no blow, lies five seconds, gets up whole and hunts again.
struct Knockdown {
  float big = 25, felt = 9, stagger_s = 3;
  int soft_from = 10, lies_at = 11, lies_for = 50, over = 80;
  int first_frame = 162;
};
inline constexpr Knockdown kKnockdown;
constexpr bool gets_up(std::string_view classname) { return classname == "monster_zombie"; }
// A blow of `taken` it lives through; `reels`: its last pain is not over. `stagger_until` is kept.
template <class Time>
constexpr bool knocked_down(float taken, bool reels, Time now, Time& stagger_until) {
  const Knockdown& d = kKnockdown;
  const bool falls = taken >= d.big || (taken >= d.felt && !reels && now < stagger_until);
  if (taken >= d.felt) stagger_until = falls ? Time{0} : now + static_cast<Time>(d.stagger_s);
  return falls;
}
constexpr int rises_at() { return kKnockdown.lies_at + kKnockdown.lies_for; }
constexpr bool lies_soft(int at) { return at >= kKnockdown.soft_from && at < rises_at(); }
constexpr int down_frame(int at) {
  const Knockdown& d = kKnockdown;
  const int shown = at <= d.lies_at ? at : at < rises_at() ? d.lies_at : at - d.lies_for + 1;
  return d.first_frame + shown - 1;
}
static_assert(down_frame(1) == 162 && down_frame(11) == 172 && down_frame(60) == 172);
static_assert(down_frame(rises_at()) == 173 && down_frame(kKnockdown.over - 1) == 191);

// One a map hangs on a wall (the zombie's first spawn flag): it writhes in place, never falls,
// hunts or is hurt, so no remix makes it another monster. Six frames, the first held 0.1 s and
// each other up to that much longer; it groans at one first frame in ten.
struct Hanging {
  int first_frame = 192, frames = 6;
  double step_s = 0.1, longer_s = 0.1, groans = 0.1;
};
inline constexpr Hanging kHanging;
constexpr bool hangs(std::string_view classname, int spawnflags) {
  return classname == "monster_zombie" && (spawnflags & 1) != 0;
}

// Whether a monster of this model is one of Quake's (a remix's roster mixes both games' kinds).
constexpr bool runs(std::string_view model) { return model.starts_with("progs/"); }

}  // namespace shooters_edge::server::q1_mind
