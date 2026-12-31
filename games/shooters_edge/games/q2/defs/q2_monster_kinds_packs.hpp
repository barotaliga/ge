// QUAKE II'S MONSTER ROSTER, the mission packs' rows (q2_monster_kinds.hpp joins them after the
// base game's): Ground Zero's monsters and bosses, and The Reckoning's, each found only under
// its pack (`kind_named`).
//
// ge:summary Quake II's monster roster, the mission packs' rows: Ground Zero's and The Reckoning's
// ge:keywords q2 monsters roster ground-zero rogue reckoning xatrix carrier widow stalker gekk
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include "shooters_edge/games/q2/defs/q2_monster_kind.hpp"

namespace ge::classic::roster {

inline constexpr Kind kPackKinds[] = {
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

}  // namespace ge::classic::roster
