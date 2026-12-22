// Return to Castle Wolfenstein's shots and harm on the server (rtcw/server/rtcw_game_arms.hpp,
// rtcw_game_harm.hpp, rtcw_game_told.hpp): a player's rounds mark a wall, hurt and kill a character
// in the way and go on through it; a headshot, armour, the shove and the death; the player's own
// death; the marks silenced and their numbers used again.
//
// ge:summary Test: Return to Castle Wolfenstein's rounds hit, hurt and kill in a served level
// ge:keywords test rtcw harm arms bullet damage death corpse armor event-entity
// ge:skill shooter testing
#include <bit>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "rtcw_test_figure.hpp"
#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using C = gc::RtcwCastCharacter;

// A floor and a wall across x 400, the player at the middle looking at it.
struct Range {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();

  Range() {
    br::BrushWorld world;
    world.models.resize(1);
    const float ground[2][3] = {{-600, -600, -32}, {600, 600, 0}};
    const float wall[2][3] = {{400, -600, 0}, {432, 600, 512}};
    world.models[0].push_back(br::box_brush(ground[0], ground[1]));
    world.models[0].push_back(br::box_brush(wall[0], wall[1]));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    sv::RtcwGameRules& r = *rules;
    r.set.map_name = "range";
    r.set.max_clients = 8;
    CHECK_MSG(sv::rtcw_rules_start(r,
                                   "{\n\"classname\" \"worldspawn\"\n}\n"
                                   "{\n\"classname\" \"info_player_start\"\n"
                                   "\"origin\" \"0 0 24\"\n}\n",
                                   sv::rtcw_brush_collide(*tracer), 1000, 7),
              r.fault);
    CHECK(sv::rtcw_rules_connect(r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(r, 0);
    r.campaign.gathering = false;  // the level is under way
    // Down from where it appears, onto the floor.
    ps(0).origin[2] = 24.125f;
    sv::rtcw_rules_frame(r, 1000);
  }

  gc::RtcwPlayerState& ps(int slot) { return rules->game.clients[size_t(slot)]; }
  sv::RtcwEnt& ent(int slot) { return rules->game.ents[size_t(slot)]; }
  int32_t health(int slot) { return ps(slot).stats[gc::kRtcwStatHealth]; }

  // A character of `who` standing at `x`, ahead of the player.
  void stand(int slot, float x, C who) {
    sv::RtcwGameRules& r = *rules;
    ps(slot) = gc::rtcw_spawn_state({x, 0, 24.125f});
    ps(slot).client = slot;
    sv::RtcwEnt& e = ent(slot);
    e.s.type = gc::kRtcwTypePlayer;
    e.r.origin = {x, 0, 24.125f};
    for (int i = 0; i < 3; ++i) e.s.pos.base[i] = e.s.origin[i] = e.r.origin[i];
    e.r.mins = {-gc::kRtcwBoxHalf, -gc::kRtcwBoxHalf, gc::kRtcwBoxLow};
    e.r.maxs = {gc::kRtcwBoxHalf, gc::kRtcwBoxHalf, gc::kRtcwBoxHigh};
    e.r.contents = gc::kRtcwBody;
    e.r.sv_flags = sv::kRtcwSvCast;
    ge::gen3::space_link(r.space, e);
    sv::RtcwCampaignCast cast;
    cast.slot = slot;
    cast.setup.character = who;
    r.campaign.cast_in[size_t(slot)] = int32_t(r.campaign.casts.size());
    r.campaign.casts.push_back(cast);
  }

  // One shot of `weapon` by `slot`, its view pitched down by `pitch` and held as steady as it goes.
  void shoot(int slot, int32_t weapon, float pitch) {
    ps(slot).weapon = weapon;
    ps(slot).aim_spread = 0;
    ps(slot).view_angles[0] = pitch;
    const int32_t before = ps(slot).event_sequence;
    gc::rtcw_add_event(ps(slot), gc::kRtcwSpEventFire);
    sv::rtcw_fire_events(*rules, slot, before);
  }
  int told(int32_t event) const {
    int n = 0;
    for (const sv::RtcwTold& t : rules->told)
      n += t.heard && rules->game.ents[size_t(t.entity)].s.type == sv::kRtcwTypeEvents + event;
    return n;
  }
};

constexpr float kAtChest = 12;  // degrees down, for a body a hundred units ahead

}  // namespace

// The flag of one who watches a scene is, on a character, how it stands: only the player is spared.
TEST(the_scene_flag_spares_the_player_and_no_character) {
  Range t;
  t.stand(1, 100, C::kSoldier);
  t.ps(1).entity_flags |= gc::kRtcwFlagViewingCamera;
  t.ps(0).entity_flags |= gc::kRtcwFlagViewingCamera;
  const int32_t player = t.ps(0).stats[gc::kRtcwStatHealth], cast = t.health(1);
  sv::rtcw_harm(*t.rules, {.target = 0, .attacker = 1, .damage = 9});
  sv::rtcw_harm(*t.rules, {.target = 1, .attacker = 0, .damage = 9});
  CHECK(t.ps(0).stats[gc::kRtcwStatHealth] == player);
  CHECK(t.health(1) == cast - 9);
}

TEST(a_round_marks_the_wall_and_the_mark_is_gone_in_a_second) {
  Range t;
  t.shoot(0, gc::kRtcwWeaponMp40, 0);
  CHECK(t.told(sv::kRtcwSpEventWallHit) == 1);
  const sv::RtcwEnt& mark = t.ent(t.rules->told.at(0).entity);
  CHECK(mark.r.linked && std::fabs(mark.s.origin[0] - 400) <= 1);
  CHECK(mark.s.other_entity == 0);
  const int32_t number = mark.s.number;
  sv::rtcw_rules_frame(*t.rules, 2100);
  CHECK(!mark.r.linked);
  // Its number rests: the next mark takes another, one after the rest takes it again.
  t.shoot(0, gc::kRtcwWeaponMp40, 0);
  CHECK(t.rules->told.size() == 2);
  sv::rtcw_rules_frame(*t.rules, 3200);
  t.shoot(0, gc::kRtcwWeaponMp40, 0);
  CHECK(t.rules->told.size() == 2);
  CHECK(t.ent(number).r.linked);
}

// A rifle round at a soldier with `had` health: what it is left with, what it moves as, and
// whether the round went on into the floor behind it.
TEST(rounds_hurt_and_kill_and_go_on_through_the_dead) {
  struct Round {
    int32_t had, left, move;
    bool through;
  };
  const Round rounds[] = {{100, 80, gc::kRtcwMoveNormal, false}, {5, -15, gc::kRtcwMoveDead, true}};
  for (const Round& round : rounds) {
    Range t;
    t.stand(1, 100, C::kSoldier);
    t.ps(1).stats[gc::kRtcwStatHealth] = round.had;
    t.shoot(0, gc::kRtcwWeaponMauser, kAtChest);
    CHECK_MSG(t.health(1) == round.left, "it has " + std::to_string(t.health(1)));
    CHECK(t.ps(1).move_type == round.move);
    CHECK(t.told(sv::kRtcwSpEventFleshHit) == 1);
    CHECK(t.told(sv::kRtcwSpEventWallHit) == int(round.through));
    CHECK(t.ps(1).velocity[0] > 90 && t.ps(1).velocity[2] < 0);
    CHECK(t.ps(1).persistant[sv::kRtcwKeptAttacker] == 0);
  }
}

// A raised shield turns a round back the way its bearer looks; from behind, nothing hurts it
// either.
TEST(a_raised_shield_turns_rounds_and_nothing_hurts_its_bearer) {
  for (const bool facing : {true, false}) {
    Range t;
    t.stand(1, 100, C::kWarriorZombie);
    t.ps(1).view_angles[1] = facing ? 180.0f : 0.0f;
    t.rules->campaign.guards[1] = sv::RtcwGuard::kWhole;
    const int32_t had = t.health(1);
    t.shoot(0, gc::kRtcwWeaponMauser, kAtChest);
    CHECK(t.health(1) == had);
    CHECK(t.told(sv::kRtcwSpEventWallHit) + t.told(sv::kRtcwSpEventFleshHit) == 1 + int(facing));
    sv::rtcw_harm(*t.rules, {.target = 1, .attacker = 0, .damage = 500});
    CHECK(t.health(1) == had);
  }
}

// A monster's own blow hurts and throws its enemy; its blast hurts who is near but not itself.
TEST(monsters_strikes_land_once) {
  Range t;
  t.stand(1, 100, C::kSoldier);
  sv::RtcwStrike blow;
  blow.slot = 1;
  blow.damage = 10;
  blow.thrown = {0, 0, 200};
  t.rules->campaign.strikes.push_back(blow);
  const int32_t had = t.health(0), other = t.health(1);
  sv::rtcw_rules_frame(*t.rules, 1050);
  const int32_t left = t.health(0);
  CHECK(left < had && t.ps(0).velocity[2] == 200);
  CHECK(t.rules->campaign.strikes.empty());
  sv::RtcwStrike blast;
  blast.slot = 1;
  blast.target = -1;
  blast.damage = 20;
  blast.reach = 300;
  blast.at = t.ent(1).r.origin;
  t.rules->campaign.strikes.push_back(blast);
  sv::rtcw_rules_frame(*t.rules, 1100);
  CHECK(t.health(0) < left && t.health(1) == other);
}

// A dead character drops its gun and its height; it is given no command, and still falls.
TEST(the_dead_lie_low_and_fall_with_no_command) {
  Range t;
  t.stand(1, 100, C::kSoldier);
  t.ent(1).s.loop_sound = 5;
  sv::rtcw_harm(*t.rules, {.target = 1, .attacker = 0, .damage = 101});
  CHECK(t.ps(1).weapon == gc::kRtcwWeaponNone && t.ent(1).s.loop_sound == 0);
  CHECK(t.ent(1).r.contents == gc::kRtcwCorpse && t.ent(1).r.maxs.z == -8);
  float& z = t.ps(1).origin[2];
  const float lifted = z += 40;
  while (t.rules->game.level_time < 1500) {
    t.rules->game.level_time += 50;
    sv::rtcw_rules_run_casts(*t.rules);
  }
  CHECK_MSG(z < lifted - 20, "it lies at z " + std::to_string(z));
}

TEST(a_headshot_kills_a_soldier_and_takes_the_hat) {
  Range t;
  t.stand(1, 100, C::kSoldier);
  t.stand(2, 200, C::kProtosoldier);
  t.shoot(0, gc::kRtcwWeaponMauser, 0);
  CHECK_MSG(t.health(1) == gc::kRtcwGibLine + 1,
            "he has " + std::to_string(t.health(1)));  // no rifle blows a body apart
  CHECK((t.ps(1).entity_flags & sv::kRtcwFlagHatOff) != 0);
  // Half the damage reached the one behind, doubled for its head.
  CHECK_MSG(t.health(2) == 80, "the one behind has " + std::to_string(t.health(2)));
}

TEST(a_shot_through_a_scope_throws_the_players_view_up_for_a_moment) {
  Range t;
  t.shoot(0, gc::kRtcwWeaponSniperrifle, 0);
  gc::RtcwCommand cmd;
  const auto pitch_after = [&](int moves) {
    for (int i = 0; i < moves; ++i) {
      t.rules->game.level_time += 50;
      cmd.server_time = t.rules->game.level_time;
      sv::rtcw_rules_move(*t.rules, 0, cmd);
    }
    return t.ps(0).view_angles[0];
  };
  const float thrown = pitch_after(2);
  CHECK(thrown < -0.1f && thrown > -5);
  const float at_rest = pitch_after(10);
  CHECK(at_rest < 0 && pitch_after(4) == at_rest);
}

TEST(an_armoured_giant_sheds_its_plates_as_it_weakens) {
  Range t;
  t.stand(1, 100, C::kProtosoldier);
  t.ps(1).stats[gc::kRtcwStatHealth] = t.ps(1).stats[gc::kRtcwStatMaxHealth] = 900;
  auto& flags = t.rules->campaign.casts[0].setup.flags;
  flags |= gc::kRtcwCastFlameProof;
  const auto shed = [&] { return std::popcount(uint32_t(t.ent(1).s.damage_flags) & 0x1ffU); };
  const auto wound_to = [&](int32_t health) {
    t.ps(1).stats[gc::kRtcwStatHealth] = health + 1;
    sv::rtcw_harm(*t.rules, {.target = 1, .damage = 1, .cause = gc::kRtcwDeathCrush});
  };
  wound_to(850);
  CHECK(shed() == 0 && t.ent(1).s.damage_flags == 0);
  wound_to(590);
  CHECK(shed() == 3 && (flags & gc::kRtcwCastFlameProof) != 0);
  const int32_t gone = t.ent(1).s.damage_flags;
  wound_to(90);
  CHECK(shed() == 8 && (t.ent(1).s.damage_flags & gone) == gone);
  CHECK((flags & gc::kRtcwCastFlameProof) == 0);
}

TEST(a_blade_reaches_a_little_way_and_not_through_plate) {
  Range t;
  t.stand(1, 60, C::kSoldier);
  t.shoot(0, gc::kRtcwWeaponKnife, 0);
  CHECK(t.told(sv::kRtcwSpEventBladeHit) == 1);
  CHECK(t.health(1) <= 95 && t.health(1) >= 91);
  t.stand(1, 60, C::kHeinrich);
  t.shoot(0, gc::kRtcwWeaponKnife, 0);
  CHECK(t.health(1) == 100);
  t.stand(1, 100, C::kSoldier);
  t.shoot(0, gc::kRtcwWeaponKnife, 0);
  CHECK(t.health(1) == 100);
}

TEST(the_player_is_hurt_through_armour_told_so_and_dies) {
  Range t;
  t.ps(0).stats[gc::kRtcwStatArmor] = 50;
  const auto struck = [&](int32_t damage) {
    sv::rtcw_harm(*t.rules, {.target = 0,
                             .attacker = gc::kRtcwEntityWorld,
                             .way = {0, 1, 0},
                             .at = {0, -18, 40},
                             .damage = damage,
                             .cause = gc::kRtcwDeathMp40});
  };
  struck(10);
  CHECK(t.health(0) == 97 && t.ps(0).stats[gc::kRtcwStatArmor] == 43);
  sv::rtcw_rules_frame(*t.rules, 1050);
  CHECK(t.ps(0).damage_event == 1 && t.ps(0).damage_count == 10);
  CHECK(t.ps(0).damage_yaw == 64 && t.ps(0).damage_pitch == 0);
  sv::rtcw_rules_frame(*t.rules, 1100);
  CHECK(t.ps(0).damage_event == 1);  // told once
  t.ps(0).stats[gc::kRtcwStatHealth] = 1;
  struck(10);
  CHECK(t.ps(0).move_type == gc::kRtcwMoveDead);
  CHECK(t.told(sv::kRtcwSpEventObituary) == 1);
  bool told_lost = false;
  for (const sv::RtcwClientText& line : t.rules->out) told_lost |= line.text == "cp missionfail0";
  CHECK(told_lost);
  sv::rtcw_rules_frame(*t.rules, 1150);
  CHECK(t.ent(0).r.contents == gc::kRtcwCorpse);
}

TEST(a_character_spares_its_own_side) {
  Range t;
  t.stand(1, 100, C::kSoldier);
  t.stand(2, 200, C::kSoldier);
  t.rules->campaign.casts[0].setup.attributes[size_t(gc::RtcwCastAttribute::kAimAccuracy)] = 1;
  t.shoot(1, gc::kRtcwWeaponMauser, kAtChest);
  CHECK(t.told(sv::kRtcwSpEventFleshHit) == 1);
  CHECK(t.health(2) == 100);
  t.rules->campaign.casts[1].setup.team = 5;
  t.shoot(1, gc::kRtcwWeaponMauser, kAtChest);
  CHECK_MSG(t.health(2) == 90, "the other side's has " + std::to_string(t.health(2)));
}

// The campaign is told of every blow: the hurt go alert, and what a dead one names is used.
TEST(the_campaign_hears_who_is_hurt_and_what_the_dead_name) {
  Range t;
  t.stand(1, 100, C::kSoldier);
  t.stand(2, 200, C::kSoldier);
  sv::RtcwCampaign& c = t.rules->campaign;
  c.casts[size_t(c.cast_in[1])].target = "gate";
  sv::RtcwSpEntity& named = t.rules->game.sp[70];
  named.number = 70;
  named.target_name = "gate";
  sv::rtcw_harm(*t.rules, {.target = 1, .attacker = 0, .damage = 5});
  CHECK(c.fights[1].pain_at == t.rules->game.level_time && c.fights[2].pain_at == 0);
  CHECK(c.minds[1].state >= gc::RtcwCastState::kAlert);
  CHECK(c.lives[1].died_at == 0 && t.rules->breaks.unanswered == 0);
  sv::rtcw_harm(*t.rules, {.target = 1, .attacker = 0, .damage = 500});
  CHECK(c.lives[1].died_at != 0 && c.uses.empty());
  CHECK(t.rules->breaks.unanswered == 1);
}

TEST(a_zombie_shot_down_gets_up_and_can_be_shot_down_again) {
  Range t;
  t.stand(1, 100, C::kZombie);
  sv::RtcwCampaign& c = t.rules->campaign;
  sv::RtcwCastSetup& zombie = c.casts[size_t(c.cast_in[1])].setup;
  for (int i = 0; i < 3; ++i) {
    zombie.mins[i] = t.ent(1).r.mins[i];
    zombie.maxs[i] = t.ent(1).r.maxs[i];
  }
  const sv::RtcwBlow blow{.target = 1, .attacker = 0, .damage = 110};
  sv::rtcw_harm(*t.rules, blow);
  CHECK(t.health(1) <= 0 && t.ent(1).r.contents == gc::kRtcwCorpse);
  CHECK(c.lives[1].rises_at > t.rules->game.level_time);
  int32_t& now = t.rules->game.level_time;
  now = c.lives[1].rises_at + 50;
  CHECK(sv::rtcw_campaign_down(t.rules->game, c, 1));
  CHECK(t.health(1) > 0 && t.ent(1).r.contents == gc::kRtcwBody);
  // Still on its way up, it falls again and for good.
  sv::rtcw_harm(*t.rules, blow);
  CHECK(t.health(1) <= 0 && t.ent(1).r.contents != gc::kRtcwBody);
  CHECK(c.lives[1].rises_at == 0);
}

// Facing along x: the head, the belly, the right shoulder and the left knee.
TEST(the_part_a_round_struck) {
  const auto part = [](ge::shooter::Vec3f at) {
    return sv::rtcw_part_struck({100, 0, 24}, 180, {100 + at.x, at.y, 24 + at.z});
  };
  CHECK(part({-10, 0, 40}) == 1);
  CHECK(part({-10, 0, 9}) == 3);
  CHECK(part({-10, 12, 26}) == 5);
  CHECK(part({-10, -6, -14}) == 8);
}

// Bodies wear their figures: the player falls with its death clip, and a clip's sound is heard
// from the body that played it.
TEST(bodies_play_their_scripts_when_hurt_and_killed) {
  Range t;
  sv::RtcwBodyAnims& anims = t.rules->game.anims;
  anims.files = rtcw_figure::files();
  sv::rtcw_anims_wear(anims, 0, "guard");
  CHECK(t.ps(0).ai_state == gc::kRtcwCombat);
  sv::rtcw_anims_event(anims, t.ps(0), gc::kRtcwEventPain, false, true);
  const int32_t before = t.ps(0).event_sequence;
  sv::rtcw_rules_frame(*t.rules, 1050);
  CHECK(anims.sounds.empty() && t.ps(0).event_sequence > before);
  CHECK(t.rules->texts[size_t(sv::kRtcwSpTextSounds) + 1] == "ouch");
  t.ps(0).legs_timer = t.ps(0).torso_timer = 0;
  sv::rtcw_kill(*t.rules, 0, 0);
  const int32_t fell = rtcw_figure::clip(t.ps(0).legs_anim);
  CHECK(fell == rtcw_figure::kFallBack || fell == rtcw_figure::kFallAhead);
}
