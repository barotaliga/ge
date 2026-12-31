// Tests: what a Return to Castle Wolfenstein character's script orders of its weapons, its fight
// and its waiting (games/shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's script orders: weapons, fire held, waiting
// ge:keywords rtcw cast-script giveweapon takeweapon setammo attack noattack wait
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace {

using namespace rtcw_crowd;

const std::vector<sv::RtcwSpawnPairs> kPost = {
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}, {"angle", "0"}},
    {{"classname", "info_player_start"}, {"origin", "-900 0 0"}},
    {{"classname", "path_corner"}, {"targetname", "Door"}, {"origin", "0 500 9"}},
};

// A level whose player's script and hans's run these lines as they join.
Crowd ordered(const std::string& player, const std::string& hans, float player_x = -900) {
  const std::string script =
      "player\n{\nspawn\n{\n" + player + "}\n}\nhans\n{\nspawn\n{\n" + hans + "}\n}\n";
  return Crowd(kPost, script.c_str(), {player_x, 0, 0});
}

struct Holding {
  int32_t weapon;
  bool held;
};

}  // namespace

TEST(weapons_given_and_taken) {
  const struct {
    const char* orders;
    std::vector<Holding> holds;
  } rows[] = {
      {"takeweapon all\ngiveweapon weapon_colt\n",
       {{gc::kRtcwWeaponColt, true}, {gc::kRtcwWeaponMp40, false}}},
      {"takeweapon all\ngiveweapon weapon_colt\ngiveweapon weapon_colt\n",
       {{gc::kRtcwWeaponColt, true}, {gc::kRtcwWeaponAkimbo, true}}},
      {"giveweapon weapon_colt\ngiveweapon weapon_colt\ntakeweapon weapon_colt\n",
       {{gc::kRtcwWeaponColt, true}, {gc::kRtcwWeaponAkimbo, false}}},
      {"giveweapon NOT_weapon_garandRifle\ngiveweapon weapon_fg42\n",
       {{gc::kRtcwWeaponSnooperscope, true}, {gc::kRtcwWeaponFg42scope, true}}},
  };
  for (const auto& r : rows) {
    const Crowd w = ordered("", r.orders);
    CHECK_MSG(w.c.faults.empty(), w.c.faults.empty() ? "" : w.c.faults.front());
    for (const Holding& h : r.holds)
      CHECK_MSG(sv::rtcw_cast_holds(w.game.clients[1], h.weapon) == h.held, r.orders);
  }
  const Crowd bad = ordered("", "giveweapon weapon_spoon\n");
  CHECK(bad.c.faults.size() == size_t{1});
}

TEST(rounds_and_the_weapon_in_hand) {
  Crowd w = ordered("",
                    "setammo ammo_9mm 60\nsetclip weapon_mp40 10\nselectweapon weapon_luger\n"
                    "noattack 5000\nnosight 700\n");
  CHECK_MSG(w.c.faults.empty(), w.c.faults.empty() ? "" : w.c.faults.front());
  const gc::RtcwPlayerState& ps = w.game.clients[1];
  CHECK(ps.ammo_clip[gc::rtcw_sp_clip_slot(gc::kRtcwWeaponMp40)] == 10);
  CHECK(ps.weapon == gc::kRtcwWeaponLuger && w.c.arms[1].weapon == gc::kRtcwWeaponLuger);
  CHECK(w.c.arms[1].by_script);
  CHECK(w.c.moods[1].script_hold_fire_until == w.c.moods[1].script_blind_until + 4300);
}

// With range 0 it stands where it is and faces what it was told to; the script goes on after.
TEST(waits_in_place_facing) {
  Crowd w = ordered("", "wait 1000 0 door\ntrigger player done\n");
  const int32_t began = w.c.scripts.back().script.status.run.changed_ms;
  CHECK(w.c.holds[1].still_until == began + 1000);
  CHECK(w.c.drives[1].ideal.y == 90.0F);
  while (w.game.level_time <= began + 950) {
    CHECK(w.c.scripts.back().script.status.run.action == 0);
    w.run(50);
  }
  w.run(100);
  CHECK(w.c.scripts.back().script.status.run.event == -1);
}

// With a range it holds its ground while it can hit its enemy, and past it goes back.
TEST(waits_within_a_range) {
  Crowd w = ordered("", "wait forever 128\n", 400);
  w.run(1500);
  CHECK(w.c.moods[1].enemy == 0);
  CHECK(w.c.holds[1].still_until == w.game.level_time + 200);
  const ge::shooter::Vec3f place = w.c.holds[1].at;
  w.place(1, place + ge::shooter::Vec3f{0, 200, 0});
  w.run(50);
  CHECK(w.c.holds[1].still_until == 0);
  CHECK(w.c.holds[1].back_until == w.game.level_time + 600);
  w.place(1, place + ge::shooter::Vec3f{0, 20, 0});  // back: it may stand again once that is over
  w.run(700);
  CHECK(w.c.holds[1].still_until == w.game.level_time + 200);
}

TEST(told_whom_to_attack) {
  Crowd w = ordered("", "attack player\n");
  CHECK(w.c.moods[1].enemy == 0);
  const Crowd nobody = ordered("", "attack karl\n");
  CHECK(nobody.c.faults.size() == size_t{1});
}
