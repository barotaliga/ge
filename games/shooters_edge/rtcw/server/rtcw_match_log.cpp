// Return to Castle Wolfenstein's match log (rtcw_match_log.hpp).
//
// ge:summary Return to Castle Wolfenstein's match log lines written: clock, kills, final scores
// ge:keywords rtcw match log kill-line means-of-death clock score red blue
// ge:skill shooter
// ge:test tests/rtcw_match_log_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_log.hpp"

#include <algorithm>
#include <string>

#include "gen3/text.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_round.hpp"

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

std::string way_to_die(int32_t cause) {
  static const std::vector<std::string_view> kWords = ge::gen3::split_words(kWaysToDie);
  if (cause < 0 || size_t(cause) >= kWords.size()) return "<bad obituary>";
  return "MOD_" + std::string(kWords[size_t(cause)]);
}

}  // namespace

void rtcw_match_logs(RtcwGameRules& r, std::string_view line) {
  constexpr size_t kMinuteWidth = 3;
  if (!r.set.keeps_log || r.game.single()) return;
  const int32_t s = r.game.level_time / 1000;
  const std::string minutes = std::to_string(s / 60);
  r.match.log.append(kMinuteWidth - std::min(kMinuteWidth, minutes.size()), ' ').append(minutes);
  r.match.log.append(s % 60 < 10 ? ":0" : ":").append(std::to_string(s % 60));
  r.match.log.append(" ").append(line).append("\n");
}

void rtcw_match_logs_kill(RtcwGameRules& r, int32_t victim, int32_t killer, int32_t cause) {
  if (!r.set.keeps_log) return;
  const bool someone = size_t(killer) < r.seats.size();
  std::string line = "Kill:";
  for (const int32_t n : {killer, victim, cause}) line.append(" ").append(std::to_string(n));
  line.append(": ").append(someone ? r.seats[size_t(killer)].name : "<world>");
  line.append(" killed ").append(r.seats[size_t(victim)].name);
  line.append(" by ").append(way_to_die(cause));
  rtcw_match_logs(r, line);
}

void rtcw_match_logs_end(RtcwGameRules& r, std::string_view why) {
  constexpr size_t kMostListed = 32;
  constexpr int32_t kMostPing = 999, kTextSideScores = 6;
  if (!r.set.keeps_log) return;
  rtcw_match_logs(r, "Exit: " + std::string(why));
  rtcw_match_logs(r, "red:" + r.texts[kTextSideScores] + "  blue:" + r.texts[kTextSideScores + 1]);
  std::vector<int> ranks = rtcw_match_ranks(r);
  ranks.resize(std::min(ranks.size(), kMostListed));
  for (const int slot : ranks) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    if (seat.team == kRtcwTeamSpectator || seat.state != RtcwSeatState::kPlaying) continue;
    std::string line = "score: ";
    line.append(std::to_string(r.game.clients[size_t(slot)].persistant[kRtcwKeptScore]));
    line.append("  ping: ").append(std::to_string(std::min(seat.ping, kMostPing)));
    line.append("  client: ").append(std::to_string(slot)).append(" ").append(seat.name);
    rtcw_match_logs(r, line);
  }
}

}  // namespace shooters_edge::server
