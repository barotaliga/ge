// The named places of a match of Return to Castle Wolfenstein and what each side is told of its
// own (rtcw_match_where.hpp); following one player after another; the cheats.
//
// ge:summary Test: Return to Castle Wolfenstein's place names, tinfo lines, following, match cheats
// ge:keywords test rtcw match target_location tinfo follow follownext followprev god give noclip
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_where.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr std::string_view kMap = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "target_location"
"message" "The Barracks"
"origin" "40 0 40"
}
{
"classname" "target_location"
"message" "The Gate"
"origin" "-540 0 40"
}
)";

struct Ground : RtcwMatchField {
  explicit Ground(std::string_view second = "r", int players = 2)
      : RtcwMatchField(kMap, "r", second, [players](sv::RtcwRulesSettings& s) {
          s.max_clients = players;
          s.cheats = true;
        }) {}
  int32_t follows(int slot) { return rules->match.players[size_t(slot)].follows; }
  int32_t team(int slot) { return rules->seats[size_t(slot)].team; }
};

}  // namespace

TEST(the_places_have_numbers_and_names) {
  Ground g;
  g.frames(300);
  CHECK(g.rules->texts[640] == "unknown");
  CHECK(g.rules->texts[641] == "The Barracks" && g.rules->texts[642] == "The Gate");
  g.stand(1, -500, 0);
  CHECK(sv::rtcw_match_place_of(*g.rules, 0) == 1);
  CHECK(sv::rtcw_match_place_of(*g.rules, 1) == 2);
}

TEST(a_side_is_told_of_its_own_each_second) {
  Ground g;
  g.stand(1, -500, 0);
  g.player(0).stats[gc::kRtcwStatHealth] = 71;
  g.rules->seats[0].last.identify_client = 1;
  g.player(1).stats[gc::kRtcwStatHealth] = 55;
  g.frames(1100);
  CHECK(g.told(0, "tinfo 1 55 2 0 1 71 0 0 1 2 55 0 0"));
  CHECK(g.told(1, "tinfo 0 71 2 0 1 71 0 0 1 2 55 0 0"));
}

TEST(the_other_side_is_not_told) {
  Ground g("b");
  g.frames(1100);
  CHECK(g.told(0, "tinfo 0 100 1 0 1 100"));
  CHECK(!g.told(0, " 1 2 100"));
}

TEST(watchers_go_on_and_back) {
  Ground g("b", 4);
  g.join(2, "Hans", "r");
  g.join(3, "Fritz", "s");
  g.types(3, {"follownext"});
  CHECK(g.follows(3) == 0);
  g.types(3, {"follownext"});
  CHECK(g.follows(3) == 1);
  g.types(3, {"followprev"});
  CHECK(g.follows(3) == 0);
  g.types(3, {"followprev"});
  CHECK(g.follows(3) == 2);
  g.types(3, {"follow", "karl"});
  CHECK(g.follows(3) == 1);
  g.types(3, {"follow"});
  CHECK(g.follows(3) == -1);
  g.types(3, {"follow", "Gustav"});
  CHECK(g.told(3, "print \"User [lof]Gustav [lon]is not on the server\n\""));
  g.types(3, {"follow", "9"});
  CHECK(g.told(3, "print \"Bad client slot: [lof]9\n\""));
}

TEST(one_who_fights_and_follows_becomes_a_watcher) {
  Ground g("b");
  g.types(0, {"follow", "1"});
  CHECK(g.team(0) == sv::kRtcwTeamSpectator);
  CHECK(g.follows(0) == 1);
}

TEST(cheats_need_leave_in_a_match) {
  Ground g("b");
  g.rules->set.cheats = false;
  g.types(0, {"god"});
  CHECK(g.told(0, "print \"Cheats are not enabled on this server.\n\""));
  CHECK(!g.rules->campaign.marks[0].unharmed);
}

TEST(marks_last_as_long_as_the_body) {
  Ground g("b");
  g.stand(0, 10, -20, 33);
  g.types(0, {"where"});
  CHECK(g.told(0, "print \"(10 -20 33)\n\""));
  g.types(0, {"god"});
  CHECK(g.told(0, "print \"godmode ON\n\""));
  CHECK(sv::rtcw_match_harm(*g.rules, {.target = 0, .attacker = 1, .damage = 50}) == 0);
  sv::rtcw_match_revive(*g.rules, 0);
  CHECK(!g.rules->campaign.marks[0].unharmed);
  g.types(0, {"levelshot"});
  CHECK(g.told(0, "Must be in g_gametype 0 for levelshot"));
}

TEST(a_match_gives_its_own_arms) {
  Ground g("b");
  const auto holds = [&](int32_t arm) {
    return (uint32_t(g.player(0).weapons[arm / 32]) >> (arm % 32) & 1U) != 0;
  };
  g.types(0, {"give", "weapons"});
  CHECK(holds(gc::kRtcwMpWeaponVenom) && holds(gc::kRtcwMpWeaponPliers));
  CHECK(!holds(gc::kRtcwMpWeaponTesla));
  g.types(0, {"give", "ammo"});
  CHECK(g.player(0).ammo[gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMp40).ammo_of] == 9999);
  CHECK(g.player(0).ammo_clip[gc::kRtcwMpWeaponVenom] ==
        gc::rtcw_mp_weapon(gc::kRtcwMpWeaponVenom).clip_most);
  g.types(0, {"give", "health", "20"});
  CHECK(g.player(0).stats[gc::kRtcwStatHealth] == 120);
}
