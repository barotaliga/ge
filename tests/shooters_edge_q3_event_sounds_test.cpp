// Tests of Quake III Arena's events as sound cues (games/q3/client/q3_event_sounds.hpp): a step's
// four files, a weapon's shot and where it ends, an item's own sound, a holdable used, the voice by
// the health left and by the figure; another game's weapon in a slot heard as its own.
//
// ge:summary Tests of Quake III Arena's event sound cues: steps, shots, impacts, items, voices
// ge:keywords test q3 event-sounds cues footsteps weapon-fire impact item-pickup voice pain
// ge:skill shooter audio
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/games/q3/client/q3_heard.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

std::vector<cl::Q3SoundCue> cues(int32_t event, int32_t parm = 0, int32_t weapon = 0,
                                 uint32_t roll = 0, bool quad = false) {
  cl::Q3SoundAsk ask;
  ask.event = event, ask.parm = parm, ask.weapon = weapon, ask.roll = roll, ask.quad = quad;
  std::vector<cl::Q3SoundCue> out;
  cl::q3_event_cues(ask, out);
  return out;
}

TEST(a_step_is_one_of_four_files_by_the_roll_on_the_bodys_channel) {
  std::set<std::string> files;
  for (uint32_t roll = 0; roll < 16; roll++) {
    const auto c = cues(gc::kQ3EvFootstep, 0, 0, roll);
    CHECK(c.size() == 1 && c[0].channel == cl::kQ3ChanBody);
    files.insert(c[0].name);
  }
  // A plain step is the figure's own kind: asked for in the figure's voice, opened by the kind.
  CHECK(files.size() == 4 && files.count("*+step1.wav") == 1 && files.count("*+step4.wav") == 1);
  cl::Q3FigureStep step;
  const std::string asked = cl::q3_voice_file("tankjr", "*+step3.wav");
  CHECK(cl::q3_figure_step(asked, step));
  CHECK(step.figure == "tankjr" && step.number == '3');
  CHECK(cl::q3_step_file(gc::Q3Footsteps::mech, step.number) == "player/footsteps/mech3.wav");
  CHECK(cl::q3_step_file(gc::Q3Footsteps::normal, '1') == "player/footsteps/step1.wav");
  CHECK(!cl::q3_figure_step("player/tankjr/jump1.wav", step));
  CHECK(!cl::q3_figure_step("player/footsteps/step3.wav", step));
  CHECK(!cl::q3_figure_step("player/tankjr/+step9.wav", step));
  CHECK(cues(gc::kQ3EvFootstepMetal)[0].name == "player/footsteps/clank1.wav");
  CHECK(cues(gc::kQ3EvSwim, 0, 0, 2)[0].name == "player/footsteps/splash3.wav");
}

TEST(a_shot_is_its_weapons_file_with_quad_damages_hum_before_it) {
  auto c = cues(gc::kQ3EvFireWeapon, 0, gc::kQ3RocketLauncher);
  CHECK(c.size() == 1 && c[0].name == "weapons/rocket/rocklf1a.wav" &&
        c[0].channel == cl::kQ3ChanWeapon);
  c = cues(gc::kQ3EvFireWeapon, 0, gc::kQ3Machinegun, 3, true);
  CHECK(c.size() == 2 && c[0].name == "items/damage3.wav" && c[0].channel == cl::kQ3ChanItem);
  CHECK(c[1].name == "weapons/machinegun/machgf4b.wav");
  CHECK(cues(gc::kQ3EvFireWeapon, 0, gc::kQ3WeaponNone).empty());
  // The lightning gun's shot starts with the press; held, only its arc hums on. Another weapon
  // fired while held still sounds each shot.
  cl::Q3SoundAsk held;
  held.event = gc::kQ3EvFireWeapon, held.weapon = gc::kQ3LightningGun, held.quad = true;
  std::vector<cl::Q3SoundCue> out;
  cl::q3_event_cues(held, out);
  CHECK(out.size() == 2 && out[1].name == "weapons/lightning/lg_fire.wav");
  out.clear();
  held.held_beam = true;
  cl::q3_event_cues(held, out);
  CHECK(out.empty());
  held.weapon = gc::kQ3Machinegun;
  cl::q3_event_cues(held, out);
  CHECK(out.size() == 2);
}

TEST(a_shot_ends_by_its_weapon_and_only_blasts_sound_on_a_player) {
  CHECK(cues(gc::kQ3EvMissileMiss, 0, gc::kQ3RocketLauncher)[0].name ==
        "weapons/rocket/rocklx1a.wav");
  CHECK(cues(gc::kQ3EvMissileMissMetal, 0, gc::kQ3PlasmaGun)[0].name ==
        "weapons/plasma/plasmx1a.wav");
  CHECK(cues(gc::kQ3EvMissileHit, 0, gc::kQ3GrenadeLauncher).size() == 1);
  CHECK(cues(gc::kQ3EvMissileHit, 0, gc::kQ3PlasmaGun).empty());
  CHECK(cues(gc::kQ3EvMissileMiss, 0, gc::kQ3Shotgun).empty());
  // The lightning gun's first hit file carries no digit.
  CHECK(cues(gc::kQ3EvMissileMiss, 0, gc::kQ3LightningGun, 0)[0].name ==
        "weapons/lightning/lg_hit.wav");
  CHECK(cues(gc::kQ3EvMissileMiss, 0, gc::kQ3LightningGun, 2)[0].name ==
        "weapons/lightning/lg_hit3.wav");
  CHECK(cues(gc::kQ3EvBulletHitWall, 0, 0, 1)[0].name == "weapons/machinegun/ric2.wav");
  // Each draws from four chances, one file favoured with two of them: the bolt's second hit, the
  // third ricochet.
  const auto share = [](int32_t event, int32_t weapon, const char* name) {
    int count = 0;
    for (uint32_t roll = 0; roll < 400; ++roll)
      if (cues(event, 0, weapon, roll)[0].name == name) count++;
    return count;
  };
  CHECK(share(gc::kQ3EvMissileMiss, gc::kQ3LightningGun, "weapons/lightning/lg_hit2.wav") == 200);
  CHECK(share(gc::kQ3EvMissileMiss, gc::kQ3LightningGun, "weapons/lightning/lg_hit.wav") == 100);
  CHECK(share(gc::kQ3EvBulletHitWall, 0, "weapons/machinegun/ric3.wav") == 200);
  CHECK(share(gc::kQ3EvBulletHitWall, 0, "weapons/machinegun/ric1.wav") == 100);
  CHECK(cues(gc::kQ3EvBulletHitFlesh).empty());
  CHECK(cues(gc::kQ3EvRailTrail, 4).size() == 1 && cues(gc::kQ3EvRailTrail, cl::kQ3NoWall).empty());
}

TEST(an_item_sounds_as_its_row_says_and_a_global_one_at_the_listener) {
  const int32_t mega = gc::q3_find_item("item_health_mega");
  CHECK(mega > 0);
  auto c = cues(gc::kQ3EvItemPickup, mega);
  CHECK(c.size() == 1 && c[0].name == "items/m_health.wav" && c[0].from == cl::Q3CueFrom::entity);
  // A power taken: its own sound comes with its global event; the taker's own is the plain one.
  const int32_t quad = gc::q3_find_item("item_quad");
  CHECK(quad > 0);
  CHECK(cues(gc::kQ3EvItemPickup, quad)[0].name == "items/n_health.wav");
  c = cues(gc::kQ3EvGlobalItemPickup, mega);
  CHECK(c.size() == 1 && c[0].from == cl::Q3CueFrom::listener);
  CHECK(cues(gc::kQ3EvItemPickup, 0).empty() && cues(gc::kQ3EvItemPickup, 9999).empty());
  CHECK(cues(gc::kQ3EvUseItem0 + int32_t(gc::kQ3HoldMedkit))[0].name == "items/use_medkit.wav");
  CHECK(cues(gc::kQ3EvUseItem0)[0].name == "items/use_nothing.wav");
  CHECK(cues(gc::kQ3EvUseItem0 + int32_t(gc::kQ3HoldTeleporter)).empty());
}

TEST(a_hum_is_by_the_weapon_held_fired_or_flying_and_every_one_is_listed) {
  CHECK(cl::q3_weapon_hum(gc::kQ3Railgun, false) == "weapons/railgun/rg_hum.wav");
  CHECK(cl::q3_weapon_hum(gc::kQ3Railgun, true) == "weapons/railgun/rg_hum.wav");
  CHECK(cl::q3_weapon_hum(gc::kQ3LightningGun, false) == "weapons/melee/fsthum.wav");
  CHECK(cl::q3_weapon_hum(gc::kQ3LightningGun, true) == "weapons/lightning/lg_hum.wav");
  CHECK(cl::q3_weapon_hum(gc::kQ3Gauntlet, false).empty());
  CHECK(cl::q3_weapon_hum(gc::kQ3Gauntlet, true) == "weapons/melee/fstrun.wav");
  CHECK(cl::q3_weapon_hum(gc::kQ3Shotgun, true).empty());
  CHECK(cl::q3_missile_hum(gc::kQ3RocketLauncher) == "weapons/rocket/rockfly.wav");
  CHECK(cl::q3_missile_hum(gc::kQ3PlasmaGun) == "weapons/plasma/lasfly.wav");
  CHECK(cl::q3_missile_hum(gc::kQ3GrenadeLauncher).empty());
  const auto listed = [](std::string_view name) {
    for (const std::string_view hum : cl::q3_hums())
      if (hum == name) return true;
    return name.empty();
  };
  for (int w = 0; w < 16; w++)
    CHECK(listed(cl::q3_weapon_hum(w, false)) && listed(cl::q3_weapon_hum(w, true)) &&
          listed(cl::q3_missile_hum(w)));
}

TEST(a_voice_is_the_figures_file_and_pain_is_by_the_health_left) {
  CHECK(cl::q3_pain_voice(10) == "*pain25_1.wav" && cl::q3_pain_voice(25) == "*pain50_1.wav");
  CHECK(cl::q3_pain_voice(74) == "*pain75_1.wav" && cl::q3_pain_voice(75) == "*pain100_1.wav");
  CHECK(cues(gc::kQ3EvPain, 60)[0].name == "*pain75_1.wav");
  CHECK(cl::q3_voice_file("visor/blue", "*jump1.wav") == "player/visor/jump1.wav");
  CHECK(cl::q3_voice_file("", "*death2.wav") == "player/sarge/death2.wav");
  CHECK(cl::q3_voice_file("../x", "*gasp.wav") == "player/sarge/gasp.wav");
  // A jump pad: the pad at its place, then the jumper's voice.
  const auto pad = cues(gc::kQ3EvJumpPad);
  CHECK(pad.size() == 2 && pad[0].name == "world/jumppad.wav" &&
        pad[0].from == cl::Q3CueFrom::place && pad[1].name == "*jump1.wav");
  CHECK(cues(gc::kQ3EvFallMedium)[0].name == "*pain100_1.wav");
  CHECK(cues(gc::kQ3EvDeath2)[0].name == "*death2.wav" && cues(gc::kQ3EvObituary).empty());
  // A figure with no file of its own borrows the first figure's; the steps are nobody's voice.
  CHECK(cl::q3_voice_stand_in("player/orbb/jump1.wav") == "player/sarge/jump1.wav");
  CHECK(cl::q3_voice_stand_in("player/sarge/jump1.wav").empty());
  CHECK(cl::q3_voice_stand_in("player/footsteps/step1.wav").empty());
  CHECK(cl::q3_voice_stand_in("weapons/rocket/rocklf1a.wav").empty());
}

}  // namespace

TEST(team_arenas_weapons_sound_their_shots_their_ends_their_mines_and_the_chainguns_spin) {
  std::set<std::string> fired;
  for (uint32_t roll = 0; roll < 8; roll++)
    fired.insert(cues(gc::kQ3EvFireWeapon, 0, gc::kQ3Chaingun, roll)[0].name);
  CHECK(fired.size() == 4 && fired.count("weapons/vulcan/vulcanf1b.wav") == 1);
  CHECK(cues(gc::kQ3EvFireWeapon, 0, gc::kQ3Nailgun)[0].name == "weapons/nailgun/wnalfire.wav");
  CHECK(cues(gc::kQ3EvFireWeapon, 0, gc::kQ3ProxLauncher)[0].name ==
        "weapons/proxmine/wstbfire.wav");
  // A nail ends by what it meets: a wall, metal, a body.
  CHECK(cues(gc::kQ3EvMissileMiss, 0, gc::kQ3Nailgun)[0].name == "weapons/nailgun/wnalimpd.wav");
  CHECK(cues(gc::kQ3EvMissileMissMetal, 0, gc::kQ3Nailgun)[0].name ==
        "weapons/nailgun/wnalimpm.wav");
  CHECK(cues(gc::kQ3EvMissileHit, 0, gc::kQ3Nailgun)[0].name == "weapons/nailgun/wnalimpl.wav");
  CHECK(cues(gc::kQ3EvMissileHit, 0, gc::kQ3ProxLauncher)[0].name ==
        "weapons/proxmine/wstbexpl.wav");
  // A mine sticks with the sound of what it sticks to, and wakes with its own.
  CHECK(cues(gc::kQ3EvProximityMineStick, gc::kQ3SurfFlesh)[0].name ==
        "weapons/proxmine/wstbimpl.wav");
  CHECK(cues(gc::kQ3EvProximityMineStick, gc::kQ3SurfMetalSteps)[0].name ==
        "weapons/proxmine/wstbimpm.wav");
  CHECK(cues(gc::kQ3EvProximityMineStick, 0)[0].name == "weapons/proxmine/wstbimpd.wav");
  CHECK(cues(gc::kQ3EvProximityMineTrigger)[0].name == "weapons/proxmine/wstbactv.wav");
  // The chaingun hums only while it fires, and winds down by a sound of its own.
  CHECK(cl::q3_weapon_hum(gc::kQ3Chaingun, true) == "weapons/vulcan/wvulfire.wav");
  CHECK(cl::q3_weapon_hum(gc::kQ3Chaingun, false).empty());
  CHECK(cl::q3_wind_down() == "weapons/vulcan/wvulwind.wav");
}

TEST(team_arena_s_obelisk_and_sphere_are_struck_the_kamikaze_heard_everywhere) {
  std::multiset<std::string> struck;
  for (uint32_t roll = 0; roll < 4; roll++) {
    const auto c = cues(gc::kQ3EvObeliskPain, 0, 0, roll);
    CHECK(c.size() == 1 && c[0].from == cl::Q3CueFrom::place && c[0].channel == cl::kQ3ChanBody);
    struck.insert(c[0].name);
  }
  // The first file twice as often as each of the others.
  CHECK(struck.count("items/obelisk_hit_01.wav") == 2 &&
        struck.count("items/obelisk_hit_02.wav") == 1 &&
        struck.count("items/obelisk_hit_03.wav") == 1);
  CHECK(cues(gc::kQ3EvInvulnerabilityImpact, 0, 0, 3)[0].name == "items/invul_impact_03.wav");
  auto c = cues(gc::kQ3EvKamikaze);
  CHECK(c.size() == 1 && c[0].name == "items/kam_explode.wav" &&
        c[0].from == cl::Q3CueFrom::listener);
  c = cues(gc::kQ3EvJuiced);
  CHECK(c.size() == 1 && c[0].name == "items/invul_juiced.wav");
  c = cues(int32_t(gc::kQ3EvUseItem0) + int32_t(gc::kQ3HoldInvulnerability));
  CHECK(c.size() == 1 && c[0].name == "items/invul_activate.wav");
}

#if SE_REMIX_Q1_Q3 || SE_REMIX_Q2_Q3
// Another game's weapon in a slot (the server's `sv_wear`): its own fire, its missile's blast,
// bounce and hit off a wall, in the slot's place; none of the slot's own.
namespace {
std::vector<cl::Q3SoundCue> worn_cues(std::string_view game, int32_t event, int32_t weapon,
                                      uint32_t roll = 0, bool held_beam = false) {
  cl::Q3SoundAsk ask;
  ask.event = event, ask.weapon = weapon, ask.roll = roll, ask.held_beam = held_beam;
  const shooters_edge::server::Q3Wear* wear = shooters_edge::server::q3_wear(game);
  CHECK(wear != nullptr);
  if (wear != nullptr) ask.worn = wear->arm[size_t(weapon)];
  std::vector<cl::Q3SoundCue> out;
  cl::q3_event_cues(ask, out);
  return out;
}
}  // namespace
#endif

#if SE_REMIX_Q1_Q3
TEST(quakes_weapons_in_the_slots_are_heard_as_their_own) {
  auto c = worn_cues("q1", gc::kQ3EvFireWeapon, gc::kQ3RocketLauncher);
  CHECK(c.size() == 1 && c[0].name == "weapons/sgun1.wav" && c[0].channel == cl::kQ3ChanWeapon);
  c = worn_cues("q1", gc::kQ3EvMissileMiss, gc::kQ3RocketLauncher);
  CHECK(c.size() == 1 && c[0].name == "weapons/r_exp3.wav");
  c = worn_cues("q1", gc::kQ3EvGrenadeBounce, gc::kQ3GrenadeLauncher);
  CHECK(c.size() == 1 && c[0].name == "weapons/bounce.wav");
  // A nail tinks off a wall, one in five a ricochet, and is silent in a body.
  std::set<std::string> ends;
  for (uint32_t roll = 0; roll < 40; roll++)
    for (const cl::Q3SoundCue& e : worn_cues("q1", gc::kQ3EvMissileMiss, gc::kQ3PlasmaGun, roll))
      ends.insert(e.name);
  CHECK(ends.count("weapons/tink1.wav") == 1 && ends.count("weapons/ric1.wav") == 1);
  CHECK(worn_cues("q1", gc::kQ3EvMissileHit, gc::kQ3PlasmaGun).empty());
  // The lightning gun is heard as its firing starts, not again while it is held.
  CHECK(worn_cues("q1", gc::kQ3EvFireWeapon, gc::kQ3LightningGun).size() == 1);
  CHECK(worn_cues("q1", gc::kQ3EvFireWeapon, gc::kQ3LightningGun, 0, true).empty());
}
#endif

#if SE_REMIX_Q2_Q3
TEST(quake_twos_weapons_in_the_slots_are_heard_as_their_own) {
  auto c = worn_cues("q2", gc::kQ3EvFireWeapon, gc::kQ3PlasmaGun);
  CHECK(c.size() == 1 && c[0].name == "weapons/hyprbf1a.wav");
  c = worn_cues("q2", gc::kQ3EvMissileMiss, gc::kQ3Gauntlet);
  CHECK(c.size() == 1 && c[0].name == "weapons/lashit.wav");
  c = worn_cues("q2", gc::kQ3EvMissileHit, gc::kQ3RocketLauncher);
  CHECK(c.size() == 1 && c[0].name == gc::kQ2RocketBoom);
  c = worn_cues("q2", gc::kQ3EvGrenadeBounce, gc::kQ3GrenadeLauncher);
  CHECK(c.size() == 1 && c[0].name == gc::kQ2GrenadeBounce);
}
#endif

// `cr_sounds` in Quake III Arena, and a thing worn from an older game: each sound's part played by
// that game's; silent where it has none, and a weapon's own left alone.
TEST(quake_three_arenas_sounds_are_heard_as_the_older_games) {
  CHECK(cl::q3_heard_as("misc/ar2_pkup.wav", "q1") == "items/armor1.wav");
  CHECK(cl::q3_heard_as("misc/ar1_pkup.wav", "q2") == "misc/ar2_pkup.wav");  // the shard's
  CHECK(cl::q3_heard_as("items/respawn1.wav", "q1") == "items/itembk2.wav");
  CHECK(cl::q3_heard_as("player/visor/jump1.wav", "q1") == "player/plyrjmp8.wav");
  CHECK(cl::q3_heard_as("player/visor/pain50_1.wav", "q2") == "player/male/pain50_1.wav");
  CHECK(cl::q3_heard_as("player/footsteps/mech3.wav", "q1").empty());
  CHECK(cl::q3_heard_as("player/footsteps/mech3.wav", "q2") == "player/step3.wav");
  CHECK(cl::q3_heard_as("weapons/rocket/rocklf1a.wav", "q1") == "weapons/rocket/rocklf1a.wav");
  CHECK(cl::q3_heard_as("misc/ar2_pkup.wav", "") == "misc/ar2_pkup.wav");
}
