// A single player mission's tally and its end (rtcw_campaign.hpp).
//
// ge:summary Return to Castle Wolfenstein's mission tally and how a level is left
// ge:keywords rtcw campaign mission-stats changelevel missionfailed
// ge:skill shooter
// ge:test tests/rtcw_campaign_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign.hpp"

#include "gen3/text.hpp"
#include "gen3/words.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

#include <cstdlib>
#include <span>
#include <string>
#include <vector>

namespace shooters_edge::server {

namespace {

constexpr int32_t kAgeStepMs = 1000;  // play time grows only in longer steps
constexpr int32_t kHourMs = 3600000;
constexpr int32_t kFadeFromMs = 250;     // a fade starts this long after the ask
constexpr int32_t kLeaveFadeMs = 750;    // added to the exit time for the screen's fade
constexpr int32_t kLeaveAfterMs = 1000;  // added to the exit or failure time before leaving
constexpr int32_t kFailSeconds = 6;
constexpr int32_t kSettleMs = 1100;  // after a load, the leaving mark clears

int32_t number(const std::string& w) { return std::atoi(w.c_str()); }

// The words of a script line, on one line.
std::vector<std::string> words_of(std::string_view params) {
  std::vector<std::string> out;
  ge::gen3::WordReader r(params);
  std::string w;
  while (r.next(w, false) && !w.empty()) out.push_back(w);
  return out;
}

int32_t objectives_met(uint32_t met) {
  int32_t n = 0;
  for (int i = 0; i < kRtcwMostObjectives; ++i) n += (met >> i) & 1U;
  return n;
}

}  // namespace

void rtcw_mission_count(RtcwMission& m, const RtcwSpLevel& level, int32_t block_secrets) {
  const std::span<const ge::classic::RtcwSpItem> items = ge::classic::rtcw_sp_items();
  m.treasure = 0;
  for (const RtcwSpEntity& e : level.entities) {
    const bool item = e.item > 0 && static_cast<size_t>(e.item) < items.size();
    m.treasure +=
        item && items[static_cast<size_t>(e.item)].kind == ge::classic::kRtcwItemTreasure ? 1 : 0;
  }
  m.secrets = block_secrets;
}

void rtcw_mission_age(RtcwMission& m, int32_t time) {
  if (m.leaving != RtcwLeaving::kNone) return;
  const int32_t gap = time - m.aged_at;
  if (gap <= kAgeStepMs) return;
  m.play_ms += gap;
  m.aged_at = time;
}

std::string rtcw_mission_stats(const RtcwMission& m, bool& can_leave) {
  const int32_t seconds = m.play_ms / 1000;
  const int32_t minutes = (m.play_ms < kHourMs ? m.play_ms : m.play_ms % kHourMs) / 1000 / 60;
  const int32_t met = objectives_met(m.met);
  can_leave = met >= m.needed;
  std::string s = "s=";
  for (int32_t v : {seconds / 60 / 60, minutes, seconds % 60, met, m.needed, m.secrets_found,
                    m.secrets, m.treasure_found, m.treasure, m.attempts + 1}) {
    s += ',';
    s += std::to_string(v);
  }
  return s;
}

bool rtcw_mission_objective(RtcwMission& m, std::string_view params, bool player_alive,
                            bool& notice, std::string& fault) {
  notice = false;
  const std::vector<std::string> w = words_of(params);
  if (w.empty()) {
    fault = "an objective's number must follow";
    return true;
  }
  if (!player_alive) return false;
  const uint32_t bit = 1U << ((number(w[0]) - 1) & 31);
  if ((m.met & bit) != 0) return true;
  m.met |= bit;
  if (w.size() < 2) {
    notice = true;
  } else if (!ge::gen3::same_text(w[1], "nodisplay")) {
    fault = "only nodisplay may follow the objective's number";
  }
  return true;
}

RtcwChangeLevel rtcw_change_level_read(std::string_view params) {
  RtcwChangeLevel c;
  c.persistent = params.find(" persistent") != std::string_view::npos;
  c.silent = params.find(" silent") != std::string_view::npos;
  const size_t space = params.find(' ');
  c.map = std::string(params.substr(0, space));
  if (space != std::string_view::npos) {
    const std::string_view rest = params.substr(space + 1);
    const int32_t ms = std::atoi(std::string(rest.substr(0, rest.find(' '))).c_str());
    if (ms != 0) c.exit_ms = ms;
  }
  c.credits = ge::gen3::same_text(c.map, "gamefinished");
  return c;
}

RtcwLeave rtcw_mission_change_level(RtcwMission& m, const RtcwChangeLevel& c, bool player_alive,
                                    int32_t time, RtcwFade& fade) {
  if (!player_alive || m.leaving != RtcwLeaving::kNone) return RtcwLeave::kIgnored;
  for (int i = 0; !c.credits && i < m.needed; ++i) {
    if ((m.met & (1U << (i & 31))) == 0) return RtcwLeave::kObjectivesMissing;
  }
  fade = {time + kFadeFromMs, kLeaveFadeMs + c.exit_ms, kLeaveAfterMs + c.exit_ms,
          !c.silent && !c.credits, 0};
  m.leave_at = time + kLeaveAfterMs + c.exit_ms;
  m.leaving = c.credits ? RtcwLeaving::kCredits : RtcwLeaving::kWaiting;
  if (!c.credits) m.next_map = c.map;
  return RtcwLeave::kLeaving;
}

RtcwFade rtcw_mission_failed(RtcwMission& m, std::string_view params, int32_t time) {
  const std::vector<std::string> w = words_of(params);
  const int32_t seconds = !w.empty() ? number(w[0]) : kFailSeconds;
  const int32_t means = w.size() > 1 ? number(w[1]) : 0;
  m.leaving = RtcwLeaving::kFailed;
  m.leave_at = time + kLeaveAfterMs + seconds * 1000;
  return {time + kFadeFromMs, seconds * 1000, seconds * 1000, true, means < 0 ? 0 : means};
}

RtcwLeaveNow rtcw_mission_tick(RtcwMission& m, int32_t time) {
  if (m.leaving == RtcwLeaving::kNone) return RtcwLeaveNow::kNothing;
  if (m.leave_at == 0) {
    if (m.settle_at != 0 && m.settle_at < time) {
      m.leaving = RtcwLeaving::kNone;
      m.settle_at = 0;
    }
    return RtcwLeaveNow::kNothing;
  }
  if (m.leave_at >= time) return RtcwLeaveNow::kNothing;
  m.leave_at = 0;
  if (m.leaving == RtcwLeaving::kWaiting) {
    m.leaving = RtcwLeaving::kNextMap;
    return RtcwLeaveNow::kNextMap;
  }
  if (m.leaving == RtcwLeaving::kCredits) return RtcwLeaveNow::kCredits;
  return RtcwLeaveNow::kRestart;
}

RtcwFade rtcw_mission_fallen(RtcwMission& m, int32_t time) {
  constexpr int32_t kDarkFromMs = 2000, kDarkOverMs = 4000;
  m.leaving = RtcwLeaving::kSave;
  m.leave_at = time + kDarkFromMs + kDarkOverMs;
  return {.start = time + kDarkFromMs,
          .length = kDarkOverMs,
          .sound_ms = kDarkFromMs + kDarkOverMs,
          .music = false,
          .means = 0};
}

void rtcw_mission_entered(RtcwMission& m, int32_t time) {
  m.leaving = RtcwLeaving::kSave;
  m.leave_at = 0;
  m.settle_at = time + kSettleMs;
}

}  // namespace shooters_edge::server
