// Tests: the monsters of our campaign mod (games/shooters_edge/q1/server/rules_campaign_ai.cpp,
// campaign_monsters*.cpp) on the campaign host, in the arena's west room. Each counts at spawn; a
// rifleman facing the player notices him and shoots; one facing away notices only a player who made
// noise; a death counts, is told and fires the monster's targets; a hound bites a player beside it;
// a hound on a path walks it corner to corner. The kinds that fight up close and in the air: a
// swordsman and a brute hurt a player near them, a ghoul shrugs off a small hit and is knocked down
// by a big one and gets up again whole, and only its whole health in one blow ends it; a flyer
// keeps its height and spits at the player, and near him slides square to him by its own test,
// waiting a flat 2 s after each spit and crying without the flinch at a small blow. Quake II's
// guard hears where a shot lands and steps aside round what blocks its way to where it last saw the
// player; Quake II's soldier and tank take their pains by Quake II's table; the soldier falls by
// one of its own deaths, fires as it falls in the first, and its corpse is torn apart by more
// blows; a tank leaves metal, a flyer blasts at once, a hover where it lands. The big and late
// kinds:
// each counts at spawn and hurts a player in front of it, the giant takes half of a blast, and a
// spawn bursts when it dies. The bosses: the lava boss rises when used, throws, and falls to three
// strikes; arriving inside the final boss kills it and ends the game; a teleport train rides its
// path. A rifleman shows its model's frames for standing, shooting and falling.
//
// ge:summary Tests: our campaign mod's monsters: counting, noticing, attacking, paths, each kind
// ge:keywords test campaign-mod monsters monster-ai rifleman hound path-corner killed-monsters
// ge:keywords notice show-hostile swordsman brute ghoul flyer eel knockdown leaper giant caster
// ge:keywords trooper spawn heavy-swordsman blast-share lava-boss final-boss telefrag
// ge:keywords teleport-train event-lightning animation-frames death-frames impact-heard side-step
// ge:keywords pains-as-data scrag-slide scrag_check dying-shot corpse-gib
// ge:skill progs shooter testing
#include <algorithm>
#include <string>

#include "check.hpp"
#include "shooters_edge_campaign_fixture.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_poses.hpp"
#endif

using namespace campfix;

#if SE_BUILT_Q2  // Quake II's parts remixed in
namespace {
// Quake II's pieces lying about: how many show `models/objects/gibs/<name>`.
int pieces(Game& g, const std::string& name) {
  int n = 0;
  for (int e = 2; e < g.s().sv.num_edicts; e++) {
    const sh::Edict& ed = g.ed(e);
    if (!ed.free && ed.modelindex > 0 &&
        g.s().models[static_cast<size_t>(ed.modelindex)] ==
            "models/objects/gibs/" + name + "/tris.md2")
      n++;
  }
  return n;
}
}  // namespace
#endif

TEST(monsters_count_at_spawn) {
  Game g(R"({
"classname" "monster_army"
"origin" "-100 200 24"
}
{
"classname" "monster_dog"
"origin" "-100 -200 24"
}
)");
  CHECK(g.s().q.faults == 0);
  CHECK(g.global("total_monsters") == 2);
  const int army = g.find("monster_army"), dog = g.find("monster_dog");
  CHECK(army > 0 && dog > 0);
  CHECK(g.field(army, g.f().health) == 30);
  CHECK(g.field(dog, g.f().health) == 25);
  CHECK(g.ed(army).origin.z > 23.9f && g.ed(army).origin.z < 24.1f);  // dropped to the floor
}

TEST(a_rifleman_facing_the_player_notices_and_shoots_him) {
  Game g(R"({
"classname" "monster_army"
"origin" "-100 0 24"
"angle" "180"
}
)");
  const int army = g.find("monster_army");
  for (int i = 0; i < kFrames * 6 && g.field(1, g.f().health) == 100; i++)
    CHECK_MSG(g.frame(180), g.error);
  CHECK(g.entity_of(army, g.f().enemy) == 1);
  CHECK(g.field(1, g.f().health) < 100);
  CHECK(g.s().q.faults == 0);
}

TEST(a_rifleman_facing_away_notices_only_a_noisy_player) {
  Game g(R"({
"classname" "monster_army"
"origin" "-100 0 24"
"angle" "0"
}
)");
  const int army = g.find("monster_army");
  for (int i = 0; i < kFrames * 3; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(g.entity_of(army, g.f().enemy) == 0);  // near, behind it and quiet: unseen
  // The player fires (away from it, into the west wall): the noise gives him away.
  for (int i = 0; i < kFrames && g.entity_of(army, g.f().enemy) == 0; i++)
    CHECK_MSG(g.frame(0, 1), g.error);
  CHECK(g.entity_of(army, g.f().enemy) == 1);
  CHECK(g.s().q.faults == 0);
}

#if SE_BUILT_Q2  // Quake II's parts remixed in
// Quake II's guard (classic remix) facing away from where the player's shot lands near it, in a
// clear line from there: it hears the impact and goes to it; lying in ambush it does not.
TEST(a_q2_guard_hears_where_a_shot_lands_unless_in_ambush) {
  for (const bool ambush : {false, true}) {
    Game g(std::string(R"({
"classname" "monster_soldier_light"
"origin" "-100 0 24"
"angle" "0"
)") + (ambush ? "\"spawnflags\" \"1\"\n" : "") +
           "}\n");
    const int guard = g.find("monster_soldier_light");
    CHECK(guard > 0);
    for (int i = 0; i < kFrames; i++) CHECK_MSG(g.frame(), g.error);
    CHECK(g.named(guard, "sq_sound") == 0);
    const pg::Def* when = pg::find_field(mod(), "sq_impact");
    const pg::Def* at = pg::find_field(mod(), "sq_impact_at");
    CHECK(when != nullptr && at != nullptr);
    if (when == nullptr || at == nullptr) return;
    // His shot lands 120 behind it, no shot heard (none fired).
    g.set(1, at->offset, -220);
    g.set(1, at->offset + 1, 0);
    g.set(1, at->offset + 2, 40);
    for (int i = 0; i < 4 && g.named(guard, "sq_sound") == 0; i++) {
      g.set(1, when->offset, g.global("time"));
      CHECK_MSG(g.frame(), g.error);
    }
    CHECK_MSG((g.named(guard, "sq_sound") > 0) == !ambush, std::to_string(ambush));
    if (!ambush) CHECK(g.named(guard, "sq_sound_at_x") == -220);
    CHECK(g.s().q.faults == 0);
  }
}
#endif

#if SE_BUILT_Q2  // Quake II's parts remixed in
// Quake II's guard (classic remix) that has lost its foe, a rifleman standing in its way to where
// it last saw him: it steps aside to the clearer side first, the sighting kept for after.
TEST(a_q2_guard_blocked_on_its_way_to_the_last_sighting_steps_aside) {
  Game g(R"({
"classname" "monster_soldier_light"
"origin" "-100 0 24"
"angle" "180"
}
{
"classname" "monster_army"
"origin" "-260 28 24"
"angle" "90"
"spawnflags" "1"
}
)");
  const int guard = g.find("monster_soldier_light");
  CHECK(guard > 0 && g.find("monster_army") > 0);
  // It sees the player past the rifleman; then he is gone from sight.
  for (int i = 0; i < kFrames * 3 && g.entity_of(guard, g.f().enemy) != 1; i++)
    CHECK_MSG(g.frame(), g.error);
  CHECK(g.entity_of(guard, g.f().enemy) == 1);
  CHECK(g.named(guard, "sq_side_step") == 0);
  for (int i = 0; i < kFrames && g.named(guard, "sq_side_step") == 0; i++) {
    g.set(1, g.f().view_ofs + 2, -4000);  // his eye under the floor: out of every sight
    CHECK_MSG(g.frame(), g.error);
  }
  CHECK(g.named(guard, "sq_side_step") == 1);
  CHECK(g.named(guard, "sq_real_goal_x") < -400);  // where it saw him, kept
  const int goal = g.entity_of(guard, g.f().goalentity);
  CHECK(goal > 0);
  if (goal > 0) {
    CHECK(g.field(goal, g.f().origin + 1) < 0);  // the left, away from the rifleman
    CHECK(g.field(goal, g.f().origin) > -400);   // short of the sighting
  }
  CHECK(g.s().q.faults == 0);
}
#endif

#if SE_BUILT_Q2  // Quake II's parts remixed in
// Quake II's soldier and tank (classic remix) hurt in Quake's campaign take their pains by Quake
// II's table: the soldier cries and plays one of its three pain runs, then waits 3 s, a blow in
// the wait doing nothing; the tank ignores a blow of 10 or less; at skill 3 the soldier only
// cries, and every blow puts the next pain 5 s off.
TEST(a_q2_soldier_and_tank_take_their_pains_by_quake_iis_table) {
  for (const int skill : {1, 3}) {
    Game g(R"({
"classname" "monster_soldier"
"origin" "-100 0 24"
"angle" "0"
}
{
"classname" "monster_tank"
"origin" "-100 200 24"
"angle" "0"
}
)",
           {"skill " + std::to_string(skill)});
    const int soldier = g.find("monster_soldier"), tank = g.find("monster_tank");
    CHECK(soldier > 0 && tank > 0);
    for (int i = 0; i < 2; i++) CHECK_MSG(g.frame(), g.error);
    const float now = g.global("time");
    CHECK_MSG(g.hit(soldier, 1, 5), g.error);
    CHECK(g.named(soldier, "sq_health") == g.field(soldier, g.f().health));
    const float first = g.named(soldier, "fr_now_x");
    const bool flinched = first == 50 || first == 55 || first == 62;
    CHECK_MSG(flinched == (skill < 3), std::to_string(first));
    const float wait = g.named(soldier, "pain_finished") - now;
    CHECK_MSG(wait > (skill < 3 ? 2.9f : 4.9f) && wait < (skill < 3 ? 3.1f : 5.1f),
              std::to_string(wait));
    if (skill < 3) {  // a blow in the wait: nothing new
      CHECK_MSG(g.hit(soldier, 1, 5), g.error);
      CHECK(g.named(soldier, "fr_now_x") == first);
    }
    CHECK_MSG(g.hit(tank, 1, 10), g.error);
    // Its wait untouched (at skill 3 every blow still puts the next pain 5 s off).
    CHECK(skill < 3 ? g.named(tank, "pain_finished") == 0
                    : g.named(tank, "pain_finished") > now + 4.9f);
    CHECK(g.named(tank, "fr_now_x") < 197);
    CHECK(g.s().q.faults == 0);
  }
}
#endif

#if SE_BUILT_Q2  // Quake II's parts remixed in
// Quake II's soldier (classic remix) killed facing the player falls by any of its five deaths, as
// Quake II picks them (never the third, a head shot's): in the first it fires its shotgun at him
// twice, at the frames Quake II's soldier does (it has not fired before); in the others nothing.
TEST(a_q2_soldier_falls_by_quake_iis_deaths_and_fires_in_the_first) {
  int seen = 0, fired = 0;
  for (int drawn = 1; drawn <= 12; drawn++) {  // another draw of the game's each time
    Game g(R"({
"classname" "monster_soldier"
"origin" "-100 0 24"
"angle" "180"
}
)");
    const int soldier = g.find("monster_soldier");
    CHECK(soldier > 0);
    CHECK_MSG(g.frame(), g.error);
    for (int i = 0; i < drawn; i++) ge::core::int_in(*g.s().q.vm.rng, 0, 1);
    CHECK(g.field(1, g.f().health) == 100);
    CHECK_MSG(g.hit(soldier, 1, 35), g.error);
    CHECK(g.field(soldier, g.f().health) <= 0);
    const float run = g.named(soldier, "fr_now_x");
    const auto& deaths = ge::classic::sq_monster_poses("monster_soldier")->death;
    int which = -1;
    for (int k = 0; k < 6; k++)
      if (run == static_cast<float>(deaths[k].first)) which = k;
    CHECK_MSG(which >= 0 && which != 2, std::to_string(run));
    seen |= 1 << (which < 0 ? 0 : which);
    for (int i = 0; i < kFrames * 4; i++) CHECK_MSG(g.frame(), g.error);
    CHECK_MSG((g.field(1, g.f().health) < 100) == (which == 0),
              std::to_string(which) + " " + std::to_string(g.field(1, g.f().health)));
    if (which == 0) fired++;
    CHECK(g.s().q.faults == 0);
  }
  CHECK_MSG(fired > 0 && (seen & (seen - 1)) != 0, std::to_string(seen));  // more than one death
}
#endif

#if SE_BUILT_Q2  // Quake II's parts remixed in
// Quake II's soldier (classic remix) killed short of its gib health: its corpse lies in Quake
// II's corpse box, still solid when its fall is over, and takes blows until its health is at its
// gib health (-30) or under, when it is torn apart into Quake II's own pieces, none of the body
// left.
TEST(a_q2_soldier_s_corpse_is_torn_apart_by_more_blows) {
  Game g(R"({
"classname" "monster_soldier"
"origin" "-100 0 24"
"angle" "0"
}
)");
  const int soldier = g.find("monster_soldier");
  CHECK(soldier > 0);
  CHECK_MSG(g.frame(), g.error);
  const float model = g.field(soldier, g.f().modelindex);
  const float gib = g.named(soldier, "gib_health");
  CHECK(gib == -30);
  CHECK_MSG(g.hit(soldier, 1, g.field(soldier, g.f().health) + 5), g.error);  // -5
  for (int i = 0; i < kFrames * 4; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(g.field(soldier, g.f().deadflag) == 2);
  CHECK(g.field(soldier, g.f().solid) == 2);      // a box shots meet
  CHECK(g.field(soldier, g.f().maxs + 2) == -8);  // lying on the floor
  CHECK(g.field(soldier, g.f().takedamage) == 1);
  CHECK_MSG(g.hit(soldier, 1, 20), g.error);  // -25: still a corpse
  CHECK(g.field(soldier, g.f().modelindex) == model);
  CHECK(g.field(soldier, g.f().solid) == 2);
  CHECK_MSG(g.hit(soldier, 1, 10), g.error);  // -35: torn apart
  CHECK(g.field(soldier, g.f().solid) == 0);
  CHECK(g.field(soldier, g.f().takedamage) == 0);
  CHECK(pieces(g, "sm_meat") == 3 && pieces(g, "chest") == 1 && pieces(g, "head2") == 1);
  CHECK(pieces(g, "bone") == 0);            // as Quake II's soldiers: three meats, a chest, a head
  CHECK(g.global("killed_monsters") == 1);  // counted once
  CHECK(g.s().q.faults == 0);
}

// Quake II's machines and fliers end in Quake's campaign as in their own game: a tank blown apart
// is metal and a gear, a flyer blasts where it is with nothing left, a hover falls and blasts
// where it lands.
TEST(a_q2_tank_flyer_and_hover_end_as_in_their_own_game) {
  Game g(R"({
"classname" "monster_tank"
"origin" "-100 200 24"
}
{
"classname" "monster_flyer"
"origin" "-100 -100 80"
}
{
"classname" "monster_hover"
"origin" "-100 0 80"
}
)");
  const int tank = g.find("monster_tank"), flyer = g.find("monster_flyer"),
            hover = g.find("monster_hover");
  CHECK(tank > 0 && flyer > 0 && hover > 0);
  CHECK_MSG(g.frame(), g.error);
  CHECK_MSG(g.hit(tank, 1, 2000), g.error);
  CHECK(pieces(g, "sm_metal") == 4 && pieces(g, "gear") == 1 && pieces(g, "chest") == 1);
  CHECK_MSG(g.hit(flyer, 1, g.field(flyer, g.f().health) + 1), g.error);
  CHECK(g.field(flyer, g.f().modelindex) == 0 && g.field(flyer, g.f().solid) == 0);
  CHECK(pieces(g, "sm_metal") == 4);  // no pieces of the flyer's
  CHECK_MSG(g.hit(hover, 1, g.field(hover, g.f().health) + 1), g.error);
  CHECK(g.field(hover, g.f().modelindex) != 0);  // falling still
  for (int i = 0; i < kFrames * 3; i++) CHECK_MSG(g.frame(), g.error);
  CHECK(g.find("monster_hover") == 0 && g.find("monster_flyer") == 0);
  CHECK(g.s().q.faults == 0);
}
#endif

TEST(a_death_counts_and_fires_the_monsters_targets) {
  Game g(R"({
"classname" "monster_army"
"origin" "-100 0 24"
"angle" "0"
"killtarget" "gone"
}
{
"classname" "info_notnull"
"origin" "0 300 24"
"targetname" "gone"
}
)");
  const int army = g.find("monster_army");
  CHECK(g.find("info_notnull") > 0);
  g.set(army, g.f().health, 1);
  for (int i = 0; i < kFrames && g.global("killed_monsters") == 0; i++)
    CHECK_MSG(g.frame(0, 1), g.error);  // the scattergun, at it
  CHECK(g.global("killed_monsters") == 1);
  CHECK(g.field(army, g.f().takedamage) == 0);
  CHECK(g.find("info_notnull") == 0);  // its killtarget removed
  CHECK(g.s().q.faults == 0);
}

TEST(a_hound_beside_the_player_bites_him) {
  Game g(R"({
"classname" "monster_dog"
"origin" "-300 0 24"
"angle" "180"
}
)");
  for (int i = 0; i < kFrames * 4 && g.field(1, g.f().health) == 100; i++)
    CHECK_MSG(g.frame(), g.error);
  CHECK(g.field(1, g.f().health) < 100);
  CHECK(g.s().q.faults == 0);
}

TEST(a_hound_on_a_path_walks_it_corner_to_corner) {
  Game g(R"({
"classname" "monster_dog"
"origin" "-100 -300 24"
"target" "p1"
}
{
"classname" "path_corner"
"origin" "-100 200 24"
"targetname" "p1"
"target" "p2"
}
{
"classname" "path_corner"
"origin" "-100 -300 24"
"targetname" "p2"
"target" "p1"
}
)");
  // The player, in, hides from monsters (no-target) so the hound only walks.
  CHECK_MSG(g.frame(), g.error);
  g.set(1, g.f().flags, g.field(1, g.f().flags) + 128);
  const int dog = g.find("monster_dog");
  float furthest = -1000;
  int goal = g.entity_of(dog, g.f().goalentity), turns = 0;
  for (int i = 0; i < kFrames * 12; i++) {
    CHECK_MSG(g.frame(), g.error);
    furthest = std::max(furthest, g.ed(dog).origin.y);
    if (g.entity_of(dog, g.f().goalentity) != goal) {
      goal = g.entity_of(dog, g.f().goalentity);
      turns++;
    }
  }
  CHECK_MSG(furthest > 150, std::to_string(furthest));  // reached the far corner
  CHECK_MSG(turns >= 2, std::to_string(turns));         // and turned back at each end
  CHECK(g.entity_of(dog, g.f().enemy) == 0);
  CHECK(g.s().q.faults == 0);
}

TEST(the_close_and_air_kinds_count_at_spawn) {
  Game g(R"({
"classname" "monster_knight"
"origin" "-100 200 24"
}
{
"classname" "monster_ogre"
"origin" "-100 -200 24"
}
{
"classname" "monster_zombie"
"origin" "0 300 24"
}
{
"classname" "monster_wizard"
"origin" "0 -300 120"
}
{
"classname" "monster_fish"
"origin" "-300 300 60"
}
)");
  CHECK(g.s().q.faults == 0);
  CHECK(g.global("total_monsters") == 5);
  CHECK(g.field(g.find("monster_knight"), g.f().health) == 75);
  CHECK(g.field(g.find("monster_ogre"), g.f().health) == 200);
  CHECK(g.field(g.find("monster_zombie"), g.f().health) == 60);
  CHECK(g.field(g.find("monster_wizard"), g.f().health) == 80);
  CHECK(g.field(g.find("monster_fish"), g.f().health) == 25);
  CHECK(g.ed(g.find("monster_wizard")).origin.z == 120);  // a flyer stays where it is placed
}

TEST(a_swordsman_and_a_brute_hurt_a_player_near_them) {
  for (const char* kind : {"monster_knight", "monster_ogre"}) {
    Game g(std::string(R"({
"classname" ")") +
           kind + R"("
"origin" "-200 0 24"
"angle" "180"
}
)");
    for (int i = 0; i < kFrames * 8 && g.field(1, g.f().health) == 100; i++)
      CHECK_MSG(g.frame(180), g.error);
    CHECK_MSG(g.field(1, g.f().health) < 100, kind);
    CHECK_MSG(g.s().q.faults == 0, kind);
  }
}

TEST(a_ghoul_shrugs_off_small_hits_and_is_knocked_down_by_big_ones) {
  Game g(R"({
"classname" "monster_zombie"
"origin" "-200 0 24"
"angle" "180"
}
)");
  const int ghoul = g.find("monster_zombie");
  // The scattergun's pellets, each a small hit: it keeps its health, and turns on the player.
  CHECK_MSG(g.frame(0, 1), g.error);
  for (int i = 0; i < 10; i++) CHECK_MSG(g.frame(0), g.error);
  CHECK(g.field(ghoul, g.f().health) == 60);
  CHECK(g.field(ghoul, g.f().takedamage) != 0);
  CHECK(g.entity_of(ghoul, g.f().enemy) == 1);
  // A blow of 40 at once: down, not dead. It falls for a second, then stops nothing and takes no
  // blow, lying in its own frame.
  CHECK(g.hit(ghoul, 1, 40));
  for (int i = 0; i < kFrames * 6 / 5; i++) CHECK_MSG(g.frame(180), g.error);
  CHECK(g.field(ghoul, g.f().frame) == 172);
  CHECK(g.field(ghoul, g.f().takedamage) == 0);
  CHECK(g.global("killed_monsters") == 0);
  // It gets up again whole.
  for (int i = 0; i < kFrames * 7 && g.field(ghoul, g.f().takedamage) == 0; i++)
    CHECK_MSG(g.frame(180), g.error);
  CHECK(g.field(ghoul, g.f().takedamage) != 0);
  CHECK(g.field(ghoul, g.f().health) == 60);
  // A blow of its whole health at once: in pieces.
  CHECK(g.hit(ghoul, 1, 60));
  CHECK(g.global("killed_monsters") == 1);
  CHECK(g.s().q.faults == 0);
}

// An axe's round takes 20: the first only staggers it, one while it still reels from that changes
// nothing, and one after, while it is on its heels, puts it down; left alone in between it stands.
TEST(a_ghoul_hit_again_on_its_heels_goes_down) {
  const auto falls_after = [](double wait_s) {
    Game g(R"({
"classname" "monster_zombie"
"origin" "-200 0 24"
"angle" "0"
}
)");
    const int ghoul = g.find("monster_zombie");
    for (int i = 0; i < 4; i++) CHECK_MSG(g.frame(), g.error);
    CHECK(g.hit(ghoul, 1, 20));
    CHECK(g.field(ghoul, g.f().takedamage) != 0);
    for (int i = 0; i < static_cast<int>(kFrames * wait_s); i++) CHECK_MSG(g.frame(180), g.error);
    CHECK(g.hit(ghoul, 1, 20));
    for (int i = 0; i < kFrames * 6 / 5; i++) CHECK_MSG(g.frame(180), g.error);
    CHECK(g.s().q.faults == 0);
    return g.field(ghoul, g.f().takedamage) == 0;
  };
  CHECK(!falls_after(0.1));
  CHECK(falls_after(1.5));
  CHECK(!falls_after(4));
}

TEST(a_flyer_keeps_its_height_and_spits_at_the_player) {
  Game g(R"({
"classname" "monster_wizard"
"origin" "-150 0 100"
"angle" "180"
}
)");
  const int wizard = g.find("monster_wizard");
  float lowest = 1000;
  for (int i = 0; i < kFrames * 8 && g.field(1, g.f().health) == 100; i++) {
    CHECK_MSG(g.frame(180), g.error);
    lowest = std::min(lowest, g.ed(wizard).origin.z);
  }
  CHECK(g.field(1, g.f().health) < 100);
  CHECK_MSG(lowest > 40, std::to_string(lowest));  // flying, not fallen to the floor
  CHECK(g.s().q.faults == 0);
}

// The flyer near the player and in his sight hunts by its own test: it slides square to him
// (its slide state, its hover frames) and spits, waiting a flat 2 s after each spit; a small blow
// makes it cry without the flinch.
TEST(a_flyer_near_the_player_slides_and_spits_by_its_own_test) {
  Game g(R"({
"classname" "monster_wizard"
"origin" "-150 0 100"
"angle" "180"
}
)");
  const int wizard = g.find("monster_wizard");
  bool slid = false;
  float wait = -1;
  for (int i = 0; i < kFrames * 8 && (!slid || wait < 0); i++) {
    CHECK_MSG(g.frame(180), g.error);
    if (g.named(wizard, "attack_state") == 2) {
      slid = true;
      CHECK(g.named(wizard, "fr_run_x") == 0);  // the hover frames
    }
    const float finished = g.named(wizard, "attack_finished");
    if (wait < 0 && finished > g.global("time") + 1.5f) wait = finished - g.global("time");
  }
  CHECK(slid);
  CHECK_MSG(wait > 1.9f && wait < 2.01f, std::to_string(wait));  // a flat 2 s after its spit
  // A blow of 1 is under 70 × nearly any draw: its pain's wait, the cry, no flinch.
  const pg::Def* pain = pg::find_field(mod(), "pain_finished");
  CHECK(pain != nullptr);
  if (pain == nullptr) return;
  g.set(wizard, pain->offset, 0);
  CHECK_MSG(g.hit(wizard, 1, 1), g.error);
  CHECK(g.named(wizard, "pain_finished") > g.global("time"));
  CHECK(g.named(wizard, "fr_now_x") != 42);  // not its pain frames
  CHECK(g.s().q.faults == 0);
}

TEST(the_big_and_late_kinds_count_at_spawn) {
  Game g(R"({
"classname" "monster_demon1"
"origin" "-100 200 24"
}
{
"classname" "monster_shambler"
"origin" "-100 -200 24"
}
{
"classname" "monster_shalrath"
"origin" "100 0 24"
}
{
"classname" "monster_enforcer"
"origin" "0 300 24"
}
{
"classname" "monster_tarbaby"
"origin" "0 -300 24"
}
{
"classname" "monster_hell_knight"
"origin" "-300 300 24"
}
)");
  CHECK(g.s().q.faults == 0);
  CHECK(g.global("total_monsters") == 6);
  CHECK(g.field(g.find("monster_demon1"), g.f().health) == 300);
  CHECK(g.field(g.find("monster_shambler"), g.f().health) == 600);
  CHECK(g.field(g.find("monster_shalrath"), g.f().health) == 400);
  CHECK(g.field(g.find("monster_enforcer"), g.f().health) == 80);
  CHECK(g.field(g.find("monster_tarbaby"), g.f().health) == 80);
  CHECK(g.field(g.find("monster_hell_knight"), g.f().health) == 250);
}

TEST(each_big_and_late_kind_hurts_a_player_in_front_of_it) {
  for (const char* kind : {"monster_demon1", "monster_shambler", "monster_shalrath",
                           "monster_enforcer", "monster_tarbaby", "monster_hell_knight"}) {
    Game g(std::string(R"({
"classname" ")") +
           kind + R"("
"origin" "-200 0 24"
"angle" "180"
}
)");
    for (int i = 0; i < kFrames * 10 && g.field(1, g.f().health) == 100; i++)
      CHECK_MSG(g.frame(180), g.error);
    CHECK_MSG(g.field(1, g.f().health) < 100, kind);
    CHECK_MSG(g.s().q.faults == 0, kind);
  }
}

TEST(the_giant_takes_half_of_a_blast) {
  Game g(R"({
"classname" "monster_shambler"
"origin" "-100 0 24"
}
{
"classname" "monster_hell_knight"
"origin" "-100 200 24"
}
)");
  const int giant = g.find("monster_shambler"), knight = g.find("monster_hell_knight");
  // A blast of 110 on each one's own origin: the giant's centre is 20 units up (100, half of
  // it taken), the heavy swordsman's 8 (106, all of it).
  CHECK(g.blast(giant, 1, 110));
  CHECK(g.blast(knight, 1, 110));
  CHECK_MSG(g.field(giant, g.f().health) == 550, std::to_string(g.field(giant, g.f().health)));
  CHECK_MSG(g.field(knight, g.f().health) == 144, std::to_string(g.field(knight, g.f().health)));
  CHECK(g.s().q.faults == 0);
}

TEST(a_spawn_bursts_when_it_dies) {
  Game g(R"({
"classname" "monster_tarbaby"
"origin" "-340 0 24"
"spawnflags" "1"
}
)");
  CHECK_MSG(g.frame(180), g.error);
  const int spawn = g.find("monster_tarbaby");
  CHECK(spawn > 0);
  CHECK(g.hit(spawn, 1, 100));
  CHECK(g.global("killed_monsters") == 1);
  CHECK(g.find("monster_tarbaby") == 0);  // nothing left of it
  CHECK(g.field(1, g.f().health) < 100);  // the player beside it caught the burst
  CHECK(g.s().q.faults == 0);
}

TEST(the_lava_boss_rises_when_used_throws_and_falls_to_three_strikes) {
  Game g(R"({
"classname" "monster_boss"
"origin" "-150 0 24"
}
)");
  const int boss = g.find("monster_boss");
  CHECK(g.global("total_monsters") == 1);
  CHECK(g.ed(boss).solid == 0);  // under the lava until used
  CHECK_MSG(g.frame(0), g.error);
  CHECK(g.call("boss_use", {}, boss));
  CHECK(g.ed(boss).solid != 0);
  CHECK(g.field(boss, g.f().frame) <= 16);  // rising
  for (int i = 0; i < kFrames * 8 && g.field(1, g.f().health) == 100; i++)
    CHECK_MSG(g.frame(0), g.error);
  CHECK(g.field(1, g.f().health) < 100);  // its fire reached the player
  // The lightning with no doors to strike between does nothing.
  CHECK(g.call("lightning_use", {}, g.find("player")));
  CHECK(g.field(boss, g.f().health) == 3);
  for (int i = 0; i < 3; i++) CHECK(g.call("boss_struck", {}));
  CHECK(g.field(boss, g.f().health) == 0);
  CHECK(g.global("killed_monsters") == 1);
  CHECK(g.ed(boss).solid == 0);
  for (int i = 0; i < kFrames * 2; i++) CHECK_MSG(g.frame(0), g.error);
  CHECK(g.field(boss, g.f().frame) == 56);  // its death frames played through
  CHECK(g.s().q.faults == 0);
}

TEST(arriving_inside_the_final_boss_kills_it_and_ends_the_game) {
  Game g(R"({
"classname" "monster_oldone"
"origin" "-416 0 24"
}
)");
  const int boss = g.find("monster_oldone");
  CHECK(g.field(boss, g.f().health) == 40000);
  CHECK_MSG(g.frame(0), g.error);
  // The player stands inside it, as a teleporter would have put him there.
  CHECK(g.call("teleport_arrived", {g.ent(1)}));
  // The game ends on the blow: counted, everyone taken away to watch, unseen.
  CHECK(g.global("killed_monsters") == 1);
  CHECK(g.global("intermission_running") == 1);
  CHECK(g.field(1, g.f().modelindex) == 0);
  CHECK(g.field(1, g.f().takedamage) == 0);
  // It sways on, then thrashes, for seven and a half seconds; no button leaves meanwhile.
  for (int i = 0; i < kFrames * 15 / 2; i++) CHECK_MSG(g.frame(0, 1), g.error);
  CHECK(g.find("monster_oldone") == boss);
  CHECK(g.global("intermission_running") == 1);
  // By eight and a half seconds it has burst, leaving a body lying where it stood.
  for (int i = 0; i < kFrames; i++) CHECK_MSG(g.frame(0, 1), g.error);
  CHECK(g.find("monster_oldone") == 0);
  int body = 0;
  for (int e = 2; e < g.s().sv.num_edicts && body == 0; e++)
    if (!g.ed(e).free && g.field(e, g.f().angles + 1) == 290 && g.field(e, g.f().frame) == 1)
      body = e;
  CHECK(body != 0);
  CHECK(g.global("intermission_running") == 1);
  CHECK(g.s().q.faults == 0);
}

TEST(a_teleport_train_rides_its_path) {
  Game g(R"({
"classname" "misc_teleporttrain"
"origin" "-300 0 100"
"target" "c1"
"speed" "200"
}
{
"classname" "path_corner"
"targetname" "c1"
"target" "c2"
"origin" "-300 0 100"
}
{
"classname" "path_corner"
"targetname" "c2"
"target" "c1"
"origin" "-100 0 100"
}
)");
  const int train = g.find("misc_teleporttrain");
  float most = -1000;
  for (int i = 0; i < kFrames * 2; i++) {
    CHECK_MSG(g.frame(0), g.error);
    most = std::max(most, g.ed(train).origin.x);
  }
  CHECK_MSG(most > -110, std::to_string(most));  // reached the far corner
  CHECK_MSG(g.ed(train).origin.x < most, std::to_string(g.ed(train).origin.x));  // and turned back
  CHECK(g.s().q.faults == 0);
}

TEST(a_rifleman_shows_its_kinds_frames_standing_shooting_and_falling) {
  Game g(R"({
"classname" "monster_army"
"origin" "-100 0 24"
"angle" "0"
}
)");
  const int army = g.find("monster_army");
  for (int i = 0; i < kFrames; i++) CHECK_MSG(g.frame(180), g.error);
  const float standing = g.field(army, g.f().frame);
  CHECK_MSG(standing >= 0 && standing <= 7, std::to_string(standing));  // its stand loop
  // Woken and angry: it runs or shoots, each with its own frames.
  CHECK(g.hit(army, 1, 1));
  bool shot = false;
  for (int i = 0; i < kFrames * 4; i++) {
    CHECK_MSG(g.frame(180), g.error);
    const float fr = g.field(army, g.f().frame);
    CHECK_MSG(fr <= 89, std::to_string(fr));
    shot = shot || (fr >= 81 && fr <= 89);
  }
  CHECK(shot);
  CHECK(g.hit(army, 1, 40));  // dead, not gibbed (-35 is the line)
  for (int i = 0; i < kFrames * 2; i++) CHECK_MSG(g.frame(180), g.error);
  // Its death frames played to the last, of one of its two sequences (8-17 or 18-28).
  const float lying = g.field(army, g.f().frame);
  CHECK_MSG(lying == 17 || lying == 28, std::to_string(lying));
  CHECK(g.s().q.faults == 0);
}
