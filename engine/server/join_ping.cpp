// A newcomer's ping measured over the handshake and held to the limits (join_ping.hpp states the
// rule).
//
// ge:summary The book of handshakes under way, a newcomer's ping span and the refusal's words
// ge:keywords join_ping_asked join_ping_heard join_ping_refusal sv_join_minping sv_join_maxping
// ge:skill net
// ge:test tests/server_join_ping_test.cpp
#include "server/join_ping.hpp"

#include <algorithm>

#include "server/rate.hpp"

namespace ge::server {

namespace {

JoinPings::Asked* entry_of(JoinPings& p, const net::Address& from) {
  const auto at = std::find_if(p.asked.begin(), p.asked.end(),
                               [&](const JoinPings::Asked& a) { return a.from == from; });
  return at == p.asked.end() ? nullptr : &*at;
}

}  // namespace

void join_ping_asked(JoinPings& p, const net::Address& from, int64_t now_us) {
  if (JoinPings::Asked* a = entry_of(p, from)) {
    const bool over = a->heard_us >= 0 || now_us - a->last_us > kJoinPingStale_us;
    if (over) a->first_us = now_us;
    a->last_us = now_us;
    a->heard_us = -1;
    return;
  }
  const JoinPings::Asked fresh{from, now_us, now_us, -1};
  if (p.asked.size() < kJoinPingsKept) {
    p.asked.reserve(kJoinPingsKept);
    p.asked.push_back(fresh);
    return;
  }
  *std::min_element(p.asked.begin(), p.asked.end(),
                    [](const auto& a, const auto& b) { return a.last_us < b.last_us; }) = fresh;
}

PingSpan join_ping_heard(JoinPings& p, const net::Address& from, int64_t now_us) {
  JoinPings::Asked* a = entry_of(p, from);
  if (a == nullptr) return {};
  if (a->heard_us < 0) a->heard_us = now_us;
  if (a->heard_us - a->last_us > kJoinPingStale_us) return {};
  return {static_cast<int>((a->heard_us - a->last_us) / 1000),
          static_cast<int>((a->heard_us - a->first_us) / 1000)};
}

std::string join_ping_refusal(const JoinPingLimits& l, const PingSpan& ping,
                              const net::Address& from) {
  if (ping.low_ms < 0 || rate_on_lan(from)) return {};
  const auto said = [](int ms, int limit, const char* side) {
    return "Your ping is " + std::to_string(ms) + " ms. This server takes players with a ping of " +
           std::to_string(limit) + " ms or " + side + ".";
  };
  if (l.max > 0 && ping.low_ms > l.max) return said(ping.low_ms, l.max, "less");
  const bool floor = l.min > 0 && (l.max <= 0 || l.min <= l.max);
  if (floor && ping.high_ms < l.min) return said(ping.high_ms, l.min, "more");
  return {};
}

}  // namespace ge::server
