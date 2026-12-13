// Quake III Arena's own bots taking a detour on their way to the enemy's base in Team Arena's
// games with a middle (q3_aas_detours.hpp finds the spots).
//
// - **The spots**: once a map, for each side, up to 32 detour spots on the routes from the middle
//   (the neutral flag, or the neutral obelisk) to that side's base (its flag, or its obelisk);
//   capture the flag has them only on a map with a neutral flag.
// - **Taken**: a bot that starts taking the flag, carrying it home, fetching its own, attacking
//   the enemy's base or gathering cubes picks one of the spots before the enemy's base at random
//   (carrying the flag home in capture the flag only when it took the flag at the enemy's base).
// - **Walked**: it heads for the spot until it is less than 0.2 s from it, then for the task's own
//   goal.
//
// ge:summary Quake III Arena's bots' detours on the way to the enemy's base in Team Arena's games
// ge:keywords q3 bot-brain team-arena detour alternative-route alt-route-goal
// ge:keywords q3_brain_pick_detour q3_brain_detour
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/server/q3_aas_detours.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"
#include "shooters_edge/q3/server/q3_bot_goals.hpp"
#include "shooters_edge/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

constexpr size_t kMostSpots = 32;
constexpr int32_t kThereWithin = 20;       // hundredths of a second from the spot: reached
constexpr float kTakenAtBaseWithin = 128;  // units from the enemy's flag

bool detour_task(Q3Task t) {
  return t == Q3Task::get_flag || t == Q3Task::rush_base || t == Q3Task::return_flag ||
         t == Q3Task::attack_base || t == Q3Task::harvest;
}

// The middle the spots are found from (false: the game has none).
bool middle_goal(const Q3Brains& br, Q3BotGoal& goal) {
  const int32_t type = br.game->set.game_type;
  std::string_view name;
  if (type == gc::kQ3GameCaptureTheFlag || type == gc::kQ3GameOneFlag) name = br.arms.neutral_flag;
  if (type == gc::kQ3GameObelisk || type == gc::kQ3GameHarvester) name = br.arms.obelisks[2];
  return !name.empty() && q3_bot_level_item_goal(br.lib.items, -1, name, goal) >= 0 &&
         goal.area > 0;
}

void find_spots(Q3Brains& br) {
  if (br.detours_map == br.map_start) return;
  br.detours_map = br.map_start;
  for (auto& side : br.detours) side.clear();
  Q3BotGoal middle, base;
  if (br.game == nullptr || !br.game->set.team_arena || !br.lib.lib || !middle_goal(br, middle))
    return;
  for (int32_t side = 0; side < 2; ++side)
    if (q3_brain_base_goal(br, side, base))
      br.detours[static_cast<size_t>(side)] = q3_aas_detours(
          br.lib.lib->routes, middle.origin, middle.area, base.area, q3tfl::kDefault, kMostSpots);
}

}  // namespace

void q3_brain_pick_detour(Q3Brains& br, Q3Mind& m) {
  m.task.detour = {};
  m.task.detour_reached_at = 0;
  if (!detour_task(m.task.task) || br.game == nullptr) return;
  find_spots(br);
  const int32_t side = q3_brain_side(br, m);
  if (side < 0) return;
  const auto& spots = br.detours[static_cast<size_t>(1 - side)];
  if (spots.empty()) return;
  auto pick = static_cast<size_t>(q3_brain_random(br) * static_cast<float>(spots.size()));
  if (pick >= spots.size()) pick = spots.size() - 1;
  Q3BotGoal& d = m.task.detour;
  d.area = spots[pick].area;
  d.origin = spots[pick].origin;
  d.mins = {-8, -8, -8};
  d.maxs = {8, 8, 8};
}

void q3_brain_skip_detour_unless_at_base(Q3Brains& br, Q3Mind& m) {
  const int32_t side = q3_brain_side(br, m);
  Q3BotGoal flag;
  if (side >= 0 && q3_brain_flag_goal(br, 1 - side, flag) &&
      sh::length(m.origin - flag.origin) < kTakenAtBaseWithin)
    return;
  m.task.detour = {};
}

Q3TaskGoal q3_brain_detour(Q3Brains& br, Q3Mind& m, Q3TaskGoal toward, Q3BotGoal& goal) {
  Q3TaskState& t = m.task;
  if (toward != Q3TaskGoal::go || !detour_task(t.task) || t.detour.area == 0 ||
      t.detour_reached_at != 0)
    return toward;
  const int32_t time = q3_brain_travel_time(br, m, t.detour.area);
  if (time > 0 && time < kThereWithin) t.detour_reached_at = q3_brain_now(br);
  goal = t.detour;
  return Q3TaskGoal::go;
}

}  // namespace shooters_edge::server
