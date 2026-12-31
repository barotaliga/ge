// Tests: Quake II's monsters in a fight: the first blow, the rail and rocket on them, a
// deathtarget, monsters turning on each other, lava, slime and water, an awake monster used, an
// impact heard, grenades in hand, a berserker's and a tank's blows, path corners, the first shot's
// wait, corpse boxes, the trail, idle sounds, a soldier's first sight and head shot.
//
// ge:summary Tests: Quake II's monsters fighting: blows, infighting, liquids, paths, trail, head
// ge:summary shots
// ge:keywords test q2 monsters infighting railgun rocket deathtarget lava slime drowning
// ge:keywords path-corner trail head-shot
// ge:skill shooter testing

#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_pain_rules.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace {

namespace gc = ge::classic;

namespace br = ge::bsp;

namespace sh = ge::shooter;

namespace sv = shooters_edge::server;

using Pairs = std::vector<std::pair<std::string, std::string>>;

br::Entity entity(Pairs pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A long floored hall, the player's start at its west end, and `monsters` placed in it.
std::shared_ptr<const br::Map> hall(const std::vector<Pairs>& monsters) {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -256, -16}, hi[3] = {1024, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  w.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "-600 0 24"}, {"angle", "0"}}));
  for (const Pairs& m : monsters) w.entities.push_back(entity(m));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

struct Hall {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p() const { return s().players[0]; }
  sv::Q2Monster& m(int i = 0) const { return s().monsters[size_t(i)]; }
  sv::Q2Entity& e(int i = 0) const { return s().entities[size_t(m(i).entity)]; }
};

std::unique_ptr<Hall> open_hall(const std::vector<Pairs>& monsters, const char* dm = "0",
                                const char* setting = nullptr) {
  auto h = std::make_unique<Hall>();
  h->r = sv::q2_runner(sv::make_q2_server({}));
  h->r.console(std::string("deathmatch ") + dm);
  if (setting != nullptr) h->r.console(setting);
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall(monsters);
  std::string error;
  CHECK_MSG(h->r.start(map, error), error);
  h->r.connect(0, "Ana", false, false);
  return h;
}

// Host ticks of 13 ms, Ana looking along `yaw` with `buttons`.
void run(Hall& h, int ticks, uint8_t buttons = 0, float yaw = 0) {
  for (int i = 0; i < ticks; i++) {
    sh::Packet pk;
    pk.client = 0;
    pk.sequence = ++h.sequence;
    sh::MoveCmd c;
    c.msec = 13;
    c.buttons = buttons;
    c.angles = {0, yaw, 0};
    pk.cmds[0] = pk.cmds[1] = pk.cmds[2] = c;
    h.r.frame(&pk, 1);
  }
}

Pairs guard(const char* origin, const char* angle) {
  return {{"classname", "monster_soldier_light"}, {"origin", origin}, {"angle", angle}};
}

constexpr int kSecond = 77;  // host ticks of 13 ms in a second

Pairs monster(const char* classname, const char* origin, const char* angle) {
  return {{"classname", classname}, {"origin", origin}, {"angle", angle}};
}

int find(const Hall& h, const char* classname) {
  for (size_t i = 0; i < h.s().monsters.size(); i++)
    if (h.s().entities[size_t(h.s().monsters[i].entity)].classname == classname)
      return static_cast<int>(i);
  return -1;
}

// Ana's hand on weapon `w` with `ammo`, raised and ready.
void arm(Hall& h, sv::SqWeapon w, int ammo) {
  const sv::SqWeaponRow& r = sv::kSqWeapons[int(w)];
  h.p().body.counts[sv::sq_item(r.item)] = 1;
  h.p().body.ammo[int(r.ammo)] = ammo;
  h.r.client_command(0, std::string("use ") + r.name);
  run(h, 100);
}

// The hall with a pool of `contents` 128 wide and 80 deep round the hall's middle.
std::unique_ptr<Hall> open_pool(const std::vector<Pairs>& monsters, int32_t contents) {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -256, -16}, hi[3] = {1024, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  const float plo[3] = {-64, -64, 0}, phi[3] = {64, 64, 80};
  w.models[0].push_back(br::box_brush(plo, phi, contents, "world/liquid"));
  w.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "-600 0 24"}, {"angle", "0"}}));
  for (const Pairs& m : monsters) w.entities.push_back(entity(m));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  auto h = std::make_unique<Hall>();
  h->r = sv::q2_runner(sv::make_q2_server({}));
  h->r.console("deathmatch 0");
  sv::MapSpec spec;
  spec.name = "pool";
  spec.brushes = map;
  CHECK_MSG(h->r.start(spec, error), error);
  h->r.connect(0, "Ana", false, false);
  return h;
}

}  // namespace

TEST(a_first_blow_on_a_monster_that_has_seen_no_one_counts_twice) {
  auto h = open_hall({monster("monster_gunner", "0 0 24", "0")});
  run(*h, 10);
  const int full = h->e().health;
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 10));
  CHECK_MSG(h->e().health == full - 20, std::to_string(h->e().health));
  CHECK(h->m().enemy == 0);  // now it has seen her: the next blow counts once
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 10));
  CHECK(h->e().health == full - 30);
  // A blast's blow never counts twice.
  auto b = open_hall({monster("monster_gunner", "0 0 24", "0")});
  run(*b, 10);
  CHECK(sv::map_damage(b->s(), b->m().entity, 0, 10, {1, 0, 0}, true));
  CHECK(b->e().health == full - 10);
}

TEST(the_railgun_passes_through_every_monster_in_line) {
  auto h = open_hall({guard("0 0 24", "0"), guard("200 0 24", "0")});
  arm(*h, sv::SqWeapon::railgun, 10);
  run(*h, 8, sh::kButtonAttack);
  CHECK_MSG(h->m(0).dead && h->m(1).dead, "one slug drops both guards in its line");
}

TEST(a_rocket_on_a_monster_hurts_it_once_and_its_blast_leaves_it_out) {
  auto h = open_hall({monster("monster_tank", "0 0 24", "0")});
  run(*h, 10);
  h->m().enemy = 0;  // it has seen her: no first blow's double
  const int full = h->e().health;
  arm(*h, sv::SqWeapon::rocket_launcher, 10);
  h->m().enemy = 0;
  run(*h, 8, sh::kButtonAttack);
  run(*h, 2 * kSecond);
  const int lost = full - h->e().health;
  CHECK_MSG(lost >= 100 && lost <= 120, std::to_string(lost));  // 100 to 120 direct, no blast
}

TEST(a_bolt_fired_into_a_monster_pressed_against_him_hurts_it) {
  // The gunner's box against Ana's: the bolt's start lies past its near face, so the bolt meets
  // it at once (before, it died there and the gunner took nothing).
  auto h = open_hall({monster("monster_gunner", "-568 0 24", "180")});
  run(*h, 2);
  h->m().enemy = 0;  // it has seen her: no first blow's double
  const int full = h->e().health;
  run(*h, kSecond, sh::kButtonAttack);
  CHECK_MSG(full - h->e().health >= 10, std::to_string(full - h->e().health));
}

TEST(a_monsters_death_fires_its_deathtarget_in_place_of_its_target) {
  Pairs g = guard("0 0 24", "0");
  g.push_back({"deathtarget", "won"});
  auto h =
      open_hall({g, {{"classname", "target_goal"}, {"origin", "0 100 24"}, {"targetname", "won"}}});
  run(*h, 10);
  CHECK(h->s().goals == 1 && h->s().goals_found == 0);
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 15));
  run(*h, 2);
  CHECK(h->m().dead && h->s().goals_found == 1);
}

TEST(a_flyer_bursts_at_death_and_leaves_nothing) {
  auto h = open_hall({monster("monster_flyer", "0 0 64", "0")});
  run(*h, 10);
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 40));
  CHECK(h->m().dead && h->e().gone);
}

TEST(a_monster_hurt_by_another_kind_turns_on_it_and_back_to_the_player_after) {
  auto h = open_hall(
      {monster("monster_gunner", "0 0 24", "0"), monster("monster_infantry", "200 0 24", "180")});
  run(*h, 10);
  // The gunner hunts Ana; the enforcer is hit by the gunner: they walk alike and differ.
  sv::map_damage(h->s(), h->m(0).entity, 0, 1);
  CHECK(h->m(0).enemy == 0);
  const int gunner = -2 - h->m(0).entity;
  CHECK(sv::map_damage(h->s(), h->m(1).entity, gunner, 5));
  CHECK_MSG(h->m(1).enemy == gunner, std::to_string(h->m(1).enemy));
  // The gunner, hit back by the one it was not aiming at, turns on it too.
  CHECK(sv::map_damage(h->s(), h->m(0).entity, -2 - h->m(1).entity, 5));
  CHECK(h->m(0).enemy == -2 - h->m(1).entity && h->m(0).old_enemy == 0);
  // Its foe dead, it goes back to Ana.
  sv::map_damage(h->s(), h->m(1).entity, 0, 100000);
  run(*h, 2 * kSecond / 10 + 10);
  CHECK_MSG(h->m(0).enemy == 0, std::to_string(h->m(0).enemy));
}

TEST(the_same_kind_or_a_heavy_kind_does_not_start_a_fight_but_its_target_is_joined) {
  auto h = open_hall({monster("monster_gunner", "0 0 24", "0"),
                      monster("monster_gunner", "200 0 24", "180"),
                      monster("monster_tank", "-300 0 24", "0")});
  run(*h, 10);
  sv::map_damage(h->s(), h->m(0).entity, 0, 1);  // the first gunner hunts Ana
  CHECK(sv::map_damage(h->s(), h->m(1).entity, -2 - h->m(0).entity, 5));
  CHECK_MSG(h->m(1).enemy == 0, std::to_string(h->m(1).enemy));           // joins it against Ana
  CHECK(sv::map_damage(h->s(), h->m(0).entity, -2 - h->m(2).entity, 5));  // the tank's splash
  CHECK(h->m(0).enemy == 0);  // a heavy kind's blow is let pass
}

TEST(a_monsters_shot_that_hits_another_monster_counts_as_its_blow) {
  auto h = open_hall(
      {monster("monster_gunner", "0 0 24", "0"), monster("monster_infantry", "200 0 24", "180")});
  run(*h, 10);
  sv::fight_monster_bullet(h->s(), h->m(0).entity, h->e(0).origin + sh::Vec3f{20, 0, 0},
                           h->e(1).origin, 3, 0, 0);
  CHECK_MSG(h->m(1).enemy == -2 - h->m(0).entity, std::to_string(h->m(1).enemy));
}

TEST(a_monster_in_lava_burns_ten_a_level_five_times_a_second) {
  auto h = open_pool({monster("monster_gunner", "0 0 24", "0")}, sh::kSqLava);
  run(*h, 10);
  const int full = h->e().health;
  run(*h, kSecond);
  CHECK(h->m().water_level == 3 && h->m().in_water);
  const int lost = full - h->e().health;
  CHECK_MSG(lost % 30 == 0 && lost >= 120 && lost <= 180, std::to_string(lost));
}

TEST(a_monster_in_slime_burns_four_a_level_each_second_and_in_water_drowns_after_twelve) {
  auto h = open_pool({monster("monster_gunner", "0 0 24", "0")}, sh::kSqSlime);
  run(*h, 10);
  const int full = h->e().health;
  run(*h, 2 * kSecond);
  const int lost = full - h->e().health;
  CHECK_MSG(lost % 12 == 0 && lost >= 24 && lost <= 36, std::to_string(lost));
  auto w = open_pool({monster("monster_gunner", "0 0 24", "0")}, sh::kSqWater);
  run(*w, 11 * kSecond);
  const int before = w->e().health;
  CHECK(before == w->s().entities[size_t(w->m().entity)].health);
  CHECK_MSG(before > 170, std::to_string(before));  // air for 12 s: unhurt
  run(*w, 3 * kSecond);
  const int drowned = before - w->e().health;
  CHECK_MSG(drowned >= 2 && drowned <= 12, std::to_string(drowned));  // 2, then 4, then 6
}

TEST(using_an_awake_monster_with_no_enemy_angers_it_and_an_ambusher_appears_without_one) {
  auto h = open_hall({guard("0 0 24", "0")});
  run(*h, 10);
  CHECK(h->m().enemy == -1);
  sv::monster_use(h->s(), h->m().entity, 0);
  CHECK(h->m().enemy == 0);
  Pairs g = guard("0 0 24", "0");
  g.push_back({"spawnflags", "3"});  // triggered, ambush
  g.push_back({"targetname", "ambush"});
  auto a = open_hall({g});
  run(*a, 10);
  sv::monster_use(a->s(), a->m().entity, 0);
  CHECK(!a->m().waiting && a->m().enemy == -1);
}

TEST(an_impact_is_heard_by_a_monster_with_no_enemy_but_not_by_an_ambusher) {
  auto h = open_hall({guard("0 0 24", "0")});
  run(*h, 10);
  sv::monster_noise(h->s(), 0, {200, 0, 24}, true);
  run(*h, 10);
  CHECK(h->m().sound_target && h->m().enemy == -1);  // a noise is a place to go, not an enemy
  Pairs g = guard("0 0 24", "0");
  g.push_back({"spawnflags", "1"});  // ambush
  auto a = open_hall({g});
  run(*a, 10);
  sv::monster_noise(a->s(), 0, {200, 0, 24}, true);
  run(*a, 10);
  CHECK(!a->m().sound_target);
  sv::monster_noise(a->s(), 0, {200, 0, 24}, false);  // her own noise, where it sees: heard
  run(*a, 10);
  CHECK(a->m().sound_target);
}

TEST(the_first_grenades_held_are_taken_in_hand_in_single_player) {
  auto h = open_hall({});
  run(*h, 10);
  const int box = sv::sq_item("ammo_grenades");
  arm(*h, sv::SqWeapon::shotgun, 10);
  CHECK(sv::sq_pick_up(box, h->p().body, false, 1, 0));
  sv::fight_took(h->s(), 0, box);
  CHECK(h->p().hand.pending == int(sv::SqWeapon::hand_grenade));
  h->p().hand.pending = -1;
  CHECK(sv::sq_pick_up(box, h->p().body, false, 1, 0));  // more: no switch
  sv::fight_took(h->s(), 0, box);
  CHECK(h->p().hand.pending == -1);
}

TEST(a_berserker_has_two_blows_and_a_tank_three_volleys_by_range) {
  namespace ro = gc::roster;
  for (const ro::Kind& k : ro::kKinds) {
    const std::string_view name = k.classname;
    if (name == "monster_berserk") {
      CHECK(k.melee[0].damage == 15 && k.melee[1].damage == 5 && k.melee[1].damage_max == 10);
    }
    if (name == "monster_tank") {
      CHECK(k.by_range && k.missile[0].shots == 3 && k.missile[1].shots == 3);
      CHECK(k.missile[0].again_skill == 2 && k.missile[2].windup == 0.5f);
    }
    if (name == "monster_soldier_light") CHECK(k.missile[0].aim_h == 1000);
    if (name == "monster_soldier_ss") CHECK(k.missile[0].h == 300 && k.missile[0].aim_v == 500);
  }
}

TEST(a_tanks_gun_swings_across_its_front_and_back) {
  namespace ro = gc::roster;
  CHECK(ro::gun_swing(0) == 40 && ro::gun_swing(5) == 0 && ro::gun_swing(9) == -32);
  CHECK(ro::gun_swing(10) == -24 && ro::gun_swing(13) == 0 && ro::gun_swing(18) == 40);
}

TEST(a_path_corner_holds_its_wait_fires_its_pathtarget_and_a_flagged_next_is_a_jump) {
  Pairs g = guard("0 0 24", "0");
  g.push_back({"target", "c1"});
  Pairs hidden = guard("400 200 24", "0");
  hidden.push_back({"spawnflags", "2"});
  hidden.push_back({"targetname", "late"});
  auto h =
      open_hall({g,
                 hidden,
                 {{"classname", "path_corner"},
                  {"origin", "100 0 8"},
                  {"targetname", "c1"},
                  {"target", "c2"},
                  {"wait", "3"},
                  {"pathtarget", "late"}},
                 {{"classname", "path_corner"},
                  {"origin", "500 -100 8"},
                  {"targetname", "c2"},
                  {"spawnflags", "1"},
                  {"target", "c3"}},
                 {{"classname", "path_corner"}, {"origin", "700 -100 8"}, {"targetname", "c3"}}});
  const int walker = find(*h, "monster_soldier_light");
  run(*h, 10);
  for (int i = 0; i < 6 * kSecond && h->m(walker).corner_wait == 0; i++) run(*h, 1);
  CHECK(h->m(walker).corner_wait > 0);
  CHECK(!h->m(1).waiting);  // the corner's pathtarget brought it out
  const sv::Q2Entity& e = h->e(walker);
  const float x = e.origin.x;
  run(*h, 2 * kSecond);
  CHECK_MSG(std::abs(h->e(walker).origin.x - x) < 1, std::to_string(h->e(walker).origin.x));
  run(*h, 2 * kSecond);  // the wait over: c2 is reached at once, on toward c3
  CHECK_MSG(h->e(walker).origin.x > 490, std::to_string(h->e(walker).origin.x));
}

TEST(a_monster_waits_a_second_after_finding_him_before_its_first_shot) {
  auto h = open_hall({guard("-200 0 24", "180")});
  run(*h, 10);
  sv::monster_use(h->s(), h->m().entity, 0);
  CHECK(h->m().attack_finished >= h->s().level_time + 0.9);
}

TEST(a_tank_and_a_chick_leave_their_own_corpse_boxes) {
  auto h = open_hall(
      {monster("monster_tank", "0 0 40", "0"), monster("monster_chick", "0 150 24", "0")});
  run(*h, 10);
  for (int i = 0; i < 2; i++) CHECK(sv::map_damage(h->s(), h->m(i).entity, -1, h->e(i).health));
  CHECK(h->m(0).dead && h->e(0).maxs.z > 0);  // as it stood until it lies
  run(*h, 6 * kSecond);
  CHECK(h->m(0).dead && h->e(0).mins.z == -16 && h->e(0).maxs.z == 0);
  CHECK(h->m(1).dead && h->e(1).mins.z == 0 && h->e(1).maxs.z == 16);
}

TEST(the_trail_drops_a_mark_where_he_stood_once_he_cannot_see_the_newest) {
  // A block in the hall's middle hides the world's origin, where the empty trail's marks lie.
  auto h = open_pool({monster("monster_gunner", "600 0 24", "180")}, sh::kSqSolid);
  run(*h, 3 * kSecond);
  int marks = 0;
  for (double t : h->s().trail_time) marks += t > 0 ? 1 : 0;
  CHECK_MSG(marks == 1, std::to_string(marks));  // one, then he sees it: no more
  const int newest = (h->s().trail_head + 7) % 8;
  CHECK(std::abs(h->s().trail_at[newest].x + 600) < 1);
}

TEST(a_tank_says_its_idle_now_and_then_and_a_flyer_carries_its_engine) {
  auto h = open_hall({monster("monster_tank", "300 200 40", "90"),
                      monster("monster_flyer", "300 -200 64", "270")});
  int idles = 0;
  for (int i = 0; i < 40 * kSecond / 8; i++) {
    const int64_t before = h->s().out.events_total;
    run(*h, 8);
    const auto& ev = h->s().out.events;
    for (size_t k = 0; k < ev.size(); k++)
      if (h->s().out.events_total - int64_t(ev.size() - k) >= before &&
          ev[k].text == "tank/tnkidle1.wav")
        idles++;
  }
  CHECK_MSG(idles >= 1 && idles <= 3, std::to_string(idles));  // 15 to 30 s apart
  const int row = sv::map_row(h->m(1).entity);
  const int loop = h->r->world.entities[size_t(row)].loop;
  CHECK(loop > 0 && h->s().sounds[size_t(loop)] == "flyer/flyidle1.wav");
}

TEST(a_soldier_far_off_fires_on_the_run_at_first_sight_above_the_easiest_skill) {
  for (const char* level : {"0", "1"}) {
    std::vector<Pairs> guards;
    for (int i = 0; i < 6; i++) {
      const std::string at = "100 " + std::to_string(-200 + 80 * i) + " 24";
      guards.push_back(guard(at.c_str(), "180"));
      guards.back().emplace_back("spawnflags", "1");  // each sees him for itself
    }
    auto h = open_hall(guards, "0", (std::string("skill ") + level).c_str());
    int ran = 0;
    for (int t = 0; t < 2 * kSecond; t++) {
      run(*h, 1);
      for (int i = 0; i < 6; i++) {
        const gc::SqMonsterPose& p = h->m(i).pose;
        if (h->m(i).run_shoot >= 0 || (p.frame >= 109 && p.frame <= 122)) ran |= 1 << i;
      }
    }
    if (level[0] == '0')
      CHECK_MSG(ran == 0, std::to_string(ran));
    else
      CHECK_MSG(ran != 0, "none ran and shot");  // half the time each: one in 64 for none
  }
}

TEST(a_soldier_shot_within_four_of_his_eye_plays_the_head_shot_death) {
  auto h = open_hall({guard("0 0 24", "180"), guard("0 150 24", "180")});
  run(*h, 10);
  const sh::Vec3f head = h->e(0).origin + sh::Vec3f{0, 0, 26};
  CHECK(sv::monster_damage(h->s(), h->m(0).entity, -1, h->e(0).health, {1, 0, 0}, false, &head));
  const sh::Vec3f chest = h->e(1).origin + sh::Vec3f{0, 0, 10};
  CHECK(sv::monster_damage(h->s(), h->m(1).entity, -1, h->e(1).health, {1, 0, 0}, false, &chest));
  run(*h, 10);
  CHECK(h->m(0).dead && h->m(0).pose.span.first == 343);
  CHECK(h->m(1).dead && h->m(1).pose.span.first != 343);
}
