// A CHANGE TO A BOT, JUDGED (team_judge.hpp).
//
// ge:summary The se-team lab's judge run: the four kinds of match, their means, the head to head
// ge:keywords lab se-team judge run_judge edge_of verdict_of before after head-to-head
// ge:skill bots labs
// ge:test tests/shooters_edge_team_judge_test.cpp
#include "shooters_edge/labs/team_judge.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "shooters_edge/labs/team_set.hpp"

namespace shooters_edge::labs::se_team {

namespace {

namespace gl = ge::lab;
using ge::core::num::to_fixed;

std::string joined(const std::string& a, const std::string& b) {
  return a.empty() ? b : b.empty() ? a : a + "," + b;
}

std::vector<std::string> split(const std::string& text) {
  std::vector<std::string> out;
  for (size_t at = 0; at <= text.size();) {
    const size_t end = std::min(text.find(',', at), text.size());
    out.push_back(text.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

}  // namespace

void run_judge(gl::Lab& lab, void (*run)(gl::Lab&)) {
  const std::vector<int> seeds =
      parse_seeds(lab.arg("seeds").empty() ? std::string("1-6") : lab.arg("seeds"));
  if (seeds.empty() || !lab.arg("variants").empty()) {
    lab.fail("se-team: --judge takes seeds that read and no --variants",
             "next: --judge=+trial --seeds=1-12 (the judge makes its own variants)");
    return;
  }
  const std::string& change = lab.arg("judge");
  // The kinds of match, in the tables' order: who plays with the change.
  const std::pair<const char*, SetFlags> kinds[4] = {
      {"before", {}},
      {"after", {{"features", joined(lab.arg("features"), change)}}},
      {"red", {{"features-red", joined(lab.arg("features-red"), change)}}},
      {"blue", {{"features-blue", joined(lab.arg("features-blue"), change)}}}};
  const std::vector<std::string> maps = split(lab.arg("map"));
  std::vector<SetRun> runs;
  for (const std::string& map : maps)
    for (const auto& [name, flags] : kinds)
      for (const int seed : seeds) {
        SetFlags f = flags;
        f.emplace_back("map", map);
        f.emplace_back("sides", "1");
        runs.push_back(set_run_of(lab, name, f, seed));
      }
  play_set(lab, run, runs);

  gl::LabTable game{"before and after: everybody without " + change + ", everybody with it",
                    {"map", "", "frags", "deaths", "damage/min", "ya lying", "mh lying", "rl lying",
                     "speed", "hand outside people's"},
                    {}};
  gl::LabTable heads{"head to head: the frags a match the side with " + change + " is ahead by",
                     {"map", "matches", "ahead", "give or take", "verdict"},
                     {}};
  const size_t n = seeds.size();
  for (size_t m = 0; m < maps.size(); m++) {
    const std::string map = maps[m].empty() ? "halls" : maps[m];
    const auto at = [&](size_t kind, size_t seed) -> const SetRun& {
      return runs[(m * 4 + kind) * n + seed];
    };
    // The mean over a kind's seeds of the metrics `keys` added up; "-" when a match has none.
    const auto mean = [&](size_t kind, std::initializer_list<const char*> keys, const char* name) {
      double sum = 0;
      for (size_t k = 0; k < n; k++)
        for (const char* key : keys) {
          double v = 0;
          if (!set_value(at(kind, k), key, v)) return std::string("-");
          sum += v;
        }
      sum /= static_cast<double>(n);
      if (name != nullptr)
        lab.metric("judge." + map + "." + kinds[kind].first + "." + name, sum, "a match");
      return to_fixed(sum, 2);
    };
    for (size_t kind = 0; kind < 2; kind++)
      game.rows.push_back(
          {map, kinds[kind].first, mean(kind, {"team.red.frags", "team.blue.frags"}, "frags"),
           mean(kind, {"team.side.red.deaths", "team.side.blue.deaths"}, "deaths"),
           mean(kind, {"team.damage-per-min"}, nullptr), mean(kind, {"team.lying.ya"}, nullptr),
           mean(kind, {"team.lying.mh"}, nullptr), mean(kind, {"team.lying.rl"}, nullptr),
           mean(kind, {"team.speed-avg"}, nullptr),
           mean(kind, {"team.hand.out-of-people"}, "hand-out-of-people")});
    std::vector<double> lead[2];  // red less blue, red alone changed and blue alone
    for (size_t side = 0; side < 2; side++)
      for (size_t k = 0; k < n; k++) {
        double r = 0, b = 0;
        set_value(at(2 + side, k), "team.red.frags", r);
        set_value(at(2 + side, k), "team.blue.frags", b);
        lead[side].push_back(r - b);
      }
    const Edge e = edge_of(lead[0], lead[1]);
    lab.metric("judge." + map + ".ahead", e.mean, "frags a match");
    lab.metric("judge." + map + ".ahead-error", e.error, "frags a match");
    heads.rows.push_back({map, std::to_string(2 * n), to_fixed(e.mean, 2),
                          to_fixed(kSure * e.error, 2), verdict_of(e)});
  }
  lab.table(game);
  lab.table(heads);
  lab.note(
      "luck: within two standard errors; more seeds narrow it (four times the seeds, half "
      "the give or take)");
}

}  // namespace shooters_edge::labs::se_team
