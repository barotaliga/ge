// What a multiplayer medic's syringe and an engineer's pliers do in Return to Castle Wolfenstein
// (rtcw_match_tools.hpp), and the ground round an objective (rtcw_match_grounds.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's syringe, pliers and objective grounds
// ge:keywords test rtcw match medic-syringe revive engineer pliers dynamite objective-ground
// ge:skill shooter testing
#include "shooters_edge/rtcw/server/rtcw_match_tools.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_harm.hpp"

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// The Axis' ground, 200 units ahead: whoever blows it up has 10.
constexpr std::string_view kMap = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_bluespawn"
"spawnflags" "3"
"origin" "-500 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "trigger_objective_info"
"model" "*1"
"spawnflags" "1"
"track" "the Radar"
"score" "10"
"target" "radar"
}
)";

// Two players on a wide floor, with a roof over its far end.
struct Field {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  std::vector<sv::RtcwClientText> heard;
  int32_t now = 1000;

  Field(std::string_view first, std::string_view second) {
    br::BrushWorld world;
    world.models.resize(2);
    const auto box = [&](size_t model, sh::Vec3f lo, sh::Vec3f hi) {
      const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
      world.models[model].push_back(br::box_brush(a, b));
    };
    box(0, {-3000, -3000, -64}, {3000, 3000, 0});
    box(0, {1500, -3000, 500}, {3000, 3000, 520});
    box(1, {150, -100, 0}, {250, 100, 100});
    std::string fault;
    std::vector<uint8_t> file;
    CHECK_MSG(br::write_brush_world(world, &file, &fault, br::Family::v46), fault);
    CHECK_MSG(br::read_bsp(file, &map, &fault), fault);
    tracer = std::make_unique<br::BrushTracer>(map);
    rules->set.release = gc::RtcwRelease::kMulti;
    rules->set.game_type = gc::kRtcwGameObjective;
    rules->set.max_clients = 2;
    CHECK(sv::rtcw_rules_start(*rules, kMap, sv::rtcw_brush_collide(*tracer), now, 3));
    join(0, "Otto", first);
    join(1, "Karl", second);
  }

  void join(int slot, const std::string& name, std::string_view side) {
    CHECK(sv::rtcw_rules_connect(*rules, slot, "\\name\\" + name, true).empty());
    sv::rtcw_rules_begin(*rules, slot);
    sv::rtcw_rules_typed(*rules, slot, {"team", side, "0", "0", "0", "0", "0"});
    player(slot).powerups[gc::kRtcwPowerInvulnerable] = 0;
  }
  gc::RtcwPlayerState& player(int slot) { return rules->game.clients[size_t(slot)]; }
  int32_t score(int slot) { return player(slot).persistant[sv::kRtcwKeptScore]; }
  void stand(int slot, float x, float y, float z = 24) {
    float(&o)[3] = player(slot).origin;
    o[0] = x;
    o[1] = y;
    o[2] = z;
    sv::rtcw_show_player(*rules, slot, true);
  }
  void fire(int slot, int32_t weapon, float pitch, float yaw = 0) {
    player(slot).weapon = weapon;
    player(slot).view_angles[0] = pitch;
    player(slot).view_angles[1] = yaw;
    sv::rtcw_match_fire(*rules, slot);
    keep();
  }
  void keep() { heard.insert(heard.end(), rules->out.begin(), rules->out.end()); }
  void frames(int32_t ms) {
    for (const int32_t until = now + ms; now < until;) {
      rules->out.clear();
      sv::rtcw_rules_frame(*rules, now += 50);
      keep();
    }
  }
  bool told(int client, std::string_view words) const {
    for (const sv::RtcwClientText& t : heard)
      if (t.client == client && t.text.find(words) != std::string::npos) return true;
    return false;
  }
};

}  // namespace

TEST(a_syringe_brings_a_teammate_back_where_they_lie) {
  Field f("r", "r");
  f.stand(1, 40, 0);
  f.player(1).ammo[gc::kRtcwMpWeaponMp40] = 77;
  const int32_t full = f.player(1).stats[gc::kRtcwStatMaxHealth];
  sv::rtcw_harm(*f.rules, {.target = 1, .damage = full + 20, .cause = gc::kRtcwMpDeathFalling});
  CHECK(f.player(1).move_type == gc::kRtcwMoveDead);
  f.fire(0, gc::kRtcwMpWeaponMedicSyringe, 60);
  CHECK(f.player(1).move_type == gc::kRtcwMoveNormal);
  CHECK(f.player(1).stats[gc::kRtcwStatHealth] == full / 2);
  CHECK(f.player(1).ammo[gc::kRtcwMpWeaponMp40] == 77);
  CHECK(f.player(1).origin[0] == 40);
  CHECK(f.score(0) == 2);
  CHECK(f.told(1, "revived by [lof]Otto"));
}

TEST(a_syringe_that_finds_nobody_is_not_used_up) {
  Field f("r", "r");
  const int32_t clip = gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMedicSyringe).clip_of;
  f.player(0).ammo_clip[clip] = 4;
  f.stand(1, 40, 0);
  f.fire(0, gc::kRtcwMpWeaponMedicSyringe, 0);  // one who is well
  CHECK(f.player(0).ammo_clip[clip] == 5);
  CHECK(f.score(0) == 0);
}

TEST(an_objectives_ground_is_named_and_marked) {
  const Field f("r", "b");
  CHECK(f.rules->match.grounds.size() == 1);
  const sv::RtcwGround& g = f.rules->match.grounds[0];
  CHECK(f.rules->texts[848] == "the Radar");
  CHECK(f.rules->game.ents[size_t(g.entity)].s.type == 13);
  const sv::RtcwEnt& mark = f.rules->game.ents[size_t(g.mark)];
  CHECK(mark.s.type == 14);
  CHECK(mark.s.team == sv::kRtcwTeamAxis);
  CHECK(mark.s.pos.base[0] == 200);
}

// Dynamite of the Allies laid in the Axis' ground, at the engineer's feet.
static int32_t lay(Field& f) {
  f.stand(1, 200, 0);
  f.fire(1, gc::kRtcwMpWeaponDynamite, 89);
  f.frames(1000);
  f.stand(1, 200, 0);
  CHECK(!f.rules->missiles.empty());
  return f.rules->missiles.back().entity;
}

// `slot` works away with the pliers over the dynamite `entity` until `done` or 200 strokes.
template <typename Done>
static int work_at(Field& f, int slot, int32_t entity, const Done& done) {
  const sh::Vec3f at = f.rules->game.ents[size_t(entity)].r.origin;
  f.stand(slot, at.x - 30, at.y);
  int strokes = 0;
  for (; strokes < 200 && !done(); ++strokes) f.fire(slot, gc::kRtcwMpWeaponPliers, 60);
  return strokes;
}

TEST(pliers_arm_dynamite_and_it_takes_the_objective) {
  Field f("r", "b");
  const int32_t entity = lay(f);
  const auto armed = [&] { return !sv::rtcw_missile_at(*f.rules, entity)->unarmed; };
  // The other side cannot arm it.
  CHECK(work_at(f, 0, entity, armed) == 200);
  f.stand(0, -1500, 0);
  CHECK(work_at(f, 1, entity, armed) == 35);
  CHECK(f.told(1, "armed with a 30 second timer"));
  CHECK(f.told(-1, "Dynamite planted near the Radar!"));
  CHECK(f.score(1) == 5);
  f.stand(1, -1500, 200);
  f.frames(29900);
  CHECK(!f.rules->match.grounds[0].gone);
  f.frames(200);
  CHECK(f.rules->match.grounds[0].gone);
  CHECK(f.score(1) == 15);
}

TEST(pliers_defuse_the_enemys_dynamite) {
  Field f("r", "b");
  const int32_t entity = lay(f);
  const auto armed = [&] { return !sv::rtcw_missile_at(*f.rules, entity)->unarmed; };
  const auto gone = [&] { return sv::rtcw_missile_at(*f.rules, entity) == nullptr; };
  work_at(f, 1, entity, armed);
  f.stand(1, -1500, 200);
  CHECK(work_at(f, 0, entity, gone) == 200);  // not for the first second
  f.frames(1100);
  const int32_t clip = gc::rtcw_mp_weapon(gc::kRtcwMpWeaponDynamite).clip_of;
  f.player(0).ammo_clip[clip] = 0;
  CHECK(work_at(f, 0, entity, gone) == 81);
  CHECK(f.player(0).ammo_clip[clip] == 1);
  CHECK(f.score(0) == 5);
  CHECK(f.told(-1, "Axis engineer disarmed the Dynamite!"));
  f.frames(30000);
  CHECK(!f.rules->match.grounds[0].gone);
}
