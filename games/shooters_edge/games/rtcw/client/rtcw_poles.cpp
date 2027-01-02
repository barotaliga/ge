// See rtcw_poles.hpp.
//
// ge:summary RtCW's flagpoles: the rows of frames of their model, and when each movement began
// ge:keywords rtcw rtcw_poles flagpole frames rises flies falls client
// ge:skill shooter morph
// ge:test tests/rtcw_poles_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_poles.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"

namespace shooters_edge::client {

namespace {

constexpr int32_t kCampaignsNumber = 18;  // a pole's entity type, as the campaign counts them
constexpr int32_t kFrameMs = 66;

// Where each movement's frames begin in the model. All but the two that fly are this long and stay
// on their last one.
constexpr int32_t kShort = 15, kFlown = 211;
struct Row {
  int32_t from = 0, frames = 1;
  bool again = false;
};
constexpr std::array<Row, 9> kRows = {{
    {},                   // no cloth
    {0, kShort},          // the Axis' goes up
    {490, kShort},        // the Allies'
    {20, kFlown, true},   // the Axis' flies
    {255, kFlown, true},  // the Allies'
    {235, kShort},        // the Axis' turns into the Allies'
    {470, kShort},        // and the other way
    {510, kShort},        // the Axis' comes down
    {530, kShort},        // the Allies'
}};

int32_t frame_at(const Row& row, int32_t step) {
  return row.from + (row.again ? step % row.frames : std::min(step, row.frames - 1));
}

}  // namespace

RtcwPosed rtcw_pole_posed(int32_t movement, int32_t since_ms) {
  const bool known = movement > 0 && static_cast<size_t>(movement) < kRows.size();
  const Row& row = kRows[known ? static_cast<size_t>(movement) : 0];
  const int32_t gone = std::max(since_ms, 0), step = gone / kFrameMs;
  RtcwPosed p{.frame = frame_at(row, step + 1), .before = frame_at(row, step)};
  if (p.frame != p.before)
    p.part = 1.0f - static_cast<float>(gone % kFrameMs) / static_cast<float>(kFrameMs);
  return p;
}

int32_t rtcw_pole_from(std::span<const RtcwPole> poles, int32_t entity) {
  const auto at = std::ranges::find(poles, entity, &RtcwPole::entity);
  return at == poles.end() ? 0 : at->from_ms;
}

void rtcw_poles_seen(std::span<const ge::classic::RtcwEntityState> entities, int32_t now_ms,
                     std::vector<RtcwPole>& poles) {
  constexpr int32_t kPole = ge::classic::rtcw_mp_type(kCampaignsNumber);
  for (const ge::classic::RtcwEntityState& s : entities) {
    if (s.type != kPole) continue;
    auto at = std::ranges::find(poles, s.number, &RtcwPole::entity);
    if (at == poles.end()) {
      poles.push_back({.entity = s.number, .movement = s.frame, .from_ms = now_ms});
    } else if (at->movement != s.frame || at->from_ms > now_ms) {  // later: wound back
      at->movement = s.frame;
      at->from_ms = now_ms;
    }
  }
}

}  // namespace shooters_edge::client
