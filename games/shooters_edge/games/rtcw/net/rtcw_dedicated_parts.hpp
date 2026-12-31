// WHAT THE CAMPAIGN'S SERVER AND A MATCH'S HAVE IN COMMON, over either served level: who is in,
// what it printed, everyone let go.
//
// ge:summary The parts both of Return to Castle Wolfenstein's server games are made of
// ge:keywords rtcw server-game people let-go goodbye printed-lines
// ge:skill net
// ge:test tests/rtcw_dedicated_test.cpp
#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "gen3/server_end.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"

namespace shooters_edge::net {

template <RtcwRelease R>
int rtcw_people(const RtcwServe<R>& serve) {
  const auto& slots = serve.host.end.slots;
  return static_cast<int>(std::count_if(slots.begin(), slots.end(), [](const auto& slot) {
    return slot.state >= ge::gen3::SlotState::connected;
  }));
}

// What the served level printed, a line each, moved to `said`.
template <RtcwRelease R>
void rtcw_take_printed(RtcwServe<R>& serve, std::vector<std::string>& said) {
  std::string& text = serve.printed;
  for (size_t at = 0; at < text.size();) {
    const size_t stop = std::min(text.find('\n', at), text.size());
    if (stop > at) said.push_back(text.substr(at, stop - at));
    at = stop + 1;
  }
  text.clear();
}

template <RtcwRelease R>
void rtcw_let_all_go(RtcwServe<R>& serve, const std::string& why) {
  auto& end = serve.host.end;
  for (size_t n = 0; n < end.slots.size(); n++)
    if (end.slots[n].state >= ge::gen3::SlotState::connected)
      ge::gen3::server_drop(end, static_cast<int>(n), why);
}

// The server's last word as it ends, sent before the port closes.
template <RtcwRelease R>
void rtcw_say_goodbye(RtcwServe<R>& serve, const std::string& reason, bool restart) {
  rtcw_let_all_go(serve, !reason.empty() ? reason : restart ? "Server restarted" : "Server quit");
  gen3_host_flush(serve.host, std::max<int64_t>(serve.last_us, 0));
}

}  // namespace shooters_edge::net
