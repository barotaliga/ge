// Characters at Return to Castle Wolfenstein's mounted guns: sent there by a script, firing within
// the arc, and leaving.
//
// ge:summary Tests: Return to Castle Wolfenstein's characters at mounted guns
// ge:keywords rtcw campaign mount unmount mounted-gun forced_mg42_unmount gunner test
// ge:skill shooter testing
#include <algorithm>
#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"

namespace {

using namespace rtcw_hall;
using Func = sv::RtcwCastFunc;

// Hans behind a gun at 200 that faces along `angle`, the player at 0.
struct Post : Hall {
  int32_t hans;
  Post(int angle, float behind, std::string_view script)
      : Hall(
            {{R"("classname" "misc_mg42" "targetname" "gun" "origin" "200 0 20" "harc" "60" "angle" ")" +
              std::to_string(angle) + "\""},
             {R"("classname" "ai_soldier" "ainame" "hans" "angle" "180" "origin" ")" +
              std::to_string(int(200 + behind)) + " 0 24\""}},
            script),
        hans(joined("hans")) {
    r->game.clients[0].stats[gc::kRtcwStatHealth] = 9999;
  }
  const sv::RtcwGunPost& gun() const { return r->game.guns.at(0); }
  Func does() const { return r->campaign.thinks[size_t(hans)].func; }
  int32_t health() const { return r->game.clients[0].stats[gc::kRtcwStatHealth]; }
};

constexpr std::string_view kMounts = "hans\n{\n  spawn\n  {\n    mount gun\n  }\n}\n";
constexpr std::string_view kStays =
    "hans\n{\n  spawn\n  {\n    mount gun\n  }\n"
    "  forced_mg42_unmount\n  {\n    deny\n  }\n}\n";
constexpr std::string_view kLeaves =
    "hans\n{\n  spawn\n  {\n    mount gun\n    wait 2000\n    unmount\n    wait forever\n  }\n}\n";

}  // namespace

TEST(sent_to_a_gun_a_character_takes_it_and_fires_at_the_player) {
  Post t(180, 28, kMounts);
  t.stand(500);
  CHECK(t.gun().user == t.hans && t.does() == Func::kMountedGun);
  const int32_t before = t.health();
  t.stand(6000);
  CHECK_MSG(t.health() < before, "the player lost " + std::to_string(before - t.health()));
  CHECK(t.gun().user == t.hans);
}

// The player steps out of the arc: the gunner lets go, unless its script holds it there.
TEST(with_its_enemy_outside_the_arc_it_leaves_unless_it_is_told_to_stay) {
  for (const bool stays : {false, true}) {
    Post t(180, 28, stays ? kStays : kMounts);
    t.stand(1000);
    CHECK(t.gun().user == t.hans);
    t.r->game.clients[0].origin[0] = 180;
    t.r->game.clients[0].origin[1] = 200;
    t.stand(3000);
    CHECK_MSG((t.gun().user == t.hans) == stays, stays ? "it left" : "it stayed");
    CHECK((t.does() == Func::kMountedGun) == stays);
  }
}

TEST(its_script_has_it_let_go) {
  Post t(180, 28, kLeaves);
  t.stand(1000);
  CHECK(t.gun().user == t.hans);
  t.stand(3000);
  CHECK(t.gun().user < 0 && t.does() != Func::kMountedGun);
}

TEST(dead_it_frees_the_gun_and_drops_nothing) {
  Post t(180, 28, kMounts);
  t.stand(1000);
  sv::rtcw_harm(*t.r,
                {.target = t.hans, .attacker = 0, .damage = 500, .cause = gc::kRtcwDeathMauser});
  t.stand(200);
  CHECK(t.gun().user < 0 && t.gun().hold == sv::RtcwGunHold::kNone);
  CHECK(std::none_of(t.r->items.all.begin(), t.r->items.all.end(),
                     [](const auto& i) { return i.dropped; }));
}

TEST(a_gun_no_map_has_is_a_fault_and_one_out_of_reach_is_not_taken) {
  Post none(180, 28, "hans\n{\n  spawn\n  {\n    mount cannon\n  }\n}\n");
  none.stand(200);
  CHECK(none.r->campaign.faults.size() == 1 && none.gun().user < 0);
  Post t(180, 100, kMounts);  // too far to use, with no bot map to walk over
  t.stand(500);
  CHECK(t.gun().user < 0 && t.does() != Func::kMountedGun);
}
