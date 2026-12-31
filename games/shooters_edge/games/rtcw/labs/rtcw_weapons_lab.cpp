// LAB `rtcw-weapons`: what stops a gun that is held. Each of the campaign's and a match's guns
// starts full and cold and fires for 20 seconds with full pockets: how long it takes to its first
// round, how many it fires before it falls silent to be loaded or to cool, for how long, and how
// many it fires in all, beside the same read off the game running. How fast, how wide and how hard
// a gun fires is the gun range's to say (gun_range_rtcw_lab.cpp), where none runs dry or hot.
//
// ge:summary Lab: each gun held till it runs dry or hot: the first round, reloads, overheating
// ge:keywords lab rtcw rtcw-weapons gun clip reload heat overheat spin-up trigger flames
// ge:skill labs shooter classic-compare
// ge:test tests/rtcw_hands_test.cpp
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_range.hpp"

namespace {

namespace gc = ge::classic;
namespace lab = ge::lab;
namespace se = shooters_edge::labs;

// What 20 seconds of the trigger give. Times in ms.
struct Held {
  int32_t first = 0;   // from the press to the first round
  int32_t burst = 0;   // rounds till the first silence
  int32_t silent = 0;  // how long that is, round to round
  int32_t rounds = 0;  // in all
};

struct Gun {
  const char* name;
  bool match;
  int32_t weapon;
  Held original;  // read off the game running, at the same lengths of command
};

constexpr Gun kGuns[] = {
    {"Luger", false, gc::kRtcwWeaponLuger, {117, 8, 1629, 37}},
    {"Silenced Luger", false, gc::kRtcwWeaponSilencer, {117, 8, 1629, 37}},
    {"Colt", false, gc::kRtcwWeaponColt, {117, 8, 1629, 37}},
    {"Two Colts", false, gc::kRtcwWeaponAkimbo, {117, 16, 2826, 58}},
    {"MP40", false, gc::kRtcwWeaponMp40, {117, 32, 2727, 110}},
    {"Thompson", false, gc::kRtcwWeaponThompson, {117, 30, 2529, 104}},
    {"Sten", false, gc::kRtcwWeaponSten, {117, 10, 2004, 60}},
    {"Mauser", false, gc::kRtcwWeaponMauser, {117, 10, 2631, 16}},
    {"Mauser Scoped", false, gc::kRtcwWeaponSniperrifle, {9, 0, 0, 10}},
    {"Garand", false, gc::kRtcwWeaponGarand, {117, 5, 2628, 15}},
    {"Garand Scoped", false, gc::kRtcwWeaponSnooperscope, {9, 0, 0, 5}},
    {"FG42", false, gc::kRtcwWeaponFg42, {117, 20, 2124, 68}},
    {"FG42 Scoped", false, gc::kRtcwWeaponFg42scope, {117, 0, 0, 20}},
    {"Venom", false, gc::kRtcwWeaponVenom, {765, 152, 2001, 212}},
    {"Knife", false, gc::kRtcwWeaponKnife, {9, 0, 0, 97}},
    {"Panzerfaust", false, gc::kRtcwWeaponPanzerfaust, {63, 0, 0, 10}},
    {"Flamethrower", false, gc::kRtcwWeaponFlamethrower, {117, 150, 1134, 323}},
    {"Tesla", false, gc::kRtcwWeaponTesla, {117, 0, 0, 79}},
    {"Match Luger", true, gc::kRtcwMpWeaponLuger, {108, 8, 1629, 37}},
    {"Match Colt", true, gc::kRtcwMpWeaponColt, {108, 8, 1629, 37}},
    {"Match MP40", true, gc::kRtcwMpWeaponMp40, {108, 32, 2727, 110}},
    {"Match Thompson", true, gc::kRtcwMpWeaponThompson, {108, 30, 2526, 104}},
    {"Match Sten", true, gc::kRtcwMpWeaponSten, {108, 10, 2004, 60}},
    {"Match Mauser", true, gc::kRtcwMpWeaponMauser, {108, 10, 2628, 16}},
    {"Match Mauser Scoped", true, gc::kRtcwMpWeaponSniperrifle, {0, 10, 3012, 11}},
    {"Match Venom", true, gc::kRtcwMpWeaponVenom, {756, 38, 2004, 128}},
    {"Match Knife", true, gc::kRtcwMpWeaponKnife, {0, 0, 0, 97}},
    {"Match Flamethrower", true, gc::kRtcwMpWeaponFlamethrower, {108, 200, 1125, 343}},
};

Held hold(se::RtcwLabRange& range, const Gun& gun) {
  constexpr int32_t kHoldMs = 20000;
  Held out;
  if (!se::rtcw_range_arm(range, {.match = gun.match, .weapon = gun.weapon, .runs_dry = true}))
    return out;
  std::vector<int32_t> at;
  bool fired = se::rtcw_range_command(range, true);
  const int32_t from = range.game().told;  // the end of the command that pressed it
  for (; range.game().told <= from + kHoldMs; fired = se::rtcw_range_command(range, true))
    if (fired) at.push_back(range.game().told);
  if (at.empty()) return out;
  out.first = at[0] - from;
  out.rounds = int32_t(at.size());
  std::vector<int32_t> gaps;
  for (size_t n = 1; n < at.size(); ++n) gaps.push_back(at[n] - at[n - 1]);
  if (gaps.empty()) return out;
  std::vector<int32_t> ordered = gaps;
  std::ranges::sort(ordered);
  const int32_t usual = ordered[ordered.size() / 2];
  for (size_t n = 0; n < gaps.size(); ++n) {
    if (gaps[n] * 2 <= usual * 3) continue;
    out.burst = int32_t(n) + 1;
    out.silent = gaps[n];
    break;
  }
  return out;
}

void run(lab::Lab& l) {
  se::RtcwLabRange range;
  if (const std::string why = se::rtcw_range_open(range); !why.empty()) {
    l.fail(
        "Return to Castle Wolfenstein's rules did not start on the range: " + why,
        "Read the level text `rtcw_range_start` builds in labs/rtcw_lab_range.hpp; skill: gen3.");
    return;
  }
  lab::LabTable table;
  table.title = "20 seconds of the trigger: ours / the game's own";
  table.columns = {"gun", "first round ms", "rounds till silent", "silent ms", "rounds in all"};
  // Where in a server's frame and in a command a wait ends is chance: a step of each.
  constexpr int32_t kChanceMs = se::kRtcwRangeLongestMs * 2;
  int32_t faults = 0;
  for (const Gun& gun : kGuns) {
    const Held ours = hold(range, gun);
    const Held& theirs = gun.original;
    const auto two = [](int32_t a, int32_t b) {
      return std::to_string(a) + " / " + std::to_string(b);
    };
    table.rows.push_back({gun.name, two(ours.first, theirs.first), two(ours.burst, theirs.burst),
                          two(ours.silent, theirs.silent), two(ours.rounds, theirs.rounds)});
    const auto hold_to = [&](const char* what, int32_t a, int32_t b, int32_t chance) {
      if (std::abs(a - b) <= chance) return;
      ++faults;
      l.fail(std::string(gun.name) + ": " + what + " " + two(a, b) + " (ours / the game's own)",
             "Read games/shooters_edge/games/rtcw/defs/rtcw_hands.hpp and the gun's row in "
             "defs/rtcw_sp_weapons.cpp or rtcw_mp_weapons.cpp; skill: shooter.");
    };
    hold_to("ms to the first round", ours.first, theirs.first, kChanceMs);
    hold_to("rounds till it falls silent", ours.burst, theirs.burst, 1);
    hold_to("ms silent", ours.silent, theirs.silent, kChanceMs);
    hold_to("rounds in 20 s", ours.rounds, theirs.rounds, std::max(1, theirs.rounds / 50));
  }
  l.table(table);
  l.metric("faults", faults, "count");
}

const lab::LabSpec kSpec{
    "rtcw-weapons",
    lab::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/defs/rtcw_hands (what stops a gun that is held)",
    "shooter",
    "How long till a held gun fires, and when does it fall silent to be loaded or to cool?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
