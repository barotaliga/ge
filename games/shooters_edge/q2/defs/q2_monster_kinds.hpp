// QUAKE II'S MONSTER ROSTER: every kind's numbers as data, read by q2_monsters.cpp. The
// numbers are the clean-room notes' (porting/shooters-edge/q2-monsters.md for the demo's
// roster, q2-monsters-full.md for the full game's); the timings between them are ours, built
// from the notes' frame counts at 0.1 s a frame.
//
// An attack is a wind-up, then shots on a loop (`every` s apart, `shots` of them a loop), then a
// recovery; at a loop's end it goes on with the chance `again` while it still has its mark. A kind
// has up to two blows (at even odds) and three ranged attacks (by `weight`).
//
// ge:summary Quake II's monster roster: health, boxes, speeds, every attack's numbers and timing
// ge:keywords q2 monsters roster monster-kinds attack-timing medic boss super-tank makron
// ge:keywords swimmer flier power-screen cr_monsters remix classic-monsters
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "shooters_edge/q1/defs/q1_monster_kinds.hpp"
#include "shooters_edge/q2/defs/q2_move.hpp"
#include "shooters_edge/q2/defs/q2_names.hpp"
#include "shooters_edge/q2/defs/q2_pack.hpp"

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
};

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
// rockets 0.3 s apart after a 2.3 s wind-up (again 40% at skill 2 and up); 19 bullets, one a frame.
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
                                 .burst_min = 1.9f,
                                 .burst_max = 1.9f};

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

// One of Quake's kinds under these rules: what it is from Quake's roster (q1/defs/
// q1_monster_kinds.hpp: its name, model, calls, health, gib health, box and body; its steps a
// tenth of a second as speeds), what it does from `row` (its weight, attacks and tests). A call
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

inline constexpr Kind kKinds[] = {
    // The demo's (q2-monsters.md § The demo's roster; speeds q2-monsters-full.md).
    {.classname = "monster_soldier_light",
     .name = "a light guard",
     .model = "models/monsters/soldier/tris.md2",
     .sight = "soldier/solsght1.wav",
     .pain = "soldier/solpain2.wav",
     .death = "soldier/soldeth2.wav",
     .health = 20,
     .gib = -30,
     .mass = 100,
     .walk = 34.8f,
     .run = 146,
     .missile = {{.fire = Fire::bolt,
                  .damage = 5,
                  .damage_max = 5,
                  .speed = 600,
                  .aim_h = 1000,
                  .aim_v = 500}}},
    {.classname = "monster_soldier",
     .name = "a guard",
     .model = "models/monsters/soldier/tris.md2",
     .sight = "soldier/solsght1.wav",
     .pain = "soldier/solpain1.wav",
     .death = "soldier/soldeth1.wav",
     .skin = 2,
     .health = 30,
     .gib = -30,
     .mass = 100,
     .walk = 34.8f,
     .run = 146,
     .missile = {{.fire = Fire::pellets,
                  .damage = 2,
                  .damage_max = 2,
                  .kick = 1,
                  .count = 12,
                  .h = 1000,
                  .v = 500,
                  .aim_h = 1000,
                  .aim_v = 500}}},
    {.classname = "monster_soldier_ss",
     .name = "a heavy guard",
     .model = "models/monsters/soldier/tris.md2",
     .sight = "soldier/solsght1.wav",
     .pain = "soldier/solpain3.wav",
     .death = "soldier/soldeth3.wav",
     .skin = 4,
     .health = 40,
     .gib = -30,
     .mass = 100,
     .walk = 34.8f,
     .run = 146,
     .missile = {{.fire = Fire::burst,
                  .damage = 2,
                  .damage_max = 2,
                  .kick = 4,
                  .h = 300,
                  .v = 500,
                  .burst_min = 0.3f,
                  .burst_max = 1,
                  .windup = 0.2f,
                  .aim_h = 1000,
                  .aim_v = 500}}},
    kInfantry,
    {.classname = "monster_gunner",
     .name = "a gunner",
     .model = "models/monsters/gunner/tris.md2",
     .sight = "gunner/sight1.wav",
     .pain = "gunner/gunpain1.wav",
     .death = "gunner/death1.wav",
     .health = 175,
     .gib = -70,
     .mass = 200,
     .walk = 49.5f,
     .run = 139,
     .close = 80,  // in reach of a blow: the chaingun, always
     // The chaingun: 0.7 s to spin up, 8 bullets, again half the time, 0.2 s behind him.
     .missile = {{.fire = Fire::burst,
                  .damage = 3,
                  .damage_max = 3,
                  .kick = 4,
                  .h = 300,
                  .v = 500,
                  .windup = 0.7f,
                  .every = 0.1f,
                  .loop = 0.8f,
                  .again = 0.5f,
                  .lead = -0.2f},
                 // Four grenades 0.3 s apart.
                 {.fire = Fire::grenade,
                  .damage = 50,
                  .damage_max = 50,
                  .speed = 600,
                  .windup = 0.4f,
                  .every = 0.3f,
                  .loop = 1.0f,
                  .shots = 4}},
     .search = {"gunner/gunsrch1.wav"}},
    {.classname = "monster_berserk",
     .name = "a berserker",
     .model = "models/monsters/berserk/tris.md2",
     .sight = "berserk/sight.wav",
     .pain = "berserk/berpain2.wav",
     .death = "berserk/berdeth2.wav",
     .health = 240,
     .gib = -60,
     .mass = 250,
     .walk = 61.3f,
     .run = 192,
     .melee = {club(15, 20, 400), club(5, 10, 400)},  // the spike or the club, even odds
     .search = {"berserk/bersrch1.wav"}},
    {.classname = "monster_parasite",
     .name = "a parasite",
     .model = "models/monsters/parasite/tris.md2",
     .sight = "parasite/parsght1.wav",
     .pain = "parasite/parpain1.wav",
     .death = "parasite/pardeth1.wav",
     .health = 175,
     .gib = -50,
     .mass = 250,
     .walk = 254,
     .run = 254,
     .maxs = {16, 16, 24},
     .missile = {{Fire::drain, 5, 2, 0}}},
    {.classname = "monster_flyer",
     .name = "a flyer",
     .model = "models/monsters/flyer/tris.md2",
     .sight = "flyer/flysght1.wav",
     .pain = "flyer/flypain1.wav",
     .death = "flyer/flydeth1.wav",
     .health = 50,
     .gib = 0,
     .mass = 50,
     .walk = 50,
     .run = 100,
     // Two slashes 0.5 s apart, again 80% of the time while in reach.
     .melee = {{.fire = Fire::club,
                .damage = 5,
                .damage_max = 5,
                .every = 0.5f,
                .loop = 1.0f,
                .again = 0.8f}},
     // Eight bolts, one a frame, after 0.3 s.
     .missile = {{.fire = Fire::bolt,
                  .damage = 1,
                  .damage_max = 1,
                  .speed = 1000,
                  .every = 0.1f,
                  .loop = 0.8f}},
     .flies = true,
     .end = End::explode,  // bursts at once, nothing left
     .idle = "flyer/flysrch1.wav",
     .loop = "flyer/flyidle1.wav"},
    {.classname = "monster_tank",
     .name = "a tank",
     .model = "models/monsters/tank/tris.md2",
     .sight = "tank/sight1.wav",
     .pain = "tank/tnkpain2.wav",
     .death = "tank/death.wav",
     .health = 750,
     .gib = -200,
     .mass = 500,
     .walk = 46.9f,
     .run = 46.9f,
     .mins = {-32, -32, -16},
     .maxs = {32, 32, 72},
     .missile = {kTankBlaster, kTankRockets, kTankGun},
     .by_range = true,
     .idle = "tank/tnkidle1.wav"},
    {.classname = "monster_tank_commander",
     .name = "a tank commander",
     .model = "models/monsters/tank/tris.md2",
     .sight = "tank/sight1.wav",
     .pain = "tank/tnkpain2.wav",
     .death = "tank/death.wav",
     .skin = 2,
     .health = 1000,
     .gib = -225,
     .mass = 500,
     .walk = 46.9f,
     .run = 46.9f,
     .mins = {-32, -32, -16},
     .maxs = {32, 32, 72},
     .missile = {kTankBlaster, kTankRockets, kTankGun},
     .by_range = true,
     .idle = "tank/tnkidle1.wav"},

    // The full game's (q2-monsters-full.md § The classes).
    {.classname = "monster_medic",
     .name = "a medic",
     .model = "models/monsters/medic/tris.md2",
     .sight = "medic/medsght1.wav",
     .pain = "medic/medpain1.wav",
     .death = "medic/meddeth1.wav",
     .health = 300,
     .gib = -130,
     .mass = 400,
     .walk = 92.6f,
     .run = 248.2f,
     .mins = {-24, -24, -24},
     .maxs = {24, 24, 32},
     // Two bolts, then nineteen times in twenty a run of twelve.
     .missile = {{.fire = Fire::bolt,
                  .damage = 2,
                  .damage_max = 2,
                  .speed = 1000,
                  .windup = 0.8f,
                  .every = 0.3f,
                  .loop = 0.4f,
                  .again = 0.95f,
                  .again_max = 1,
                  .again_every = 0.1f,
                  .again_loop = 1.2f,
                  .recover = 0.1f}},
     .medic = true,
     .idle = "medic/idle.wav",
     .search = {"medic/medsrch1.wav"},
     .search_reach = 2},
    kBrain,
    kIronMaiden,
    kGladiator,
    {.classname = "monster_mutant",
     .name = "a mutant",
     .model = "models/monsters/mutant/tris.md2",
     .sight = "mutant/mutsght1.wav",
     .pain = "mutant/mutpain1.wav",
     .death = "mutant/mutdeth1.wav",
     .health = 300,
     .gib = -120,
     .mass = 300,
     .walk = 75,
     .run = 226.7f,
     .revive_after = 65,
     .mins = {-32, -32, -24},
     .maxs = {32, 32, 48},
     .melee = {{.fire = Fire::club,
                .damage = 10,
                .damage_max = 14,
                .kick = 100,
                .windup = 0.2f,
                .every = 0.3f,
                .loop = 0.7f,
                .again = 1,
                .recover = 0.1f}},
     .missile = {{.fire = Fire::leap,
                  .damage = 40,
                  .damage_max = 50,
                  .speed = 600,
                  .windup = 0.2f,
                  .recover = 0.3f}},
     .test = Test::mutant,
     .idle = "mutant/mutidle1.wav",
     .search = {"mutant/mutsrch1.wav"}},
    {.classname = "monster_floater",
     .name = "a technician",
     .model = "models/monsters/float/tris.md2",
     .sight = "floater/fltsght1.wav",
     .pain = "floater/fltpain1.wav",
     .death = "floater/fltdeth1.wav",
     .health = 200,
     .gib = kNoGib,
     .mass = 300,
     .walk = 50,
     .run = 130,
     .mins = {-24, -24, -24},
     .maxs = {24, 24, 32},
     .melee = {{.fire = Fire::zap, .damage = 5, .damage_max = 10, .windup = 0.8f, .recover = 2.6f},
               {.fire = Fire::club,
                .damage = 5,
                .damage_max = 10,
                .kick = -50,
                .windup = 1.1f,
                .recover = 1.4f}},
     .missile = {{.fire = Fire::bolt,
                  .damage = 1,
                  .damage_max = 1,
                  .speed = 1000,
                  .windup = 0.3f,
                  .every = 0.1f,
                  .loop = 0.7f,
                  .recover = 0.4f}},
     .flies = true,
     .end = End::explode,
     .idle = "floater/fltidle1.wav",
     .loop = "floater/fltsrch1.wav"},
    {.classname = "monster_hover",
     .name = "an icarus",
     .model = "models/monsters/hover/tris.md2",
     .sight = "hover/hovsght1.wav",
     .pain = "hover/hovpain1.wav",
     .death = "hover/hovdeth1.wav",
     .health = 240,
     .gib = -100,
     .mass = 150,
     .walk = 40,
     .run = 100,
     .death_time = 1.1f,
     .mins = {-24, -24, -24},
     .maxs = {24, 24, 32},
     .missile = {{.fire = Fire::bolt,
                  .damage = 1,
                  .damage_max = 1,
                  .speed = 1000,
                  .windup = 0.3f,
                  .every = 0.1f,
                  .loop = 0.3f,
                  .shots = 2,
                  .again = 0.6f,
                  .recover = 0.2f}},
     .flies = true,
     .end = End::crash,
     .search = {"hover/hovsrch1.wav", "hover/hovsrch2.wav"},
     .loop = "hover/hovidle1.wav"},
    {.classname = "monster_flipper",
     .name = "a barracuda shark",
     .model = "models/monsters/flipper/tris.md2",
     .sight = "flipper/flpsght1.wav",
     .pain = "flipper/flppain1.wav",
     .death = "flipper/flpdeth1.wav",
     .health = 50,
     .gib = -30,
     .mass = 100,
     .walk = 40,
     .run = 240,
     .mins = {-16, -16, 0},
     .maxs = {16, 16, 32},
     .melee = {{.fire = Fire::club,
                .damage = 5,
                .damage_max = 5,
                .windup = 1.3f,
                .every = 0.5f,
                .loop = 0.6f,
                .recover = 0.1f}},
     .swims = true},
    kSuperTank,
    {.classname = "monster_boss2",
     .name = "a hornet",
     .model = "models/monsters/boss2/tris.md2",
     .pain = "bosshovr/bhvpain1.wav",
     .death = "bosshovr/bhvdeth1.wav",
     .health = 2000,
     .gib = kNoGib,
     .mass = 1000,
     .walk = 80,
     .run = 80,
     .close = 125,
     .death_time = 4.9f,
     .mins = {-56, -56, 0},
     .maxs = {56, 56, 80},
     .missile = {{.fire = Fire::guns,
                  .damage = 6,
                  .damage_max = 6,
                  .kick = 4,
                  .count = 2,
                  .h = 300,
                  .v = 500,
                  .windup = 0.9f,
                  .every = 0.1f,
                  .loop = 0.6f,
                  .shots = 5,
                  .again = 0.7f,
                  .recover = 0.4f,
                  .weight = 0.6f,
                  .lead = -0.2f},
                 {.fire = Fire::rockets,
                  .damage = 50,
                  .damage_max = 50,
                  .speed = 500,
                  .count = 4,
                  .windup = 1.2f,
                  .every = 0.1f,
                  .loop = 0.1f,
                  .recover = 0.8f,
                  .weight = 0.4f}},
     .flies = true,
     .test = Test::hover,
     .end = End::boss,
     .search = {"bosshovr/bhvunqv1.wav"},
     .search_odds = 0.5f,
     .search_reach = 0,
     .loop = "bosshovr/bhvengn1.wav"},
    {.classname = "monster_jorg",
     .name = "Jorg",
     .model = "models/monsters/boss3/jorg/tris.md2",
     .pain = "boss3/bs3pain1.wav",
     .death = "boss3/bs3deth1.wav",
     .health = 3000,
     .gib = kNoGib,
     .mass = 1000,
     .walk = 76.4f,
     .run = 76.4f,
     .death_time = 4.9f,
     .mins = {-80, -80, 0},
     .maxs = {80, 80, 140},
     .missile = {{.fire = Fire::guns,
                  .damage = 6,
                  .damage_max = 6,
                  .kick = 4,
                  .count = 2,
                  .h = 300,
                  .v = 500,
                  .windup = 0.8f,
                  .every = 0.1f,
                  .loop = 0.6f,
                  .again = 0.9f,
                  .recover = 0.4f,
                  .weight = 0.75f,
                  .lead = -0.2f},
                 {.fire = Fire::bfg,
                  .damage = 50,
                  .damage_max = 50,
                  .speed = 300,
                  .windup = 0.6f,
                  .recover = 0.6f,
                  .weight = 0.25f,
                  .reach = 200}},
     .test = Test::rider,
     .end = End::launch,
     .search = {"boss3/bs3srch1.wav", "boss3/bs3srch2.wav", "boss3/bs3srch3.wav"}},
    {.classname = "monster_makron",
     .name = "the Makron",
     .model = "models/monsters/boss3/rider/tris.md2",
     .pain = "makron/pain2.wav",
     .death = "makron/death.wav",
     .health = 3000,
     .gib = -2000,
     .mass = 500,
     .walk = 84,
     .run = 84,
     .death_time = 9.5f,
     .mins = {-30, -30, 0},
     .maxs = {30, 30, 90},
     .missile = {{.fire = Fire::bfg,
                  .damage = 50,
                  .damage_max = 50,
                  .speed = 300,
                  .windup = 0.3f,
                  .recover = 0.4f,
                  .weight = 0.3f,
                  .reach = 300},
                 {.fire = Fire::sweep,
                  .damage = 15,
                  .damage_max = 15,
                  .speed = 1000,
                  .windup = 0.4f,
                  .every = 0.1f,
                  .loop = 1.7f,
                  .recover = 0.5f,
                  .weight = 0.3f},
                 {.fire = Fire::rail,
                  .damage = 50,
                  .damage_max = 50,
                  .kick = 100,
                  .windup = 0.8f,
                  .recover = 0.7f,
                  .weight = 0.4f,
                  .remember = 0.1f}},
     .test = Test::rider},
    {.classname = "monster_boss3_stand",
     .name = "the Makron",
     .model = "models/monsters/boss3/rider/tris.md2",
     .mins = {-32, -32, 0},
     .maxs = {32, 32, 90},
     .prop = true},
    {.classname = "monster_commander_body",
     .name = "a tank commander",
     .model = "models/monsters/commandr/tris.md2",
     .mins = {-32, -32, 0},
     .maxs = {32, 32, 48},
     .prop = true,
     .keep = true},
    // A prisoner (q2-campaign.md § misc_insane): never fights back; spawnflag 8 hangs it.
    {.classname = "misc_insane",
     .name = "a prisoner",
     .model = "models/monsters/insane/tris.md2",
     .pain = "player/male/pain50_1.wav",
     .death = "player/male/death1.wav",
     .health = 100,
     .gib = -50,
     .mass = 300,
     .good = true},
    // A turret's driver (q2-campaign.md § turret_breach): rides the breach and aims it.
    {.classname = "turret_driver",
     .name = "a turret",
     .model = "models/monsters/infantry/tris.md2",
     .pain = "infantry/infpain1.wav",
     .death = "infantry/infdeth1.wav",
     .health = 100,
     .gib = 0,
     .mass = 200,
     .turret = true},
    // Quake's campaign monsters (classic remix's `cr_monsters q1` under Quake II's rules,
    // profiles/remix_monsters.hpp): what each is from Quake's roster (`from_q1`), what it does
    // here beside it.
    from_q1(*ge::classic::q1_monster("monster_army"), Kind{.mass = 100,
                                                           .missile = {{.fire = Fire::pellets,
                                                                        .damage = 4,
                                                                        .damage_max = 4,
                                                                        .count = 4,
                                                                        .h = 819,
                                                                        .v = 819,
                                                                        .windup = 0.4f,
                                                                        .recover = 0.3f}}}),
    from_q1(*ge::classic::q1_monster("monster_dog"), Kind{.mass = 100,
                                                          .melee = {{.fire = Fire::club,
                                                                     .damage = 0,
                                                                     .damage_max = 24,
                                                                     .kick = 0,
                                                                     .windup = 0.2f,
                                                                     .recover = 0.2f}},
                                                          .missile = {{.fire = Fire::leap,
                                                                       .damage = 10,
                                                                       .damage_max = 20,
                                                                       .speed = 300,
                                                                       .windup = 0.1f,
                                                                       .recover = 0.4f}},
                                                          .test = Test::mutant}),
    from_q1(*ge::classic::q1_monster("monster_enforcer"), Kind{.mass = 200,
                                                               .missile = {{.fire = Fire::bolt,
                                                                            .damage = 15,
                                                                            .damage_max = 15,
                                                                            .speed = 600,
                                                                            .windup = 0.5f,
                                                                            .every = 0.4f,
                                                                            .loop = 0.5f,
                                                                            .recover = 0.3f}}}),
    from_q1(*ge::classic::q1_monster("monster_knight"), Kind{.mass = 150,
                                                             .melee = {{.fire = Fire::club,
                                                                        .damage = 0,
                                                                        .damage_max = 9,
                                                                        .kick = 0,
                                                                        .windup = 0.2f,
                                                                        .every = 0.2f,
                                                                        .loop = 0.3f,
                                                                        .recover = 0.5f}}}),
    from_q1(*ge::classic::q1_monster("monster_ogre"), Kind{.mass = 300,
                                                           .melee = {{.fire = Fire::club,
                                                                      .damage = 0,
                                                                      .damage_max = 12,
                                                                      .kick = 0,
                                                                      .windup = 0.2f,
                                                                      .every = 0.1f,
                                                                      .loop = 0.4f,
                                                                      .recover = 0.2f}},
                                                           .missile = {{.fire = Fire::grenade,
                                                                        .damage = 40,
                                                                        .damage_max = 40,
                                                                        .speed = 600,
                                                                        .windup = 0.3f,
                                                                        .recover = 0.2f}}}),
    from_q1(*ge::classic::q1_monster("monster_ogre"), Kind{.classname = "monster_ogre_marksman",
                                                           .mass = 300,
                                                           .melee = {{.fire = Fire::club,
                                                                      .damage = 0,
                                                                      .damage_max = 12,
                                                                      .kick = 0,
                                                                      .windup = 0.2f,
                                                                      .every = 0.1f,
                                                                      .loop = 0.4f,
                                                                      .recover = 0.2f}},
                                                           .missile = {{.fire = Fire::grenade,
                                                                        .damage = 40,
                                                                        .damage_max = 40,
                                                                        .speed = 600,
                                                                        .windup = 0.3f,
                                                                        .recover = 0.2f}}}),
    from_q1(*ge::classic::q1_monster("monster_hell_knight"), Kind{.mass = 250,
                                                                  .melee = {{.fire = Fire::club,
                                                                             .damage = 0,
                                                                             .damage_max = 6,
                                                                             .kick = 0,
                                                                             .windup = 0.4f,
                                                                             .every = 0.1f,
                                                                             .loop = 0.7f,
                                                                             .recover = 0.2f}},
                                                                  .missile = {{.fire = Fire::bolt,
                                                                               .damage = 9,
                                                                               .damage_max = 9,
                                                                               .speed = 300,
                                                                               .windup = 0.5f,
                                                                               .every = 0.1f,
                                                                               .loop = 0.6f,
                                                                               .recover = 0.3f}}}),
    from_q1(*ge::classic::q1_monster("monster_wizard"), Kind{.mass = 100,
                                                             .missile = {{.fire = Fire::bolt,
                                                                          .damage = 9,
                                                                          .damage_max = 9,
                                                                          .speed = 600,
                                                                          .windup = 0.5f,
                                                                          .every = 0.2f,
                                                                          .loop = 0.3f,
                                                                          .recover = 0.4f}}}),
    from_q1(*ge::classic::q1_monster("monster_zombie"), Kind{.mass = 100,
                                                             .missile = {{.fire = Fire::grenade,
                                                                          .damage = 10,
                                                                          .damage_max = 10,
                                                                          .speed = 600,
                                                                          .windup = 1,
                                                                          .recover = 0.4f}}}),
    from_q1(*ge::classic::q1_monster("monster_demon1"), Kind{.mass = 300,
                                                             .melee = {{.fire = Fire::club,
                                                                        .damage = 10,
                                                                        .damage_max = 15,
                                                                        .kick = 0,
                                                                        .windup = 0.4f,
                                                                        .every = 0.3f,
                                                                        .loop = 0.4f,
                                                                        .recover = 0.4f}},
                                                             .missile = {{.fire = Fire::leap,
                                                                          .damage = 40,
                                                                          .damage_max = 50,
                                                                          .speed = 600,
                                                                          .windup = 0.2f,
                                                                          .recover = 0.4f}},
                                                             .test = Test::mutant}),
    from_q1(*ge::classic::q1_monster("monster_shalrath"), Kind{.mass = 400,
                                                               .missile = {{.fire = Fire::rockets,
                                                                            .damage = 80,
                                                                            .damage_max = 80,
                                                                            .speed = 400,
                                                                            .windup = 0.7f,
                                                                            .recover = 0.4f}}}),
    from_q1(*ge::classic::q1_monster("monster_shambler"), Kind{.mass = 500,
                                                               .melee = {{.fire = Fire::club,
                                                                          .damage = 10,
                                                                          .damage_max = 60,
                                                                          .kick = 100,
                                                                          .windup = 0.6f,
                                                                          .recover = 0.5f}},
                                                               .missile = {{.fire = Fire::rail,
                                                                            .damage = 10,
                                                                            .damage_max = 10,
                                                                            .windup = 0.6f,
                                                                            .every = 0.1f,
                                                                            .loop = 0.3f,
                                                                            .recover = 0.4f}}}),
    from_q1(*ge::classic::q1_monster("monster_fish"), Kind{.sight = "fish/idle.wav",
                                                           .mass = 50,
                                                           .melee = {{.fire = Fire::club,
                                                                      .damage = 0,
                                                                      .damage_max = 6,
                                                                      .kick = 0,
                                                                      .windup = 0.3f,
                                                                      .every = 0.2f,
                                                                      .loop = 0.6f,
                                                                      .recover = 0.3f}}}),
    from_q1(*ge::classic::q1_monster("monster_tarbaby"), Kind{.death = "blob/death1.wav",
                                                              .mass = 100,
                                                              .missile = {{.fire = Fire::leap,
                                                                           .damage = 10,
                                                                           .damage_max = 20,
                                                                           .speed = 600,
                                                                           .windup = 0.2f,
                                                                           .recover = 0.4f}},
                                                              .end = End::explode,
                                                              .burst = 120}),
    // A scripted figure (q2_actor.hpp): walks its target_actor points when used, says its lines,
    // taunts a player who shoots it and fights only what an ATTACK point or a monster's blow names.
    {.classname = "misc_actor",
     .name = "a man",
     .model = "players/male/tris.md2",
     .health = 100,
     .gib = -80,
     .mass = 200,
     .walk = 48.75f,  // 39 units over its 8 walking frames
     .run = 128.3f,   // 77 over its 6 running frames
     .missile = {{.fire = Fire::burst,
                  .damage = 3,
                  .damage_max = 3,
                  .kick = 4,
                  .h = 300,
                  .v = 500,
                  .burst_min = 1.0f,
                  .burst_max = 2.5f}},
     .good = true},

    // Ground Zero's (gz-monsters.md § 7). The daedalus: the hover's body (its frames, runs, bursts
    // and fall) on skin 2, stronger and heavier, its bolts green, a power screen in front.
    {.classname = "monster_daedalus",
     .name = "a daedalus",
     .model = "models/monsters/hover/tris.md2",
     .sight = "daedalus/daedsght1.wav",
     .pain = "daedalus/daedpain1.wav",
     .death = "daedalus/daeddeth1.wav",
     .skin = 2,
     .health = 450,
     .gib = -100,
     .mass = 225,
     .walk = 40,
     .run = 100,
     .death_time = 1.1f,
     .mins = {-24, -24, -24},
     .maxs = {24, 24, 32},
     .missile = {{.fire = Fire::bolt,
                  .damage = 1,
                  .damage_max = 1,
                  .speed = 1000,
                  .windup = 0.3f,
                  .every = 0.1f,
                  .loop = 0.3f,
                  .shots = 2,
                  .again = 0.6f,
                  .recover = 0.2f,
                  .shot = Shot::green_bolt}},
     .flies = true,
     .end = End::crash,
     .screen = true,
     .search = {"daedalus/daedsrch1.wav", "daedalus/daedsrch2.wav"},
     .loop = "daedalus/daedidle1.wav",
     .pack = Q2Pack::ground_zero,
     .like = "monster_hover"},
    // The medic commander: the medic's body on skin 2, its bolts green, and when it cannot raise
    // the dead it calls a group of guards in (q2_gz_monsters.cpp).
    {.classname = "monster_medic_commander",
     .name = "a medic commander",
     .model = "models/monsters/medic/tris.md2",
     .sight = "medic_commander/medsght.wav",
     .pain = "medic_commander/medpain1.wav",
     .death = "medic_commander/meddeth.wav",
     .skin = 2,
     .health = 600,
     .gib = -130,
     .mass = 600,
     .walk = 92.6f,
     .run = 248.2f,
     .mins = {-24, -24, -24},
     .maxs = {24, 24, 32},
     .missile = {{.fire = Fire::bolt,
                  .damage = 2,
                  .damage_max = 2,
                  .speed = 1000,
                  .windup = 0.8f,
                  .every = 0.3f,
                  .loop = 0.4f,
                  .again = 0.95f,
                  .again_max = 1,
                  .again_every = 0.1f,
                  .again_loop = 1.2f,
                  .recover = 0.1f,
                  .shot = Shot::green_bolt}},
     .medic = true,
     .idle = "medic_commander/medidle.wav",
     .search = {"medic_commander/medsrch.wav"},
     .search_reach = 2,
     .pack = Q2Pack::ground_zero,
     .like = "monster_medic"},
    // The turret: a gun on a wall, a floor or a ceiling that never moves (q2_gz_monsters.cpp
    // aims and fires it); mechanical, it explodes at its death.
    {.classname = "monster_turret",
     .name = "a turret",
     .model = "models/monsters/turret/tris.md2",
     .health = 240,
     .gib = -100,
     .mass = 250,
     .mins = {-12, -12, -12},
     .maxs = {12, 12, 12},
     .end = End::explode,
     .pack = Q2Pack::ground_zero},
    // The stalker: a spider on floors and ceilings (q2_gz_monsters.cpp: its jumps, its pounce,
    // its false death); green bolts, two claws.
    {.classname = "monster_stalker",
     .name = "a stalker",
     .model = "models/monsters/stalker/tris.md2",
     .sight = "stalker/sight.wav",
     .pain = "stalker/pain.wav",
     .death = "stalker/death.wav",
     .health = 250,
     .gib = -50,
     .mass = 250,
     .walk = 56.25f,  // 45 units over its 8 walking frames
     .run = 172.5f,   // 69 over its 4 running frames
     .mins = {-28, -28, -18},
     .maxs = {28, 28, 18},
     .melee = {club(5, 9, 50), club(5, 9, 50)},
     .missile = {{.fire = Fire::bolt,
                  .damage = 15,
                  .damage_max = 15,
                  .speed = 800,
                  .windup = 0.1f,
                  .recover = 0.2f,
                  .shot = Shot::green_bolt}},
     .idle = "stalker/idle.wav",
     .pack = Q2Pack::ground_zero},
    // Ground Zero's bosses (q2_gz_bosses.cpp plays their attacks, pains and deaths by hand; their
    // health is set by skill at spawn). The carrier: a flying gunship keeping 104 over its enemy,
    // two machine guns, grenades, rockets, a rail, and fliers it launches.
    {.classname = "monster_carrier",
     .name = "a carrier",
     .model = "models/monsters/carrier/tris.md2",
     .sight = "carrier/sight.wav",
     .health = 2000,
     .gib = -200,
     .mass = 1000,
     .walk = 40,
     .run = 60,
     .death_time = 1.6f,
     .mins = {-56, -56, -44},
     .maxs = {56, 56, 44},
     .flies = true,
     .end = End::boss,
     .loop = "bosshovr/bhvengn1.wav",
     .pack = Q2Pack::ground_zero,
     .yaw_speed = 15,
     .hover = 104,
     .laser_proof = true,
     .ignore_shots = true},
    // The black widow's first stage: a walker with a turret's blaster, rails, a kick and stalkers;
    // at her death she beams out and leaves her legs.
    {.classname = "monster_widow",
     .name = "the black widow",
     .model = "models/monsters/blackwidow/tris.md2",
     .health = 2000,
     .gib = kNoGib,
     .mass = 1500,
     .walk = 38.8f,  // 50.47 units over her 13 walking frames
     .run = 38.8f,
     .mins = {-40, -40, 0},
     .maxs = {40, 40, 144},
     .pack = Q2Pack::ground_zero,
     .yaw_speed = 30,
     .laser_proof = true,
     .ignore_shots = true},
    // Her second stage: a heat beam, a disruptor, a tongue that pulls, and stalkers; every stalker
    // in the level dies with her, and she burns down in a chain of blasts.
    {.classname = "monster_widow2",
     .name = "the black widow",
     .model = "models/monsters/blackwidow2/tris.md2",
     .health = 2800,
     .gib = -900,
     .mass = 2500,
     .walk = 75.8f,  // 68.24 units over her 9 walking frames
     .run = 75.8f,
     .mins = {-70, -70, 0},
     .maxs = {70, 70, 144},
     .pack = Q2Pack::ground_zero,
     .yaw_speed = 30,
     .laser_proof = true,
     .ignore_shots = true},
    // Ground Zero's flyer: the base one with a lower box top (16; 32 in the base game), and its
    // strafing burst (q2_gz_base_monsters.cpp).
    {.classname = "monster_flyer",
     .name = "a flyer",
     .model = "models/monsters/flyer/tris.md2",
     .sight = "flyer/flysght1.wav",
     .pain = "flyer/flypain1.wav",
     .death = "flyer/flydeth1.wav",
     .health = 50,
     .gib = 0,
     .mass = 50,
     .walk = 50,
     .run = 100,
     .maxs = {16, 16, 16},
     .melee = {{.fire = Fire::club,
                .damage = 5,
                .damage_max = 5,
                .every = 0.5f,
                .loop = 1.0f,
                .again = 0.8f}},
     .missile = {{.fire = Fire::bolt,
                  .damage = 1,
                  .damage_max = 1,
                  .speed = 1000,
                  .every = 0.1f,
                  .loop = 0.8f}},
     .flies = true,
     .end = End::explode,
     .idle = "flyer/flysrch1.wav",
     .loop = "flyer/flyidle1.wav",
     .pack = Q2Pack::ground_zero,
     .like = "monster_flyer"},
    // Ground Zero's iron maiden: its own model, the rest as the base game's (its rockets and blind
    // fire in q2_gz_base_monsters.cpp).
    {.classname = "monster_chick",
     .name = "an iron maiden",
     .model = "models/monsters/bitch2/tris.md2",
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
                  .recover = 0.5f}},
     .pack = Q2Pack::ground_zero,
     .like = "monster_chick"},
    // The kamikaze: a flyer that only charges its enemy at 400 and bursts on him within 90 (50,
    // straight to him), or bursts harmlessly where it is blocked; no pain
    // (q2_gz_base_monsters.cpp).
    {.classname = "monster_kamikaze",
     .name = "a flyer",
     .model = "models/monsters/flyer/tris.md2",
     .sight = "flyer/flysght1.wav",
     .pain = "flyer/flypain1.wav",
     .death = "flyer/flydeth1.wav",
     .health = 50,
     .gib = 0,
     .mass = 100,
     .walk = 400,
     .run = 400,
     .maxs = {16, 16, 16},
     .flies = true,
     .end = End::explode,
     .idle = "flyer/flysrch1.wav",
     .loop = "flyer/flyidle1.wav",
     .pack = Q2Pack::ground_zero,
     .like = "monster_flyer"},
    // The Reckoning's (q2-reckoning-monsters.md), found only under its pack (`kind_named`).
    // The three guards: the base guards' frames, moves and choices, a spread ten times tighter
    // (100 by 50 at 8192), and the pack's guns.
    {.classname = "monster_soldier_ripper",
     .name = "a ripper guard",
     .model = "models/monsters/soldierh/tris.md2",
     .sight = "soldier/solsght1.wav",
     .pain = "soldier/solpain2.wav",
     .death = "soldier/soldeth2.wav",
     .health = 50,
     .gib = -30,
     .mass = 100,
     .walk = 34.8f,
     .run = 146,
     // Three discs a frame apart from its third frame; again (from its second) at skill 3 half
     // the time.
     .missile = {{.fire = Fire::bolt,
                  .damage = 5,
                  .damage_max = 5,
                  .speed = 600,
                  .windup = 0.2f,
                  .every = 0.1f,
                  .loop = 0.3f,
                  .shots = 3,
                  .again = 0.5f,
                  .again_skill = 3,
                  .aim_h = 100,
                  .aim_v = 50,
                  .shot = Shot::ripper}},
     .pack = Q2Pack::reckoning,
     .like = "monster_soldier_light",
     .sounds = {"misc/lasfly.wav", "soldier/solatck2.wav", "infantry/infatck3.wav"}},
    {.classname = "monster_soldier_hypergun",
     .name = "a hyperblaster guard",
     .model = "models/monsters/soldierh/tris.md2",
     .sight = "soldier/solsght1.wav",
     .pain = "soldier/solpain1.wav",
     .death = "soldier/soldeth1.wav",
     .skin = 2,
     .health = 60,
     .gib = -30,
     .mass = 100,
     .walk = 34.8f,
     .run = 146,
     // Spun up on its second frame, three bolts, then 7 times in 10 a loop of two more, ending
     // in the spin-down: about 7.7 bolts a burst.
     .missile = {{.fire = Fire::bolt,
                  .damage = 1,
                  .damage_max = 1,
                  .speed = 600,
                  .windup = 0.2f,
                  .every = 0.1f,
                  .loop = 0.3f,
                  .shots = 3,
                  .again = 0.7f,
                  .again_every = 0.2f,
                  .again_loop = 0.4f,
                  .aim_h = 100,
                  .aim_v = 50,
                  .shot = Shot::blue_bolt,
                  .cry = "weapons/hyprbl1a.wav"}},
     .pack = Q2Pack::reckoning,
     .like = "monster_soldier",
     .flash = 17,  // every bolt: the tank's machine-gun slot
     .sounds = {"weapons/hyprbd1a.wav", "soldier/solatck1.wav", "infantry/infatck3.wav"}},
    {.classname = "monster_soldier_lasergun",
     .name = "a laser guard",
     .model = "models/monsters/soldierh/tris.md2",
     .sight = "soldier/solsght1.wav",
     .pain = "soldier/solpain3.wav",
     .death = "soldier/soldeth3.wav",
     .skin = 4,
     .health = 70,
     .gib = -30,
     .mass = 100,
     .walk = 34.8f,
     .run = 146,
     // A beam a frame held 4 to 11 frames from its third.
     .missile = {{.fire = Fire::laser,
                  .damage = 1,
                  .damage_max = 1,
                  .burst_min = 0.3f,
                  .burst_max = 1.0f,
                  .windup = 0.2f,
                  .words = Words::light}},
     .pack = Q2Pack::reckoning,
     .like = "monster_soldier_ss",
     .sounds = {"misc/lasfly.wav", "soldier/solatck3.wav", "infantry/infatck3.wav"}},
    // The gekk: claws in reach, else on land a spit or a leap nearly every frame it faces its
    // enemy; it swims in water, heals as it idles and bleeds green.
    {.classname = "monster_gekk",
     .name = "a gekk",
     .model = "models/monsters/gekk/tris.md2",
     .sight = "gek/gk_sght1.wav",
     .pain = "gek/gk_pain1.wav",
     .death = "gek/gk_deth1.wav",
     .health = 125,
     .gib = -30,
     .mass = 300,
     .walk = 116,
     .run = 232.5f,
     .mins = {-24, -24, -24},
     .maxs = {24, 24, 24},
     .melee = {{.fire = Fire::club,  // claws A: the left on its fourth frame
                .damage = 15,
                .damage_max = 19,
                .kick = 100,
                .windup = 0.3f,
                .recover = 0.5f,
                .words = Words::hurt},
               {.fire = Fire::club,  // claws B: the left on its third, the right on its sixth
                .damage = 15,
                .damage_max = 19,
                .kick = 100,
                .windup = 0.2f,
                .every = 0.3f,
                .loop = 0.4f,
                .shots = 2,
                .recover = 0.3f,
                .words = Words::hurt}},
     .missile = {{.fire = Fire::leap,  // off on its fifth frame; 10 to 20 on what it strikes
                  .damage = 10,
                  .damage_max = 20,
                  .speed = 700,
                  .windup = 0.4f,
                  .recover = 0.8f,
                  .words = Words::hurt,
                  .rise = 250},
                 {.fire = Fire::bolt,  // the spit, on its sixth frame
                  .damage = 5,
                  .damage_max = 5,
                  .speed = 550,
                  .windup = 0.5f,
                  .recover = 0.1f,
                  .shot = Shot::spit,
                  .words = Words::hurt}},
     .test = Test::gekk,
     .idle = "gek/gk_idle1.wav",
     .pack = Q2Pack::reckoning,
     .sounds = {"gek/gk_atck1.wav", "gek/gk_atck2.wav", "gek/gk_atck3.wav", "gek/gk_step1.wav",
                "gek/gk_step2.wav", "gek/gk_step3.wav", "mutant/thud1.wav", "misc/udeath.wav"},
     .pain_at_3 = true,
     .green = true,
     .heals = true,
     .amphibian = true,
     .chant = {"gek/gek_low.wav", "gek/gek_mid.wav", "gek/gek_high.wav"}},
    // The repair bot: roams and welds what is broken, raises the dead with its healing beam, and
    // fights only a player it has found: a bolt after a 2 s charge.
    {.classname = "monster_fixbot",
     .name = "a repair bot",
     .model = "models/monsters/fixbot/tris.md2",
     .pain = "flyer/flypain1.wav",
     .death = "flyer/flydeth1.wav",
     .health = 150,
     .gib = kNoGib,
     .mass = 150,
     .walk = 50,
     .run = 100,
     .mins = {-32, -32, -24},
     .maxs = {32, 32, 24},
     .missile = {{.fire = Fire::bolt,
                  .damage = 15,
                  .damage_max = 15,
                  .speed = 1000,
                  .windup = 2.0f,
                  .recover = 1.0f}},
     .flies = true,
     .end = End::explode,
     .medic = true,
     .pack = Q2Pack::reckoning,
     .flash = 62,  // the icarus's blaster slot
     .sounds = {"misc/welder1.wav", "misc/welder2.wav", "misc/welder3.wav", "misc/lasfly.wav"},
     .pain_at_3 = true,
     .repairs = true},
    // The beta gladiator: twice the health in a power shield's armour, phalanx rounds.
    [] {
      Kind k = kGladiator;
      k.classname = "monster_gladb";
      k.name = "a beta gladiator";
      k.model = "models/monsters/gladb/tris.md2";
      k.health = 800;
      k.mass = 350;
      // A round on its third and sixth frames, and its ninth at skill 3, at the remembered point.
      k.missile[0] = {.fire = Fire::bolt,
                      .damage = 100,
                      .damage_max = 100,
                      .speed = 725,
                      .windup = 0.2f,
                      .every = 0.3f,
                      .loop = 0.4f,
                      .shots = 2,
                      .again = 1,
                      .again_max = 1,
                      .again_loop = 0.1f,
                      .recover = 0.3f,
                      .closest = 112,
                      .again_skill = 3,
                      .shot = Shot::plasma,
                      .cry = "weapons/plasshot.wav"};
      k.pack = Q2Pack::reckoning;
      k.like = "monster_gladiator";
      k.shield = 400;
      k.pain_at_3 = true;
      return k;
    }(),
    // The beta iron maiden: the maiden's rocket made a heat-seeking one, 50 within 50.
    [] {
      Kind k = kIronMaiden;
      k.classname = "monster_chick_heat";
      k.name = "a beta iron maiden";
      k.skin = 3;
      k.hurt_skin = 1;  // the maiden's own hurt skin
      k.missile[0].shot = Shot::heat_rocket;
      k.pack = Q2Pack::reckoning;
      k.like = "monster_chick";
      return k;
    }(),
    // The beta super tank: a power shield of 400, and its flinches at skill 3.
    [] {
      Kind k = kSuperTank;
      k.classname = "monster_boss5";
      k.name = "a beta super tank";
      k.model = "models/monsters/boss5/tris.md2";
      k.pack = Q2Pack::reckoning;
      k.like = "monster_supertank";
      k.shield = 400;
      k.pain_at_3 = true;
      return k;
    }(),
    // The pack's super tank: spawn flag 8 gives it the same shield.
    [] {
      Kind k = kSuperTank;
      k.pack = Q2Pack::reckoning;
      k.shield = 400;
      k.shield_flag = 8;
      return k;
    }(),
    // The pack's brain: a ranged attack, near its tongue or its eyes' lasers at even odds,
    // farther the lasers.
    [] {
      Kind k = kBrain;
      // The tongue: the chest open from its fifth frame, strikes on its sixth and tenth.
      k.missile[0] = {.fire = Fire::tongue,
                      .damage = 5,
                      .damage_max = 5,
                      .kick = -1200,
                      .windup = 0.5f,
                      .every = 0.4f,
                      .loop = 0.5f,
                      .shots = 2,
                      .recover = 0.7f,
                      .words = Words::hurt,
                      .farthest = 500,
                      .cry = "brain/brnatck1.wav"};
      // The eyes: two beams a frame for ten frames, again from the second half the time.
      k.missile[1] = {.fire = Fire::laser,
                      .damage = 1,
                      .damage_max = 1,
                      .count = 2,
                      .windup = 0.1f,
                      .every = 0.1f,
                      .loop = 1.0f,
                      .again = 0.5f,
                      .again_loop = 0.9f,
                      .recover = 0.1f,
                      .words = Words::light};
      k.pack = Q2Pack::reckoning;
      k.sounds[0] = "brain/brnatck3.wav";
      k.sounds[1] = "misc/lasfly.wav";
      return k;
    }(),
    // The pack's trooper: its burst from its third frame, the cock after (the same count).
    [] {
      Kind k = kInfantry;
      k.missile[0].windup = 0.2f;
      k.pack = Q2Pack::reckoning;
      return k;
    }(),
};
inline constexpr int kKindCount = int(sizeof(kKinds) / sizeof(kKinds[0]));

// The roster's row of `classname` under `pack` by a scan of every row (`kind_named`).
constexpr int kind_named_scan(std::string_view classname, Q2Pack pack) {
  if (pack != Q2Pack::base)
    for (int k = 0; k < kKindCount; k++)
      if (kKinds[k].pack == pack && kKinds[k].classname != nullptr &&
          classname == kKinds[k].classname)
        return k;
  for (int k = 0; k < kKindCount; k++)
    if (kKinds[k].pack == Q2Pack::base && kKinds[k].classname != nullptr &&
        classname == kKinds[k].classname)
      return k;
  return -1;
}

// `kind_named_scan` answered from a table built once per pack: the server asks it of every
// entity's class name many times a frame, and the scan's string compares cost a fifth of a
// campaign's frame (docs/perf.md § Quake II's class names).
inline int kind_named_lookup(std::string_view classname, Q2Pack pack) {
  using Rows = std::vector<std::pair<std::string_view, int>>;
  static const auto kTables = [] {
    std::array<Rows, 3> rows;
    for (size_t p = 0; p < rows.size(); p++)
      for (int k = 0; k < kKindCount; k++)
        if (kKinds[k].classname != nullptr)
          rows[p].emplace_back(kKinds[k].classname,
                               kind_named_scan(kKinds[k].classname, static_cast<Q2Pack>(p)));
    return std::array<NameTable<int>, 3>{NameTable<int>(rows[0], -1), NameTable<int>(rows[1], -1),
                                         NameTable<int>(rows[2], -1)};
  }();
  return kTables[static_cast<size_t>(pack)](classname);
}

// The roster's row of `classname` under `pack`: the pack's own row first (one that replaces a base
// monster), then the base game's; -1 when there is none.
constexpr int kind_named(std::string_view classname, Q2Pack pack) {
  if (std::is_constant_evaluated()) return kind_named_scan(classname, pack);
  return kind_named_lookup(classname, pack);
}

// ---- Dodging: each kind's duck as data (q2_monsters.cpp's ducking) ----

// A kind's duck: its model's first frame of it (measured from the frame names), its frames, the
// one the box goes down on, the one held low until the hold's end, the one it comes up on, and
// each frame's walk along its facing (times `scale`, walked once a frame, not while held).
struct Duck {
  const char* classname;
  int16_t first;
  int16_t frames, down, held, up;
  float scale;
  int8_t steps[16];
};

constexpr Duck kDucks[] = {
    {"monster_soldier_light", 45, 5, 0, 1, 3, 1.2f, {5, -1, 1, 0, 5}},
    {"monster_soldier", 45, 5, 0, 1, 3, 1.2f, {5, -1, 1, 0, 5}},
    {"monster_soldier_ss", 45, 5, 0, 1, 3, 1.2f, {5, -1, 1, 0, 5}},
    {"monster_infantry", 120, 5, 0, 1, 3, 1, {-2, -5, 3, 4, 0}},
    {"monster_gunner", 201, 8, 0, 2, 6, 1.15f, {1, 1, 1, 0, -1, -1, 0, -1}},
    {"monster_medic",
     131,
     16,
     2,
     3,
     6,
     1,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}},
    {"monster_brain", 146, 8, 1, 2, 4, 1, {0, -2, 17, -3, -1, -5, -6, -6}},
    {"monster_chick", 83, 7, 0, 2, 4, 1, {0, 1, 4, -4, -5, 3, 1}},
};
// The soldiers' duck that shoots: down and a shot on its third frame, round again from its sixth
// while 0.4 s still falls inside the hold, up on its seventh; turning to the enemy all through.
constexpr Duck kDuckShoot{"", 30, 9, 2, -1, 6, 1.2f, {}};
constexpr int kDuckShootLoop = 5;

}  // namespace ge::classic::roster
