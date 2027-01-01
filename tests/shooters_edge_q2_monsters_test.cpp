// Tests: Quake II's monsters (games/shooters_edge/games/q2/server/q2_monsters.cpp) in a hall built
// here: removed in deathmatch; sight, a shot heard, a corpse, a big blow, a path, a waiting
// monster; the full game's medic, brain, technician, super tank, Jorg and the Makron, gladiator and
// the commander's body; the classic monsters under Quake II's rules; ducking; the g_ settings.
//
// ge:summary Tests: Quake II's monsters: sight, noise, attack, death, corpse, gibs, path, waiting
// ge:keywords test q2 monsters monster-ai sight noise corpse gib path-corner triggered-spawn medic
// ge:keywords boss makron duck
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

// The pain table read by any rules: a kind's cries each once, and the rule on the caller's draws.
TEST(the_pain_table_lists_each_cry_once_and_picks_on_the_callers_draws) {
  using gc::q2_pain::cry;
  CHECK(std::string_view(cry("monster_floater", 0)) == "floater/fltpain1.wav");
  CHECK(std::string_view(cry("monster_floater", 1)) == "floater/fltpain2.wav");
  CHECK(cry("monster_floater", 2) == nullptr);  // the second twice, listed once
  CHECK(cry("monster_nobody", 0) == nullptr);
  std::vector<double> draws{0.5};
  size_t used = 0;
  const auto roll = [&] { return draws[used++]; };
  // The tank: a blow of 20 shrugged off (0.5 is under 0.8), its wait spent, no draw after.
  auto c = gc::q2_pain::pain("monster_tank", 20, 1, 0, 0, 0, false, false, roll);
  CHECK(c.spent && c.run.none() && c.sound == nullptr && used == 1);
  // A blow of 40: past the shrug, the band up to 60, its one run and cry with no draw.
  c = gc::q2_pain::pain("monster_tank", 40, 1, 0, 0, 0, false, false, roll);
  CHECK(c.run.first == 201 && std::string_view(c.sound) == "tank/tnkpain2.wav" && used == 1);
}

Pairs monster(const char* classname, const char* origin, const char* angle) {
  return {{"classname", classname}, {"origin", origin}, {"angle", angle}};
}

int find(const Hall& h, const char* classname) {
  for (size_t i = 0; i < h.s().monsters.size(); i++)
    if (h.s().entities[size_t(h.s().monsters[i].entity)].classname == classname)
      return static_cast<int>(i);
  return -1;
}

bool has(const std::vector<std::string>& v, const char* name) {
  for (const std::string& s : v)
    if (s == name) return true;
  return false;
}

// The named line effects the server sent over `seconds`, by name; with `first`, only until it sends
// one named `of`, and `first` is where that one starts.
std::vector<std::string> lines_sent(Hall& h, int seconds, const char* of = "",
                                    sh::Vec3f* first = nullptr) {
  std::vector<std::string> names;
  for (int i = 0; i < seconds * kSecond; i++) {
    h.s().out.events.clear();
    run(h, 1);
    for (const sv::NetEvent& ev : h.s().out.events) {
      if (ev.kind != sv::EventKind::trail_effect) continue;
      names.push_back(ev.text);
      if (first == nullptr || ev.text != of) continue;
      *first = ev.origin;
      return names;
    }
  }
  return names;
}

// The step sounds a walking `classname` on its path made over three seconds.
std::vector<std::string> walker_sounds(const char* setting,
                                       const char* classname = "monster_infantry") {
  auto h = open_hall(
      {{{"classname", classname}, {"origin", "800 0 24"}, {"angle", "0"}, {"target", "c1"}},
       {{"classname", "path_corner"}, {"origin", "500 0 8"}, {"targetname", "c1"}}},
      "0", setting);
  std::vector<std::string> names;
  for (int i = 0; i < 3 * kSecond; i++) {
    h->s().out.events.clear();
    run(*h, 1);
    for (const sv::NetEvent& ev : h->s().out.events)
      if (ev.kind == sv::EventKind::sound && ev.text.find("step") != std::string::npos)
        names.push_back(ev.text);
  }
  return names;
}

}  // namespace

TEST(monsters_are_not_spawned_in_deathmatch) {
  auto h = open_hall({guard("0 0 24", "180")}, "1");
  run(*h, 10);
  CHECK(h->s().monsters.empty());
  CHECK(h->s().monsters_total == 0);
}

TEST(a_guard_facing_the_player_sees_him_and_shoots_him) {
  auto h = open_hall({guard("0 0 24", "180")});
  run(*h, 10);
  CHECK(h->s().monsters_total == 1);
  CHECK_MSG(h->e().origin.z >= 24 && h->e().origin.z < 24.1f,
            std::to_string(h->e().origin.z));  // on the floor
  run(*h, kSecond);
  CHECK(h->m().enemy == 0);
  for (int i = 0; i < 30 && h->p().alive && h->p().health == 100; i++) run(*h, kSecond);
  CHECK_MSG(h->p().health < 100, std::to_string(h->p().health));
  CHECK(h->e().origin.x < 0);  // it came on toward him
}

TEST(a_guard_facing_away_is_deaf_to_nothing_and_hears_a_shot) {
  auto h = open_hall({guard("0 0 24", "0")});
  run(*h, 3 * kSecond);
  CHECK(h->m().enemy == -1);
  run(*h, kSecond / 2, sh::kButtonAttack, 180);  // the blaster, fired away: heard
  CHECK(h->m().sound_target || h->m().enemy == 0);
  for (int i = 0; i < 5 * kSecond && h->m().enemy != 0; i++) run(*h, 1);
  CHECK(h->m().enemy == 0);  // turned to it, it sees her
}

TEST(a_guard_shot_dead_leaves_a_corpse_counts_and_drops_its_item) {
  Pairs g = guard("0 0 24", "0");
  g.push_back({"item", "ammo_shells"});
  auto h = open_hall({g});
  run(*h, 10);
  // Ana's blaster at it down the hall until it falls.
  for (int i = 0; i < 20 && !h->m().dead; i++) run(*h, kSecond / 2, sh::kButtonAttack);
  CHECK(h->m().dead && h->e().corpse && !h->e().gone);
  CHECK(h->s().monsters_killed == 1);
  bool dropped = false;
  for (const sv::Q2Drop& d : h->s().drops)
    if (d.live && d.item == sv::sq_item("ammo_shells")) dropped = true;
  CHECK(dropped);
  // A move passes the corpse; a shot meets it, and enough of them throw it apart.
  const ge::classic::Q2Trace t =
      sv::map_trace(h->s(), {-100, 0, 4}, {}, {}, {100, 0, 4}, sh::kSqSolid | sh::kSqMonster);
  CHECK(t.fraction == 1);
  const ge::classic::Q2Trace shot =
      sv::map_trace(h->s(), {-100, 0, 4}, {}, {}, {100, 0, 4}, sh::kSqSolid | sh::kSqDeadMonster);
  CHECK(shot.fraction < 1);
  sv::fight_blast(h->s(), h->e().origin, 0, 100, 140, int(sv::SqWeapon::rocket_launcher));
  CHECK_MSG(h->e().gone, "a blast beside the corpse did not throw it apart");
}

// The snap to the eighth-unit grid asks whether a place is free by a trace that goes nowhere: one a
// fraction inside a monster is not, one that only touches it is. Told that every place was free,
// the snap put a player inside whoever he ran into, and he stood locked to him (jail2's prisoners).
TEST(a_place_a_fraction_inside_a_monster_is_not_free_to_stand_in) {
  auto h = open_hall({guard("0 0 24", "0")});
  run(*h, 10);
  const sh::Vec3f mins{-16, -16, -24}, maxs{16, 16, 32};
  const sv::Q2Entity& e = h->e();
  const float face = e.origin.x + e.mins.x - 16;  // his box's east face on its west one
  const auto at = [&](float x) {
    const sh::Vec3f p{x, e.origin.y, 24.125f};
    return sv::map_trace(h->s(), p, mins, maxs, p, sh::kSqSolid | sh::kSqMonster);
  };
  CHECK(at(face + 0.0625f).all_solid && at(face + 0.0625f).start_solid);
  CHECK(!at(face).all_solid && !at(face - 0.125f).all_solid);
}

TEST(a_big_blow_throws_a_monster_apart) {
  auto h = open_hall({guard("0 0 24", "0")});
  run(*h, 10);
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 200));
  CHECK(h->m().dead && h->e().gone);
  run(*h, 1);
  CHECK(h->r->world.entities[size_t(sv::map_row(h->m().entity))].free);
}

TEST(a_monster_with_a_path_walks_it_until_it_finds_an_enemy) {
  auto h = open_hall({{{"classname", "monster_infantry"},
                       {"origin", "800 0 24"},
                       {"angle", "0"},
                       {"target", "c1"}},
                      {{"classname", "path_corner"}, {"origin", "500 0 8"}, {"targetname", "c1"}}});
  run(*h, 10);
  const float x0 = h->e().origin.x;
  run(*h, 3 * kSecond);  // 50 a second toward the corner, Ana beyond its sight
  CHECK_MSG(h->e().origin.x < x0 - 100, std::to_string(h->e().origin.x));
  CHECK(h->m().enemy == -1);
}

TEST(a_waiting_monster_appears_on_a_use_and_turns_on_the_user) {
  Pairs g = guard("0 0 24", "0");
  g.push_back({"spawnflags", "2"});
  g.push_back({"targetname", "ambush"});
  auto h = open_hall({g});
  run(*h, 10);
  CHECK(h->m().waiting && h->e().hidden && !h->e().box);
  CHECK(h->r->world.entities[size_t(sv::map_row(h->m().entity))].free);
  sv::monster_use(h->s(), h->m().entity, 0);  // used by Ana, as her trigger would
  CHECK(!h->m().waiting && h->e().box && h->m().enemy == 0);
  run(*h, 1);
  CHECK(!h->r->world.entities[size_t(sv::map_row(h->m().entity))].free);
}

TEST(a_waiting_monster_waits_on_the_floor) {
  // Placed 8 units above the floor and hidden until a use: it waits standing on the floor, so it
  // appears there and not in the air.
  Pairs g = guard("0 0 32", "0");
  g.push_back({"spawnflags", "2"});
  g.push_back({"targetname", "ambush"});
  auto h = open_hall({g});
  run(*h, 2);
  CHECK(h->m().waiting);
  CHECK_MSG(h->e().origin.z < 24.5f && h->e().origin.z > 23.5f, std::to_string(h->e().origin.z));
}

TEST(a_medic_raises_a_dead_guard_who_counts_again) {
  // Both face away from Ana, 800 off: neither sees her.
  auto h = open_hall({guard("100 0 24", "0"), monster("monster_medic", "250 0 24", "0")});
  run(*h, 10);
  CHECK(h->s().monsters_total == 2);
  // 12, twice over on a guard that has seen no one: dead, not thrown apart.
  CHECK(sv::map_damage(h->s(), h->m(0).entity, 0, 12));
  CHECK(h->m(0).dead && !h->e(0).gone);
  for (int i = 0; i < 10 && h->m(0).dead; i++) run(*h, kSecond);
  CHECK_MSG(!h->m(0).dead, "the medic never raised the guard");
  CHECK(h->e(0).health == 20 && h->e(0).box);
  CHECK(h->s().monsters_total == 3 && h->s().monsters_killed == 1);
}

TEST(a_brains_screen_takes_a_third_of_a_blow_from_in_front) {
  auto h = open_hall({monster("monster_brain", "0 0 24", "180")});
  run(*h, 2);
  CHECK(sv::monster_damage(h->s(), h->m().entity, -1, 30, {1, 0, 0}));  // into its face
  CHECK_MSG(h->e().health == 280, std::to_string(h->e().health));
  CHECK(sv::monster_damage(h->s(), h->m().entity, -1, 30, {-1, 0, 0}));  // into its back
  CHECK_MSG(h->e().health == 250, std::to_string(h->e().health));
}

TEST(a_technician_explodes_and_a_super_tank_burns_down_to_a_wreck) {
  auto h = open_hall(
      {monster("monster_floater", "0 100 60", "0"), monster("monster_supertank", "300 0 24", "0")});
  run(*h, 2);
  CHECK(sv::map_damage(h->s(), h->m(0).entity, 0, 500));
  CHECK(h->m(0).dead && h->e(0).gone);  // nothing left
  CHECK(sv::map_damage(h->s(), h->m(1).entity, 0, 5000));
  CHECK(h->m(1).dead && !h->e(1).gone);  // dying
  run(*h, 2 * kSecond);
  CHECK(!h->e(1).gone);
  run(*h, 2 * kSecond);
  CHECK(h->e(1).gone);  // blown apart after its death and eight blasts
}

TEST(jorgs_death_brings_out_the_makron) {
  auto h = open_hall({monster("monster_jorg", "300 0 24", "0")});
  run(*h, 2);
  CHECK(h->s().monsters_total == 1);
  const int makron = find(*h, "monster_makron");
  CHECK(makron >= 0 && h->m(makron).waiting && h->e(makron).hidden);
  CHECK(sv::map_damage(h->s(), h->m(0).entity, 0, 5000));
  run(*h, 4 * kSecond);
  CHECK(h->m(makron).waiting);
  run(*h, 2 * kSecond);
  CHECK(!h->m(makron).waiting && !h->e(makron).hidden && h->e(0).gone);
  CHECK(h->s().monsters_total == 2);
}

TEST(a_gladiators_rail_hits_for_fifty) {
  auto h = open_hall({monster("monster_gladiator", "-300 0 24", "180")});
  for (int i = 0; i < 30 && h->p().alive && h->p().health == 100; i++) run(*h, kSecond / 2);
  CHECK_MSG(h->p().health == 50 || !h->p().alive, std::to_string(h->p().health));
}

TEST(the_commanders_body_stays_in_deathmatch_uncounted_and_slumps_when_used) {
  auto h = open_hall({monster("monster_commander_body", "0 0 24", "0")}, "1");
  run(*h, 10);
  CHECK(h->s().monsters.size() == 1 && h->s().monsters_total == 0 && !h->e().gone);
  sv::monster_use(h->s(), h->m().entity, 0);
  run(*h, 3 * kSecond);
  CHECK(h->r->world.entities[size_t(sv::map_row(h->m().entity))].frame == 24);
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 500));  // a figure: never hurt
  CHECK(!h->e().gone && !h->m().dead);
}

TEST(a_guards_shot_leaves_with_a_blaster_flash_the_window_draws) {
  auto h = open_hall({guard("0 0 24", "180")});
  const std::vector<std::string> sent = lines_sent(*h, 8);
  CHECK_MSG(has(sent, "te_monster_flash.blaster"), sent.empty() ? "none" : sent[0]);
}

TEST(a_parasites_drain_and_a_medics_cable_are_sent_as_lines) {
  auto p = open_hall({monster("monster_parasite", "-450 0 24", "180")});
  sh::Vec3f from{};
  CHECK(has(lines_sent(*p, 8, "te_parasite_attack", &from), "te_parasite_attack"));
  // From its mouth, ahead of it and low, never out of its back.
  CHECK_MSG(std::abs(from.z - 30) < 1.5f, std::to_string(from.z));
  auto m = open_hall({guard("100 0 24", "0"), monster("monster_medic", "250 0 24", "0")});
  run(*m, 10);
  CHECK(sv::map_damage(m->s(), m->m(0).entity, 0, 12));  // twice over: dead, whole
  CHECK(has(lines_sent(*m, 6, "te_medic_cable_attack", &from), "te_medic_cable_attack"));
  // From the tip of its raised arm, at most fifty ahead of it, its cable frames playing.
  const float off = std::abs(from.x - m->e(1).origin.x);
  CHECK_MSG(off > 20 && off < 60, std::to_string(off));
}

#if SE_BUILT_Q1  // Quake's monster
// Classic remix's `cr_monsters q1` under Quake II's rules: Quake's monsters are rows of
// the roster with the classic campaign's numbers, so a rifleman, a brute and a fiend spawn with
// its health and hurt the player before them.
TEST(the_classic_monsters_run_by_q2_rules) {
  auto h = open_hall({monster("monster_army", "-300 -96 24", "180"),
                      monster("monster_ogre", "-300 96 40", "180"),
                      monster("monster_demon1", "-420 0 40", "180")});
  run(*h, 10);
  CHECK(h->s().monsters_total == 3);
  const int army = find(*h, "monster_army"), ogre = find(*h, "monster_ogre"),
            fiend = find(*h, "monster_demon1");
  CHECK(army >= 0 && ogre >= 0 && fiend >= 0);
  if (army < 0 || ogre < 0 || fiend < 0) return;
  CHECK(h->e(army).health == 30 && h->e(ogre).health == 200 && h->e(fiend).health == 300);
  for (int i = 0; i < 30 && h->p().alive && h->p().health == 100; i++) run(*h, kSecond);
  CHECK_MSG(h->p().health < 100 || !h->p().alive, std::to_string(h->p().health));
  CHECK(h->m(army).pose.span.last > 0 && h->m(ogre).pose.span.last > 0);  // their own runs
}
#endif

#if SE_BUILT_Q1  // Quake's monster
// Quake's monsters keep Quake's mind under Quake II's rules (games/q1/defs/q1_monster_mind.hpp):
// one that faces away 600 units off hears none of the player's shots, where one of Quake II's goes
// to them.
TEST(a_classic_monster_hears_no_shot_under_q2_rules) {
  for (const char* kind : {"monster_army", "monster_infantry"}) {
    auto h = open_hall({monster(kind, "0 0 24", "0")});
    run(*h, 10);
    for (int i = 0; i < kSecond; i++) run(*h, 1, sh::kButtonAttack, 180);  // the blaster, away
    const bool quake = std::string_view(kind) == "monster_army";
    CHECK_MSG((h->m().enemy == -1 && !h->m().sound_target) == quake, kind);
  }
}
#endif

#if SE_BUILT_Q1  // Quake's monster
TEST(a_classic_monster_flinches_again_after_its_own_wait_under_q2_rules) {
  auto h = open_hall({monster("monster_ogre", "0 0 24", "0")});  // the brute: 1.5 s
  run(*h, 10);
  const int e = h->m().entity;
  CHECK(sv::map_damage(h->s(), e, 0, 5));
  CHECK(h->m().pain_hold > h->s().level_time);  // it flinched
  const double first = h->m().pain_at;          // its wait set
  run(*h, kSecond);                             // a second on: still within its wait
  CHECK(sv::map_damage(h->s(), e, 0, 5));
  CHECK(h->m().pain_at == first);
  run(*h, kSecond / 2 + 5);  // past 1.5 s, short of Quake II's 3
  CHECK(sv::map_damage(h->s(), e, 0, 5));
  CHECK_MSG(h->m().pain_at > first, std::to_string(h->m().pain_at));
}
#endif

#if SE_BUILT_Q1  // Quake's monster
TEST(a_classic_scrag_slides_square_to_him_when_near_under_q2_rules) {
  auto h = open_hall({monster("monster_wizard", "-300 0 40", "180")});  // 300 off, facing him
  run(*h, 10);
  bool slid = false;
  float sideways = 0;
  const float y0 = h->e().origin.y;
  for (int i = 0; i < 8 * kSecond && h->p().alive; i++) {
    run(*h, 1);
    slid = slid || h->m().slide;
    sideways = std::max(sideways, std::abs(h->e().origin.y - y0));
  }
  CHECK(slid);
  CHECK_MSG(sideways > 16, std::to_string(sideways));  // off the line to him
}
#endif

#if SE_BUILT_Q1  // Quake's monster
// What Quake's monsters throw under Quake II's rules is Quake's own: its model, its speed, its
// fall.
TEST(the_classic_monsters_throw_their_own_things_under_q2_rules) {
  struct Row {
    const char* kind;
    const char* model;
    float speed;
    bool falls;
  };
  for (const Row& r : {Row{"monster_wizard", "progs/w_spike.mdl", 600, false},
                       Row{"monster_shalrath", "progs/v_spike.mdl", 400, false},
                       Row{"monster_zombie", "progs/zom_gib.mdl", 600, true},
                       Row{"monster_hell_knight", "progs/k_spike.mdl", 300, false},
                       Row{"monster_enforcer", "progs/laser.mdl", 600, false}}) {
    auto h = open_hall({monster(r.kind, "-150 0 40", "180")});
    run(*h, 10);
    CHECK_MSG(std::find(h->s().models.begin(), h->s().models.end(), r.model) != h->s().models.end(),
              r.kind);
    bool threw = false, turned = false;
    for (int i = 0; i < 30 * kSecond && !threw; i++) {
      run(*h, 1);
      h->p().health = 100;
      for (const sv::Q2Missile& p : h->s().missiles) {
        if (!p.live || p.from != h->m().entity) continue;
        threw = true;
        const float level = std::hypot(p.velocity.x, p.velocity.y);
        CHECK_MSG(r.falls ? level < r.speed + 1 && p.velocity.z > 0
                          : std::abs(sh::length(p.velocity) - r.speed) < 1,
                  std::string(r.kind) + " " + std::to_string(sh::length(p.velocity)));
        turned = p.prey == h->m().enemy;
      }
    }
    CHECK_MSG(threw && turned, r.kind);
  }
}

// The death knight charges from 250 away or less, its first second after seeing him over: started
// farther off, so it isn't on him by then.
TEST(a_classic_death_knight_charges_under_q2_rules) {
  auto h = open_hall({monster("monster_hell_knight", "-200 0 24", "180")});
  run(*h, 10);
  bool charged = false;
  for (int i = 0; i < 30 * kSecond && !charged; i++) {
    run(*h, 1);
    h->p().health = 100;
    charged = h->m().attack == 3 && h->m().burst_frame > 0;
  }
  CHECK(charged);
}
#endif

#if SE_BUILT_Q1  // Quake's monster
TEST(the_classic_spawn_bursts_on_whoever_is_near_under_q2_rules) {
  auto h = open_hall({monster("monster_tarbaby", "-560 0 40", "180")});
  run(*h, 2);
  const int spawn = find(*h, "monster_tarbaby");
  CHECK(spawn >= 0);
  if (spawn < 0) return;
  const float before = h->p().health;
  CHECK(sv::map_damage(h->s(), h->m(spawn).entity, 0, 200));  // its death, here
  run(*h, 2);
  CHECK(h->m(spawn).dead && h->e(spawn).gone);
  CHECK_MSG(h->p().health < before, std::to_string(h->p().health));  // caught by the burst
}
#endif

TEST(a_monster_facing_the_shooter_ducks_his_bolts_and_rises_again) {
  auto h = open_hall({{{"classname", "monster_infantry"}, {"origin", "0 0 24"}, {"angle", "180"}}});
  run(*h, 10);
  const float top = h->e().maxs.z;
  bool ducked = false;
  for (int i = 0; i < 6 * kSecond && !ducked && h->p().alive; i++) {
    run(*h, 1, sh::kButtonAttack);  // the blaster, straight at it
    ducked = h->m().ducked;
  }
  CHECK(ducked);
  CHECK_MSG(h->e().maxs.z == top - 32, std::to_string(h->e().maxs.z));  // its top lowered
  CHECK(h->m().enemy == 0);
  run(*h, 2 * kSecond);  // no more bolts: up again after its hold
  CHECK(!h->m().ducked);
  CHECK(h->e().maxs.z == top);
}

TEST(a_monster_without_a_duck_or_facing_away_never_ducks) {
  // A berserker faces her but has no duck; an infantryman alone faces away (none sees her to tell
  // him).
  const char* kinds[2][2] = {{"monster_berserk", "180"}, {"monster_infantry", "0"}};
  for (const auto& k : kinds) {
    auto h = open_hall({{{"classname", k[0]}, {"origin", "0 0 24"}, {"angle", k[1]}}});
    run(*h, 10);
    for (int i = 0; i < 2 * kSecond; i++) {
      sv::monster_dodge(h->s(), h->m().entity, 0, 600, 1000,
                        {0, 0, 40});  // every offer taken by its roll
      run(*h, 1);
      CHECK_MSG(!h->m().ducked && h->m().duck_frame < 0, k[0]);
    }
  }
}

// A monster set to wait for a use with no name to be used by is said on the console, and stands
// from the start with g_fix_triggered 1.
TEST(g_fix_triggered_stands_a_waiting_monster_nothing_can_wake) {
  Pairs g = guard("0 0 24", "0");
  g.push_back({"spawnflags", "2"});
  auto as_made = open_hall({g});
  run(*as_made, 10);
  CHECK(as_made->m().waiting && as_made->e().hidden);
  bool said = false;
  for (const std::string& l : as_made->s().console)
    said = said || l == "triggered monster_soldier_light at (0 0 24) has no targetname";
  CHECK(said);
  auto fixed = open_hall({g}, "0", "g_fix_triggered 1");
  run(*fixed, 10);
  CHECK(!fixed->m().waiting && !fixed->e().hidden && fixed->e().box);
}

// g_commanderbody_nogod 1: the first blow throws the commander's body apart.
TEST(g_commanderbody_nogod_lets_the_first_blow_throw_the_body_apart) {
  auto h =
      open_hall({monster("monster_commander_body", "0 0 24", "0")}, "0", "g_commanderbody_nogod 1");
  run(*h, 10);
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 10));
  CHECK(h->e().gone);
  run(*h, 1);
  CHECK(h->r->world.entities[size_t(sv::map_row(h->m().entity))].free);
}

TEST(g_monsterfootsteps_lets_a_walking_infantry_step_on_its_walks_frames_and_is_off_by_default) {
  CHECK(walker_sounds(nullptr).empty());
  const std::vector<std::string> steps = walker_sounds("g_monsterfootsteps 1");
  // Two step frames in each round of its walk's frames: a few in three seconds.
  CHECK_MSG(steps.size() >= 2 && steps.size() <= 6, std::to_string(steps.size()));
  for (const std::string& name : steps)
    CHECK_MSG(name == "infantry/step1.wav" || name == "infantry/step2.wav", name);
}

TEST(a_walking_tank_steps_whatever_g_monsterfootsteps_says) {
  const std::vector<std::string> steps = walker_sounds(nullptr, "monster_tank");
  CHECK_MSG(steps.size() >= 2, std::to_string(steps.size()));
  for (const std::string& name : steps) CHECK_MSG(name == "tank/step.wav", name);
}

#if SE_BUILT_Q1  // Quake's monsters
// Quake's zombie: a hit gives its health back, a big one knocks it down for five seconds, and only
// a blow of its whole health at once ends it, in pieces.
TEST(a_classic_zombie_gets_up_again_under_q2_rules) {
  auto h = open_hall({monster("monster_zombie", "-300 0 24", "180")});
  h->p().health = 100000;
  run(*h, 2);
  h->m().enemy = 0;  // aware of him: these rules double a blow on one that isn't
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 20));
  CHECK(h->e().health == 60 && h->m().down_step == 0);
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 40));
  CHECK(h->m().down_step > 0 && h->e().box);
  run(*h, 12 * kSecond / 10);
  CHECK_MSG(h->m().pose.frame == 172 && !h->e().box, std::to_string(h->m().pose.frame));
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 200));  // lying: nothing finds it
  CHECK(!h->m().dead);
  run(*h, 7 * kSecond);
  CHECK(h->m().down_step == 0 && h->e().box && h->e().health == 60);
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 60));
  CHECK(h->m().dead && h->e().gone);
}

// One standing for a monster of 100: once that much has been given back, the next hit ends it.
TEST(a_classic_zombie_in_anothers_place_stays_down_once_that_ones_health_is_spent) {
  Pairs ghoul = monster("monster_zombie", "-300 0 24", "180");
  ghoul.emplace_back("match_health", "100");
  auto h = open_hall({ghoul});
  h->p().health = 100000;
  run(*h, 2);
  h->m().enemy = 0;
  CHECK(h->e().health == 60 && h->m().mends_left == 100);
  for (int i = 0; i < 4; i++) {
    CHECK(sv::map_damage(h->s(), h->m().entity, 0, 20));
    CHECK(h->e().health == 60 && !h->m().dead);
  }
  CHECK(sv::map_damage(h->s(), h->m().entity, 0, 20));
  CHECK(h->m().dead);
}

// Quake's rifleman killed under Quake II's rules ends as at home: a hard blow leaves his own head
// and three of Quake's pieces, none of Quake II's; a soft one a body that stops no shot once down.
TEST(a_classic_rifleman_ends_as_in_his_own_game_under_q2_rules) {
  for (const bool hard : {true, false}) {
    auto h = open_hall({monster("monster_army", "-300 0 24", "180")});
    run(*h, 2);
    CHECK(sv::map_damage(h->s(), h->m().entity, 0, hard ? 90 : 31));
    CHECK(h->m().dead && h->e().gone == hard);
    int pieces = 0, heads = 0, others = 0;
    for (const sv::Q2Gib& g : h->s().gibs) {
      if (!g.live) continue;
      const std::string& model = h->s().models[size_t(g.model)];
      (model.starts_with("progs/gib") ? pieces : model == "progs/h_guard.mdl" ? heads : others)++;
    }
    CHECK_MSG(pieces == (hard ? 3 : 0) && heads == (hard ? 1 : 0) && others == 0,
              std::to_string(pieces) + " " + std::to_string(heads) + " " + std::to_string(others));
    if (hard) continue;
    CHECK(h->e().box);  // as he starts to fall
    run(*h, 2 * kSecond);
    CHECK(!h->e().box && !h->e().gone);
  }
}
#endif

// A quad shotgun up close throws a soldier apart: each pellet that lands after the one that killed
// him goes into the body, well past where it bursts. Without the quad he falls whole.
TEST(a_quad_shotgun_throws_a_soldier_apart_and_a_plain_one_leaves_his_body) {
  for (const bool quad : {true, false}) {
    auto h = open_hall({monster("monster_soldier", "-500 0 24", "0")});
    h->p().body.counts[sv::sq_item("weapon_shotgun")] = 1;
    h->p().body.ammo[int(sv::SqAmmo::shells)] = 10;
    CHECK(h->r.client_command(0, "use Shotgun") == sv::CommandResult::mod);
    run(*h, 2 * kSecond);
    h->p().health = 1000;
    if (quad) h->p().quad_until = h->s().level_time + 20;
    for (int n = 0; n < 20 && !h->m().dead; n++) run(*h, 1, sh::kButtonAttack);
    run(*h, 5);  // no second blast
    CHECK_MSG(h->m().dead, std::to_string(h->e().health));
    CHECK_MSG(h->e().gone == quad, std::to_string(h->e().health));
  }
}
