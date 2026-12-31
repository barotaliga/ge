// Chairs and barrels in Return to Castle Wolfenstein's campaign: shoved, taken up, thrown, broken
// and blown up.
//
// ge:summary Tests: Return to Castle Wolfenstein's chairs, barrels, fire columns and the kick
// ge:keywords rtcw props_chair props_flamebarrel props_firecolumn furniture kick shards test
// ge:skill shooter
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
#include "shooters_edge/games/rtcw/server/rtcw_game_barrels.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

// A floor with the player on it looking along +x, and the blocks given, block n (from 1) being
// entity `kRtcwSpFirstEntity + n`; one that asks for "*1" is a box 60 units ahead.
class Hall {
 public:
  explicit Hall(const std::vector<std::string>& things) {
    br::BrushWorld world;
    const float floor[2][3] = {{-400, -400, -32}, {900, 400, 0}};
    const float box[2][3] = {{60, -20, 1}, {70, 20, 100}};
    world.models = {{br::box_brush(floor[0], floor[1])}, {br::box_brush(box[0], box[1])}};
    std::string text =
        R"({ "classname" "worldspawn"} { "classname" "info_player_start" "origin" "0 0 24"})";
    for (const std::string& t : things) text += " { " + t + "}";
    std::string why;
    std::vector<uint8_t> bytes;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r->set.max_clients = 2;
    CHECK_MSG(sv::rtcw_rules_start(*r, text, sv::rtcw_brush_collide(*tracer_), now_, 5), r->fault);
    CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->campaign.gathering = false;  // the level is under way
    r->game.clients[0].origin[2] = 24.125f;
  }

  void pass(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) sv::rtcw_rules_frame(*r, now_ += 50);
  }
  void press() {
    for (const int32_t buttons : {gc::kRtcwButtonActivate, 0}) {
      pass(50);
      gc::RtcwCommand cmd;
      cmd.server_time = now_;
      cmd.buttons = uint8_t(buttons);
      sv::rtcw_rules_move(*r, 0, cmd);
    }
  }
  // On the ground, straight ahead, for `ms`.
  void walk(int32_t ms) {
    for (int32_t t = 0; t < ms; t += 50) {
      gc::RtcwCommand cmd;
      cmd.forward_move = 127;
      cmd.server_time = now_ + 50;
      sv::rtcw_rules_move(*r, 0, cmd);
      pass(50);
    }
  }
  void look(float down) { r->game.clients[0].delta_angles[0] = gc::rtcw_angle_to_short(down); }
  void kick() {
    gc::RtcwCommand cmd;
    cmd.server_time = now_;
    cmd.kick = 1;
    sv::rtcw_rules_move(*r, 0, cmd);
  }
  const sv::RtcwFurniture& chair() { return r->furnishings.all[0]; }
  void use(std::string_view name) { sv::rtcw_use_named(*r, name, -1, 0); }
  sv::RtcwEnt& ent(int n) {
    const int32_t at = sv::kRtcwSpFirstEntity + n;
    return r->game.ents[size_t(at)];
  }
  bool there(int n) { return ent(n).r.linked; }
  const std::string& text(int32_t n) { return r->texts[size_t(n)]; }
  int32_t told(int32_t event) {
    return int32_t(std::count_if(r->told.begin(), r->told.end(), [&](const sv::RtcwTold& t) {
      const sv::RtcwEnt& e = r->game.ents[size_t(t.entity)];
      return t.heard && e.s.type == sv::kRtcwTypeEvents + event;
    }));
  }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

}  // namespace

using State = sv::RtcwFurnitureState;

TEST(a_chair_walked_into_slides_away_and_creaks) {
  Hall h({R"("classname" "props_chair_side" "origin" "40 0 1")"});
  CHECK(h.ent(1).s.model != 0 && h.ent(1).s.type == 4);
  h.pass(100);
  h.walk(400);
  CHECK(h.chair().state == State::kStands);
  CHECK_MSG(h.ent(1).r.origin.x > 60, std::to_string(h.ent(1).r.origin.x));
  CHECK(h.chair().creaks_ms > 0);
  const float where = h.ent(1).r.origin.x;
  h.r->game.clients[0].velocity[0] = 0;
  h.pass(1000);
  CHECK(h.ent(1).s.pos.kind == gc::kRtcwTrStationary);
  CHECK(h.ent(1).r.origin.x >= where);
}

TEST(a_chair_is_carried_thrown_and_stands_where_it_lands) {
  Hall h({R"("classname" "props_chair_side" "origin" "40 0 1")"});
  auto& ps = h.r->game.clients[0];
  ps.weapon = gc::kRtcwWeaponMp40;
  h.pass(100);
  h.look(30);
  h.press();
  CHECK(h.r->furnishings.carried < 0);  // both hands on the gun
  ps.weapon = gc::kRtcwWeaponLuger;
  h.press();
  h.pass(100);
  CHECK(h.r->furnishings.carried == h.ent(1).s.number);
  CHECK((ps.entity_flags & sv::kRtcwFlagCarries) != 0);
  CHECK(h.ent(1).s.type == sv::kRtcwTypeCarried && h.ent(1).s.other_entity == 1);
  CHECK(h.ent(1).s.frame == 23 && h.ent(1).r.origin.x == h.ent(0 - 64).r.origin.x);
  h.look(0);
  h.press();
  CHECK(h.r->furnishings.carried < 0 && (ps.entity_flags & sv::kRtcwFlagCarries) == 0);
  h.pass(50);
  CHECK(h.chair().state == State::kFlies);
  h.pass(2000);
  CHECK(h.chair().state == State::kStands && h.r->furnishings.broken == 0);
  CHECK(h.ent(1).r.origin.x > 60);
}

TEST(a_chair_broken_goes_to_pieces_and_uses_what_it_names) {
  Hall h({R"("classname" "props_chair" "origin" "200 0 1" "target" "it")",
          R"("classname" "corona" "targetname" "it")"});
  const int32_t at = h.ent(1).s.number;
  h.pass(100);
  CHECK(h.r->game.sp[size_t(at)].health == 10);
  CHECK(sv::rtcw_break_harm(*h.r, at, 0, 4, gc::kRtcwDeathLuger));
  CHECK(h.chair().state == State::kStands);
  CHECK(sv::rtcw_break_harm(*h.r, at, 0, 40, gc::kRtcwDeathLuger));
  CHECK(h.chair().state == State::kBroken && h.told(sv::kRtcwSpEventShards) == 1);
  CHECK(h.ent(1).r.contents == 0);
  h.pass(500);
  CHECK(h.there(2));
  h.pass(1200);
  CHECK(h.ent(1).s.frame == 27 && !h.there(2));
  h.pass(2000);
  CHECK(!h.there(1) && h.chair().state == State::kGone);
}

TEST(a_barrel_of_oil_leaks_then_blows_up_the_next_one_and_the_player) {
  Hall h({R"("classname" "props_flamebarrel" "origin" "100 0 1" "spawnflags" "6")",
          R"("classname" "props_flamebarrel" "origin" "180 0 1" "spawnflags" "3")",
          R"("classname" "props_chair_side" "origin" "100 110 1")"});
  const int32_t at = h.ent(1).s.number;
  h.pass(100);
  sv::rtcw_break_harm(*h.r, at, 0, 5, gc::kRtcwDeathLuger);
  sv::rtcw_break_harm(*h.r, at, 0, 5, gc::kRtcwDeathLuger);
  CHECK(h.told(sv::kRtcwSpEventSlick) == 1);
  const int32_t health = h.r->game.clients[0].stats[gc::kRtcwStatHealth];
  sv::rtcw_break_harm(*h.r, at, 0, 30, gc::kRtcwDeathLuger);
  CHECK(h.r->furnishings.broken == 1);
  h.pass(100);
  CHECK(h.told(sv::kRtcwSpEventSmallBurst) == 1);
  CHECK(h.r->furnishings.broken == 3);
  CHECK(h.r->game.clients[0].stats[gc::kRtcwStatHealth] < health);
  CHECK(h.ent(1).r.origin.x > 100);  // driven back from the player who shot it
  h.pass(300);
  CHECK(h.told(sv::kRtcwSpEventSmoke) > 0);  // the second smokes
  CHECK(h.r->missiles.empty());              // neither had a lid to lose
  h.pass(30000);
  CHECK(!h.there(1) && !h.there(2));
}

TEST(a_lid_flies_off_and_lands_and_a_column_of_fire_leaves_when_used) {
  Hall h({R"("classname" "props_flamebarrel" "origin" "300 200 1")",
          R"("classname" "props_FireColumn" "targetname" "fire" "origin" "300 -200 50" "target" "up"
             "spawnflags" "5" "start_size" "7" "end_size" "3" "duration" "1")",
          R"("classname" "info_notnull" "targetname" "up" "origin" "300 -200 250")"});
  sv::rtcw_break_harm(*h.r, h.ent(1).s.number, 0, 30, gc::kRtcwDeathLuger);
  h.pass(50);
  CHECK(h.r->missiles.size() == 1);
  CHECK(h.r->game.ents[size_t(h.r->missiles[0].entity)].s.type == sv::kRtcwTypeLid);
  h.use("fire");
  h.pass(50);
  CHECK(h.r->missiles.size() == 2);
  const auto& fire = h.r->game.ents[size_t(h.r->missiles[1].entity)];
  CHECK(fire.s.type == sv::kRtcwTypeFireColumn && fire.s.angles[1] == 7 && fire.s.angles[2] == 3);
  h.pass(50);
  CHECK(fire.r.origin.z > 50);
  h.pass(950);
  CHECK(h.r->missiles.size() == 1);
  h.pass(2100);
  CHECK(h.r->missiles.empty());
}

TEST(a_kick_breaks_a_chair_and_throws_the_one_in_the_hand) {
  Hall h({R"("classname" "props_chair_side" "origin" "60 0 1")"});
  h.r->game.clients[0].weapon = gc::kRtcwWeaponLuger;
  h.pass(100);
  h.look(20);
  h.press();
  h.pass(100);
  CHECK(h.r->furnishings.carried >= 0);
  h.look(60);
  h.kick();
  CHECK(h.told(110) == 1);
  CHECK(h.r->furnishings.carried < 0);
  h.pass(3000);
  Hall other({R"("classname" "props_chair_side" "origin" "60 0 1")"});
  other.pass(100);
  other.look(20);
  other.kick();
  CHECK(other.chair().state == State::kBroken);
  other.pass(2000);
  other.look(-40);
  other.kick();
  CHECK(other.told(111) == 1);
}
