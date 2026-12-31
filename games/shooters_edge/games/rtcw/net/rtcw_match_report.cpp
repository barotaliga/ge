// A finished round told (rtcw_match_report.hpp).
//
// ge:summary Return to Castle Wolfenstein's finished round as a match report and as demo metadata
// ge:keywords rtcw match-report demo_match kills by_cause winner objectives left
// ge:skill net shooter
// ge:test tests/rtcw_match_dedicated_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_match_report.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_words.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"

namespace shooters_edge::net {

namespace {

namespace sv = shooters_edge::server;
namespace md = ge::replay::metadata;
namespace g3 = ge::gen3;

constexpr size_t kTextMatch = 15, kTextObjectives = 18;
constexpr int32_t kMostObjectives = 6, kMostPing = 999;

// Neither colours nor signs no other program shows.
std::string plain(std::string_view raw) {
  std::string out;
  for (size_t i = 0; i < raw.size(); ++i) {
    if (raw[i] == '^' && i + 1 < raw.size() && raw[i + 1] != '^')
      ++i;
    else if (raw[i] >= ' ' && raw[i] < 127)
      out += raw[i];
  }
  return out;
}

int32_t round_ms(const sv::RtcwGameRules& r) {
  return std::max(r.game.level_time - r.game.start_time, 0);
}

// Everyone the round is told of, in the report's order.
std::vector<sv::RtcwMatchGone> told_of(const RtcwMpServe& serve, size_t& left_from) {
  const sv::RtcwGameRules& r = serve.rules;
  const int32_t whole = round_ms(r);
  std::vector<sv::RtcwMatchGone> all;
  for (const int slot : sv::rtcw_match_ranks(r)) {
    const auto n = size_t(slot);
    const sv::RtcwSeat& seat = r.seats[n];
    if (seat.state != sv::RtcwSeatState::kPlaying ||
        (seat.team != sv::kRtcwTeamAxis && seat.team != sv::kRtcwTeamAllies))
      continue;
    const sv::RtcwMatchPlayer& f = r.match.players[n];
    all.push_back({.name = seat.name,
                   .team = seat.team,
                   .play_as = f.play_as,
                   .score = sv::rtcw_match_points(r, slot),
                   .ping = seat.ping,
                   .played_ms = r.game.level_time - f.entered_at,
                   .bot = rtcw_is_a_bot(serve, n),
                   .tally = f.tally});
  }
  left_from = all.size();
  all.insert(all.end(), r.match.gone.begin(), r.match.gone.end());
  if (all.size() > ge::net::kReportPlayers) all.resize(ge::net::kReportPlayers);
  for (sv::RtcwMatchGone& p : all) p.played_ms = std::clamp(p.played_ms, 0, whole);
  return all;
}

// `began_ms`: when the round began in the recording.
std::vector<md::Objective> objectives_of(const sv::RtcwGameRules& r, int64_t began_ms) {
  std::vector<md::Objective> out;
  const int32_t defender = rtcw_task_defender(r.set.game_type, sv::rtcw_match_defender(r));
  const int32_t all =
      std::clamp(g3::packet_number(g3::packet_info_value(r.texts[kTextMatch], "numobjectives")), 0,
                 kMostObjectives);
  for (size_t n = 0; n < size_t(all); ++n) {
    const std::string& text = r.texts[kTextObjectives + n];
    const sv::RtcwHeld& held = r.match.held[n];
    RtcwTask task{.brief = {plain(g3::packet_info_value(text, "short_axis_desc")),
                            plain(g3::packet_info_value(text, "short_allied_desc"))},
                  .began = held.began.value_or(-1),
                  .holder = held.now};
    if (held.since_ms) task.changed_ms = began_ms + (*held.since_ms - r.game.start_time);
    if (md::Objective told = rtcw_objective_told(task, defender); !told.name.empty())
      out.push_back(std::move(told));
  }
  return out;
}

}  // namespace

bool rtcw_is_a_bot(const RtcwMpServe& serve, size_t slot) {
  return !g3::info_get(serve.rules.seats[slot].info, ge::classic::protocol::kInfoBotKey).empty() ||
         (serve.bots && slot < serve.bots->all.size() && serve.bots->all[slot].in);
}

bool rtcw_match_report(RtcwMpServe& serve, std::string_view map, ge::net::MatchReport& out) {
  sv::RtcwGameRules& r = serve.rules;
  if (!serve.running || !r.match.round.ended || r.match.round.reported) return false;
  r.match.round.reported = true;
  out.mode = rtcw_mode_words(r.set.game_type).mode;
  out.map = map;
  out.duration_ms = round_ms(r);
  for (size_t side = 0; side < kRtcwSideWords.size(); ++side)
    out.teams.push_back({.name = std::string(kRtcwSideWords[side]), .score = r.match.scores[side]});
  size_t left_from = 0;
  for (const sv::RtcwMatchGone& p : told_of(serve, left_from)) {
    ge::net::ReportPlayer& to = out.players.emplace_back();
    to.name = plain(p.name);
    to.team = kRtcwSideWords[p.team == sv::kRtcwTeamAxis ? 0 : 1];
    to.bot = p.bot;
    to.score = p.score;
    to.frags = p.tally.kills;
    to.deaths = p.tally.deaths;
    to.suicides = p.tally.suicides;
    to.team_kills = p.tally.team_kills;
    to.seconds = p.played_ms / 1000;
    to.ping_avg = p.bot ? 0 : std::clamp(p.ping, 0, kMostPing);
  }
  return true;
}

void rtcw_game_told(std::string_view mod, md::Demo& demo) {
  demo.game = "rtcw";
  if (!mod.empty() && mod != "main") demo.mod.emplace().id = std::string(mod);
}

void rtcw_match_told(const RtcwMpServe& serve, std::string_view mod, md::Demo& demo,
                     md::Match& match) {
  const sv::RtcwGameRules& r = serve.rules;
  rtcw_game_told(mod, demo);
  match.mode_name = std::string(rtcw_mode_words(r.set.game_type).name);
  if (r.match.round.limit_minutes > 0)
    match.limits.emplace().time_ms = std::llround(r.match.round.limit_minutes * 60000);
  const int32_t won = sv::rtcw_match_winner(r);
  if (won == 0 || won == 1) match.winner.emplace().team = std::string(kRtcwSideWords[size_t(won)]);
  if (r.set.game_type == ge::classic::kRtcwGameStopwatch)
    match.round = rtcw_round_told(r.match.round.number, r.match.round.limit_minutes);
  // The clock stopped where the match's end is.
  const int64_t began_ms = match.end_ms.value_or(round_ms(r)) - round_ms(r);
  if (std::vector<md::Objective> all = objectives_of(r, began_ms); !all.empty())
    match.objectives = std::move(all);
  if (!match.players) return;
  size_t left_from = 0;
  const std::vector<sv::RtcwMatchGone> everyone = told_of(serve, left_from);
  for (size_t n = 0; n < everyone.size() && n < match.players->size(); ++n) {
    const sv::RtcwMatchGone& p = everyone[n];
    md::MatchPlayer& to = (*match.players)[n];
    if (n >= left_from) to.left = true;
    if (p.play_as >= 0 && size_t(p.play_as) < kRtcwClassWords.size())
      to.role = std::string(kRtcwClassWords[size_t(p.play_as)]);
    md::Stats& did = to.stats ? *to.stats : to.stats.emplace();
    did.kills = p.tally.kills;
    did.world_deaths = p.tally.mishaps;
    for (const auto& [cause, times] : p.tally.by_cause) {
      const std::string_view name = rtcw_metadata_weapon(cause);
      if (name.empty() || !r.set.wear.empty()) continue;  // another game's weapons: unknown
      auto at = std::ranges::find(did.weapons, name, &std::pair<std::string, md::Weapon>::first);
      if (at == did.weapons.end()) at = did.weapons.insert(at, {std::string(name), md::Weapon{}});
      at->second.kills = at->second.kills.value_or(0) + times;
    }
  }
}

}  // namespace shooters_edge::net
