// QUAKE II'S MONSTER ROSTER, the shape of a row: what an attack fires and when, a kind's
// numbers, and the named rows several kinds start from. The rows themselves are in
// q2_monster_kinds_base.hpp and q2_monster_kinds_packs.hpp, joined in q2_monster_kinds.hpp.
// The numbers are the clean-room notes' (porting/shooters-edge/q2-monsters.md for the demo's
// roster, q2-monsters-full.md for the full game's); the timings between them are ours, built
// from the notes' frame counts at 0.1 s a frame.
//
// An attack is a wind-up, then shots on a loop (`every` s apart, `shots` of them a loop), then a
// recovery; at a loop's end it goes on with the chance `again` while it still has its mark. A kind
// has up to two blows (at even odds) and three ranged attacks (by `weight`).
//
// ge:summary Quake II's monster roster's row: attacks, a kind's numbers, shared rows, from_q1
// ge:keywords q2 monsters roster monster-kind attack-timing from_q1 swimmer flier power-screen
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <array>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// Quake's kinds under these rules (classic remix's `cr_monsters q1`) only in a build with Quake.
#if !defined(SE_BUILT_Q1)
#error \
    "SE_BUILT_Q1 unset: link ge_classic, which sets it (games/shooters_edge/classic/CMakeLists.txt)"
#endif
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"
#endif
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/defs/q2_names.hpp"
#include "shooters_edge/games/q2/defs/q2_pack.hpp"

namespace ge::classic::roster {

namespace sh = ge::shooter;

// What an attack fires.
enum class Fire : uint8_t {
  none,
  bolt,     // a blaster bolt, `count` at once
  pellets,  // a shotgun's `count` pellets
  burst,    // one bullet a frame for `burst_min`..`burst_max` s (or a loop)
  club,     // a blow within reach: damage..damage_max, `kick` added to the target's velocity
  grenade,
  rockets,  // `count` rockets, one every 0.2 s (or `count` at once on a loop)
  drain,    // a tongue that holds while the line is clear
  rail,     // a rail at the aim taken `remember` s before the shot
  bfg,      // a ball whose final burst is `damage` strong within `reach`
  guns,     // `count` bullets a shot, aimed `lead` s along the enemy's motion
  sweep,    // a bolt a shot, its yaw sweeping across the enemy
  zap,      // an energy blow wherever the enemy is
  leap,     // a jump at the enemy that hurts what it strikes fast
  laser,    // `count` beams a shot (one an eye), re-aimed each frame, burning through bodies
  tongue,   // a strike that pulls its enemy in, within 512 and 30 degrees of level
};

// The missile a `bolt` or `rockets` attack throws: the base game's, or a pack's (q2_combat.hpp's
// SqShot: the ion ripper's disc, the blue bolt, the phalanx's ball, the heat rocket, the spit).
enum class Shot : uint8_t { usual, ripper, blue_bolt, plasma, heat_rocket, spit, green_bolt };

// The words a death by an attack reads: its kind's ("died." in co-op), a laser's ("saw the
// light.") or a bite's ("that's gotta hurt.").
enum class Words : uint8_t { usual, light, hurt };

// How a kind decides to attack.
enum class Test : uint8_t {
  usual,   // q2-monsters.md § Choosing to attack
  hover,   // 0.8 a frame within mid range, not by skill (the hornet)
  rider,   // 0.8 at melee range, 0.4 near, 0.2 mid, not by skill (Jorg and the Makron)
  mutant,  // claws in melee range, else a leap when its test passes
  gekk,    // claws in melee range; on land, else nearly always a spit or a leap; in water, claws
};

// What its death leaves.
enum class End : uint8_t {
  corpse,   // a corpse, or gibs under its gib health
  explode,  // an explosion at once, nothing left
  boss,     // `death_time` s of dying, then eight blasts and the wreck thrown apart
  crash,    // a corpse that explodes on landing (or 15 s on)
  launch,   // a boss's death that brings out the Makron (Jorg)
};

struct Attack {
  Fire fire = Fire::none;
  int damage = 0, damage_max = 0;
  int kick = 0;
  float speed = 0;
  int count = 1;
  float h = 0, v = 0;                     // the spread at 8192, right and up
  float burst_min = 0, burst_max = 0;     // s
  float windup = 0.3f;                    // s before the first shot
  float every = 0;                        // s between shots on a loop; 0 the older rules by fire
  float loop = 0;                         // s a loop lasts
  int shots = 0;                          // shots a loop (0: every one the loop has room for)
  float again = 0;                        // the chance of another loop
  int again_max = 0;                      // loops more at most (0 no limit)
  float again_every = 0, again_loop = 0;  // the later loops' (0: the first's)
  float recover = 0.3f;                   // s after the last shot
  float weight = 1;                       // its share among the kind's ranged attacks
  float closest = 0;                      // it holds its fire nearer than this
  float reach = 0;                        // a ball's burst reach
  float lead = 0;                         // s along the enemy's motion it aims
  float remember = 0;                     // a rail's aim taken this long before the shot
  int follow = -1;                        // the blow that follows a hit (at skill 1 and up)
  int again_skill = 0;                    // the least skill that loops again
  float aim_h = 0, aim_v = 0;             // the soldiers' spread at 8192, once a shot, before h/v
  Shot shot = Shot::usual;                // a bolt's or a rocket's missile
  Words words = Words::usual;             // a death by it
  float farthest = 0;                     // taken only within this (0 any range)
  float rise = 250;                       // a leap's speed up
  const char* cry = nullptr;              // its sound as it starts (a spin-up, a chest opening)
  int splash = 0;                         // a missile's splash (0 its shot's own)
  bool level = false;                     // thrown level the way it faces, aimed at nobody
  bool swung = false;                     // a burst swung across its facing and back (`gun_swing`)
};

// Where round `n` of a swung burst goes, degrees left of the way the monster faces as it opens
// fire: from 40 on one side over to 32 on the other, eight a round, and back the same way. It
// crosses straight ahead twice, so who stands off it is passed over by most of its rounds.
constexpr float gun_swing(int n) { return static_cast<float>(n <= 9 ? 8 * (5 - n) : 8 * (n - 13)); }

struct Kind {  // NOLINT(clang-analyzer-optin.performance.Padding): rows read by name
  const char* classname = nullptr;
  const char* name = nullptr;  // the obituary's
  const char* model = nullptr;
  const char *sight = nullptr, *pain = nullptr, *death = nullptr;
  int skin = 0;
  int health = 0, gib = 0, mass = 0;
  float walk = 50, run = 150;  // units/s
  float close = 0;             // nearer than this the first ranged attack, always
  float death_time = 1;        // s from its death to its end
  float revive_after = 1;      // s from its death until a medic may raise it
  sh::Vec3f mins{-16, -16, -24}, maxs{16, 16, 32};
  Attack melee[2] = {};
  Attack missile[3] = {};
  bool flies = false, swims = false;
  Test test = Test::usual;
  End end = End::corpse;
  int burst = 0;          // an explosion's harm: this less half the distance, within this + 40
  bool screen = false;    // a power screen of 100 in front
  bool medic = false;     // raises the dead
  bool prop = false;      // not a monster: a figure that only answers a use
  bool keep = false;      // kept in deathmatch
  bool good = false;      // a good guy: never hunts, never counted, never angered
  bool turret = false;    // rides and aims a turret (q2_targets.cpp) instead of walking
  bool by_range = false;  // the tank's choice: blaster or gun near, any of three far
  // Its voice standing (`idle`, an idle's short reach) and walking its path (`search`, one of up
  // to three at even odds, played `search_odds` of the time, at `search_reach`: 1 normal, 2 an
  // idle's, 0 the whole map), on one timer: 15 to 30 s apart. `loop` it carries all along.
  const char* idle = nullptr;
  const char* search[3] = {};
  float search_odds = 1;
  int8_t search_reach = 1;
  const char* loop = nullptr;
  // The rules it belongs to (q2_pack.hpp). A pack's row of a base class name replaces the base
  // row under that pack (`kind_named`).
  Q2Pack pack = Q2Pack::base;
  // A pack's kind built on a base one: the base class whose model frames, pains, deaths, ducks,
  // steps, gibs and muzzle flashes it shares (`looks_like`).
  const char* like = nullptr;
  // A power shield of `shield` points over every direction (a pack's armoured kinds): two thirds
  // of a blow taken, two damage a point, the green shell shown. With `shield_flag`, only when its
  // map sets that spawn flag.
  int shield = 0;
  int shield_flag = 0;
  int flash = 0;          // the muzzle flash every shot sends (0: its class's by the shot's look)
  int8_t hurt_skin = -1;  // its skin below half health (-1: its skin's next)
  // More sounds it plays (its attacks', its chant's, its work's), listed at load.
  const char* sounds[8] = {};
  bool pain_at_3 = false;     // flinches at skill 3 too
  bool green = false;         // bleeds green
  bool heals = false;         // its search and idle heal it 10 to 20
  bool amphibian = false;     // walks on land, swims in water, by where it stands
  bool repairs = false;       // the repair bot: roams, welds, raises the dead with its beam
  const char* chant[3] = {};  // spawn flag 8: it chants (one of three) and looks for no one
  // Ground Zero's bosses' (q2_gz_bosses.cpp): its turn a frame in degrees (0: a walker's 20, a
  // flier's 10), the height a flier keeps over its enemy, lasers pass it by, and shots between it
  // and another monster start no fight.
  float yaw_speed = 0;
  float hover = 35;
  bool laser_proof = false;
  bool ignore_shots = false;
  float eye = 0;  // above its origin (0: a swimmer's 10, else 25)
};

// The class whose frames, pains, deaths and flashes kind `k` plays: its base kind's, or its own.
constexpr const char* looks_like(const Kind& k) { return k.like != nullptr ? k.like : k.classname; }

constexpr int kNoGib = -100000;  // a kind that is never thrown apart

constexpr Attack club(int lo, int hi, int kick) {
  Attack a;
  a.fire = Fire::club;
  a.damage = lo;
  a.damage_max = hi;
  a.kick = kick;
  return a;
}

// The tank's three: three bolts 0.3 s apart (at skill 2 and up two more 60% of the time); three
// rockets 0.3 s apart after a 2.3 s wind-up (again 40% at skill 2 and up); 19 bullets, one a frame,
// swung across its front and back.
inline constexpr Attack kTankBlaster{.fire = Fire::bolt,
                                     .damage = 30,
                                     .damage_max = 30,
                                     .speed = 800,
                                     .windup = 0.9f,
                                     .every = 0.3f,
                                     .loop = 0.7f,
                                     .shots = 3,
                                     .again = 0.6f,
                                     .again_max = 1,
                                     .again_loop = 0.4f,
                                     .again_skill = 2};
inline constexpr Attack kTankRockets{.fire = Fire::rockets,
                                     .damage = 50,
                                     .damage_max = 50,
                                     .speed = 550,
                                     .windup = 2.3f,
                                     .every = 0.3f,
                                     .loop = 0.7f,
                                     .shots = 3,
                                     .again = 0.4f,
                                     .again_skill = 2};
inline constexpr Attack kTankGun{.fire = Fire::burst,
                                 .damage = 20,
                                 .damage_max = 20,
                                 .kick = 4,
                                 .h = 300,
                                 .v = 500,
                                 .burst_min = 1.8f,
                                 .burst_max = 1.8f,
                                 .windup = 0.5f,
                                 .recover = 0.6f,
                                 .swung = true};

// The roster.
// The base kinds a mission pack builds on, named so its rows can start from them.
inline constexpr Kind kInfantry{
    .classname = "monster_infantry",
    .name = "a trooper",
    .model = "models/monsters/infantry/tris.md2",
    .sight = "infantry/infsght1.wav",
    .pain = "infantry/infpain1.wav",
    .death = "infantry/infdeth1.wav",
    .health = 100,
    .gib = -40,
    .mass = 200,
    .walk = 45,
    .run = 144,
    .revive_after = 65,
    .melee = {{.fire = Fire::club, .damage = 5, .damage_max = 9, .kick = 50, .windup = 0.5f}},
    // Cocked 0.3 s in, firing from 1 s in until 1 to 2.5 s after the cock, 0.2 s behind him.
    .missile = {{.fire = Fire::burst,
                 .damage = 3,
                 .damage_max = 3,
                 .kick = 4,
                 .h = 300,
                 .v = 500,
                 .burst_min = 0.3f,
                 .burst_max = 1.8f,
                 .windup = 1.0f,
                 .lead = -0.2f}},
    .idle = "infantry/infidle1.wav"};

inline constexpr Kind kBrain{.classname = "monster_brain",
                             .name = "a brain",
                             .model = "models/monsters/brain/tris.md2",
                             .sight = "brain/brnsght1.wav",
                             .pain = "brain/brnpain1.wav",
                             .death = "brain/brndeth1.wav",
                             .health = 300,
                             .gib = -150,
                             .mass = 400,
                             .walk = 20,
                             .run = 22.7f,
                             .melee = {{.fire = Fire::club,
                                        .damage = 15,
                                        .damage_max = 19,
                                        .kick = 40,
                                        .windup = 0.7f,
                                        .every = 0.4f,
                                        .loop = 0.5f,
                                        .recover = 0.7f},
                                       {.fire = Fire::club,
                                        .damage = 10,
                                        .damage_max = 14,
                                        .kick = -600,  // a pull
                                        .windup = 0.6f,
                                        .recover = 1.0f,
                                        .follow = 0}},
                             .screen = true,
                             .idle = "brain/brnlens1.wav",
                             .search = {"brain/brnsrch1.wav"}};

inline constexpr Kind kIronMaiden{.classname = "monster_chick",
                                  .name = "an iron maiden",
                                  .model = "models/monsters/bitch/tris.md2",
                                  .sight = "chick/chksght1.wav",
                                  .pain = "chick/chkpain1.wav",
                                  .death = "chick/chkdeth1.wav",
                                  .health = 175,
                                  .gib = -70,
                                  .mass = 200,
                                  .walk = 75,
                                  .run = 75,
                                  .mins = {-16, -16, 0},
                                  .maxs = {16, 16, 56},
                                  .melee = {{.fire = Fire::club,
                                             .damage = 10,
                                             .damage_max = 15,
                                             .kick = 100,
                                             .windup = 0.4f,
                                             .every = 0.9f,
                                             .loop = 0.9f,
                                             .again = 0.9f,
                                             .recover = 0.4f}},
                                  .missile = {{.fire = Fire::rockets,
                                               .damage = 50,
                                               .damage_max = 50,
                                               .speed = 500,
                                               .windup = 1.3f,
                                               .every = 1.4f,
                                               .loop = 1.4f,
                                               .again = 0.6f,
                                               .recover = 0.5f}}};

inline constexpr Kind kGladiator{.classname = "monster_gladiator",
                                 .name = "a gladiator",
                                 .model = "models/monsters/gladiatr/tris.md2",
                                 .sight = "gladiator/sight.wav",
                                 .pain = "gladiator/pain.wav",
                                 .death = "gladiator/glddeth2.wav",
                                 .health = 400,
                                 .gib = -175,
                                 .mass = 400,
                                 .walk = 55,
                                 .run = 161.7f,
                                 .mins = {-32, -32, -24},
                                 .maxs = {32, 32, 64},
                                 .melee = {{.fire = Fire::club,
                                            .damage = 20,
                                            .damage_max = 24,
                                            .kick = 300,
                                            .windup = 0.6f,
                                            .every = 0.7f,
                                            .loop = 0.8f,
                                            .recover = 0.4f}},
                                 .missile = {{.fire = Fire::rail,
                                              .damage = 50,
                                              .damage_max = 50,
                                              .kick = 100,
                                              .windup = 0.3f,
                                              .recover = 0.6f,
                                              .closest = 112,
                                              .remember = 0.3f}},
                                 .idle = "gladiator/gldidle1.wav",
                                 .search = {"gladiator/gldsrch1.wav"}};

inline constexpr Kind kSuperTank{.classname = "monster_supertank",
                                 .name = "a super tank",
                                 .model = "models/monsters/boss1/tris.md2",
                                 .pain = "bosstank/btkpain2.wav",
                                 .death = "bosstank/btkdeth1.wav",
                                 .health = 1500,
                                 .gib = kNoGib,
                                 .mass = 800,
                                 .walk = 40,
                                 .run = 120,
                                 .close = 160,
                                 .death_time = 2.4f,
                                 .mins = {-64, -64, 0},
                                 .maxs = {64, 64, 112},
                                 .missile = {{.fire = Fire::burst,
                                              .damage = 6,
                                              .damage_max = 6,
                                              .kick = 4,
                                              .h = 300,
                                              .v = 500,
                                              .windup = 0.1f,
                                              .every = 0.1f,
                                              .loop = 0.6f,
                                              .again = 0.9f,
                                              .recover = 1.4f,
                                              .weight = 0.3f},
                                             {.fire = Fire::rockets,
                                              .damage = 50,
                                              .damage_max = 50,
                                              .speed = 500,
                                              .windup = 0.7f,
                                              .every = 0.3f,
                                              .loop = 0.9f,
                                              .recover = 1.3f,
                                              .weight = 0.7f}},
                                 .end = End::boss,
                                 .search = {"bosstank/btkunqv1.wav", "bosstank/btkunqv2.wav"}};

#if SE_BUILT_Q1
// One of Quake's kinds under these rules: what it is from Quake's roster (q1/defs/
// q1_monster_kinds.hpp: its name, model, calls, health, gib health, box and body; its steps a
// tenth of a second as speeds), its weight and which attacks it has from `row`. A call
// `row` names is kept over the roster's.
constexpr Kind from_q1(const ge::classic::Q1MonsterKind& k, Kind row) {
  const auto text = [](std::string_view t) { return t.empty() ? nullptr : t.data(); };
  if (row.classname == nullptr) row.classname = k.classname.data();
  row.name = k.name.data();
  row.model = k.model.data();
  if (row.sight == nullptr) row.sight = text(k.sight[0]);
  if (row.pain == nullptr) row.pain = text(k.pain);
  if (row.death == nullptr) row.death = text(k.death);
  row.health = static_cast<int>(k.health);
  row.gib = k.gib <= ge::classic::kQ1NeverGibbed ? kNoGib : static_cast<int>(k.gib);
  row.walk = k.walk * 10;
  row.run = k.run * 10;
  row.mins = {k.mins[0], k.mins[1], k.mins[2]};
  row.maxs = {k.maxs[0], k.maxs[1], k.maxs[2]};
  row.flies = k.body == ge::classic::Q1Body::flies;
  row.swims = k.body == ge::classic::Q1Body::swims;
  return row;
}
#endif  // SE_BUILT_Q1

}  // namespace ge::classic::roster
