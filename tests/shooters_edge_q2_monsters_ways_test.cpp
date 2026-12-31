// Tests: Quake II's monsters' ways: a prisoner's flags; the dark and a muzzle flash; pains by the
// blow's size and skill; deaths by the killing blow; flies on corpses; fidgets and stances; the
// Makron's torso; a tank's stamp; a map's ammo count; the chaingun's spin; a flyer knocked back;
// monsters placed in the roof, stuck in a block, or a fish in a pool.
//
// ge:summary Tests: Quake II's monsters' ways: pains, deaths, idles, flies, placement
// ge:keywords test q2 monsters pain death idle flies stance makron chaingun knockback placement
// ge:keywords fish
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

bool has(const std::vector<std::string>& v, const char* name) {
  for (const std::string& s : v)
    if (s == name) return true;
  return false;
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

// The sounds the server sent over `ticks` host ticks, by name.
std::vector<std::string> sounds_sent(Hall& h, int ticks) {
  std::vector<std::string> names;
  for (int i = 0; i < ticks; i++) {
    h.s().out.events.clear();
    run(h, 1);
    for (const sv::NetEvent& ev : h.s().out.events)
      if (ev.kind == sv::EventKind::sound) names.push_back(ev.text);
  }
  return names;
}

// The hall with every face's light one luxel of `level` (0..255).
std::unique_ptr<Hall> open_lit_hall(const std::vector<Pairs>& monsters, uint8_t level) {
  auto map = std::make_shared<br::Map>(*hall(monsters));
  map->lightmaps.push_back({1, 1, 0});
  map->light_rgb = {level, level, level};
  // The floor drawn: two triangles over the hall's top face, lit by the one luxel.
  const uint32_t at = static_cast<uint32_t>(map->vertices.size());
  for (float x : {-1024.0f, 1024.0f})
    for (float y : {-256.0f, 256.0f}) {
      br::Vertex v;
      v.pos[0] = x;
      v.pos[1] = y;
      map->vertices.push_back(v);
    }
  for (uint32_t i : {0u, 2u, 1u, 1u, 2u, 3u}) map->indices.push_back(at + i);
  if (map->textures.empty()) map->textures.emplace_back();
  br::Surface floor;
  floor.first = static_cast<uint32_t>(map->indices.size()) - 6;
  floor.count = 6;
  floor.lightmap = 0;
  map->models[0].first_surface = static_cast<uint32_t>(map->surfaces.size());
  map->models[0].surface_count = 1;
  map->surfaces.push_back(floor);
  auto h = std::make_unique<Hall>();
  h->r = sv::q2_runner(sv::make_q2_server({}));
  h->r.console("deathmatch 0");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = map;
  std::string error;
  CHECK_MSG(h->r.start(spec, error), error);
  h->r.connect(0, "Ana", false, false);
  return h;
}

// The hall with a block over its middle, from `low` to 130 above the floor.
std::unique_ptr<Hall> open_low_roof(const std::vector<Pairs>& monsters, float low) {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -256, -16}, hi[3] = {1024, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  const float blo[3] = {-64, -64, low}, bhi[3] = {64, 64, 130};
  w.models[0].push_back(br::box_brush(blo, bhi, sh::kSqSolid, "world/block"));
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
  spec.name = "low_roof";
  spec.brushes = map;
  CHECK_MSG(h->r.start(spec, error), error);
  h->r.connect(0, "Ana", false, false);
  return h;
}

}  // namespace

TEST(a_prisoner_hangs_on_his_cross_lies_down_or_stands_by_his_flags_and_cries_on_cue) {
  const auto insane = [](const char* origin, const char* flags) {
    return Pairs{{"classname", "misc_insane"}, {"origin", origin}, {"spawnflags", flags}};
  };
  auto h = open_hall({insane("0 0 24", "8"), insane("0 150 24", "20"), insane("0 -150 24", "32")});
  bool cross = true, down = true, upright = true;
  std::vector<std::string> heard;
  for (int t = 0; t < 10 * kSecond / 8; t++) {
    for (const std::string& n : sounds_sent(*h, 8)) heard.push_back(n);
    const int c = h->m(0).pose.frame, d = h->m(1).pose.frame, u = h->m(2).pose.frame;
    cross = cross && c >= 252 && c <= 281;
    down = down && d >= 99 && d <= 159;
    upright = upright && u >= 59 && u <= 93;
  }
  CHECK(cross);
  CHECK(down);
  CHECK(upright);
  CHECK(has(heard, "insane/insane7.wav"));   // the moan on the cross
  CHECK(has(heard, "insane/insane11.wav"));  // the fist lying down
  // Dead, the hung one hangs on where he was; the one lying down dies low.
  const int hung = h->m(0).pose.frame;
  for (int i = 0; i < 2; i++) CHECK(sv::map_damage(h->s(), h->m(i).entity, -1, h->e(i).health));
  run(*h, kSecond);
  CHECK(h->m(0).pose.frame == hung || h->m(0).pose.frame == hung + 1);
  CHECK(h->m(1).pose.span.first == 245);
}

TEST(a_player_in_the_dark_is_not_spotted_until_his_muzzle_flashes) {
  auto dark = open_lit_hall({guard("0 0 24", "180")}, 4);  // 150 × 4/255: 2.4
  run(*dark, 2 * kSecond);
  CHECK(dark->m().enemy == -1);
  run(*dark, 1, 1);  // a shot: his flash, and the noise
  run(*dark, kSecond);
  CHECK(dark->m().enemy == 0);
  auto lit = open_lit_hall({guard("0 0 24", "180")}, 20);  // 150 × 20/255: 11.8
  run(*lit, 2 * kSecond);
  CHECK(lit->m().enemy == 0);
}

TEST(a_gunner_flinches_by_the_blows_size_and_at_skill_3_only_cries) {
  auto h = open_hall({monster("monster_gunner", "300 200 24", "90"),
                      monster("monster_gunner", "300 -200 24", "90")});
  run(*h, 10);
  CHECK(sv::monster_damage(h->s(), h->m(0).entity, -1, 5, {1, 0, 0}));
  CHECK(sv::monster_damage(h->s(), h->m(1).entity, -1, 30, {1, 0, 0}));
  run(*h, 8);
  CHECK_MSG(h->m(0).pose.span.first == 185, std::to_string(h->m(0).pose.span.first));
  CHECK_MSG(h->m(1).pose.span.first == 159, std::to_string(h->m(1).pose.span.first));
  auto hard = open_hall({monster("monster_gunner", "300 200 24", "90")}, "0", "skill 3");
  run(*hard, 10);
  hard->s().out.events.clear();
  CHECK(sv::monster_damage(hard->s(), hard->m().entity, -1, 30, {1, 0, 0}));
  bool cried = false;
  for (const sv::NetEvent& ev : hard->s().out.events)
    cried = cried || ev.text.rfind("gunner/gunpain", 0) == 0;
  run(*hard, 8);
  CHECK(cried);
  CHECK(hard->m().pose.act != gc::SqMonsterPose::Act::pain);
}

TEST(a_tank_shrugs_off_a_small_blow_and_a_soldier_knocked_up_plays_its_air_pain) {
  auto h = open_hall({monster("monster_tank", "300 200 40", "90"), guard("300 -200 24", "90")});
  run(*h, 10);
  h->s().out.events.clear();
  CHECK(sv::monster_damage(h->s(), h->m(0).entity, -1, 8, {1, 0, 0}));
  for (const sv::NetEvent& ev : h->s().out.events) CHECK(ev.text != "tank/tnkpain2.wav");
  h->m(1).velocity.z = 200;
  CHECK(sv::monster_damage(h->s(), h->m(1).entity, -1, 2, {}));
  run(*h, 8);
  CHECK_MSG(h->m(1).pose.span.first == 80, std::to_string(h->m(1).pose.span.first));
}

TEST(a_berserker_falls_by_the_killing_blow_and_a_chick_cries_by_its_death) {
  auto h = open_hall({monster("monster_berserk", "300 200 24", "90"),
                      monster("monster_berserk", "300 -200 24", "90"),
                      monster("monster_chick", "300 0 24", "90")});
  run(*h, 10);
  CHECK(sv::monster_damage(h->s(), h->m(0).entity, -1, h->e(0).health + 60, {}));
  h->e(1).health = 10;
  CHECK(sv::monster_damage(h->s(), h->m(1).entity, -1, 10, {}));
  h->s().out.events.clear();
  CHECK(sv::monster_damage(h->s(), h->m(2).entity, -1, h->e(2).health, {}));
  std::string cry;
  for (const sv::NetEvent& ev : h->s().out.events)
    if (ev.text.rfind("chick/chkdeth", 0) == 0) cry = ev.text;
  run(*h, 8);
  CHECK(h->m(0).pose.span.first == 223);
  CHECK(h->m(1).pose.span.first == 236);
  const int run_first = h->m(2).pose.span.first;
  CHECK_MSG((run_first == 48 && cry == "chick/chkdeth1.wav") ||
                (run_first == 60 && cry == "chick/chkdeth2.wav"),
            cry + " " + std::to_string(run_first));
}

TEST(flies_come_to_some_infantry_corpses_and_buzz) {
  std::vector<Pairs> foot;
  foot.reserve(4);
  for (int i = 0; i < 4; i++)
    foot.push_back(monster("monster_infantry",
                           ("300 " + std::to_string(-200 + 130 * i) + " 24").c_str(), "90"));
  auto h = open_hall(foot);
  run(*h, 10);
  for (int i = 0; i < 4; i++) CHECK(sv::map_damage(h->s(), h->m(i).entity, -1, h->e(i).health));
  run(*h, 18 * kSecond);
  int buzzing = 0;
  for (int i = 0; i < 4; i++) {
    const sv::WorldEntity& r = h->r->world.entities[size_t(sv::map_row(h->m(i).entity))];
    if ((r.effects & sv::kSqFliesEffect) != 0) {
      buzzing++;
      CHECK(h->s().sounds[size_t(r.loop)] == "infantry/inflies1.wav");
    }
  }
  CHECK_MSG(buzzing >= 1, "none of four corpses drew flies");
}

TEST(a_gunner_standing_fidgets_now_and_then) {
  std::vector<Pairs> guns;
  guns.reserve(3);
  for (int i = 0; i < 3; i++)
    guns.push_back(
        monster("monster_gunner", ("400 " + std::to_string(-200 + 200 * i) + " 24").c_str(), "90"));
  auto h = open_hall(guns);
  bool fidgeted = false;
  for (int t = 0; t < 60 * kSecond / 8 && !fidgeted; t++) {
    run(*h, 8);
    for (int i = 0; i < 3; i++)
      fidgeted = fidgeted || (h->m(i).pose.frame >= 30 && h->m(i).pose.frame <= 69);
  }
  CHECK(fidgeted);
}

TEST(a_technician_stands_either_of_its_two_ways) {
  std::vector<Pairs> techs;
  techs.reserve(8);
  for (int i = 0; i < 8; i++)
    techs.push_back(monster(
        "monster_floater",
        (std::to_string(300 + 100 * (i / 4)) + " " + std::to_string(-210 + 140 * (i % 4)) + " 64")
            .c_str(),
        "90"));
  auto h = open_hall(techs);
  int first = 0, second = 0;
  for (int i = 0; i < 8; i++) {
    const int f = h->m(i).pose.frame;
    first += f >= 144 && f <= 195 ? 1 : 0;
    second += f >= 196 && f <= 247 ? 1 : 0;
  }
  CHECK_MSG(first > 0 && second > 0 && first + second == 8,
            std::to_string(first) + " " + std::to_string(second));
}

TEST(the_makron_falling_whole_leaves_his_torso_writhing) {
  auto h = open_hall({monster("monster_makron", "300 0 24", "180")});
  run(*h, 10);
  int torso = -1;
  for (size_t i = 0; i < h->s().entities.size(); i++)
    if (h->s().entities[i].classname == "makron_torso") torso = static_cast<int>(i);
  CHECK(torso >= 0 && h->s().entities[size_t(torso)].hidden);
  CHECK(sv::map_damage(h->s(), h->m().entity, -1, h->e().health));
  run(*h, kSecond);
  const sv::Q2Entity& t = h->s().entities[size_t(torso)];
  CHECK(!t.hidden);
  CHECK_MSG(t.origin.y == h->e().origin.y - 84, std::to_string(t.origin.y));
  const sv::WorldEntity& r = h->r->world.entities[size_t(sv::map_row(torso))];
  CHECK(!r.free);
  CHECK_MSG(r.frame >= 346 && r.frame <= 364, std::to_string(r.frame));
  CHECK(h->s().sounds[size_t(r.loop)] == "makron/spine.wav");
}

TEST(a_tank_stamps_on_a_fallen_player_then_forgets_him) {
  auto h = open_hall({monster("monster_tank", "-450 0 40", "180")});
  run(*h, 2 * kSecond);
  CHECK(h->m().enemy == 0);
  h->m().busy_until = 0;
  sv::fight_hurt(h->s(), 0, -1, {}, 110, 0, 0);
  CHECK(!h->p().alive && h->p().health > -80);
  bool stamped = false;
  for (int t = 0; t < 5 * kSecond && !stamped; t++) {
    run(*h, 8);
    stamped = h->m().pose.frame >= 77 && h->m().pose.frame <= 114;
  }
  CHECK(stamped);
  run(*h, 5 * kSecond);
  CHECK(h->m().enemy == -1);
}

TEST(a_maps_count_on_ammo_gives_that_many) {
  auto h = open_hall({{{"classname", "ammo_shells"}, {"origin", "-590 0 24"}, {"count", "3"}}});
  const int before = h->p().body.ammo[int(sv::SqAmmo::shells)];
  run(*h, kSecond);
  CHECK_MSG(h->p().body.ammo[int(sv::SqAmmo::shells)] == before + 3,
            std::to_string(h->p().body.ammo[int(sv::SqAmmo::shells)]));
}

TEST(the_chaingun_spins_up_and_down_and_the_hornet_is_proof_against_lasers) {
  auto h = open_hall({monster("monster_boss2", "600 0 200", "180")});
  CHECK(sv::monster_laser_proof(h->s(), h->m().entity));
  arm(*h, sv::SqWeapon::chaingun, 100);
  std::vector<std::string> heard;
  for (int i = 0; i < 2 * kSecond; i++) {  // held past the spin (let go by frame 14: no wind-down)
    h->s().out.events.clear();
    run(*h, 1, sh::kButtonAttack, 90);
    for (const sv::NetEvent& ev : h->s().out.events)
      if (ev.kind == sv::EventKind::sound) heard.push_back(ev.text);
  }
  for (const std::string& n : sounds_sent(*h, 2 * kSecond)) heard.push_back(n);
  CHECK(has(heard, "weapons/chngnu1a.wav"));
  CHECK(has(heard, "weapons/chngnd1a.wav"));
}

TEST(a_flyer_is_knocked_back_and_wears_the_push_off) {
  Pairs flyer = monster("monster_flyer", "300 0 120", "0");  // facing away, waiting unseen
  flyer.emplace_back("spawnflags", "1");
  auto h = open_hall({flyer});
  run(*h, 10);
  const sh::Vec3f was = h->e().origin;
  CHECK(sv::monster_damage(h->s(), h->m().entity, -1, 40, {1, 0, 0}));  // 400 u/s
  CHECK(h->m().velocity.x > 0);
  run(*h, 2 * kSecond);
  CHECK(h->e().origin.x > was.x + 1);
}

TEST(a_monster_placed_with_its_head_in_the_roof_still_drops_to_the_floor) {
  // Its top in the block and its feet below it: the block it starts in does not hold it, and on
  // the floor it is clear of the block and stands.
  auto h = open_low_roof({guard("0 0 60", "0")}, 70);
  CHECK_MSG(h->e().origin.z < 24.5f && h->e().origin.z > 23.5f, std::to_string(h->e().origin.z));
  CHECK(h->m().on_ground && !h->m().start_solid);
}

TEST(a_monster_left_stuck_in_a_block_has_no_footing) {
  // A block too low for it: it drops to the floor still inside the block, so it is stuck there
  // and stands on nothing (a monster placed in a crate), and stays so.
  auto h = open_low_roof({guard("0 0 60", "0")}, 40);
  CHECK_MSG(h->e().origin.z < 24.5f && h->e().origin.z > 23.5f, std::to_string(h->e().origin.z));
  CHECK(h->m().start_solid && !h->m().on_ground);
  run(*h, kSecond);
  CHECK(!h->m().on_ground);
}

TEST(a_fish_placed_in_the_pool_sinks_toward_its_floor) {
  // Not dropped like a walker: two frames of gravity at the load, then it sinks on through the
  // water, which slows it.
  auto h = open_pool({monster("monster_flipper", "0 0 60", "0")}, sh::kSqWater);
  CHECK_MSG(h->e().origin.z < 60 - 23.5f, std::to_string(h->e().origin.z));
  CHECK(h->m().water_level > 0);
  run(*h, 3 * kSecond);
  CHECK_MSG(h->e().origin.z < 8.0f, std::to_string(h->e().origin.z));
}
