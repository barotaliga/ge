// A match in the words of demo metadata (rtcw_match_words.hpp).
//
// ge:summary Return to Castle Wolfenstein's tables of metadata words: causes, modes, objectives
// ge:keywords rtcw demo-metadata cause-of-death weapon-names mode_name objectives holder
// ge:skill shooter replay
// ge:test tests/rtcw_metadata_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_match_words.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;
namespace md = ge::replay::metadata;

// Every weapon with the causes it kills by: its blast, its scope, one held in each hand.
struct Killer {
  std::string_view weapon;
  std::array<int8_t, 4> causes;  // 0: no more
};
constexpr std::array<Killer, 17> kKillers = {{
    {"knife", {12, 13, 14}},
    {"luger", {15, 24}},
    {"colt", {16, 25}},
    {"mp40", {17}},
    {"thompson", {18}},
    {"sten", {19}},
    {"mauser", {20}},
    {"sniper_rifle", {21}},
    {"fg42", {27, 28}},
    {"mg42", {3}},
    {"venom", {32, 33}},
    {"flamethrower", {34}},
    {"tesla", {35}},
    {"panzerfaust", {7, 29, 30}},
    {"grenade", {4, 5, 31, 38}},
    {"dynamite", {44, 45}},
    {"support_fire", {46, 49}},
}};

}  // namespace

RtcwModeWords rtcw_mode_words(int32_t game_type) {
  switch (game_type) {
    case gc::kRtcwGameStopwatch:
      return {"objective", "Stopwatch"};
    case gc::kRtcwGameCheckpoint:
      return {"checkpoint", "Checkpoint"};
    case gc::kRtcwGameCaptureHold:
      return {"hold", "Capture & Hold"};
    default:
      return {"objective", "Objective"};
  }
}

std::string_view rtcw_metadata_weapon(int32_t cause) {
  for (const Killer& k : kKillers)
    if (cause > 0 && std::ranges::count(k.causes, cause) != 0) return k.weapon;
  return {};
}

md::Round rtcw_round_told(int32_t number, double limit_minutes) {
  constexpr double kMinute = 60000;
  md::Round round;
  round.number = number;
  round.of = 2;
  if (number == 2 && limit_minutes > 0 && std::round(limit_minutes) != limit_minutes)
    round.beat_ms = std::llround(limit_minutes * kMinute);
  return round;
}

md::Objective rtcw_objective_told(const RtcwTask& task, int32_t defender) {
  const auto a_side = [](int32_t side) { return side == 0 || side == 1; };
  int32_t side = -1;  // whose task it is
  if (!a_side(defender) || (task.began == -1 && task.brief[0] == task.brief[1]))
    side = task.holder;
  else if (task.began)
    side = 1 - (a_side(*task.began) ? *task.began : defender);
  const int32_t teller = a_side(side) ? side : a_side(defender) ? 1 - defender : 0;
  md::Objective out;
  out.name = task.brief[size_t(teller)];
  if (out.name.empty()) out.name = task.brief[size_t(1 - teller)];
  if (a_side(side)) out.team = std::string(kRtcwSideWords[size_t(side)]);
  if (!task.began) return out;  // what changed before is not known
  const bool done = a_side(side) && task.holder == side;
  out.done = done;
  if (done) out.done_ms = task.changed_ms;
  return out;
}

int32_t rtcw_task_defender(int32_t game_type, int32_t defender) {
  return game_type == gc::kRtcwGameCheckpoint || game_type == gc::kRtcwGameCaptureHold ? -1
                                                                                       : defender;
}

}  // namespace shooters_edge::net
