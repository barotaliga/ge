// THE SERVER'S FRAMES TIMED IN A LAB THAT PLAYS BOTS ON IT: a lab calls `tick` in place of
// `server_frame`, and `tick_report` puts what the frames cost on the lab: the mean, the median, the
// 99th percentile and the worst, on the wall clock (measured, never in the digest). The bots' own
// thinking is outside it, as it is outside a real server.
//
// With `wire` on, every datagram the server's socket sent and heard is kept, and the report holds
// their hash: two builds that say the same bytes to the same players have the same number, so a
// change meant to make the server faster and nothing else is held by it.
//
// ge:summary A lab's server frames timed on the wall clock, with a hash of every byte on the wire
// ge:keywords tick-meter server-tick server_frame wall-clock wire-hash capture lab
// ge:skill perf bots labs
// ge:test tests/bot_q2_squad_test.cpp
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "net/capture.hpp"
#include "server/server.hpp"

namespace shooters_edge::net {

struct TickMeter {
  std::vector<double> us;
  ge::net::Capture wire;
  bool keeps_wire = false;
};

inline void watch_wire(TickMeter& m, ge::net::Transport& port) {
  m.keeps_wire = true;
  m.wire = ge::net::make_capture();
  port.capture = &m.wire;
}

inline void tick(TickMeter& m, ge::server::Server& server) {
  const auto from = std::chrono::steady_clock::now();
  ge::server::server_frame(server);
  const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - from;
  m.us.push_back(took.count());
}

inline void tick_report(TickMeter& m, ge::lab::Lab& lab) {
  if (m.us.empty()) return;
  double sum = 0;
  for (const double t : m.us) sum += t;
  std::ranges::sort(m.us);
  const auto last = static_cast<double>(m.us.size() - 1);
  const auto share = [&](double at) { return m.us[static_cast<size_t>(at * last)]; };
  using ge::lab::Det;
  lab.metric("server.tick.mean", sum / static_cast<double>(m.us.size()), "us", Det::measured);
  lab.metric("server.tick.p50", share(0.5), "us", Det::measured);
  lab.metric("server.tick.p99", share(0.99), "us", Det::measured);
  lab.metric("server.tick.max", m.us.back(), "us", Det::measured);
  if (!m.keeps_wire) return;
  uint64_t hash = 14695981039346656037ull;
  for (const uint8_t b : m.wire.bytes) hash = (hash ^ b) * 1099511628211ull;
  char text[17];
  std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(hash));
  lab.note("the wire: " + std::to_string(m.wire.packets) + " datagrams, " +
           std::to_string(m.wire.bytes.size()) + " bytes with their headers, hash " + text);
}

}  // namespace shooters_edge::net
