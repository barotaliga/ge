// Tests: Quake III Arena's body (games/shooters_edge/games/q3/defs/q3_body.hpp): what a hit, a
// blast, an item and a second do to a player, each on numbers small enough to work out by hand. A
// rocket at one's own feet lifts fully and costs half; armour takes two thirds, rounded up, while
// it lasts; the battle suit takes no blast and half of a hit; a shielded player is pushed and not
// hurt; a handicapped dealer deals less; a blow is at least 1; a blast falls off evenly to its
// radius, measured to the box, and pushes from below; ammunition stops at 200; a weapon on the map
// tops its ammunition up; the small and the mega health go over the most; armour stops at twice the
// most; a power's time adds up from the whole second; one holdable at a time; a flag by the
// capture rules; the touch box reaches further behind than ahead; a second drains what is over
// the most and regeneration fills; a spawn's loadout. The whole of it bit for bit is
// tests/classic_q3_arms_test.cpp's recorded cases.
//
// ge:summary Test: Quake III Arena's body: damage, push, armour, blasts, pickups, the second
// ge:keywords test q3 q3-body damage knockback rocket-jump armour battle-suit handicap blast
// ge:keywords pickup can-grab ammo-cap health-cap powerup holdable flag touch-box regeneration
// ge:skill classic shooter testing
#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"

namespace {

using namespace ge::classic;  // NOLINT(google-build-using-namespace)
using ge::shooter::Vec3f;

// A player as a spawn leaves it, with `armour`.
Q3PlayerState player(int32_t armour = 0) {
  Q3PlayerState ps = q3_spawn_state({0, 0, 0});
  ps.stats[kQ3StatMaxHealth] = 100;
  ps.stats[kQ3StatHealth] = 100;
  ps.stats[kQ3StatArmor] = armour;
  return ps;
}

Q3Blow blow(int32_t damage, Vec3f dir = {1, 0, 0}) {
  Q3Blow b;
  b.damage = damage;
  b.means = kQ3MeansRocket;
  b.aimed = true;
  b.dir = dir;
  return b;
}

int32_t row(std::string_view class_name) {
  const int32_t r = q3_find_item(class_name);
  CHECK_MSG(r > 0, std::string("no item ") + std::string(class_name));
  return r;
}

TEST(a_rocket_at_ones_own_feet_lifts_fully_and_costs_half) {
  Q3PlayerState ps = player();
  Q3Blow b = blow(100, {0, 0, 1});
  b.flags = kQ3BlowBlast;
  b.by_self = true;
  const Q3Hurt hurt = q3_hurt(ps, b);
  CHECK(ps.velocity[2] == 500);  // 100 × 1000 / 200, before the halving
  CHECK(hurt.take == 50 && hurt.push == 100 && hurt.landed);
  // The push holds the player's own steering for 2 ms a point, 200 at most.
  CHECK(ps.move_time == 200 && (ps.move_flags & kQ3MfTimeKnockback) != 0);
}

TEST(the_push_counts_200_damage_at_most_along_the_blow) {
  Q3PlayerState ps = player();
  CHECK(q3_hurt(ps, blow(1000, {0, 3, 0})).push == 200);  // a direction of any length
  CHECK(ps.velocity[0] == 0 && ps.velocity[1] == 1000);
  Q3PlayerState light = player();
  q3_hurt(light, blow(7));
  CHECK(light.velocity[0] == 35 && light.move_time == 50);  // at least 50 ms
  // A hold already running is left alone.
  Q3PlayerState held = player();
  held.move_time = 30;
  q3_hurt(held, blow(100));
  CHECK(held.move_time == 30 && (held.move_flags & kQ3MfTimeKnockback) == 0);
  // No direction, or a blow that says so, or a body that takes none: no push.
  Q3PlayerState still = player();
  Q3Blow fall = blow(10);
  fall.aimed = false;
  CHECK(q3_hurt(still, fall).push == 0 && still.velocity[0] == 0);
  Q3Blow quiet = blow(10);
  quiet.flags = kQ3BlowNoPush;
  CHECK(q3_hurt(still, quiet).push == 0);
  CHECK(q3_hurt(still, blow(10), {false, true, false}).push == 0 && still.velocity[0] == 0);
  // The push's scale is the server's: half of it, half the push.
  Q3PlayerState soft = player();
  q3_hurt(soft, blow(100), {}, 500);
  CHECK(soft.velocity[0] == 250);
}

TEST(armour_takes_two_thirds_rounded_up_while_it_lasts) {
  Q3PlayerState ps = player(200);
  Q3Hurt hurt = q3_hurt(ps, blow(100));
  CHECK(hurt.armour == 66 && hurt.take == 34 && ps.stats[kQ3StatArmor] == 134);  // 66 exactly
  hurt = q3_hurt(ps, blow(10));
  CHECK(hurt.armour == 7 && hurt.take == 3);  // 6.6 up
  Q3PlayerState thin = player(20);
  hurt = q3_hurt(thin, blow(100));
  CHECK(hurt.armour == 20 && hurt.take == 80 && thin.stats[kQ3StatArmor] == 0);
  // A blow past armour (drowning, a fall) leaves it.
  Q3PlayerState wet = player(100);
  Q3Blow drown = blow(15);
  drown.flags = kQ3BlowPastArmour;
  hurt = q3_hurt(wet, drown);
  CHECK(hurt.armour == 0 && hurt.take == 15 && wet.stats[kQ3StatArmor] == 100);
}

TEST(the_battle_suit_takes_no_blast_or_fall_and_half_of_a_hit) {
  Q3PlayerState ps = player();
  ps.powerups[kQ3PowerBattleSuit] = 30000;
  Q3Blow splash = blow(80);
  splash.flags = kQ3BlowBlast;
  Q3Hurt hurt = q3_hurt(ps, splash);
  CHECK(!hurt.landed && hurt.take == 0 && hurt.suit);
  CHECK(ps.velocity[0] == 400);  // still pushed
  Q3Blow fall = blow(10);
  fall.means = kQ3MeansFalling;
  CHECK(!q3_hurt(ps, fall).landed);
  hurt = q3_hurt(ps, blow(100));
  CHECK(hurt.landed && hurt.take == 50 && hurt.suit);
}

TEST(a_shielded_player_is_pushed_and_not_hurt) {
  Q3PlayerState ps = player(100);
  Q3Hurt hurt = q3_hurt(ps, blow(100), {false, false, true});
  CHECK(!hurt.landed && hurt.take == 0 && ps.stats[kQ3StatArmor] == 100 && ps.velocity[0] == 500);
  // What goes past shields (a telefrag, a crusher) lands.
  Q3Blow sure = blow(100);
  sure.flags = kQ3BlowPastShields;
  CHECK(q3_hurt(ps, sure, {false, false, true}).landed);
  // Nothing reaches a noclip player, not even the push.
  Q3PlayerState ghost = player();
  hurt = q3_hurt(ghost, blow(100), {true, false, false});
  CHECK(!hurt.landed && hurt.push == 0 && ghost.velocity[0] == 0);
}

TEST(a_handicapped_dealer_deals_less_and_a_blow_is_at_least_1) {
  Q3PlayerState ps = player();
  Q3Blow weak = blow(100);
  weak.by_other_player = true;
  weak.dealer_max_health = 50;
  const Q3Hurt hurt = q3_hurt(ps, weak);
  CHECK(hurt.take == 50 && hurt.push == 50);  // the push is scaled too
  Q3Blow own = blow(1);
  own.by_self = true;
  CHECK(q3_hurt(ps, own).take == 1);  // half of 1 is nothing, and 1 is the least
  CHECK(q3_hurt(ps, blow(0)).take == 1);
}

TEST(a_blast_falls_off_evenly_to_its_radius_measured_to_the_box) {
  CHECK(q3_blast_points(100, 120, 0) == 100);
  CHECK(q3_blast_points(100, 120, 60) == 50);
  CHECK(q3_blast_points(100, 120, 119) == 0);   // in reach: still a blow of 1
  CHECK(q3_blast_points(100, 120, 120) == -1);  // out of reach
  CHECK(q3_blast_points(100, 0, 0.5f) == 50);   // a radius is at least 1
  // To the nearest point of the box; inside it, nothing.
  CHECK(q3_blast_distance({0, 0, 0}, {10, -5, -5}, {20, 5, 5}) == 10);
  CHECK(q3_blast_distance({0, 0, 0}, {3, 4, -5}, {20, 20, 5}) == 5);
  CHECK(q3_blast_distance({12, 0, 0}, {10, -5, -5}, {20, 5, 5}) == 0);
  // The push comes from 24 below the target's place: a blast at one's feet lifts.
  const Vec3f dir = q3_blast_dir({0, 0, 0}, {0, 0, 0});
  CHECK(dir.x == 0 && dir.y == 0 && dir.z == 24);
}

TEST(ammunition_stops_at_200_and_a_weapon_on_the_map_tops_up) {
  Q3PlayerState ps = player();
  int32_t health = 100;
  const int32_t shotgun = row("weapon_shotgun"), shells = row("ammo_shells");
  ps.ammo[kQ3Shotgun] = 0;
  CHECK(q3_pick_up(ps, health, shotgun, {}) == kQ3ReturnWeapon);
  CHECK((ps.stats[kQ3StatWeapons] & (1 << kQ3Shotgun)) != 0 && ps.ammo[kQ3Shotgun] == 10);
  ps.ammo[kQ3Shotgun] = 4;
  q3_pick_up(ps, health, shotgun, {});
  CHECK(ps.ammo[kQ3Shotgun] == 10);  // up to the weapon's amount
  q3_pick_up(ps, health, shotgun, {});
  CHECK(ps.ammo[kQ3Shotgun] == 11);  // at or over it: one round
  // A dropped weapon gives what it holds; in team deathmatch a weapon gives its full amount and
  // is slower to return.
  Q3Pickup dropped;
  dropped.dropped = true;
  dropped.count = 5;
  q3_pick_up(ps, health, shotgun, dropped);
  CHECK(ps.ammo[kQ3Shotgun] == 16);
  Q3Pickup team;
  team.game_type = kQ3GameTeam;
  CHECK(q3_pick_up(ps, health, shotgun, team) == kQ3ReturnWeaponTeam && ps.ammo[kQ3Shotgun] == 26);
  // Ammunition: the box's amount, 200 at most, and not grabbed when full.
  CHECK(q3_pick_up(ps, health, shells, {}) == kQ3ReturnAmmo && ps.ammo[kQ3Shotgun] == 36);
  ps.ammo[kQ3Shotgun] = 195;
  CHECK(q3_can_grab(kQ3GameFreeForAll, shells, false, ps));
  q3_pick_up(ps, health, shells, {});
  CHECK(ps.ammo[kQ3Shotgun] == 200 && !q3_can_grab(kQ3GameFreeForAll, shells, false, ps));
  CHECK(q3_can_grab(kQ3GameFreeForAll, shotgun, false, ps));  // a weapon always
}

TEST(the_small_and_the_mega_health_go_over_the_most) {
  Q3PlayerState ps = player();
  int32_t health = 100;
  const int32_t small = row("item_health_small"), box = row("item_health"),
                mega = row("item_health_mega");
  CHECK(!q3_can_grab(kQ3GameFreeForAll, box, false, ps));  // 25 health at full health
  CHECK(q3_can_grab(kQ3GameFreeForAll, small, false, ps));
  CHECK(q3_pick_up(ps, health, small, {}) == kQ3ReturnHealth);
  CHECK(health == 105 && ps.stats[kQ3StatHealth] == 105);
  CHECK(q3_pick_up(ps, health, mega, {}) == kQ3ReturnMegaHealth &&
        health == 200);  // twice the most
  CHECK(!q3_can_grab(kQ3GameFreeForAll, mega, false, ps));
  health = ps.stats[kQ3StatHealth] = 90;
  q3_pick_up(ps, health, box, {});
  CHECK(health == 100);  // the most, no further
}

TEST(armour_stops_at_twice_the_most_health) {
  Q3PlayerState ps = player(0);
  int32_t health = 100;
  CHECK(q3_pick_up(ps, health, row("item_armor_shard"), {}) == kQ3ReturnArmour);
  CHECK(ps.stats[kQ3StatArmor] == 5);
  q3_pick_up(ps, health, row("item_armor_combat"), {});
  q3_pick_up(ps, health, row("item_armor_body"), {});
  CHECK(ps.stats[kQ3StatArmor] == 155);
  q3_pick_up(ps, health, row("item_armor_body"), {});
  CHECK(ps.stats[kQ3StatArmor] == 200);
  CHECK(!q3_can_grab(kQ3GameFreeForAll, row("item_armor_shard"), false, ps));
}

TEST(a_powers_time_adds_up_from_the_whole_second) {
  Q3PlayerState ps = player();
  int32_t health = 100;
  Q3Pickup how;
  how.now_ms = 12345;
  CHECK(q3_pick_up(ps, health, row("item_quad"), how) == kQ3ReturnPower);
  CHECK(ps.powerups[kQ3PowerQuad] == 42000);  // 12 s + 30 s: when it ends
  q3_pick_up(ps, health, row("item_quad"), how);
  CHECK(ps.powerups[kQ3PowerQuad] == 72000);  // a second one adds its seconds
  how.count = 7;                              // a dropped power holds what was left of it
  q3_pick_up(ps, health, row("item_haste"), how);
  CHECK(ps.powerups[kQ3PowerHaste] == 19000);
}

TEST(one_holdable_at_a_time) {
  Q3PlayerState ps = player();
  int32_t health = 100;
  const int32_t medkit = row("holdable_medkit");
  CHECK(q3_can_grab(kQ3GameFreeForAll, medkit, false, ps));
  CHECK(q3_pick_up(ps, health, medkit, {}) == kQ3ReturnHoldable);
  CHECK(ps.stats[kQ3StatHoldable] == medkit);
  CHECK(!q3_can_grab(kQ3GameFreeForAll, row("holdable_teleporter"), false, ps));
}

TEST(a_flag_is_grabbed_by_the_capture_rules) {
  Q3PlayerState red = player();
  red.persistant[kQ3PersTeam] = kQ3TeamRed;
  const int32_t red_flag = row("team_CTF_redflag"), blue_flag = row("team_CTF_blueflag");
  CHECK(q3_can_grab(kQ3GameCaptureTheFlag, blue_flag, false, red));  // theirs, always
  CHECK(!q3_can_grab(kQ3GameCaptureTheFlag, red_flag, false, red));  // one's own at its base
  CHECK(q3_can_grab(kQ3GameCaptureTheFlag, red_flag, true, red));    // where it fell: returned
  red.powerups[kQ3PowerBlueFlag] = 1;
  CHECK(q3_can_grab(kQ3GameCaptureTheFlag, red_flag, false, red));  // carrying theirs: the capture
  CHECK(!q3_can_grab(kQ3GameTeam, blue_flag, false, red));          // no flags in other games
  Q3PlayerState watcher = player();
  watcher.persistant[kQ3PersTeam] = kQ3TeamSpectator;
  CHECK(!q3_can_grab(kQ3GameCaptureTheFlag, blue_flag, false, watcher));
  int32_t health = 100;
  CHECK(q3_pick_up(red, health, blue_flag, {}) == 0);  // the team rules', not a pickup
}

TEST(the_touch_box_reaches_further_behind_than_ahead) {
  Q3PlayerState ps = player();
  CHECK(q3_touches_item(ps, {0, 0, 0}));
  // The player's place less the item's: 44 one way along x, 50 the other; 36 along y and z.
  CHECK(q3_touches_item(ps, {-44, 0, 0}) && !q3_touches_item(ps, {-44.5f, 0, 0}));
  CHECK(q3_touches_item(ps, {50, 0, 0}) && !q3_touches_item(ps, {50.5f, 0, 0}));
  CHECK(q3_touches_item(ps, {0, 36, -36}) && !q3_touches_item(ps, {0, 36.5f, 0}));
  CHECK(!q3_touches_item(ps, {0, 0, 37}));
}

TEST(a_second_drains_what_is_over_the_most_and_regeneration_fills) {
  Q3PlayerState ps = player(150);
  int32_t health = 150;
  CHECK(!q3_second(ps, health));
  CHECK(health == 149 && ps.stats[kQ3StatArmor] == 149);
  health = 100;
  ps.stats[kQ3StatArmor] = 100;
  q3_second(ps, health);
  CHECK(health == 100 && ps.stats[kQ3StatArmor] == 100);  // at the most: kept
  ps.powerups[kQ3PowerRegeneration] = 30000;
  health = 50;
  CHECK(q3_second(ps, health) && health == 65);  // 15 a second below the most
  health = 99;
  q3_second(ps, health);
  CHECK(health == 110);  // to 1.1 × the most
  q3_second(ps, health);
  CHECK(health == 115);  // then 5 a second
  health = 198;
  q3_second(ps, health);
  CHECK(health == 200);                            // to twice the most
  CHECK(!q3_second(ps, health) && health == 200);  // and no drain while it lasts
}

TEST(a_spawn_gives_the_gauntlet_the_machinegun_and_25_over_the_most) {
  Q3PlayerState ps{};
  ps.stats[kQ3StatMaxHealth] = 100;
  int32_t health = 0;
  q3_spawn_loadout(ps, health, kQ3GameFreeForAll);
  CHECK(ps.stats[kQ3StatWeapons] == ((1 << kQ3Gauntlet) | (1 << kQ3Machinegun)));
  CHECK(ps.ammo[kQ3Machinegun] == 100 && ps.ammo[kQ3Gauntlet] == -1);
  CHECK(health == 125 && ps.stats[kQ3StatHealth] == 125 && ps.weapon == kQ3Machinegun);
  q3_spawn_loadout(ps, health, kQ3GameTeam);
  CHECK(ps.ammo[kQ3Machinegun] == 50);  // half in team deathmatch
}

}  // namespace
