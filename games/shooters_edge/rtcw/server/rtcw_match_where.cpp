// Named places and the sides' lists of their own (rtcw_match_where.hpp).
//
// ge:summary Return to Castle Wolfenstein's nearest named place in sight, and the tinfo lines
// ge:keywords rtcw match target_location location tinfo team-overlay looked-at-health
// ge:skill shooter
// ge:test tests/rtcw_match_where_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_where.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>

#include "gen3/space.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_round.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kTextUnknown = 640;  // and from the next on, a place each
constexpr size_t kMostPlaces = 191;    // before the objectives' own texts
constexpr int32_t kNamesAfterMs = 200, kToldEveryMs = 1000;

bool on_side(const RtcwSeat& s) {
  return s.state == RtcwSeatState::kPlaying &&
         (s.team == kRtcwTeamAxis || s.team == kRtcwTeamAllies);
}

void tell_names(RtcwGameRules& r) {
  if (r.match.named_told || r.match.named.empty() ||
      r.game.level_time - r.game.start_time < kNamesAfterMs)
    return;
  r.match.named_told = true;
  rtcw_set_text(r, kTextUnknown, "unknown");
  int32_t at = kTextUnknown;
  for (const RtcwNamedPlace& place : r.match.named) rtcw_set_text(r, ++at, place.words);
}

// The side's list, the same for all of it.
std::string list_of(const RtcwGameRules& r, int32_t team, const std::vector<int>& ranks) {
  constexpr int kMost = 8;
  std::string rows;
  int count = 0;
  for (const int slot : ranks) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    if (count == kMost || seat.team != team || !on_side(seat)) continue;
    const bool waits = rtcw_match_in_limbo(r, slot);
    const int32_t health = r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth];
    const RtcwMatchPlayer& f = r.match.players[size_t(slot)];
    for (const int32_t told : {int32_t(slot), f.place, waits ? 0 : std::max(health, 0),
                               r.game.ents[size_t(slot)].s.powerups, f.play_as})
      rows.append(" ").append(std::to_string(told));
    ++count;
  }
  return std::to_string(count) + rows;
}

void tell_sides(RtcwGameRules& r) {
  if (r.game.level_time - r.match.sides_told_ms <= kToldEveryMs) return;
  r.match.sides_told_ms = r.game.level_time;
  const int seats = int(r.seats.size());
  for (int slot = 0; slot < seats; ++slot)
    if (on_side(r.seats[size_t(slot)]))
      r.match.players[size_t(slot)].place = rtcw_match_place_of(r, slot);
  const std::vector<int> ranks = rtcw_match_ranks(r);
  const std::string lists[2] = {list_of(r, kRtcwTeamAxis, ranks),
                                list_of(r, kRtcwTeamAllies, ranks)};
  for (int slot = 0; slot < seats; ++slot) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    if (!on_side(seat)) continue;
    const auto looked = int32_t(seat.last.identify_client);
    const bool known = looked >= 0 && looked < seats;
    const int32_t health = known ? r.game.clients[size_t(looked)].stats[gc::kRtcwStatHealth] : 0;
    r.out.push_back({slot, "tinfo " + std::to_string(known ? looked : -1) + " " +
                               std::to_string(health) + " " +
                               lists[seat.team == kRtcwTeamAxis ? 0 : 1]});
  }
}

}  // namespace

void rtcw_match_where_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  if (r.game.single() || e.class_name != "target_location" || r.match.named.size() == kMostPlaces)
    return;
  const std::string colour(rtcw_sp_spawn_value(e.pairs, "count"));
  r.match.named.push_back({.at = {e.origin[0], e.origin[1], e.origin[2]},
                           .words = e.message,
                           .colour = std::clamp(std::atoi(colour.c_str()), 0, 7)});
}

int32_t rtcw_match_place_of(const RtcwGameRules& r, int slot) {
  const sh::Vec3f from = r.game.ents[size_t(slot)].r.origin;
  float nearest = std::numeric_limits<float>::max();
  int32_t found = 0, number = 0;
  for (const RtcwNamedPlace& place : r.match.named) {
    ++number;
    const float away = sh::length(place.at - from);
    if (away >= nearest || !ge::gen3::space_sees(r.space, from, place.at)) continue;
    nearest = away;
    found = number;
  }
  return found;
}

std::string rtcw_match_place_words(const RtcwGameRules& r, int slot) {
  const int32_t number = rtcw_match_place_of(r, slot);
  if (number == 0) return {};
  // The client puts the name in its own language, and nothing round it.
  const RtcwNamedPlace& place = r.match.named[size_t(number) - 1];
  const std::string name = "[lon]" + place.words + "[lof]";
  return place.colour == 0 ? name : "^" + std::to_string(place.colour) + name + "^7";
}

void rtcw_match_where_frame(RtcwGameRules& r) {
  tell_names(r);
  tell_sides(r);
}

}  // namespace shooters_edge::server
