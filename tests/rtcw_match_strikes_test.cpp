// A multiplayer lieutenant's airstrike and artillery in Return to Castle Wolfenstein
// (rtcw_match_strikes.hpp): when they may be called, how they are answered, what falls and when.
//
// ge:summary Test: Return to Castle Wolfenstein's airstrike and artillery called and falling
// ge:keywords test rtcw match lieutenant airstrike smoke-grenade artillery binoculars
// ge:skill shooter testing
#include "shooters_edge/rtcw/server/rtcw_match_strikes.hpp"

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
#include "shooters_edge/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_arms.hpp"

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

static void make_lieutenant(Field& f, int slot) {
  f.rules->match.players[size_t(slot)].play_as = gc::kRtcwMpLieutenant;
  f.player(slot).stats[gc::kRtcwStatKeys] |= 1 << gc::kRtcwMpKeyBinocs;
  f.player(slot).class_weapon_time = -999999;
}

static void raise_binoculars(Field& f, int slot, bool up) {
  constexpr int32_t kLooksThrough = 0x400000;
  if (up)
    f.player(slot).entity_flags |= kLooksThrough;
  else
    f.player(slot).entity_flags &= ~kLooksThrough;
}

TEST(smoke_calls_ten_bombs_in_a_row) {
  Field f("r", "b");
  make_lieutenant(f, 0);
  f.fire(0, gc::kRtcwMpWeaponSmokeGrenade, 0);
  CHECK(f.rules->missiles.size() == 1);
  CHECK(f.player(0).class_weapon_time == f.now);
  f.fire(0, gc::kRtcwMpWeaponSmokeGrenade, 0);
  CHECK(f.rules->missiles.size() == 1);  // the bar is empty
  f.frames(3950);
  CHECK(f.rules->match.shells.empty());
  f.frames(100);
  CHECK(f.rules->match.shells.size() == 10);
  const auto smoke = f.rules->game.ents[size_t(f.rules->missiles[0].entity)].r.origin;
  for (const sv::RtcwShell& s : f.rules->match.shells) {
    CHECK(std::fabs(s.at.z) < 1);
    CHECK(sh::length(s.at - smoke) < 850);
  }
  f.frames(900);
  CHECK(f.rules->match.shells.size() == 10);
  f.frames(1300);
  CHECK(f.rules->match.shells.empty());
}

TEST(no_strike_comes_under_a_roof) {
  Field f("r", "b");
  make_lieutenant(f, 0);
  f.stand(0, 2300, 0);
  f.fire(0, gc::kRtcwMpWeaponSmokeGrenade, 60);
  f.frames(4100);
  CHECK(f.rules->match.shells.empty());
  CHECK(f.told(0, "Pilot: ^3Aborting, can't see target."));
  f.player(0).class_weapon_time = -999999;
  raise_binoculars(f, 0, true);
  f.fire(0, gc::kRtcwMpWeaponLuger, 45);
  CHECK(f.told(0, "Fire Mission: ^3Aborting"));
  CHECK(f.rules->match.shells.empty());
}

TEST(artillery_is_called_through_the_binoculars_by_a_lieutenant) {
  Field f("r", "b");
  raise_binoculars(f, 0, true);
  f.fire(0, gc::kRtcwMpWeaponLuger, 5);
  CHECK(f.rules->match.shells.empty());
  make_lieutenant(f, 0);
  f.fire(0, gc::kRtcwMpWeaponLuger, 5);
  CHECK(f.told(0, "Fire Mission: ^3Firing for effect!"));
  CHECK(f.rules->match.shells.size() == 5);
  f.frames(4950);
  CHECK(f.rules->missiles.empty());
  f.frames(100);
  CHECK(f.rules->missiles.size() == 7);  // the spotter's trails
  CHECK(f.rules->match.shells.size() == 4);
  f.frames(1500);
  CHECK(f.rules->missiles.empty());
  f.frames(11500);
  CHECK(f.rules->match.shells.empty());
}

TEST(a_bomb_kills_who_stands_there_for_its_caller) {
  Field f("r", "b");
  f.stand(1, 600, 0);
  f.rules->match.shells.push_back({.at = {600, 0, 2}, .lands_ms = f.now + 50, .shooter = 0});
  f.frames(100);
  CHECK(f.player(1).move_type == gc::kRtcwMoveDead);
  CHECK(f.score(0) > 0);
  CHECK(f.told(1, "shake"));
}
