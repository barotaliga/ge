// THE MONSTERS A GAME LENDS THE OTHERS, SAID BY ITS OWN MODULE (classic remix's `cr_monsters`):
// each enemy whole, as a plain row with its own numbers, its figure, its sounds, its attacks and
// the functions it decides by. As with the things of `cr_items` (lent_things.hpp), the shared code
// holds nothing of a game whose module it may not read: the module's row of the module table says
// `lends_monsters` (server/game_module.hpp), and the played game's rules run the rows.
//
//   constexpr LentRun kRuns[] = {{"stand", "stand_rifle", "", 12}, {"walk", ...}, ...};
//   constexpr LentAttack kFires[] = {{.strike = LentStrike::rounds, .run = 3, .damage = 8, ...}};
//   constexpr LentMonster kAll[] = {{.name = "ai_soldier", .runs = kRuns, .attacks = kFires,
//                                    .mind = soldier_decides, ...}};
//   constexpr LentMonsters kLent{.kinds = kAll};
//
// WHO DOES WHAT. The lender says what its monster is and what it wants to do next; the played
// game's rules carry it out in their own world. Every 0.1 s they gather what the monster knows
// (`LentSense`) and, when it has nothing left to do, ask `mind` for one thing (`LentChoice`): fire
// that attack, go for him, hide, step aside. Nothing here moves or hurts anything by itself, and a
// mind keeps no state but its `LentMemory`, which the played game saves with the monster.
//
// - **Frames** (`LentRun`): the played games draw one model stepping through whole-body frames, ten
//   a second, so each run is baked from the figure's own clips to that many frames, one after
//   another in the row's order. All of a row's runs together: `kMostLentFrames` at most, which is
//   what a frame number holds on the wire.
// - **Attacks** (`LentAttack`): a wind-up, `shots` strikes `every_s` apart, a recovery. A leap, a
//   thrown spirit and a stream of fire are strikes like a bullet.
// - **Minds** (`mind`, `notices`, `struck`): the lender's own code behind plain functions. A null
//   one takes the shared default (lent_monsters_play.hpp), so a row works before its mind does.
// - **Numbers** are in the lender's own units: health points, map units, seconds. By skill: easiest
//   first; both sides count four.
// - **Files** as the lender's packs spell them, a sound's below `sound/`; empty where there is
// none.
//
// ge:summary A game's monsters as rows its module lends: numbers, figure, attacks, sounds, mind
// ge:keywords lent-monsters lends_monsters cr_monsters classic-remix monster-row lent-mind
// ge:keywords lent-attack lent-run lent-sense lent-choice module-licence
// ge:skill classic shooter
// ge:test tests/shooters_edge_lent_monsters_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ge::classic {

inline constexpr int kMostLentFrames = 255;

// A run of whole-body frames, a tenth of a second each, baked from clips of the figure's table.
struct LentRun {
  std::string_view name;
  std::string_view legs;        // the clip the legs play
  std::string_view torso = {};  // the clip the body above them plays; empty: the legs' too
  int32_t frames = 1;           // how many frames of ours the whole clip is spread over
  bool once = false;            // ends on its last frame and holds it (a death); else goes round
  bool armed = true;            // the weapon is in its hands
};

// How an attack hits. `blow`: whoever stands within `reach`. `rounds`: `count` bullets at once.
// `grenade`, `rocket`: a missile whose blast is `splash`. `spirit`: a missile that turns after its
// foe. `bolt`: a straight missile that hurts what it meets. `arc`: harm along a line of sight held
// on him within `reach`. `flame`: a stream that sets alight what stands in it. `leap`: a jump at
// him that hurts what it lands on. `burst`: a blast round itself; with no harm of either kind a
// mere gesture, its run and sounds and no blast (a shield raised; `lent_gesture`).
enum class LentStrike : uint8_t {
  blow,
  rounds,
  grenade,
  rocket,
  spirit,
  bolt,
  arc,
  flame,
  leap,
  burst
};

struct LentAttack {
  LentStrike strike = LentStrike::blow;
  bool falls = false;     // a `bolt` that falls as it flies
  int16_t run = 0;        // of the row's `runs`, shown from the wind-up to the recovery's end
  int16_t shots = 1;      // strikes, `every_s` apart
  int16_t count = 1;      // rounds or missiles a strike
  float windup_s = 0;     // before the first
  float every_s = 0.1f;   // between two
  float recover_s = 0;    // after the last
  float damage = 0;       // each round's, a blow's, a missile's hit, a touch of a stream
  float damage_most = 0;  // when more than `damage`: anywhere from that to this
  float splash = 0;       // a blast's points at its middle
  float spread = 0;       // how far aside at most, a share of the way flown
  float speed = 0;        // units a second: a missile's, a leap's along
  float rise = 0;         // units a second up: a leap's, a thrown grenade's
  float reach = 0;        // units: as far as it strikes (0: any distance)
  float nearest = 0;      // units: not taken nearer than this
  float kick = 0;         // units a second away from it, on who is hit
  float moves = 0;        // units a second toward him while it attacks
  float life_s = 5;       // a missile's; a grenade's fuse
  float turns_s = 0;      // a missile's: s between two turns straight at its prey (0: none)
  // Where a shot leaves it, from its eye: ahead, to the right, up.
  std::array<float, 3> from{16, 4, -8};
  std::string_view missile = {};      // the model that flies
  std::string_view start_sound = {};  // as the wind-up begins
  std::string_view fire_sound = {};   // at each strike
  std::string_view land_sound = {};   // a blow that hit, a missile's hit
  std::string_view blast_sound = {};
  std::string_view death = {};  // how a death by it reads, after the victim's name
  // A grenade's bounce (empty: the played game's); at the end so that rows written before it stand.
  std::string_view bounce_sound = {};
};

// A strike of no harm at all: the monster plays its run and its sounds, and nothing bursts.
inline bool lent_gesture(const LentAttack& a) {
  return a.damage <= 0 && a.damage_most <= 0 && a.splash <= 0;
}

// WHAT IT KNOWS as it decides.
struct LentSense {
  float time = 0;     // the game's clock, s
  float awake_s = 0;  // since it found its foe
  float health = 0;   // and `full`, what it had whole
  float full = 0;
  float hurt = 0;            // health lost since it last decided
  float dist = 0;            // to its foe, units
  float rise = 0;            // how much higher he stands, units
  float turned = 0;          // degrees it must still turn to face him, 0 to 180
  float watched = 0;         // degrees he must turn to face it, 0 to 180
  float unseen_s = 0;        // since it last saw him
  float rested_s = 0;        // since its last attack ended (since it woke, before any)
  int16_t skill = 1;         // 0 to 3
  int16_t last_attack = -1;  // of the row's, or -1
  bool sees = false;         // a clear line from its eye to his
  bool clear = false;        // and nobody in the way of a shot
  bool arrived = false;      // where its last choice sent it
  bool blocked = false;      // its last choice could not be carried out (no cover, no way)
  bool foe_fired = false;    // in the last second
};

// The lender's own notes about one monster, all zero as it is spawned. Kept in saves.
struct LentMemory {
  std::array<float, 6> v{};
};

// The played game's random numbers: `next()` in [0, 1).
struct LentRoll {
  float (*draw)(void* of) = nullptr;
  void* of = nullptr;
  float next() const { return draw != nullptr ? draw(of) : 0.0f; }
};

// WHAT IT DOES NEXT, for `for_s` at most, then it is asked again; sooner when it arrives, when it
// is blocked or when the attack is over. Being hurt while it hides, waits or walks asks at once.
enum class LentDo : uint8_t {
  hold,    // stands facing him
  hunt,    // goes for him, by where he was last seen when he is out of sight
  hide,    // to the nearest place he cannot see
  aside,   // a step to the side of the line to him: `side` below 0 left, else right
  back,    // away from him, facing him
  attack,  // `attack` of the row's
};

struct LentChoice {
  LentDo what = LentDo::hunt;
  int16_t attack = 0;
  int16_t side = 1;
  int16_t shots = 0;  // strikes this time (0: the attack's own)
  float for_s = 0.5f;
  float speed = 0;             // units a second (0: the row's `run`)
  float spread = -1;           // this time's aim (below 0: the attack's own)
  float harm = 1;              // times the attack's damage, its splash too
  std::string_view says = {};  // a sound it makes as it begins
};

// A player it might notice.
struct LentGlance {
  float dist = 0;    // units
  float turned = 0;  // degrees it would have to turn to face him
  int16_t skill = 1;
  bool clear = false;  // a clear line from eye to eye
  bool fired = false;  // he fired in the last second
};

// A blow about to land on it, and what comes of it.
enum class LentHarm : uint8_t { shot, blade, blast, fire, arc, other };
struct LentBlow {
  LentHarm harm = LentHarm::other;
  float points = 0;
  float turned = 0;  // degrees from the way it faces to where the blow came from
  float health = 0;  // before the blow
  int16_t skill = 1;
  int16_t doing_attack = -1;  // the attack it is in the middle of
  bool may_flinch = true;     // its `pain_wait_s` is over
};
struct LentTaken {
  float share = 1;             // of the points
  bool flinches = true;        // a pain's run, what it was doing broken off
  std::string_view says = {};  // in place of one of the row's pains
};

struct LentMonster {       // NOLINT(clang-analyzer-optin.performance.Padding): rows read by name
  std::string_view name;   // the lender's own word for it ("ai_soldier")
  std::string_view title;  // as a player reads it, with its article ("a soldier")

  // The figure on bones (figure_bones.hpp): its folder ("models/players/infantryss/"), its skin
  // (`body_<skin>.skin`) and its head's (`head_<head>.skin`; empty: the body's), and the model in
  // its hands (empty: none).
  std::string_view folder;
  std::string_view skin;
  std::string_view head = {};
  std::string_view weapon = {};
  std::span<const LentRun> runs;
  int16_t stand = 0, walk = 1, run = 2;  // of `runs`
  int16_t first_pain = -1, pains = 0;    // -1: it never flinches
  int16_t first_death = -1, deaths = 0;
  int16_t gets_up = -1;  // the run of rising again, for `rises`

  std::span<const LentAttack> attacks;

  std::array<float, 4> health{};  // by skill
  float gib_health = -100;        // torn apart at this or under
  float mass = 200;               // a heavier one is thrown less by a blow
  int16_t side = 0;               // those of one side never turn on each other
  std::array<float, 3> mins{-16, -16, -24}, maxs{16, 16, 40};
  float eye = 25;                          // above its origin
  float walk_speed = 60, run_speed = 160;  // units a second
  float turn = 200;                        // degrees a second
  float pain_wait_s = 1;                   // from one flinch to the next, at the soonest
  int32_t rises = 0;                       // times it gets up again after it is killed
  float lies_s = 3;                        // how long it lies before it does

  std::array<std::string_view, 3> sight{}, idle{}, pain{}, death{};  // one at random
  std::string_view gibbed = {};
  // Every other sound `mind` or `struck` may name, so that it is loaded with the map.
  std::span<const std::string_view> cries = {};

  // Null: the shared default's.
  LentChoice (*mind)(const LentMonster&, const LentSense&, LentMemory&, const LentRoll&) = nullptr;
  bool (*notices)(const LentMonster&, const LentGlance&, const LentRoll&) = nullptr;
  LentTaken (*struck)(const LentMonster&, const LentBlow&, LentMemory&, const LentRoll&) = nullptr;
};

struct LentMonsters {
  std::span<const LentMonster> kinds;
};

// Where a run's frames lie among the baked model's: the first, and how many.
struct LentFrames {
  int first = 0, count = 0;
};
constexpr LentFrames lent_frames(const LentMonster& k, int run) {
  if (run < 0 || size_t(run) >= k.runs.size()) return {};
  int first = 0;
  for (int i = 0; i < run; ++i) first += k.runs[size_t(i)].frames;
  return {first, k.runs[size_t(run)].frames};
}

// What is wrong with a row, or empty: a run or an attack out of its span, too many frames, no
// health, no box. For the lender's test, which holds every row of its own to it.
constexpr std::string_view lent_fault(const LentMonster& k) {
  const auto within = [&](int run) { return run >= 0 && size_t(run) < k.runs.size(); };
  if (k.name.empty() || k.title.empty()) return "it has no name or no title";
  if (k.folder.empty() || k.skin.empty()) return "it has no figure";
  if (!within(k.stand) || !within(k.walk) || !within(k.run))
    return "stand, walk or run is not one of its runs";
  if (k.first_pain >= 0 && (k.pains < 1 || !within(k.first_pain + k.pains - 1)))
    return "its pains go past its runs";
  if (k.first_death < 0 || k.deaths < 1 || !within(k.first_death + k.deaths - 1))
    return "its deaths are not among its runs";
  if (k.rises > 0 && !within(k.gets_up)) return "it rises with no run for getting up";
  int frames = 0;
  for (const LentRun& r : k.runs) {
    if (r.frames < 1 || r.legs.empty()) return "a run has no frames or no clip";
    frames += r.frames;
  }
  if (frames > kMostLentFrames) return "its runs have more frames than a frame number holds";
  if (k.attacks.empty()) return "it has no attack";
  for (const LentAttack& a : k.attacks) {
    if (!within(a.run)) return "an attack's run is not one of its runs";
    if (a.shots < 1 || a.count < 1 || !(a.every_s > 0)) return "an attack never strikes";
  }
  for (const float h : k.health)
    if (!(h > 0)) return "it has no health at some skill";
  for (size_t i = 0; i < 3; ++i)
    if (!(k.maxs[i] > k.mins[i])) return "its box is empty";
  return {};
}

constexpr const LentMonster* lent_monster(const LentMonsters& all, std::string_view name) {
  for (const LentMonster& k : all.kinds)
    if (k.name == name) return &k;
  return nullptr;
}

}  // namespace ge::classic
