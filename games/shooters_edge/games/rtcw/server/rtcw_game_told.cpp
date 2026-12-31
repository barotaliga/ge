// Return to Castle Wolfenstein's event entities (rtcw_game_told.hpp).
//
// ge:summary Return to Castle Wolfenstein's event entities told, silenced and numbered
// ge:keywords rtcw event-entity temp-entity told reuse
// ge:skill shooter net
// ge:test tests/rtcw_game_harm_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/classic/match_log.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kToldMs = 1000, kRestMs = 1000;

// A number for a new one: a rested one, else one never used. With none of either left, the one
// told longest ago is cut short.
RtcwTold& take_number(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  const auto rested = [&](const RtcwTold& t) { return !t.heard && now - t.since >= kRestMs; };
  const auto free = std::find_if(r.told.begin(), r.told.end(), rested);
  if (free != r.told.end()) return *free;
  if (r.entity_count < gc::kRtcwEntityWorld)
    return r.told.emplace_back(RtcwTold{.entity = r.entity_count++});
  if (r.told.empty()) {  // the map alone fills the space: its last entity gives way
    if (r.fault.empty()) r.fault = "the map leaves no entity number for a shot to be told by";
    return r.told.emplace_back(RtcwTold{.entity = gc::kRtcwEntityWorld - 1});
  }
  // The missiles' own go last.
  return *std::min_element(r.told.begin(), r.told.end(), [](const RtcwTold& a, const RtcwTold& b) {
    return a.lent != b.lent ? b.lent : a.since < b.since;
  });
}

int32_t number_of(const RtcwGameRules& r, int32_t event) {
  return r.game.single() ? event : gc::rtcw_mp_event(event);
}

// Its entity as new, unlinked.
RtcwEnt& clear(RtcwGameRules& r, RtcwTold& told) {
  told.since = r.game.level_time;
  told.heard = true;
  told.lent = false;
  RtcwEnt& e = r.game.ents[size_t(told.entity)];
  if (e.r.linked) ge::gen3::space_unlink(r.space, e);
  const int32_t links = e.r.link_count;
  e = RtcwEnt{};
  e.r.link_count = links;
  e.s.number = told.entity;
  return e;
}

}  // namespace

RtcwEnt& rtcw_tell(RtcwGameRules& r, sh::Vec3f at, int32_t event) {
  RtcwEnt& e = clear(r, take_number(r));
  e.r.event_time = r.game.level_time;
  e.r.origin = {std::trunc(at.x), std::trunc(at.y), std::trunc(at.z)};
  e.s.type = kRtcwTypeEvents + number_of(r, event);
  for (int i = 0; i < 3; ++i) e.s.origin[i] = e.s.pos.base[i] = e.r.origin[i];
  ge::gen3::space_link(r.space, e);
  return e;
}

RtcwEnt& rtcw_borrow(RtcwGameRules& r) {
  RtcwTold& told = take_number(r);
  RtcwEnt& e = clear(r, told);
  told.lent = true;
  return e;
}

void rtcw_give_back(RtcwGameRules& r, int32_t entity) {
  for (RtcwTold& t : r.told) {
    if (t.entity != entity || !t.lent) continue;
    t.lent = t.heard = false;
    t.since = r.game.level_time;
    ge::gen3::space_unlink(r.space, r.game.ents[size_t(entity)]);
  }
}

void rtcw_tell_on(RtcwGameRules& r, RtcwEnt& e, int32_t event, int32_t parm) {
  const auto at = size_t(e.s.event_sequence++ & (gc::kRtcwMaxEvents - 1));
  e.s.events[at] = number_of(r, event);
  e.s.event_parms[at] = parm;
  e.r.event_time = r.game.level_time;
}

void rtcw_tell_player(RtcwGameRules& r, int32_t slot, int32_t event, int32_t parm) {
  gc::rtcw_add_event(r.game.clients[size_t(slot)], number_of(r, event), parm);
}

int32_t rtcw_type_of(const RtcwGameRules& r, int32_t type) {
  return r.game.single() ? type : gc::rtcw_mp_type(type);
}

void rtcw_hush(RtcwGameRules& r, RtcwEnt& e) {
  if (e.r.event_time == 0 || r.game.level_time - e.r.event_time <= kToldMs) return;
  std::fill(std::begin(e.s.events), std::end(e.s.events), 0);
  std::fill(std::begin(e.s.event_parms), std::end(e.s.event_parms), 0);
  e.s.event_sequence = 0;
  e.r.event_time = 0;
}

void rtcw_told_frame(RtcwGameRules& r) {
  for (RtcwTold& t : r.told) {
    if (!t.heard || t.lent || r.game.level_time - t.since <= kToldMs) continue;
    t.heard = false;
    t.since = r.game.level_time;
    ge::gen3::space_unlink(r.space, r.game.ents[size_t(t.entity)]);
  }
}

void rtcw_set_text(RtcwGameRules& r, int32_t n, std::string text) {
  if (r.texts[size_t(n)] == text) return;
  const int32_t player = n - rtcw_player_text(r.set.release);
  if (player >= 0 && size_t(player) < r.seats.size() && !text.empty())
    rtcw_match_logs(r, gc::log_known(player, text));
  r.texts[size_t(n)] = std::move(text);
  r.texts_changed.push_back(n);
}

void rtcw_say_text(RtcwGameRules& r, int32_t n, std::string text) {
  if (!r.game.single()) n = gc::rtcw_mp_text(n);
  if (n != 0) rtcw_set_text(r, n, std::move(text));
}

int32_t rtcw_file_number(RtcwGameRules& r, int32_t first, std::string_view name, int32_t most) {
  if (!r.game.single()) first = gc::rtcw_mp_text(first);
  for (int32_t n = 1; n < most; ++n) {
    const int32_t at = first + n;
    const std::string& text = r.texts[size_t(at)];
    if (!text.empty() && text != name) continue;
    rtcw_set_text(r, at, std::string(name));
    return n;
  }
  return 0;
}

}  // namespace shooters_edge::server
