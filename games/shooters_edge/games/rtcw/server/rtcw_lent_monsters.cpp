// The enemies this game lends the others (rtcw_lent_monsters.hpp).
//
// ge:summary The rows of the enemies this game lends the others: figures, clips, attacks, sounds
// ge:keywords rtcw rtcw_lent_monsters lent-monsters lends_monsters cr_monsters lent-run lent-attack
// ge:skill classic shooter
// ge:test tests/rtcw_lent_monsters_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_lent_monsters.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_fires.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent_minds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flames.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

using gc::LentAttack;
using gc::LentMonster;
using gc::LentRun;
using gc::LentStrike;
using A = gc::RtcwCastAttribute;
using C = gc::RtcwCastCharacter;

constexpr float kSecondMs = 1000;
constexpr float seconds(int32_t ms) { return static_cast<float>(ms) / kSecondMs; }

// THE CLIPS

constexpr LentRun ends(std::string_view name, std::string_view clip, int32_t frames) {
  return {.name = name, .legs = clip, .frames = frames, .once = true};
}
constexpr LentRun falls(std::string_view name, std::string_view clip, int32_t frames) {
  return {.name = name, .legs = clip, .frames = frames, .once = true, .armed = false};
}

constexpr LentRun kGunman[] = {
    {"stand", "alert_idle_2h", {}, 40},
    {"walk", "alert_walk_2h", {}, 28},
    {"run", "alert_run_2h", {}, 6},
    {"fire", "firing_machinegun", {}, 9},
    ends("throw", "firing_grenadeA", 13),
    ends("pain1", "pain_chest", 10),
    ends("pain2", "pain_shoulderR", 8),
    ends("pain3", "pain_shoulderL", 8),
    falls("death1", "death_machinegun_1", 20),
    falls("death2", "death_gut", 23),
    falls("death3", "death_rifle_torso_1", 19),
};
constexpr LentRun kOfficer[] = {
    {"stand", "alert_idle_1h", {}, 47}, {"walk", "alert_walk_1h", {}, 19},
    {"run", "alert_run_1h", {}, 5},     {"fire", "firing_pistolA_1", {}, 5},
    ends("pain1", "pain_chest", 10),    ends("pain2", "pain_shoulderR", 8),
    ends("pain3", "pain_shoulderL", 8), falls("death1", "death_machinegun_1", 20),
    falls("death2", "death_gut", 23),   falls("death3", "death_rifle_torso_1", 19),
};
constexpr LentRun kSniper[] = {
    {"stand", "alert_idle_2h", {}, 40}, {"walk", "alert_walk_2h", {}, 28},
    {"run", "alert_run_2h", {}, 6},     ends("fire", "firing_rifle", 11),
    ends("pain1", "pain_chest", 10),    ends("pain2", "pain_shoulderR", 8),
    ends("pain3", "pain_shoulderL", 8), falls("death1", "death_machinegun_1", 20),
    falls("death2", "death_gut", 23),   falls("death3", "death_rifle_torso_1", 19),
};
constexpr LentRun kElite[] = {
    {"stand", "alert_idle_2h", {}, 61},
    {"walk", "alert_walk_2h", {}, 23},
    {"run", "alert_run_2h", {}, 4},
    {"fire", "firing_machinegun", {}, 11},
    ends("throw", "firing_grenadeA", 13),
    ends("pain1", "pain_chest", 10),
    ends("pain2", "pain_shoulderR", 13),
    ends("pain3", "pain_shoulderL", 15),
    falls("death1", "death_machinegun_1", 22),
    falls("death2", "death_gut", 23),
    falls("death3", "death_machinegun_2", 17),
};
constexpr LentRun kBlackGuard[] = {
    {"stand", "alert_idle_2h", {}, 40},
    {"walk", "alert_walk_2h", {}, 28},
    {"run", "alert_run_2h", {}, 6},
    {"fire", "firing_machinegun", {}, 9},
    ends("kick", "kick", 13),
    ends("pain1", "pain_chest", 10),
    ends("pain2", "pain_shoulderR", 8),
    ends("pain3", "pain_shoulderL", 8),
    falls("death1", "death_machinegun_1", 20),
    falls("death2", "death_gut", 23),
    falls("death3", "death_rifle_torso_1", 19),
};
constexpr LentRun kVenom[] = {
    {"stand", "alert_idle_2h", {}, 40}, {"walk", "alert_walk_2h", {}, 41},
    {"run", "alert_run_2h", {}, 6},     {"fire", "alert_walk_2h", "firing_venom", 41},
    ends("pain1", "pain_chest", 10),    ends("pain2", "pain_shoulderR", 8),
    ends("pain3", "pain_shoulderL", 8), falls("death1", "death_machinegun_1", 20),
    falls("death2", "death_gut", 23),   falls("death3", "death_rifle_torso_1", 19),
};
constexpr LentRun kZombie[] = {
    {"stand", "alert_idle", {}, 70}, {"walk", "walk_1", {}, 22},   {"run", "run", {}, 14},
    ends("claw", "attack1", 14),     ends("claws", "attack4", 15), ends("rakes", "attack5", 18),
    ends("pain1", "pain1", 9),       ends("pain2", "pain2", 12),   ends("death", "death_1", 33),
    ends("rise", "revive", 33),
};
constexpr LentRun kWarrior[] = {
    {"stand", "alert_idle", {}, 60},
    {"walk", "walk", {}, 13},
    {"run", "run", {}, 9},
    ends("swing1", "attack1", 13),
    ends("swing2", "attack2", 17),
    ends("swing3", "attack3", 21),
    {"shield", "defense", {}, 11},
    ends("pain1", "pain_chest", 12),
    ends("pain2", "pain_shoulderL", 10),
    ends("pain3", "pain_shoulderR", 9),
    ends("death1", "death_1", 30),
    ends("death2", "death_4", 23),
};
constexpr LentRun kLoper[] = {
    {"stand", "legs_idle", "torso_stand", 14},
    {"walk", "legs_walk", "torso_stand", 6},
    {"run", "legs_run", "torso_stand", 5},
    {"leap", "legs_extra3", "torso_attack", 7, true},
    {"shock", "legs_extra5", "torso_attack5", 31, true},
    ends("death1", "both_death1", 16),
    ends("death2", "both_death2", 15),
    ends("death3", "both_death3", 14),
};
constexpr LentRun kGiant[] = {
    {"stand", "alert_idle", {}, 72},       {"walk", "combat_walk_1", {}, 21},
    {"run", "combat_walk_run_1", {}, 16},  {"fire", "combat_walk_1", "combat_firing_1", 21},
    ends("rocket", "combat_firing_2", 12), ends("tesla", "combat_firing_3", 11),
    ends("pain1", "pain_chest", 13),       ends("pain2", "pain_shoulderL", 13),
    ends("death", "death_1", 64),
};

// THE ATTACKS

struct Heard {
  std::string_view fire, land, blast;
};

LentAttack gun(std::string_view name, int16_t run, std::string_view sound, std::string_view death) {
  const RtcwLentWay& w = *rtcw_lent_way(name);
  RtcwArmsNow now;
  now.character = w.character;
  LentAttack a;
  a.strike = LentStrike::rounds;
  a.run = run;
  a.shots = w.burst;
  a.every_s = seconds(gc::rtcw_gap_after_shot_sp(w.weapon));
  a.recover_s = a.every_s;
  a.damage = static_cast<float>(gc::rtcw_sp_round_damage(*gc::rtcw_sp_gun(w.weapon), true));
  a.spread = rtcw_lent_aim(w.weapon, w.accuracy, 0);
  a.reach = rtcw_cast_arms_range({}, {}, now, w.weapon);
  a.fire_sound = sound;
  a.death = death;
  return a;
}

// A weapon that bursts, thrown or fired.
LentAttack charge(int32_t weapon, LentStrike strike, int16_t run, const Heard& heard) {
  const gc::RtcwCharge& row = *gc::rtcw_sp_charge(weapon);
  const gc::RtcwLoad load = gc::rtcw_sp_load(row, true);
  LentAttack a;
  a.strike = strike;
  a.run = run;
  a.damage = static_cast<float>(load.strike);
  a.splash = static_cast<float>(load.blast);
  a.speed = load.speed;
  a.fire_sound = heard.fire;
  a.land_sound = heard.land;
  a.blast_sound = heard.blast;
  return a;
}

constexpr std::string_view kBlast = "weapons/rocket/rocklx1a.wav";

LentAttack grenade(std::string_view death) {
  constexpr float kHandS = 0.6f;  // from the arm's going back to its letting go
  LentAttack a = charge(gc::kRtcwWeaponGrenadeLauncher, LentStrike::grenade, 4,
                        {"weapons/grenade/grenlf1a.wav", "weapons/grenade/hgrenb1a.wav", kBlast});
  // aimed half way up: as much of the throw along as up
  constexpr float kHalfWayUp = -25, kAlong = 0.906f, kUp = 0.423f;
  const float speed = rtcw_throw_speed(gc::kRtcwWeaponGrenadeLauncher, kHalfWayUp);
  a.damage = 0;
  a.windup_s = kHandS;
  a.recover_s = 0.7f;
  a.speed = speed * kAlong;
  a.rise = speed * kUp;
  a.life_s = seconds(kRtcwGrenadeFuseMs);
  a.nearest = 200;
  a.reach = 800;
  a.missile = "models/ammo/grenade1.mdc";
  a.death = death;
  return a;
}
LentAttack rocket(std::string_view death) {
  LentAttack a = charge(gc::kRtcwWeaponPanzerfaust, LentStrike::rocket, 4,
                        {"weapons/rocket/rocklf1a.wav", {}, kBlast});
  a.windup_s = 0.4f;
  a.recover_s = 0.8f;
  a.nearest = 300;
  a.reach = 8000;
  a.missile = "models/ammo/rocket/rocket.mdc";
  a.death = death;
  return a;
}
LentAttack flames(std::string_view death) {
  LentAttack a;
  a.strike = LentStrike::flame;
  a.run = 3;
  a.shots = 16;
  a.recover_s = 0.2f;
  a.damage = static_cast<float>(kRtcwGoutTakes);
  a.reach = 575;
  a.moves = gc::rtcw_cast_row(C::kVenom).attributes[size_t(A::kWalkingSpeed)];
  a.start_sound = "weapons/flamethrower/fl_start.wav";
  a.fire_sound = "weapons/flamethrower/fl_fire.wav";
  a.death = death;
  return a;
}
LentAttack tesla(std::string_view death) {
  LentAttack a;
  a.strike = LentStrike::arc;
  a.run = 5;
  a.shots = 10;
  a.every_s = seconds(kRtcwTeslaEveryMs);
  a.recover_s = 0.3f;
  a.damage = static_cast<float>(kRtcwTeslaTakes) / 2;  // a character's does half the player's
  a.reach = 670;
  a.fire_sound = "weapons/tesla/zap2.wav";
  a.death = death;
  return a;
}

// A swing of claws or a blade: `shots` blows, the first after `windup`.
struct Swing {
  int16_t run = 0;
  float damage = 0, windup = 0, every = 0.1f;
  int16_t shots = 1;
  float after = 0.4f;
};
LentAttack swing(const Swing& of, float reach, std::string_view hits, std::string_view death) {
  LentAttack a;
  a.run = of.run;
  a.shots = of.shots;
  a.windup_s = of.windup;
  a.every_s = of.every;
  a.recover_s = of.after;
  a.damage = of.damage;
  a.reach = reach + kRtcwLentBodies;
  a.land_sound = hits;
  a.death = death;
  return a;
}

LentAttack spirits(std::string_view death) {
  LentAttack a;
  a.strike = LentStrike::spirit;
  a.run = 1;  // he walks on while they come
  a.shots = 3;
  a.windup_s = 1.2f;
  a.every_s = 2;
  a.damage = 6;
  a.speed = 300;
  a.nearest = 200;
  a.reach = 1000;
  a.moves = gc::rtcw_cast_row(C::kZombie).attributes[size_t(A::kWalkingSpeed)];
  a.life_s = 6;
  a.missile = "models/mapobjects/skull/skul2t.mdc";
  a.start_sound = "zombie/attack/spirit_start.wav";
  a.death = death;
  return a;
}
LentAttack shield() {
  LentAttack a;
  a.strike = LentStrike::burst;
  a.run = 6;
  a.shots = 4;
  a.every_s = 0.75f;
  a.nearest = 128;
  a.reach = 2000;
  a.moves = 60;
  return a;
}

LentAttack leap() {
  LentAttack a;
  a.strike = LentStrike::leap;
  a.run = 3;
  a.windup_s = 0.1f;
  a.recover_s = 1;
  a.damage = 40;  // the bolts he throws on the way, together
  a.speed = 750;
  a.rise = 300;
  a.nearest = 200;
  a.reach = 700;
  a.start_sound = "player/loper/attack/attack1.wav";
  a.land_sound = "weapons/melee/lop_hit1.wav";
  a.death = "was leapt on by a loper";
  return a;
}
LentAttack shock() {
  LentAttack a;
  a.strike = LentStrike::burst;
  a.run = 4;
  a.shots = 8;
  a.windup_s = 0.9f;
  a.every_s = 0.15f;
  a.recover_s = 0.6f;
  a.splash = 20;
  a.reach = 200;
  a.start_sound = "player/loper/attack/attack3.wav";
  a.fire_sound = "weapons/tesla/zap3.wav";
  a.death = "was shocked by a loper";
  return a;
}

struct Attacks {
  std::array<LentAttack, 2> soldier, elite, black, proto, loper;
  std::array<LentAttack, 1> officer, sniper, venom;
  std::array<LentAttack, 3> super;
  std::array<LentAttack, 4> zombie, warrior;
};

Attacks attacks() {
  constexpr std::string_view kVenomShot = "weapons/venom/venomf1.wav";
  constexpr float kClaws = 48, kBlade = 44, kFoot = 64;
  Attacks a;
  a.soldier = {gun("ai_soldier", 3, "weapons/mp40/mp40f1.wav", "was shot by a soldier"),
               grenade("was blown up by a soldier's grenade")};
  a.elite = {gun("ai_eliteguard", 3, "weapons/sten/stenf1.wav", "was shot by an elite guard"),
             grenade("was blown up by an elite guard's grenade")};
  a.officer = {gun("ai_officer", 3, "weapons/luger/lugerf1.wav", "was shot by an officer")};
  a.sniper = {gun("ai_sniper", 3, "weapons/mauser/sniperf1.wav", "was picked off by a sniper")};
  a.black = {gun("ai_blackguard", 3, "weapons/fg42/fg42f1.wav", "was shot by a black guard"),
             swing({4, 25, 0.3f, 0.1f, 1, 0.9f}, kFoot, "weapons/melee/fstatck.wav",
                   "was kicked down by a black guard")};
  a.black[1].kick = 300;
  a.venom = {flames("was burned by a venom soldier")};
  a.proto = {gun("ai_protosoldier", 3, kVenomShot, "was cut down by a protosoldier"),
             rocket("ate a protosoldier's rocket")};
  a.super = {gun("ai_supersoldier", 3, kVenomShot, "was cut down by a super soldier"),
             rocket("ate a super soldier's rocket"), tesla("was fried by a super soldier")};
  constexpr float kGiantsPace = 100;
  a.proto[0].moves = a.super[0].moves = kGiantsPace;
  constexpr std::string_view kClawed = "was clawed by a zombie", kCut = "was cut down by a warrior",
                             kFist = "weapons/melee/fstatck.wav",
                             kAxe = "weapons/melee/warz_hit.wav";
  a.zombie = {swing({3, 16, 0.55f}, kClaws, kFist, kClawed),
              swing({4, 12, 0.4f, 0.4f, 2}, kClaws, kFist, kClawed),
              swing({5, 20, 0.4f, 0.4f, 3}, kClaws, kFist, kClawed),
              spirits("was taken by a zombie's spirits")};
  a.warrior = {swing({3, 16, 0.5f}, kBlade, kAxe, kCut), swing({4, 16, 0.75f}, kBlade, kAxe, kCut),
               swing({5, 16, 0.9f}, kBlade, kAxe, kCut), shield()};
  constexpr float kSwingsOn = 150;  // he runs on while he swings
  for (LentAttack& s : std::span(a.warrior).first(3)) s.moves = kSwingsOn;
  a.loper = {leap(), shock()};
  return a;
}

// THE ROWS

using Three = std::array<std::string_view, 3>;

constexpr Three kMenSee{"player/infantryss/attack/attack2.wav",
                        "player/infantryss/attack/attack3.wav",
                        "player/infantryss/orders/angreif.wav"};
constexpr Three kMenHurt{"player/infantryss/pain/hurt25.wav", "player/infantryss/pain/hurt50.wav",
                         "player/infantryss/pain/hurt75.wav"};
constexpr Three kMenDie{"player/infantryss/death/death1.wav", "player/infantryss/death/death2.wav",
                        "player/infantryss/death/death3.wav"};
constexpr Three kDeadSee{"zombie/firstsight/firstsight1.wav", "zombie/firstsight/firstsight2.wav",
                         "zombie/firstsight/firstsight3.wav"};
constexpr Three kDeadHurt{"zombie/pain/pain25.wav", "zombie/pain/pain50.wav",
                          "zombie/pain/pain75.wav"};
constexpr Three kDeadDie{"zombie/death/death1.wav", "zombie/death/death2.wav",
                         "zombie/death/death3.wav"};

// What every kind has from its character's row: the pace, the turn, the size and when it bursts.
LentMonster of(std::string_view name, std::string_view title, float health) {
  const gc::RtcwCastRow& row = gc::rtcw_cast_row(rtcw_lent_way(name)->character);
  const auto trait = [&](A a) { return row.attributes[static_cast<size_t>(a)]; };
  LentMonster k;
  k.name = name;
  k.title = title;
  k.health = {health, health, health, health};
  k.gib_health = static_cast<float>(gc::kRtcwGibLine);
  k.eye = 32;
  if (row.large) {
    k.mins = {-32, -32, -24};
    k.maxs = {32, 32, 64};
    k.mass = 400;
    k.eye = 48;
  }
  k.walk_speed = trait(A::kWalkingSpeed);
  k.run_speed = trait(A::kRunningSpeed);
  k.turn = trait(A::kYawSpeed);
  k.notices = rtcw_lent_notices;
  k.struck = rtcw_lent_struck;
  return k;
}

void wears(LentMonster& k, std::string_view folder, std::string_view weapon,
           std::string_view skin = "default") {
  k.folder = folder;
  k.skin = skin;
  k.weapon = weapon;
}

// Its runs, and which of them are its pains and deaths, by their names' beginnings.
void moves_as(LentMonster& k, std::span<const LentRun> runs) {
  k.runs = runs;
  for (size_t i = 0; i < runs.size(); ++i) {
    const auto at = static_cast<int16_t>(i);
    if (runs[i].name.starts_with("pain")) {
      if (k.pains++ == 0) k.first_pain = at;
    } else if (runs[i].name.starts_with("death")) {
      if (k.deaths++ == 0) k.first_death = at;
    } else if (runs[i].name == "rise") {
      k.gets_up = at;
    }
  }
}
void sounds_as(LentMonster& k, const Three& sight, const Three& pain, const Three& death) {
  k.sight = sight;
  k.pain = pain;
  k.death = death;
}

struct Lent {
  Attacks all = attacks();
  std::array<LentMonster, 11> kinds;
  gc::LentMonsters monsters;
};

LentMonster man(const LentMonster& start, std::string_view folder, std::string_view weapon,
                std::span<const LentRun> runs, std::span<const LentAttack> attacks) {
  LentMonster k = start;
  wears(k, folder, weapon);
  moves_as(k, runs);
  sounds_as(k, kMenSee, kMenHurt, kMenDie);
  k.idle = {"player/infantryss/quer_rel/nada1.wav", "player/infantryss/quer_rel/nada2.wav",
            "player/infantryss/quer_rel/nada3.wav"};
  k.attacks = attacks;
  k.mind = rtcw_lent_gunman;
  return k;
}

LentMonster elite(std::span<const LentAttack> attacks) {
  LentMonster k = man(of("ai_eliteguard", "an elite guard", 60), "models/players/eliteguard/",
                      "models/weapons2/sten/sten.mdc", kElite, attacks);
  sounds_as(k, {},
            {"player/eliteguard/pain/hurt1.wav", "player/eliteguard/pain/hurt2.wav",
             "player/eliteguard/pain/hurt3.wav"},
            {"player/eliteguard/death/death1.wav", "player/eliteguard/death/death2.wav",
             "player/eliteguard/death/death3.wav"});
  k.idle = {};
  return k;
}
LentMonster burner(std::span<const LentAttack> attacks) {
  LentMonster k = man(of("ai_venom", "a venom soldier", 150), "models/players/venom/",
                      "models/weapons2/flamethrower/flamethrower.mdc", kVenom, attacks);
  sounds_as(k, {}, kMenHurt, kMenDie);
  k.idle = {};
  k.mind = rtcw_lent_burner;
  return k;
}
LentMonster dead(const LentMonster& start, std::string_view folder, std::string_view skin,
                 std::span<const LentRun> runs, std::span<const LentAttack> attacks) {
  LentMonster k = start;
  k.side = 1;  // the dead never turn on each other, but on the living
  wears(k, folder, {}, skin);
  moves_as(k, runs);
  sounds_as(k, kDeadSee, kDeadHurt, kDeadDie);
  k.attacks = attacks;
  k.mind = rtcw_lent_dead;
  return k;
}
LentMonster loper(std::span<const LentAttack> attacks) {
  constexpr std::string_view kGrowl = "player/loper/growl1.wav";
  LentMonster k = of("ai_loper", "a loper", 250);
  wears(k, "models/players/loper/", {});
  moves_as(k, kLoper);
  sounds_as(k, {kGrowl}, {kGrowl},
            {"player/loper/death/lop_death1.wav", "player/loper/death/lop_death2.wav",
             "player/loper/death/lop_death3.wav"});
  k.idle = {kGrowl};
  k.attacks = attacks;
  k.mind = rtcw_lent_loper;
  return k;
}
LentMonster giant(const LentMonster& start, std::string_view folder, std::string_view weapon,
                  std::span<const LentAttack> attacks) {
  constexpr float kNever = -10000;  // a giant is not torn apart
  LentMonster k = start;
  wears(k, folder, weapon);
  moves_as(k, kGiant);
  k.death = {"player/supersoldier/death/sup_death1.wav"};
  k.gib_health = kNever;
  k.mass = 1000;
  k.attacks = attacks;
  k.mind = rtcw_lent_giant;
  return k;
}

void fill(Lent& l) {
  constexpr std::string_view kMen = "models/players/infantryss/";
  const Attacks& a = l.all;
  l.kinds = {
      man(of("ai_soldier", "a soldier", 40), kMen, "models/weapons2/mp40/mp40.mdc", kGunman,
          a.soldier),
      man(of("ai_officer", "an officer", 30), "models/players/officerss/",
          "models/weapons2/luger/luger.mdc", kOfficer, a.officer),
      man(of("ai_sniper", "a sniper", 40), kMen, "models/weapons2/mauser/mauser.mdc", kSniper,
          a.sniper),
      elite(a.elite),
      man(of("ai_blackguard", "a black guard", 70), "models/players/blackguard/",
          "models/weapons2/fg42/fg42.mdc", kBlackGuard, a.black),
      burner(a.venom),
      dead(of("ai_zombie", "a zombie", 80), "models/players/zombie/", "default", kZombie, a.zombie),
      dead(of("ai_warzombie", "a warrior", 100), "models/players/warrior/", "crypt2", kWarrior,
           a.warrior),
      loper(a.loper),
      giant(of("ai_protosoldier", "a protosoldier", 600), "models/players/protosoldier/",
            "models/weapons2/venom/venom.mdc", a.proto),
      giant(of("ai_supersoldier", "a super soldier", 600), "models/players/supersoldier/",
            "models/weapons2/tesla/tesla.mdc", a.super),
  };
  l.kinds[1].head = "escape1";  // his figure has no plain head
  LentMonster& zombie = l.kinds[6];
  zombie.rises = 1;
  zombie.lies_s = 6;
  l.monsters.kinds = l.kinds;
}

}  // namespace

const gc::LentMonsters& rtcw_lent_monsters() {
  static const Lent& lent = []() -> const Lent& {
    static Lent made;
    fill(made);
    return made;
  }();
  return lent.monsters;
}

}  // namespace shooters_edge::server
