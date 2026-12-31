// Return to Castle Wolfenstein's events as sounds (rtcw_event_sounds.hpp): who walks on what, a
// shot and its echo, things picked up, blasts, wounds, walls, voices, a held grenade's ticks.
//
// ge:summary Tests of Return to Castle Wolfenstein's event sounds and the shakes with them
// ge:keywords test rtcw rtcw_event_sounds event-sounds footsteps echo blast ricochet voice
// ge:skill audio classic testing
#include "shooters_edge/games/rtcw/client/rtcw_event_sounds.hpp"

#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace gc = ge::classic;
namespace se = shooters_edge::client;
using Who = gc::RtcwCastCharacter;
using From = se::RtcwCueFrom;
using Channel = se::RtcwChannel;

namespace {

se::RtcwHeard heard(const se::RtcwSoundAsk& ask) {
  se::RtcwHeard out;
  se::rtcw_event_heard(ask, out);
  return out;
}

std::string only(const se::RtcwHeard& h) { return h.cues.size() == 1 ? h.cues[0].name : "?"; }

std::string step(Who who, int32_t event, uint8_t which = 2) {
  return only(heard({.event = event, .who = who, .step = which}));
}

}  // namespace

TEST(a_step_goes_by_the_ground_and_the_walker) {
  const std::string at = "sound/player/footsteps/";
  CHECK(step(Who::kNone, 1) == at + "step3.wav");
  CHECK(only(heard({.event = 1, .steps = gc::RtcwFootsteps::kBoot, .step = 0})) ==
        at + "boot1.wav");
  CHECK(step(Who::kNone, 2) == at + "clank3.wav");
  CHECK(step(Who::kEliteGuard, 5) == at + "eliteguard/gravel3.wav");
  CHECK(step(Who::kEliteGuard, 4) == at + "grass3.wav");
  CHECK(step(Who::kHeinrich, 1) == at + "heinrich/step3.wav");
  CHECK(step(Who::kHeinrich, 3) == at + "supersoldier/wood3.wav");
  CHECK(step(Who::kHeinrich, 2) == at + "supersoldier/clank1.wav");
  CHECK(step(Who::kHelga, 3) == "beastStep");
  CHECK(step(Who::kHelga, 7) == at + "snow3.wav");
  CHECK(step(Who::kNone, 10) == at + "splash3.wav");
}

TEST(only_the_heavy_shake_the_ground_and_only_hard_ground) {
  CHECK(heard({.event = 1}).shakes.empty());
  const se::RtcwHeard proto = heard({.event = 2, .who = Who::kProtosoldier});
  CHECK(proto.shakes.size() == 1 && proto.shakes[0].for_ms == 400);
  CHECK(heard({.event = 4, .who = Who::kProtosoldier}).shakes.empty());
}

TEST(no_step_sounds_twice_running) {
  se::RtcwStepTurn turn;
  for (uint32_t roll = 0; roll < 64; ++roll) {
    const uint8_t before = turn.at;
    turn.turn(roll * 7 / 3);
    CHECK(turn.at != before && turn.at < 4);
  }
}

TEST(a_far_shot_echoes_ahead_of_the_listener) {
  const int32_t luger = gc::kRtcwWeaponLuger;
  CHECK(only(heard({.event = gc::kRtcwSpEventFire, .weapon = luger, .distance = 500})) ==
        "sound/weapons/luger/lugerf1.wav");
  const se::RtcwHeard far =
      heard({.event = gc::kRtcwSpEventFire, .weapon = luger, .distance = 900});
  CHECK(far.cues.size() == 2 && far.cues[1].from == From::kToward && !far.cues[1].cuts);
  CHECK(heard({.event = gc::kRtcwSpEventFire, .weapon = luger, .distance = 5000}).cues.size() == 1);
}

TEST(what_silences_and_what_adds_to_a_shot) {
  const int32_t fire = gc::kRtcwSpEventFire, last = gc::kRtcwSpEventFireLast;
  const int32_t grenade = gc::kRtcwWeaponGrenadeLauncher;
  CHECK(heard({.event = fire, .weapon = grenade, .low_throw = true}).cues.empty());
  CHECK(heard({.event = fire, .weapon = grenade}).cues.size() == 1);
  CHECK(only(heard({.event = last, .weapon = gc::kRtcwWeaponMauser})) ==
        "sound/weapons/mauser/mauserf1_last.wav");
  CHECK(only(heard({.event = last, .weapon = gc::kRtcwWeaponMp40})) ==
        "sound/weapons/mp40/mp40f1.wav");
  const se::RtcwHeard quad = heard({.event = fire, .weapon = gc::kRtcwWeaponMp40, .quad = true});
  CHECK(quad.cues.size() == 2 && quad.cues[0].channel == Channel::kItem);
  CHECK(heard({.event = fire, .mounted = true, .scripted_gun = true}).cues.empty());
  CHECK(heard({.event = 44, .mounted = true}).shakes.size() == 1);
}

TEST(an_empty_hand_of_grenades_makes_no_click) {
  const int32_t event = gc::kRtcwSpEventNoAmmo;
  CHECK(only(heard({.event = event, .weapon = gc::kRtcwWeaponMp40})) == se::kRtcwNoAmmoSound);
  CHECK(heard({.event = event, .weapon = gc::kRtcwWeaponDynamite}).cues.empty());
}

TEST(a_thing_picked_up_has_its_own_sound) {
  const auto items = gc::rtcw_sp_items();
  int32_t food = 0, power = 0;
  for (size_t i = 1; i < items.size(); ++i) {
    if (food == 0 && items[i].kind == gc::kRtcwItemHealth) food = int32_t(i);
    if (power == 0 && items[i].kind == gc::kRtcwItemPowerup) power = int32_t(i);
  }
  CHECK(food > 0 && power > 0);
  CHECK(only(heard({.event = 30, .parm = food})) == items[size_t(food)].pickup_sound);
  CHECK(only(heard({.event = 30, .parm = power})) == "sound/items/n_health.wav");
  CHECK(heard({.event = 31, .parm = food}).cues.empty());
  CHECK(heard({.event = 30, .parm = 9999}).cues.empty());
  const se::RtcwHeard all = heard({.event = 32, .parm = power});
  CHECK(all.cues.size() == 1 && all.cues[0].from == From::kEars);
}

TEST(dynamite_is_heard_everywhere) {
  const se::RtcwHeard h = heard({.event = 73, .weapon = gc::kRtcwWeaponDynamite});
  CHECK(h.cues.size() == 2 && h.cues[0].from == From::kPlace && h.cues[1].from == From::kEars);
  CHECK(h.shakes.size() == 1 && h.shakes[0].for_ms == 2800);
  CHECK(heard({.event = 72, .weapon = gc::kRtcwWeaponPanzerfaust}).shakes.size() == 2);
}

TEST(a_wound_is_near_when_it_is_ones_own) {
  CHECK(heard({.event = 70, .own = true}).cues[0].from == From::kEntity);
  const se::RtcwHeard other = heard({.event = 70, .who = Who::kSuperSoldier});
  CHECK(other.cues[0].from == From::kThrice && other.cues[0].name == "bulletHitFleshMetal");
  CHECK(heard({.event = 109}).cues.size() == 2);
}

TEST(a_grenade_bounces_by_the_surface) {
  const auto bounce = [](int32_t surface, int32_t weapon) {
    return only(heard({.event = 67, .parm = surface >> 12, .weapon = weapon}));
  };
  const int32_t grenade = gc::kRtcwWeaponGrenadeLauncher;
  CHECK(bounce(0x40000, grenade) == "sound/weapons/grenade/hg_wood1a.wav");
  CHECK(bounce(0x800000, grenade) == "sound/weapons/grenade/hg_metal1a.wav");
  CHECK(bounce(0, grenade) == "sound/weapons/grenade/hgrenb1a.wav");
  CHECK(bounce(0x40000, gc::kRtcwWeaponDynamite) == "sound/weapons/dynamite/dynamite_bounce.wav");
}

TEST(a_wall_is_heard_near_by_or_through_a_scope) {
  const auto wall = [](const se::RtcwWallHit& hit) {
    se::RtcwHeard out;
    se::rtcw_wall_heard(hit, out);
    return out;
  };
  constexpr int32_t kWood = 0x40000;
  const int32_t mp40 = gc::kRtcwWeaponMp40;
  CHECK(only(wall({.weapon = mp40, .surface = kWood, .distance = 100})) ==
        "sound/weapons/bullethit_wood1.wav");
  CHECK(wall({.weapon = mp40, .surface = kWood, .distance = 900}).cues.empty());
  CHECK(
      wall({.weapon = gc::kRtcwWeaponSniperrifle, .surface = kWood, .distance = 900}).cues.size() ==
      1);
  CHECK(wall({.weapon = mp40, .surface = kWood, .distance = 9, .into_water = true}).cues.empty());
  int whines = 0;
  for (uint32_t roll = 0; roll < 32; ++roll)
    whines += int(wall({.weapon = mp40, .distance = 900, .roll = roll << 5}).cues.size());
  CHECK(whines == 3);
}

TEST(a_voice_is_the_figures_or_the_usual_mans) {
  CHECK(only(heard({.event = 83})) == "*death2.wav");
  CHECK(only(heard({.event = 128})) == "*exert3.wav");
  CHECK(se::rtcw_voice_file("infantryss", "*death2.wav") == "sound/player/infantryss/death2.wav");
  CHECK(se::rtcw_voice_stand_in("*gasp.wav") == "sound/player/bj2/gasp.wav");
  CHECK(se::rtcw_pain_voice(24) == "*pain25_1.wav");
  CHECK(se::rtcw_pain_voice(25) == "*pain50_1.wav");
  CHECK(se::rtcw_pain_voice(300) == "*pain100_1.wav");
  CHECK(heard({.event = 80, .parm = 30, .who = Who::kSoldier}).cues.empty());
}

TEST(a_held_grenade_ticks_each_second) {
  CHECK(se::rtcw_grenade_tick(3010, 2990) == "sound/weapons/grenade/grenpulse3.wav");
  CHECK(se::rtcw_grenade_tick(2990, 2980).empty());
  CHECK(se::rtcw_grenade_tick(1010, 990) == "sound/weapons/grenade/grenpulse1.wav");
  CHECK(se::rtcw_grenade_tick(5010, 4990).empty());
}

TEST(an_event_of_no_sound_is_silent) {
  std::set<int32_t> loud;
  for (int32_t event = 0; event < 160; ++event)
    if (!heard({.event = event, .weapon = gc::kRtcwWeaponMp40}).cues.empty()) loud.insert(event);
  CHECK(!loud.contains(0) && !loud.contains(12) && !loud.contains(65) && !loud.contains(86));
  CHECK(!loud.contains(37) == se::rtcw_weapon_sounds(gc::kRtcwWeaponMp40).overheat.empty());
  CHECK(!loud.contains(140) && !loud.contains(159));
}

TEST(a_match_has_falls_echoes_and_far_blasts_of_its_own) {
  CHECK(only(heard({.event = 21, .match = true})) == "sound/multiplayer/land_hurt.wav");
  CHECK(only(heard({.event = 21})) == "*fall1.wav");
  const se::RtcwHeard shot = heard({.event = gc::kRtcwSpEventFire,
                                    .weapon = gc::kRtcwWeaponThompson,
                                    .match = true,
                                    .distance = 900});
  CHECK(shot.cues.size() == 2 && shot.cues[1].name == "sound/multiplayer/thompson_far.wav");
  const se::RtcwHeard blast = heard(
      {.event = 73, .weapon = gc::kRtcwWeaponGrenadeLauncher, .match = true, .distance = 2000});
  CHECK(blast.cues.size() == 2 && blast.cues[1].from == From::kToward);
  CHECK(blast.cues[1].ahead == 1400);
  CHECK(only(heard({.event = 73, .weapon = gc::kRtcwWeaponGrenadeLauncher, .match = true})) ==
        "sound/weapons/rocket/rocklx1a.wav");
}

TEST(a_match_tells_what_the_campaign_has_not) {
  CHECK(only(heard({.event = se::kRtcwMatchGunMended, .match = true})) ==
        "sound/weapons/mauser/mauser_reload.wav");
  CHECK(only(heard({.event = 104, .weapon = gc::kRtcwWeaponPanzerfaust, .match = true})) ==
        "sound/multiplayer/p_charge1.wav");
  CHECK(only(heard({.event = se::kRtcwMatchGunFlesh, .match = true})) == "bulletHitFlesh");
  const auto items = gc::rtcw_mp_items();
  for (size_t n = 1; n < items.size(); ++n)
    if (items[n].kind == gc::kRtcwItemTeam)
      CHECK(only(heard({.event = 30, .parm = int32_t(n), .match = true})) ==
            "sound/misc/w_pkup.wav");
}

TEST(a_worn_weapon_is_heard_as_its_own_game_has_it) {
  se::RtcwWornLook look;
  look.fire = "sound/f.wav", look.bounce = "sound/b.wav", look.blast = "sound/x.wav";
  look.again = "sound/a.wav";
  se::RtcwSoundAsk ask;
  ask.event = gc::kRtcwSpEventFire, ask.weapon = gc::kRtcwWeaponMauser, ask.worn = &look;
  ask.distance = 900;  // no echo from afar
  CHECK(only(heard(ask)) == look.fire);
  ask.quad = true;
  CHECK(heard(ask).cues.size() == 2);
  ask.quad = false;
  look.line = se::RtcwWornLine::kBeam;
  ask.hisses = true;
  CHECK(heard(ask).cues.size() == 2);
  ask.already_firing = true;
  CHECK(only(heard(ask)) == look.again);
  ask.hisses = false;
  CHECK(heard(ask).cues.empty());
  ask.event = gc::kRtcwSpEventFillClip;  // nothing of it is loaded
  CHECK(heard(ask).cues.empty());

  look.line = se::RtcwWornLine::kNone;
  look.shots = {{"sound/s#.wav", 3}, {"sound/pump.wav", 0, 0.1f}};
  ask.event = gc::kRtcwSpEventFire, ask.hisses = ask.already_firing = false;
  for (uint32_t roll = 0; roll < 3; ++roll) {
    ask.roll = roll;
    const se::RtcwHeard shot = heard(ask);
    CHECK(shot.cues.size() == 2);
    CHECK(shot.cues[0].name == "sound/s" + std::to_string(roll + 1) + ".wav");
    CHECK(shot.cues[0].worn && shot.cues[1].after_s == 0.1f);
  }
}

TEST(a_worn_weapons_rounds_end_with_its_own_games_sounds) {
  se::RtcwWornLook look;
  look.walls = {"sound/tink.wav", ""};
  look.body = "sound/thud.wav";
  se::RtcwHeard wall;
  se::rtcw_wall_heard({.sparks = true, .roll = 0, .worn = &look}, wall);
  CHECK(only(wall) == "sound/tink.wav");
  wall = {};
  se::rtcw_wall_heard({.sparks = true, .roll = 1, .worn = &look}, wall);  // most make none
  CHECK(wall.cues.empty());
  // A missile ends the same on a wall, and a cut's own sound is for a body alone.
  se::RtcwSoundAsk ask;
  ask.weapon = gc::kRtcwWeaponMauser, ask.worn = &look;
  ask.event = 73;
  CHECK(only(heard(ask)) == "sound/tink.wav");
  ask.event = 72;
  CHECK(only(heard(ask)) == "sound/thud.wav");
  ask.event = gc::kRtcwSpEventNoAmmo;  // Quake's says nothing
  CHECK(heard(ask).cues.empty());
}
