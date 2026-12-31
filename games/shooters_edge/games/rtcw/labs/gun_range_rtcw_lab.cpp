// LAB `gun-range-rtcw`: do Return to Castle Wolfenstein's guns fire as the game's own do? Its rules
// run on the shooter's gun range (shooter/gun_range.hpp): each gun, the campaign's and then a
// match's, is held on a wall 1900 units off and then on a body, and its rounds, rate, muzzle,
// spread and damage are laid beside the game's own.
//
// THE GAME'S OWN NUMBERS were read off the game running (`measured`): each gun held 66 seconds by a
// player who stood still, at 90 pictures a second, every round's line told as it left. As here, the
// gun never ran dry or hot and the view was put back on the aim before each command; what a dry
// clip and a hot barrel do is the lab `rtcw-weapons`. The damage is the rules' (a table).
//
// ge:summary Lab: Return to Castle Wolfenstein's guns on the range, beside the game's own
// ge:keywords lab gun-range rtcw weapons spread rate-of-fire campaign match compare-original
// ge:skill shooter labs
// ge:test tests/shooter_gun_range_test.cpp
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "shooter/gun_range.hpp"
#include "shooter/labs/gun_range_report.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_range.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"

namespace {

namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace se = shooters_edge::labs;
namespace sv = shooters_edge::server;

// In a match a blow of more than 190 blows a body apart whatever health it had, down to 176 under
// none: so much is off the body here.
constexpr float kApart = float(se::kRtcwRangeSound) + 176;

struct Row {
  const char* name;
  bool match;
  int32_t weapon;
  sh::RangeNumbers original;
};

// Read off the game running: every line of fire a gun held for a minute gave. The campaign's
// Thompson was held for two: its aim wanders and its farthest round with it (48 thousandths in one,
// 53 in the other), so read its spread, not its farthest, when `--marks` is changed. Two are as the
// range tells them: a mark on the wall is in whole units, short of the true line, so the scoped
// FG42's sway up and down (half a thousandth) shows as none; and the body is a player, whom a
// campaign of medium skill spares a quarter of a rocket.
const Row kRows[] = {
    {"Luger", false, gc::kRtcwWeaponLuger, {12, 1, 0.407f, 0, 0, 30.4f, 28.9f, 17.3f, 17.1f, 6, 6}},
    {"Silenced Luger",
     false,
     gc::kRtcwWeaponSilencer,
     {12, 1, 0.407f, 0, 0, 44.6f, 45.5f, 24.6f, 24.9f, 6, 6}},
    {"Colt", false, gc::kRtcwWeaponColt, {12, 1, 0.407f, 0, 0, 34.8f, 35.2f, 20, 19.8f, 8, 8}},
    {"Two Colts",
     false,
     gc::kRtcwWeaponAkimbo,
     {22, 1, 0.208f, 0, 0, 34.9f, 35.2f, 20.6f, 19.6f, 8, 8}},
    {"MP40", false, gc::kRtcwWeaponMp40, {41, 1, 0.11f, 0, 0, 122.1f, 122.1f, 69, 70.4f, 6, 6}},
    {"Thompson",
     false,
     gc::kRtcwWeaponThompson,
     {37, 1, 0.122f, 0, 0, 52.7f, 53.4f, 17, 16.9f, 8, 8}},
    {"Sten",
     false,
     gc::kRtcwWeaponSten,
     {40, 1, 0.113f, 0, 0, 146.5f, 146.5f, 82.3f, 83.2f, 10, 10}},
    {"Mauser", false, gc::kRtcwWeaponMauser, {4, 1, 1.203f, 0, 0, 7.4f, 8, 4.3f, 4.2f, 20, 20}},
    {"Mauser Scoped",
     false,
     gc::kRtcwWeaponSniperrifle,
     {3, 1, 1.705f, 0, 0, 13.2f, 2.2f, 9.2f, 1.5f, 55, 55}},
    {"Garand", false, gc::kRtcwWeaponGarand, {4, 1, 1.203f, 0, 0, 10.1f, 9.8f, 5.6f, 5.5f, 25, 25}},
    {"Garand Scoped",
     false,
     gc::kRtcwWeaponSnooperscope,
     {4, 1, 1.203f, 0, 0, 10.4f, 1.7f, 7.3f, 1.2f, 25, 25}},
    {"FG42", false, gc::kRtcwWeaponFg42, {22, 1, 0.208f, 0, 0, 97.7f, 97.7f, 52.6f, 56.7f, 15, 15}},
    {"FG42 Scoped",
     false,
     gc::kRtcwWeaponFg42scope,
     {22, 1, 0.208f, 0, 0, 5.3f, 0, 2.4f, 0, 15, 15}},
    {"Venom",
     false,
     gc::kRtcwWeaponVenom,
     {91, 1, 0.0495f, 0, 0, 122.1f, 122.1f, 70.6f, 69.5f, 12, 12}},
    {"Knife", false, gc::kRtcwWeaponKnife, {22, 1, 0.208f, 0, 0, 0, 0, 0, 0, 5, 9}},
    {"Panzerfaust",
     false,
     gc::kRtcwWeaponPanzerfaust,
     {3, 1, 2.002f, 10, -9.1f, 17.4f, 17.4f, 9.4f, 11.2f, 150, 150}},
    {"Flamethrower", false, gc::kRtcwWeaponFlamethrower, {82, 1, 0.055f, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Tesla", false, gc::kRtcwWeaponTesla, {18, 1, 0.253f, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Match Luger",
     true,
     gc::kRtcwMpWeaponLuger,
     {12, 1, 0.407f, 0, 0, 11.4f, 11.2f, 6.4f, 6.4f, 18, 18}},
    {"Match Colt",
     true,
     gc::kRtcwMpWeaponColt,
     {12, 1, 0.407f, 0, 0, 15, 15.1f, 8.2f, 8.2f, 18, 18}},
    {"Match MP40",
     true,
     gc::kRtcwMpWeaponMp40,
     {41, 1, 0.11f, 0, 0, 48.8f, 48.8f, 28.2f, 28.2f, 14, 14}},
    {"Match Thompson",
     true,
     gc::kRtcwMpWeaponThompson,
     {37, 1, 0.122f, 0, 0, 73.2f, 73.2f, 42.8f, 42.8f, 18, 18}},
    {"Match Sten",
     true,
     gc::kRtcwMpWeaponSten,
     {40, 1, 0.113f, 0, 0, 24.4f, 24.4f, 14.1f, 14.1f, 14, 14}},
    {"Match Mauser",
     true,
     gc::kRtcwMpWeaponMauser,
     {4, 1, 1.203f, 0, 0, 244.1f, 244.1f, 137, 137, 80, 80}},
    {"Match Mauser Scoped",
     true,
     gc::kRtcwMpWeaponSniperrifle,
     {3, 1, 1.705f, 0, 0, 13.5f, 2.2f, 9.2f, 1.5f, 80, 80}},
    {"Match Venom",
     true,
     gc::kRtcwMpWeaponVenom,
     {91, 1, 0.0495f, 0, 0, 73.2f, 73.2f, 42.1f, 42.1f, 20, 20}},
    {"Match Knife", true, gc::kRtcwMpWeaponKnife, {22, 1, 0.208f, 0, 0, 0, 0, 0, 0, 10, 14}},
    {"Match Panzerfaust",
     true,
     gc::kRtcwMpWeaponPanzerfaust,
     {1, 1, 20.04f, 10, 0, 0, 0, 0, 0, kApart, kApart}},
    {"Match Flamethrower",
     true,
     gc::kRtcwMpWeaponFlamethrower,
     {82, 1, 0.055f, 0, 0, 0, 0, 0, 0, 0, 0}},
};

void step(se::RtcwLabRange& range, bool held, sh::RangeStep& out) {
  const bool fired = se::rtcw_range_command(range, held);
  sv::RtcwGameRules& r = *range.game().r;
  out.time = double(range.game().told) / 1000;
  out.damage = float(se::kRtcwRangeSound - r.game.clients[1].stats[gc::kRtcwStatHealth]);
  if (range.hold.body) return;
  for (size_t n = 0; n < r.game.ents.size(); ++n) {
    sv::RtcwEnt& e = r.game.ents[n];
    if (!e.r.linked) continue;
    if (e.s.type == sv::kRtcwTypeMissile) {
      // One in flight is read once, by its line, and taken away.
      const auto& p = e.s.pos;
      out.rounds.push_back(
          {{p.base[0], p.base[1], p.base[2]}, {p.delta[0], p.delta[1], p.delta[2]}});
      sv::rtcw_missile_crushed(r, int32_t(n));
    } else if (e.s.type > sv::kRtcwTypeEvents && e.r.origin.x > sh::kRangeWall / 2) {
      out.rounds.push_back({e.r.origin, {}});
      e.s.type = sv::kRtcwTypeEvents;  // it is told for a while: read it once
    }
  }
  // A blade, a jet of fire and a bolt do not reach the wall: the shot itself is counted.
  if (fired && out.rounds.empty()) out.rounds.push_back({{}, {}, 1, false});
}

void run(gl::Lab& lab) {
  se::RtcwLabRange range;
  const std::string error = se::rtcw_range_open(range);
  if (!error.empty()) {
    lab.fail(
        "Return to Castle Wolfenstein's rules did not start on the range: " + error,
        "Read the level text `rtcw_range_start` builds in labs/rtcw_lab_range.hpp; skill: gen3.");
    return;
  }
  std::vector<sh::RangeGun> guns;
  for (const Row& row : kRows) guns.push_back({row.name, row.original, "measured"});
  constexpr float kEye = 40;
  sh::RangeHost host;
  host.arm = [&range](int gun, bool body) {
    return se::rtcw_range_arm(
        range, {.match = kRows[gun].match, .weapon = kRows[gun].weapon, .body = body});
  };
  host.step = [&range](bool held, sh::RangeStep& out) { step(range, held, out); };
  host.eye = sh::kRangeMark + sh::Vec3f{0, 0, kEye};
  host.wall = sh::kRangeWall;
  host.step_time = double(se::kRtcwRangeLongestMs) / 1000;
  sh::labs::range_report(lab, "RETURN TO CASTLE WOLFENSTEIN", guns, host,
                         "Read games/shooters_edge/games/rtcw/defs/rtcw_hands.hpp (the pace), "
                         "defs/rtcw_shots.hpp or rtcw_mp_shots.hpp (spread, damage) and "
                         "server/rtcw_game_arms.cpp; skill: shooter.");
}

const gl::LabSpec kSpec = {
    "gun-range-rtcw",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Return to Castle Wolfenstein's weapons as its rules fire them "
    "(games/shooters_edge/games/rtcw)",
    "shooter",
    "Do Return to Castle Wolfenstein's guns fire as many rounds, as fast, as wide and as hard as "
    "the game's own?",
    sh::labs::range_flags(),
    "",
    run};
GE_LAB(kSpec);

}  // namespace
