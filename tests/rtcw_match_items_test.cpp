// What players of Return to Castle Wolfenstein's multiplayer hand round and fight over
// (rtcw_match_items.hpp): packs, guns let go of, the objective.
//
// ge:summary Test: Return to Castle Wolfenstein's packs, dropped guns and the stolen objective
// ge:keywords test rtcw match medic-pack ammo-pack drop-weapon objective stolen returned
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_items.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

// A field with the Axis's papers on it. Slot 0 is a medic and 1 an engineer of the Allies, 2 a
// soldier of the Axis, each taking what it walks over.
struct Field {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  int32_t now = 1000;
  int32_t papers = -1;

  Field() {
    br::BrushWorld world;
    world.models.resize(1);
    const float low[3] = {-2000, -2000, -32}, high[3] = {2000, 2000, 0};
    world.models[0].push_back(br::box_brush(low, high));
    std::vector<uint8_t> file;
    std::string fault;
    CHECK_MSG(br::write_brush_world(world, &file, &fault, br::Family::v46), fault);
    CHECK_MSG(br::read_bsp(file, &map, &fault), fault);
    tracer = std::make_unique<br::BrushTracer>(map);
    sv::RtcwGameRules& r = *rules;
    r.set.release = gc::RtcwRelease::kMulti;
    r.set.game_type = gc::kRtcwGameObjective;
    r.set.max_clients = 3;
    const std::string text =
        "{\n\"classname\" \"worldspawn\"\n}\n"
        "{\n\"classname\" \"team_CTF_redspawn\"\n\"spawnflags\" \"3\"\n\"origin\" \"-900 0 "
        "24\"\n}\n"
        "{\n\"classname\" \"team_CTF_bluespawn\"\n\"spawnflags\" \"3\"\n\"origin\" \"900 0 "
        "24\"\n}\n"
        "{\n\"classname\" \"team_CTF_redflag\"\n\"message\" \"the papers\"\n"
        "\"origin\" \"0 500 30\"\n}\n";
    CHECK_MSG(sv::rtcw_rules_start(r, text, sv::rtcw_brush_collide(*tracer), now, 3), r.fault);
    for (int slot = 0; slot < 3; ++slot) {
      CHECK(sv::rtcw_rules_connect(r, slot, "\\name\\p\\cg_autoactivate\\1", true).empty());
      sv::rtcw_rules_begin(r, slot);
      sv::rtcw_rules_typed(r, slot,
                           {"team", slot == 2 ? "r" : "b",
                            slot == 0   ? "1"
                            : slot == 1 ? "2"
                                        : "0",
                            "0", "0", "0", "0"});
      ps(slot).powerups[gc::kRtcwPowerInvulnerable] = 0;
    }
    for (const sv::RtcwItemOut& i : r.items.all) papers = i.entity;
    frames(300);
    r.out.clear();
  }

  gc::RtcwPlayerState& ps(int slot) { return rules->game.clients[size_t(slot)]; }
  int32_t score(int slot) { return ps(slot).persistant[0]; }
  void frames(int32_t ms) {
    for (const int32_t until = now + ms; now < until;) {
      sv::rtcw_rules_frame(*rules, now += 50);
      for (const sv::RtcwMatchCall& c : rules->match.calls) calls.emplace_back(c.word);
    }
  }
  std::vector<std::string> calls;
  void put(int slot, float x, float y, float yaw = 0) {
    gc::RtcwPlayerState& p = ps(slot);
    p.origin[0] = x;
    p.origin[1] = y;
    p.origin[2] = 24;
    p.view_angles[0] = 0;
    p.view_angles[1] = yaw;
    sv::rtcw_show_player(*rules, slot, true);
  }
  // It stands there and moves for a moment: what it reaches is its.
  void touch(int slot, float x, float y) {
    put(slot, x, y);
    sv::rtcw_items_reached(*rules, slot);
    for (const sv::RtcwMatchCall& c : rules->match.calls) calls.emplace_back(c.word);
  }
  const sv::RtcwItemOut* let_go() const {
    const auto& all = rules->items.all;
    const auto at = std::ranges::find_if(all, [](const sv::RtcwItemOut& i) { return i.dropped; });
    return at == all.end() ? nullptr : &*at;
  }
  ge::shooter::Vec3f where(int32_t entity) const {
    return rules->game.ents[size_t(entity)].r.origin;
  }
  bool said(std::string_view words) const {
    return std::ranges::any_of(rules->out, [&](const sv::RtcwClientText& t) {
      return t.text.find(words) != std::string::npos;
    });
  }
  bool called(std::string_view word) const { return std::ranges::find(calls, word) != calls.end(); }
  void fell(int slot, int by) {
    sv::rtcw_match_harm(*rules, {.target = slot,
                                 .attacker = by,
                                 .way = {1, 0, 0},
                                 .at = where(slot),
                                 .damage = 120,
                                 .cause = gc::kRtcwDeathGrenade});
  }
};

}  // namespace

TEST(a_medic_throws_packs_for_a_quarter_of_the_bar_and_scores_for_the_first_and_each_fifth) {
  Field f;
  sv::RtcwGameRules& r = *f.rules;
  gc::RtcwPlayerState& medic = f.ps(0);
  for (int n = 0; n < 5; ++n) {
    f.put(0, 0, 0);
    medic.weapon = gc::kRtcwMpWeaponMedkit;
    medic.class_weapon_time = f.now - 12000;  // a little over a quarter of 45 seconds
    CHECK(sv::rtcw_match_throw_pack(r, 0));
    CHECK(f.let_go() != nullptr);
    const int32_t before = medic.class_weapon_time;
    CHECK(sv::rtcw_match_throw_pack(r, 0));  // not enough left for another
    CHECK(medic.class_weapon_time == before);
    f.frames(1500);
    f.ps(1).stats[gc::kRtcwStatHealth] = 40;
    const auto lies = f.where(f.let_go()->entity);
    CHECK(lies.x > 60 && lies.z < 8);
    f.touch(1, lies.x, lies.y);
    CHECK(f.ps(1).stats[gc::kRtcwStatHealth] == 60);
    f.frames(100);
    CHECK(f.let_go() == nullptr);
    CHECK(f.score(0) == (n == 4 ? 2 : 1));
  }
}

TEST(a_pack_nobody_takes_sinks_and_is_gone) {
  Field f;
  f.put(0, 0, 0);
  f.ps(0).weapon = gc::kRtcwMpWeaponMedkit;
  f.ps(0).class_weapon_time = f.now - 45000;
  sv::rtcw_match_throw_pack(*f.rules, 0);
  f.frames(29900);
  CHECK(f.let_go() != nullptr);
  const int32_t entity = f.let_go()->entity;
  const float lay = f.rules->game.ents[size_t(entity)].s.pos.base[2];
  f.frames(600);
  CHECK(f.let_go() != nullptr);
  CHECK(f.rules->game.ents[size_t(entity)].s.pos.base[2] < lay - 3);
  CHECK(f.rules->game.ents[size_t(entity)].r.contents == 0);
  f.frames(1000);
  CHECK(f.let_go() == nullptr);
}

TEST(a_soldier_throws_away_its_gun_with_the_rounds_in_it_once_a_press) {
  Field f;
  f.put(2, 0, 0);
  gc::RtcwPlayerState& ps = f.ps(2);
  const int32_t gun = gc::rtcw_mp_gun_held(ps), clip = gc::rtcw_mp_weapon(gun).clip_of;
  CHECK(gun != 0);
  ps.weapon = gun;
  ps.ammo_clip[clip] = 9;
  sv::rtcw_match_drop_button(*f.rules, 2, true);
  CHECK(gc::rtcw_mp_gun_held(ps) == 0 && ps.weapon == 0 && ps.ammo_clip[clip] == 0);
  CHECK(f.let_go() != nullptr && f.let_go()->count == 9);
  sv::rtcw_match_drop_button(*f.rules, 2, true);
  CHECK(f.rules->items.all.size() == 2);  // the papers and the one gun
  f.frames(1500);
  const auto lies = f.where(f.let_go()->entity);
  f.touch(2, lies.x, lies.y);
  CHECK(gc::rtcw_mp_gun_held(ps) == gun);
  CHECK(ps.ammo_clip[clip] == 9);
}

TEST(the_fallen_leave_their_gun_once_they_wait) {
  Field f;
  f.put(2, 0, 0);
  gc::RtcwPlayerState& ps = f.ps(2);
  const int32_t gun = gc::rtcw_mp_gun_held(ps);
  ps.weapon = gun;
  f.fell(2, 1);
  CHECK(f.let_go() == nullptr);
  sv::rtcw_match_to_limbo(*f.rules, 2, true);
  CHECK(f.let_go() != nullptr);
  CHECK(f.let_go()->item == gc::rtcw_mp_find_weapon_item(gun));
}

TEST(the_objective_is_stolen_falls_with_its_carrier_and_is_brought_home) {
  Field f;
  sv::RtcwGameRules& r = *f.rules;
  CHECK(f.papers >= 0);
  CHECK(sv::rtcw_item_at(r, f.papers)->there);
  f.touch(2, 0, 500);  // its own side leaves it be
  CHECK(sv::rtcw_item_at(r, f.papers)->there);
  f.touch(1, 0, 500);
  CHECK(!sv::rtcw_item_at(r, f.papers)->there);
  CHECK(f.ps(1).powerups[gc::kRtcwMpPowerRedflag] != 0);
  CHECK(f.score(1) == 10);
  CHECK(f.said("Allies have stolen the papers!"));
  CHECK(f.called("axis_object_stolen"));
  f.frames(500);
  CHECK(f.ps(1).powerups[gc::kRtcwMpPowerRedflag] != 0);

  f.put(1, -200, 0);
  f.put(2, 600, 0);
  f.fell(1, 2);
  CHECK(f.ps(1).powerups[gc::kRtcwMpPowerRedflag] == 0);
  CHECK(f.let_go() != nullptr);
  f.frames(800);
  const auto lies = f.where(f.let_go()->entity);
  const int32_t before = f.score(2);
  f.touch(2, lies.x, lies.y);
  CHECK(f.score(2) == before + 10);
  CHECK(f.said("Axis have returned the papers!"));
  CHECK(f.called("axis_object_returned"));
  CHECK(sv::rtcw_item_at(r, f.papers)->there);
  f.frames(100);
  CHECK(f.let_go() == nullptr);
}

TEST(an_objective_left_lying_goes_home_after_half_a_minute) {
  Field f;
  f.touch(1, 0, 500);
  f.put(1, -200, 0);
  f.fell(1, 2);
  f.rules->out.clear();
  f.frames(29000);
  CHECK(!sv::rtcw_item_at(*f.rules, f.papers)->there);
  f.frames(1500);
  CHECK(sv::rtcw_item_at(*f.rules, f.papers)->there);
  CHECK(f.said("Axis have returned the objective!"));
  CHECK(f.called("axis_object_returned"));
}
