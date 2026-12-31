// Return to Castle Wolfenstein's match log (rtcw_match_log.hpp).
//
// ge:summary Return to Castle Wolfenstein's match log lines written: clock, kills, final scores
// ge:keywords rtcw match log kill-line means-of-death clock score red blue
// ge:skill shooter
// ge:test tests/rtcw_match_log_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "gen3/text.hpp"
#include "shooters_edge/classic/match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

namespace shooters_edge::server {

namespace {

// The log's word for each way to die, in the order of their numbers.
constexpr std::string_view kWaysToDie =
    "UNKNOWN SHOTGUN GAUNTLET MACHINEGUN GRENADE GRENADE_SPLASH ROCKET ROCKET_SPLASH RAILGUN "
    "LIGHTNING BFG BFG_SPLASH KNIFE KNIFE2 KNIFE_STEALTH LUGER COLT MP40 THOMPSON STEN MAUSER "
    "SNIPERRIFLE GARAND SNOOPERSCOPE SILENCER AKIMBO BAR FG42 FG42SCOPE PANZERFAUST "
    "ROCKET_LAUNCHER GRENADE_LAUNCHER VENOM VENOM_FULL FLAMETHROWER TESLA SPEARGUN SPEARGUN_CO2 "
    "GRENADE_PINEAPPLE CROSS MORTAR MORTAR_SPLASH KICKED GRABBER DYNAMITE DYNAMITE_SPLASH "
    "AIRSTRIKE SYRINGE AMMO ARTY WATER SLIME LAVA CRUSH TELEFRAG FALLING SUICIDE TARGET_LASER "
    "TRIGGER_HURT GRAPPLE EXPLOSIVE POISONGAS";

constexpr std::string_view kNobody = "<world>";

std::string way_to_die(int32_t cause) {
  static const std::vector<std::string_view> kWords = ge::gen3::split_words(kWaysToDie);
  if (cause < 0 || size_t(cause) >= kWords.size()) return "<bad obituary>";
  return "MOD_" + std::string(kWords[size_t(cause)]);
}

}  // namespace

void rtcw_match_logs(RtcwGameRules& r, std::string_view line) {
  if (!r.set.keeps_log || r.game.single()) return;
  gc::log_line(r.match.log, r.game.level_time, line);
}

void rtcw_match_logs_kill(RtcwGameRules& r, int32_t victim, int32_t killer, int32_t cause) {
  if (!r.set.keeps_log) return;
  const bool someone = size_t(killer) < r.seats.size();
  rtcw_match_logs(r, gc::log_kill({.killer = killer,
                                   .victim = victim,
                                   .means = cause,
                                   .killer_name = someone ? r.seats[size_t(killer)].name : kNobody,
                                   .victim_name = r.seats[size_t(victim)].name,
                                   .means_name = way_to_die(cause)}));
}

void rtcw_match_logs_end(RtcwGameRules& r, std::string_view why) {
  constexpr size_t kMostListed = 32;
  constexpr size_t kTextSideScores = 6;
  constexpr int32_t kMostPing = 999;
  if (!r.set.keeps_log) return;
  const auto score = [&](size_t side) {
    return std::atoi(r.texts[kTextSideScores + side].c_str());
  };
  rtcw_match_logs(r, gc::log_over(why));
  rtcw_match_logs(r, gc::log_side_scores(score(0), score(1)));
  std::vector<int> ranks = rtcw_match_ranks(r);
  ranks.resize(std::min(ranks.size(), kMostListed));
  for (const int slot : ranks) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    if (seat.team == kRtcwTeamSpectator || seat.state != RtcwSeatState::kPlaying) continue;
    const int32_t points = r.game.clients[size_t(slot)].persistant[kRtcwKeptScore];
    rtcw_match_logs(r, gc::log_score(points, std::min(seat.ping, kMostPing), slot, seat.name));
  }
}

}  // namespace shooters_edge::server
