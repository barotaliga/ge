// Return to Castle Wolfenstein's mounted guns under the campaign's rules: who may take one, how it
// turns, what its rounds do, and how it is lost.
//
// ge:summary Tests: Return to Castle Wolfenstein's mounted guns
// ge:keywords rtcw mounted-gun misc_mg42 mount dismount fire-arc wreck test
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"

namespace {

using namespace rtcw_hall;
using Hold = sv::RtcwGunHold;

// A gun before the player, facing away from it.
Thing gun(const std::string& keys = "") {
  return {R"("classname" "misc_mg42" "targetname" "gun" "origin" "60 0 26" )" + keys};
}

const sv::RtcwGunPost& post(const Hall& t) { return t.r->game.guns.at(0); }
float turned(const Hall& t) {
  return std::remainder(t.r->game.ents[size_t(post(t).entity)].s.apos.base[1], 360.0f);
}
int32_t kept(const Hall& t) { return t.r->game.clients[0].persistant[sv::kRtcwKeptMountedGun]; }

}  // namespace

TEST(a_gun_stands_on_its_base_unless_it_has_none) {
  Hall t({gun(R"("health" "30" "harc" "10")"), gun(R"("spawnflags" "2" "accuracy" "0.5")")});
  const auto& guns = t.r->game.guns;
  CHECK(guns.size() == 2 && guns[0].base > 0 && guns[1].base < 0);
  CHECK(t.ent(1).s.origin[2] == 50 && t.ent(1).r.contents == gc::kRtcwTrigger);
  const sv::RtcwEnt& base = t.r->game.ents[size_t(guns[0].base)];
  CHECK(base.s.origin[2] == 2 && base.r.contents == gc::kRtcwSolid && base.r.linked);
  CHECK(guns[0].health == 30 && guns[0].arc_h == 45 && guns[0].arc_v == 90);
  CHECK(guns[1].health == 100 && guns[1].arc_h == 115 && guns[1].accuracy == 0.5f);
}

TEST(only_one_standing_behind_it_with_free_hands_takes_it) {
  struct Case {
    const char* keys;
    float y;  // where the player stands, 60 behind the gun
    int32_t weapon;
    bool takes;
  };
  for (const Case& c : {Case{"", 0, gc::kRtcwWeaponMp40, true},
                        Case{R"("angle" "180")", 0, gc::kRtcwWeaponMp40, false},
                        Case{"", 0, gc::kRtcwWeaponSniperrifle, false},
                        Case{R"("angle" "50" "grabarc" "30")", 0, gc::kRtcwWeaponMp40, true},
                        Case{R"("angle" "70" "grabarc" "30")", 0, gc::kRtcwWeaponMp40, false}}) {
    Hall t({gun(c.keys)});
    t.stand(100);
    t.r->game.clients[0].weapon = c.weapon;
    t.press();
    CHECK_MSG((post(t).user == 0) == c.takes, std::string(c.keys));
    CHECK_MSG(kept(t) == (c.takes ? 1 : 0), std::string(c.keys));
  }
}

TEST(it_follows_its_users_eyes_within_its_arc) {
  Hall t({gun(R"("harc" "50" "target" "wall")"),
          {R"("classname" "func_static" "targetname" "wall")", true, false, 300}});
  t.press();
  CHECK(!t.there(2));  // taking it uses what it names
  t.yaw = 20;
  t.stand(200);
  CHECK(std::abs(turned(t) - 20) < 0.1f);
  const float* at = t.r->game.clients[0].origin;
  CHECK(std::abs(at[0] - (60 - 36 * std::cos(20 * 3.14159f / 180))) < 0.1f);
  CHECK(std::abs(at[1] + 36 * std::sin(20 * 3.14159f / 180)) < 0.1f);
  t.yaw = 90;
  t.stand(50);
  CHECK(turned(t) < 50);  // not all at once
  t.stand(400);
  CHECK(std::abs(turned(t) - 50) < 0.1f);
  CHECK(std::abs(t.r->game.clients[0].view_angles[1] - 50) < 0.1f);
}

TEST(it_fires_every_tenth_of_a_second_while_the_trigger_is_held) {
  Hall t({gun(), {R"("classname" "func_explosive" "health" "50")", true, false, 200}});
  t.press();
  CHECK(!t.ent(2).s.frame);
  t.stand(200, gc::kRtcwButtonAttack);
  CHECK(t.told(sv::kRtcwSpEventWallHit) == 2 && t.r->breaks.all.at(0).health == 14);
  CHECK(t.r->game.clients[0].view_locked != 0);
  const int32_t flash = post(t).flash;
  CHECK(flash > 0 && t.r->game.ents[size_t(flash)].r.linked);
  t.stand(100, gc::kRtcwButtonAttack);
  CHECK(t.ent(2).s.frame == 1);
  t.stand(200);
  CHECK(post(t).flash < 0);
}

TEST(a_second_use_lets_it_go_once_it_is_back) {
  Hall t({gun()});
  t.press();
  t.yaw = 60;
  t.stand(300);
  t.stand(50, gc::kRtcwButtonActivate);
  CHECK(post(t).hold == Hold::kLeaving && post(t).user == 0);
  t.stand(1000);
  CHECK(post(t).hold == Hold::kNone && post(t).user < 0 && kept(t) == 0);
  CHECK(turned(t) == 0 && t.r->game.clients[0].view_locked == 0);
}

TEST(a_wreck_throws_its_user_off_and_is_no_use) {
  Hall t({gun(R"("health" "40")")});
  t.press();
  const auto hit = [&](int32_t part) {
    CHECK(sv::rtcw_break_harm(*t.r, part, 0, 30, gc::kRtcwDeathMauser));
  };
  hit(post(t).base);
  hit(post(t).entity);  // each has its own health
  CHECK(post(t).user == 0 && !post(t).wrecked);
  hit(post(t).base);
  CHECK(post(t).wrecked && post(t).user < 0 && kept(t) == 0 && t.ent(1).s.frame == 2);
  t.press();
  CHECK(post(t).user < 0);
}

TEST(named_it_throws_its_user_off_and_the_dead_lose_it) {
  Hall t({gun()});
  t.press();
  t.use("gun");
  CHECK(post(t).user < 0 && kept(t) == 0);
  t.press();
  CHECK(post(t).user == 0);
  t.r->game.clients[0].stats[gc::kRtcwStatHealth] = 0;
  t.pass(200);
  CHECK(post(t).user < 0);
}
