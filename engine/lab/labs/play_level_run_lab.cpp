// THE LEVEL-RUN LAB: a level played to its end with saves (engine/play/level_run.hpp), shown on the
// sample level (sample_level.hpp), which needs no game's data. The labs that play a game's own
// levels are written the same way: a LevelGame, the rules, and these tables.
//
// Three questions, each a table: does the bot get through at every skill, with saves and with only
// the one at the start; what shuts it off when its plan forgets a switch (`--plan=bE`); does a run
// begun part of the way in get through (`--from=<goal>@<x>,<y>`). The picture is the level from
// above with the saves and the deaths of the hardest skill on it.
//
// ge:summary Lab: the sample level played with saves, its deaths, what shuts a bad plan off
// ge:keywords lab level-run level saves deaths reach part-way skill sample map picture
// ge:skill labs agent-interface
// ge:test tests/play_level_run_test.cpp
#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "play/level_report.hpp"
#include "play/level_run.hpp"
#include "play/sample_level.hpp"

namespace {

namespace play = ge::play;
using ge::lab::Rgba;

constexpr int kCell = 28;  // pixels a square

Rgba ground(char c) {
  if (c == '#') return {38, 42, 52};
  if (c >= 'A' && c <= 'D') return {196, 150, 60};
  if (c >= 'a' && c <= 'd') return {90, 170, 230};
  if (c == 'E') return {90, 190, 110};
  if (c == 'f') return {236, 140, 70};
  return {226, 226, 218};
}

ge::lab::Picture from_above(const play::LevelResult& run) {
  const std::vector<std::string>& map = play::sample_level_map();
  ge::lab::Picture p = ge::lab::create_picture(static_cast<int>(map[0].size()) * kCell,
                                               static_cast<int>(map.size()) * kCell, {0, 0, 0});
  for (size_t y = 0; y < map.size(); y++) {
    for (size_t x = 0; x < map[y].size(); x++) {
      const double left = static_cast<double>(x) * kCell, top = static_cast<double>(y) * kCell;
      ge::lab::fill_rect(p, left, top, kCell - 1, kCell - 1, ground(map[y][x]));
      if (map[y][x] != '#' && map[y][x] != '.')
        ge::lab::draw_text(p, left + 9, top + 7, std::string(1, map[y][x]), {30, 30, 30}, 2);
    }
  }
  const double scale = kCell / play::SampleLevel::kSquare;
  for (const play::DeathSpot& s : play::death_spots(run.deaths, play::SampleLevel::kSquare)) {
    const double x = s.at[0] * scale, y = s.at[1] * scale;
    const std::string n = std::to_string(s.deaths);
    ge::lab::fill_disc(p, x, y, 11, {200, 40, 40});
    ge::lab::draw_text(p, x - ge::lab::text_width(n) / 2.0, y - 3, n, {255, 255, 255});
  }
  for (const auto& at : run.saved_at)
    ge::lab::draw_ring(p, at[0] * scale, at[1] * scale, 13, {40, 70, 220});
  return p;
}

// "1@352,480": a goal and a place.
bool read_start(const std::string& text, play::LevelStart& out) {
  const size_t at = text.find('@'), comma = text.find(',');
  if (at == std::string::npos || comma == std::string::npos || comma < at) return false;
  out.goal = std::atoi(text.c_str());
  out.at = {std::atof(text.c_str() + at + 1), std::atof(text.c_str() + comma + 1), 0};
  return true;
}

void run(ge::lab::Lab& lab) {
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  const std::string& plan = lab.arg("plan");
  play::LevelRules rules;
  play::LevelStart start;
  if (!lab.arg("from").empty()) {
    if (!read_start(lab.arg("from"), start)) {
      lab.fail("--from=" + lab.arg("from") + " is not <goal>@<x>,<y>",
               "next: give a goal's number and a place, such as --from=1@352,480");
      return;
    }
    rules.start = &start;
  }
  play::LevelRules only_start = rules;
  only_start.saves.every_s = only_start.saves.hurt_every_s = rules.most_s * 2;

  std::vector<std::pair<std::string, play::LevelResult>> runs;
  const std::vector<double> skills = lab.arg_nums("skills");
  for (const double skill : skills) {
    const std::string name = "skill-" + std::to_string(static_cast<int>(skill));
    play::SampleLevel game(play::sample_level_map(), plan, static_cast<int>(skill), seed);
    const play::LevelResult r = play::play_level(game, rules);
    play::SampleLevel again(play::sample_level_map(), plan, static_cast<int>(skill), seed);
    runs.emplace_back(name, r);
    runs.emplace_back(name + "-one-save", play::play_level(again, only_start));
    lab.metric(name + ".played", r.played_s, "s");
    lab.metric(name + ".played-one-save", runs.back().second.played_s, "s");
    if (r.end != play::LevelEnd::left)
      lab.fail("the bot did not get through at " + name + ": " + play::level_end_name(r.end) +
                   ", " + r.why,
               "next: run it alone with --skills and read the deaths table and the picture");
    if (skill != skills.back()) continue;
    lab.table(play::goals_table(game, r));
    lab.table(play::deaths_table(game, r, play::SampleLevel::kSquare));
    lab.shot(
        {"deaths",
         "WHERE THE BOT DIED AND WHERE IT WAS SAVED",
         "The sample level from above at the last skill asked for. Red: deaths on a square, "
         "with their number. Blue rings: saves. S start, a and b switches, A and B their "
         "doors, f flame vents, g guards, m medkits, E the exit.",
         "saves stand before each room of guards; deaths gather in the rooms, not at the start",
         {{"skill", std::to_string(static_cast<int>(skill))}, {"seed", lab.arg("seed")}}},
        from_above(r));
  }
  lab.table(play::runs_table(runs));

  play::SampleLevel shut(play::sample_level_map(), "bE", 0, seed);
  const play::LevelResult stuck = play::play_level(shut, {});
  lab.note("a plan that forgets switch a: " + stuck.why);
  lab.table(play::reach_table(stuck.reach));
  if (stuck.end != play::LevelEnd::stuck) {
    lab.fail("a plan without switch a should be stuck and ended " +
                 std::string(play::level_end_name(stuck.end)),
             "next: see the goal's clock in engine/play/level_run.cpp");
  }
}

const ge::lab::LabSpec kSpec{
    "level-run",
    ge::lab::LabKind::scenario,
    "engine",
    "engine/play/level_run.hpp",
    "agent-interface",
    "Does a bot get through a level it dies in when it goes on from saves, and what stops it?",
    {{"skills", "0,1,2,3", "how hard the guards are, each a run"},
     {"seed", "7", "the level's dice"},
     {"plan", "abE", "the switches in order, then the exit"},
     {"from", "", "begin part of the way in: <goal>@<x>,<y>"}},
    "--skills=1,2",
    run,
};
GE_LAB(kSpec);

}  // namespace
