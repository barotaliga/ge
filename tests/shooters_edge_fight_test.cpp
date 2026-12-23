// FIGHTERS ON THE BASELINE MOD (bot/brain/fighter.hpp, fight_run.hpp): four
// fighters (two expert aims, two novice) play the baseline mod's deathmatch on the arena for two
// minutes, on six seeds. Every one dies (and an expert scores, the novices as a pair), believes
// it took the items the server saw it take, picks items up, switches weapons and holds one
// better than the starting scattergun for a while, and over the six seeds spends time in each of
// its four modes; the mod never faults; the experts outscore the novices over the six seeds (one
// seed is a coin toss); aggressive novices fight more than cowardly ones, who back off
// (shooterbots/temper.hpp); and a match replays to the bit and matches its golden
// (tests/golden/shooters_edge_fight.txt, GE_GOLDEN_WRITE=1 rewrites it; the PR says why).
//
// ge:summary Tests: fighters play the baseline mod's deathmatch: score, items, modes, skill, bits
// ge:keywords test fighter deathmatch frags deaths items weapon modes skill golden replay
// ge:skill shooter bots testing
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "bot/q1/runs/q1_fight_run.hpp"
#include "check.hpp"
#include "core/parallel.hpp"
#include "golden.hpp"

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace fb = shooters_edge::bots;

namespace {

constexpr const char* kGolden = "tests/golden/shooters_edge_fight.txt";

bool env_set(const char* name) {
  const char* v = std::getenv(name);
  return v != nullptr && v[0] != '\0' && v[0] != '0';
}

fb::FightOptions duel_of_skills(uint32_t seed, int frames) {
  fb::FightOptions o;
  o.frames = frames;
  o.seed = seed;
  o.skills = {sb::AimSkill::expert, sb::AimSkill::novice, sb::AimSkill::expert,
              sb::AimSkill::novice};
  return o;
}

}  // namespace

TEST(fighters_play_the_baseline_mod_and_aim_tells) {
  constexpr int64_t kSeeds = 6;
  float expert = 0, novice = 0;
  // Each player's commands in each mode over the six seeds: a balanced novice goes after no fresh
  // enemy (shooterbots/temper.hpp), so in one two-minute match he may never chase.
  std::map<std::string, std::array<int64_t, 4>> modes;
  std::set<std::string> novices;
  std::map<std::string, float> frags;          // each player's over the six seeds
  std::map<std::string, int64_t> deaths;       // the same
  std::map<std::string, int64_t> chase_held;   // thinks a chase was weighed and held (`chasekill`)
  std::map<std::string, int64_t> pickups;      // the same
  std::map<std::string, int64_t> better_held;  // commands with a weapon past the scattergun
  for (uint32_t seed = 1; seed <= static_cast<uint32_t>(kSeeds); seed++) {
    const fb::FightReport r = fb::run_fight(duel_of_skills(seed, 9000));
    CHECK_MSG(r.ok, r.error);
    if (!r.ok) return;
    CHECK_MSG(r.faults == 0, "the baseline mod faulted under the fighters");
    float novices_seed = 0;
    int64_t novices_better = 0;
    for (const fb::FightPlayer& p : r.players) {
      const std::string name = p.name + " seed " + std::to_string(seed);
      const fb::FighterStats& s = p.stats;
      // Every seed he dies, and an expert scores; the novices score as a pair every seed (one
      // novice's two-minute match against two experts is a coin toss: about 4 frags a match,
      // so one of the twelve novice matches at 0 about one run in six, 51 frags over the six
      // seeds either way); three frags a seed is held for an expert over the six, two for a novice
      // (2.6 to 3.7 a seed over 18 seeds of two builds). Three deaths a seed
      // is held over the six too: an expert who keeps his way to the items in a fight (`goalfeet`)
      // scored 35 and died twice in one two-minute seed against the novices.
      CHECK_MSG((p.frags >= 1 || p.skill == sb::AimSkill::novice) && p.deaths >= 1,
                name + " scored " + std::to_string(p.frags) + " and died " +
                    std::to_string(p.deaths) + " times in two minutes");
      if (p.skill == sb::AimSkill::novice) novices_seed += p.frags, novices.insert(p.name);
      // What his client believes he took is what the server saw him take, give or take three (an
      // own pickup is read off the status bar, knowledge.hpp; a box at the edge of the server's
      // 96 units is the slack; 3 off in one match of 36, two builds alike).
      CHECK_MSG(s.pickups >= p.took - 3 && s.pickups <= p.took + 3,
                name + " believes he took " + std::to_string(s.pickups) + " items, the server " +
                    std::to_string(p.took));
      frags[p.name] += p.frags;
      deaths[p.name] += p.deaths;
      chase_held[p.name] += s.chase_held;
      // Every seed he picks something up; two a seed is held over the six (an expert in a
      // fight most of a two-minute match took 1 to 8 a seed, 36 to 50 in four).
      CHECK_MSG(s.pickups >= 1, name + " picked up " + std::to_string(s.pickups) + " items");
      pickups[p.name] += s.pickups;
      CHECK_MSG(s.switches >= 3,
                name + " switched weapons " + std::to_string(s.switches) + " times");
      int64_t better = 0;
      for (int w = 3; w <= 8; w++) better += s.weapon_commands[w];
      // Every seed an expert holds a better weapon than the scattergun, and the novices as a pair
      // (one novice spawn-killed through a two-minute match is a coin toss: 4 pickups and 19
      // deaths on one seed, the six's novice pickups 66 and 66); 200 commands a seed is held over
      // the six for each (a novice with three pickups in one match held one 95 commands).
      CHECK_MSG(better > 0 || p.skill == sb::AimSkill::novice,
                name + " never held a weapon better than the scattergun");
      if (p.skill == sb::AimSkill::novice) novices_better += better;
      better_held[p.name] += better;
      for (int m = 0; m < 4; m++) modes[p.name][static_cast<size_t>(m)] += s.mode_commands[m];
      (p.skill == sb::AimSkill::expert ? expert : novice) += p.frags;
    }
    CHECK_MSG(novices_seed >= 1, "the novices scored nothing on seed " + std::to_string(seed));
    CHECK_MSG(novices_better > 0,
              "the novices never held a weapon better than the scattergun on seed " +
                  std::to_string(seed));
    std::printf("seed %u: experts %.0f novices %.0f so far\n", seed, expert, novice);
  }
  for (const auto& [name, n] : frags)
    CHECK_MSG(n >= (novices.contains(name) ? 2 : 3) * kSeeds,
              name + " scored " + std::to_string(n) + " in " + std::to_string(kSeeds) + " seeds");
  for (const auto& [name, n] : deaths)
    CHECK_MSG(n >= 3 * kSeeds, name + " died " + std::to_string(n) + " times in " +
                                   std::to_string(kSeeds) + " seeds (under 3 a seed)");
  for (const auto& [name, n] : better_held)
    CHECK_MSG(n >= 200 * kSeeds, name + " held a weapon better than the scattergun " +
                                     std::to_string(n) + " commands in " + std::to_string(kSeeds) +
                                     " seeds (under 200 a seed)");
  for (const auto& [name, n] : pickups)
    CHECK_MSG(n >= 2 * kSeeds, name + " picked up " + std::to_string(n) + " items in " +
                                   std::to_string(kSeeds) + " seeds (under 2 a seed)");
  // Every mode is reached; the chase is a choice (`chasekill`: one lost from sight is followed
  // only when believed killable or holding the launcher the follower lacks), so a chase weighed
  // and held by that rule counts as the chase reached.
  for (const auto& [name, m] : modes)
    for (size_t k = 0; k < 4; k++)
      CHECK_MSG(m[k] > 0 ||
                    (static_cast<fb::FightMode>(k) == fb::FightMode::chase && chase_held[name] > 0),
                name + " never entered " + fb::fight_mode_name(static_cast<fb::FightMode>(k)) +
                    " in six seeds");
  CHECK_MSG(expert > novice, "over six seeds the experts scored " + std::to_string(expert) +
                                 ", the novices " + std::to_string(novice));
}

TEST(aggressive_novices_fight_more_than_cowardly_ones) {
  // Four novices, two aggressive and two cowards, on twelve seeds: the aggressive are in a fight
  // far more of their time; the cowards spend two fifths or more of theirs backing
  // off. Not who dies more: in this small hall a coward is run down about as often as an aggressive
  // novice is shot in his fights (12 seeds: 249 deaths against 253, each side ahead in half the
  // seeds; backing off to cover, or fighting back nearer, did not change it).
  int64_t deaths[2] = {}, frags[2] = {}, fight[2] = {}, alive[2] = {}, turned[2] = {};
  // Twelve seeds, played side by side: a frag count over four swings by block (seeds 1-4 gave the
  // cowards 78 to 72, all twelve 241 to 215 the other way).
  constexpr uint32_t kSeeds = 12;
  std::vector<fb::FightReport> reports(kSeeds);
  ge::core::parallel_bands(kSeeds, kSeeds, [&](size_t lo, size_t hi) {
    for (size_t i = lo; i < hi; i++) {
      fb::FightOptions o = duel_of_skills(static_cast<uint32_t>(i + 1), 9000);
      o.skills.assign(4, sb::AimSkill::novice);
      o.tempers = {sb::Temper::aggressive, sb::Temper::aggressive, sb::Temper::coward,
                   sb::Temper::coward};
      reports[i] = fb::run_fight(o);
    }
  });
  for (const fb::FightReport& r : reports) {
    CHECK_MSG(r.ok, r.error);
    if (!r.ok) return;
    for (const fb::FightPlayer& p : r.players) {
      const int k = p.temper == sb::Temper::aggressive ? 0 : 1;
      deaths[k] += p.deaths;
      frags[k] += static_cast<int64_t>(p.frags);
      fight[k] += p.stats.mode_commands[static_cast<int>(fb::FightMode::fight)];
      turned[k] += p.stats.mode_commands[static_cast<int>(fb::FightMode::retreat)];
      for (int m = 0; m < 4; m++) alive[k] += p.stats.mode_commands[m];
    }
  }
  std::printf(
      "aggressive: %lld frags, %lld deaths, fight %.2f; cowards: %lld frags, %lld deaths, fight "
      "%.2f, retreat %.2f\n",
      static_cast<long long>(frags[0]), static_cast<long long>(deaths[0]),
      static_cast<double>(fight[0]) / static_cast<double>(alive[0]),
      static_cast<long long>(frags[1]), static_cast<long long>(deaths[1]),
      static_cast<double>(fight[1]) / static_cast<double>(alive[1]),
      static_cast<double>(turned[1]) / static_cast<double>(alive[1]));
  // Who scores more is not claimed: with a person's hand on the mouse (ai/mouse.hpp, a novice's
  // flick landing within about 45 degrees) a novice's eagerness no longer pays in frags (12
  // seeds: 197 to the cowards' 209; with the old spring's aim 241 to 215 the other way).
  // Twice, not more: an aggressive player stands and fights within the double's range rather than
  // breaking off, so he corners the cowards (who must fight one that near) more often.
  CHECK_MSG(fight[0] * alive[1] > 2 * fight[1] * alive[0],
            "the aggressive novices were not in a fight twice the cowards' share");
  CHECK_MSG(turned[1] * 5 > alive[1] * 2,
            "the cowards spent less than two fifths of their time backing off");
}

TEST(a_fighters_match_replays_to_the_bit_and_matches_its_golden) {
  uint64_t a = 0, b = 0;
  for (int run = 0; run < 2; run++) {
    const fb::FightReport r = fb::run_fight(duel_of_skills(3, 3000));
    CHECK_MSG(r.ok, r.error);
    (run == 0 ? a : b) = r.final_digest;
  }
  CHECK_MSG(a == b, "two fighters' matches on one seed differ");
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# games/bot/q1/runs/q1_fight_run.hpp: four fighters (expert, novice, expert, "
           "novice) on the baseline mod, seed 3, 3000 frames: the last frame's digest "
           "(tests/shooters_edge_fight_test.cpp)\n";
    char line[32];
    std::snprintf(line, sizeof line, "%016llx\n", static_cast<unsigned long long>(a));
    out << line;
    std::printf("wrote %s\n", kGolden);
    return;
  }
  const auto rows = ge::test::golden_rows(kGolden);
  CHECK_MSG(rows.size() == 1 && rows[0].size() == 1,
            std::string(kGolden) + " is missing or malformed: write it with GE_GOLDEN_WRITE=1");
  if (rows.size() == 1 && rows[0].size() == 1)
    CHECK_MSG(rows[0][0] == a,
              "the fighters' match moved off its golden bits: if the fighter, the bot, the mod or "
              "the move changed on purpose, rewrite with GE_GOLDEN_WRITE=1 and say why in the PR");
}
