// What one of the game's own bots is doing, as one line in its bot info string while
// `bot_report` is on: whether it leads its team, what it carries, and its task in words.
//
// ge:summary Quake III bots' report line: leader, carried flag or cubes, the task in words
// ge:keywords q3 bot-brain bot_report bot-info team-play debugging task-words
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/server/q3_bot_goals.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace {

// What the words after a task name: nothing, a team mate, the task's goal, the player it hunts.
enum class After : uint8_t { nothing, mate, goal, prey };

struct Words {
  Q3Task task;
  const char* said;
  After after;
};

constexpr std::array<Words, 13> kWords = {{
    {Q3Task::patrol, "patrolling", After::nothing},
    {Q3Task::help, "helping", After::mate},
    {Q3Task::accompany, "accompanying", After::mate},
    {Q3Task::defend, "defending", After::goal},
    {Q3Task::get_item, "getting item", After::goal},
    {Q3Task::kill, "killing", After::prey},
    {Q3Task::camp, "camping", After::nothing},
    {Q3Task::camp_order, "camping", After::nothing},
    {Q3Task::get_flag, "capturing flag", After::nothing},
    {Q3Task::rush_base, "rushing base", After::nothing},
    {Q3Task::return_flag, "returning flag", After::nothing},
    {Q3Task::attack_base, "attacking the enemy base", After::nothing},
    {Q3Task::harvest, "harvesting", After::nothing},
}};

// Two characters: "F " with a flag, the cubes' count in Harvester, else blank.
std::string carried(const Q3Brains& br, const Q3Mind& m) {
  const int32_t kind = br.game != nullptr ? br.game->set.game_type : 0;
  if (kind == gc::kQ3GameHarvester) {
    if (!q3_brain_carrying_cubes(br, m)) return "  ";
    char count[16];
    std::snprintf(count, sizeof(count), "%2d", std::min(m.ps.generic1, 99));
    return count;
  }
  if (kind == gc::kQ3GameCaptureTheFlag && q3_brain_carrying_flag(m)) return "F ";
  if (kind == gc::kQ3GameOneFlag && q3_brain_carrying_one_flag(br, m)) return "F ";
  return "  ";
}

std::string doing(Q3Brains& br, const Q3Mind& m) {
  const auto w = std::find_if(kWords.begin(), kWords.end(),
                              [&m](const Words& x) { return x.task == m.task.task; });
  if (w == kWords.end()) {
    Q3BotGoal top;
    const bool known = ge::gen3::bot_top_goal(m.goals, top);
    return "roaming " + (known ? ge::gen3::bot_goal_name(br.lib.items, top.number) : std::string());
  }
  std::string line = w->said;
  switch (w->after) {
    case After::mate:
      return line + " " + q3_brain_spoken_name(br, m.task.mate);
    case After::goal:
      return line + " " + ge::gen3::bot_goal_name(br.lib.items, m.task.goal.number);
    case After::prey:
      return line + " " + q3_brain_shown_name(br, m.task.goal.entity);
    case After::nothing:
      break;
  }
  return line;
}

}  // namespace

std::string q3_brain_report_line(Q3Brains& br, const Q3Mind& m) {
  const bool leads = !m.leader.empty() && q3_brain_client_named(br, m.leader) == m.client;
  return std::string("l\\") + (leads ? "L" : " ") + "\\c\\" + carried(br, m) + "\\a\\" +
         doing(br, m);
}

}  // namespace shooters_edge::server
