// Quake III Arena's own bots, watched on their way to an item (`bot_unstick`; q3_brain_tricks.hpp
// says what it does). A bot waiting for a lift or opening a door is not held up. An item given up
// is avoided for a while as one just taken is, so the next choice is another.
//
// ge:summary Quake III Arena's bots: held up on the way, their feet, another way, another item
// ge:keywords q3 bot-brain bot_unstick q3_brain_tricks tricks-settings bot-stuck
// ge:keywords held-up another-way another-goal
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_tricks_test.cpp
#include <cstdint>

#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_brain_tricks.hpp"

namespace shooters_edge::server {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {
constexpr float kPush = 400;  // units a second a move asks for
constexpr float kBarWay = 8;  // seconds the way it was held up on is not taken

bool switched_on(const ge::console::Cvars& settings, const char* name) {
  const ge::console::Cvar* c = settings.find(name);
  return c != nullptr && c->number != 0;
}
}  // namespace

Q3Tricks q3_brain_tricks(const ge::console::Cvars& settings) {
  return {.walls = switched_on(settings, "bot_walls"),
          .grenades = switched_on(settings, "bot_grenades"),
          .unstick = switched_on(settings, "bot_unstick")};
}

void q3_brain_watch_way(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal, const Q3BotMoveResult& r,
                        bool near) {
  Q3SharedTricks& t = br.tricks;
  if (!t.on.unstick) return;
  const float now = q3_brain_now(br);
  int32_t time = 0, way = 0;
  float left = -1;
  if (goal.area == m.area)
    left = sh::length(goal.origin - m.origin) / kPush;
  else if (ge::gen3::aas_route(br.lib.lib->routes, m.area, &m.origin, goal.area, m.allowed, time,
                               way))
    left = static_cast<float>(time) * 0.01f;
  const bool waits =
      (r.flags & q3mr::kWaiting) != 0 || m.mood == Q3Mood::opening || m.ps.ground_entity < 0;
  const sb::HeldStep step = m.tricks.held.see(now, goal.number, m.origin, left, waits);
  const bool fresh = step.what != m.tricks.last;
  m.tricks.last = step.what;
  switch (step.what) {
    case sb::HeldDo::go:
      return;
    case sb::HeldDo::feet: {
      t.count.feet += fresh ? 1 : 0;
      const sh::Vec3f ahead =
          sh::length(r.dir) > 0 ? r.dir : sh::angle_vectors({0, m.view.y, 0}).forward;
      const auto side = static_cast<float>(step.side);
      const sh::Vec3f aside{ahead.y * side, -ahead.x * side, 0};
      ge::gen3::bot_move_in_direction(*br.lib.lib, m.move, aside + ahead * 0.5f, kPush,
                                      step.hop ? q3mv::kJump : q3mv::kWalk);
      return;
    }
    case sb::HeldDo::another_way:
      ++t.count.other_ways;
      ge::gen3::bot_avoid_this_way(m.move, now + kBarWay);
      return;
    case sb::HeldDo::another_goal:
      ++t.count.other_goals;
      if ((goal.flags & q3gfl::kItem) != 0) {
        const float leave = m.tricks.held.rules().leave;
        ge::gen3::bot_avoid_goal(m.goals, br.lib.items, goal.number, leave, now);
        m.tricks.goals.leave_goal(goal.number, now + leave);
      }
      (near ? m.near_until : m.long_until) = 0;
      return;
  }
}

}  // namespace shooters_edge::server
