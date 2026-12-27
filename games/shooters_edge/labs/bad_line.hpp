// A LINE MADE WORSE ON PURPOSE between one client of ours and a server on real sockets: every
// datagram, each way, meets engine/net's conditions (lost, late, swapped, sent twice, a slow
// link's queue) before it goes on. The server is any program at all and knows nothing of it; the
// same conditions inside one program are the simulated network's (net/sim_network.hpp).
//
// The words a lab's flag takes: a preset's name ("wifi", "mobile", "bad"), or what is wanted,
// comma by comma: `loss=0.1` (a share lost), `late=80` (ms each way), `jitter=20` (ms more at
// most), `swap=0.05` (a share overtaken by the ones behind it), `twice=0.05` (a share doubled),
// `kbps=64`. "" is the line as it is.
//
// ge:summary A bad line on purpose between a client and any server: datagrams lost, late, swapped
// ge:summary or doubled each way by engine/net's conditions
// ge:keywords bad-line packet-loss latency reorder duplicate conditions preset real-socket
// ge:keywords script-player bad_line_words
// ge:skill net labs
// ge:test tests/shooters_edge_gen3_script_player_test.cpp
#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "net/address.hpp"
#include "net/conditions.hpp"

namespace shooters_edge::labs {

// The conditions `words` name. False with what is wrong with them in `error`.
inline bool bad_line_words(std::string_view words, ge::net::LinkConditions& out,
                           std::string& error) {
  out = {};
  if (words.empty() || ge::net::conditions_preset(words, out)) return true;
  while (!words.empty()) {
    const size_t comma = std::min(words.find(','), words.size());
    const std::string_view one = words.substr(0, comma);
    words.remove_prefix(std::min(comma + 1, words.size()));
    const size_t is = one.find('=');
    const std::string_view name = one.substr(0, is);
    double value = 0;
    const std::string_view number = is == one.npos ? std::string_view() : one.substr(is + 1);
    const auto read = std::from_chars(number.data(), number.data() + number.size(), value);
    const bool good = !number.empty() && read.ec == std::errc() &&
                      read.ptr == number.data() + number.size() && value >= 0;
    const bool share = name == "loss" || name == "swap" || name == "twice";
    if (!good || (share && value > 1)) {
      error = "the line's '" + std::string(one) + "' is not a preset or <name>=<number>";
      return false;
    }
    if (name == "loss") {
      out.loss = value;
    } else if (name == "late") {
      out.latency_ms = value;
    } else if (name == "jitter") {
      out.jitter_ms = value;
    } else if (name == "swap") {
      out.reorder = value;
      out.reorder_ms = 40;
    } else if (name == "twice") {
      out.duplicate = value;
    } else if (name == "kbps") {
      out.bandwidth_kbps = value;
    } else {
      error = "the line has no '" + std::string(name) +
              "'; it knows loss, late, jitter, swap, twice and kbps";
      return false;
    }
  }
  return true;
}

// One way of the line: what is on it, in the order it arrives.
struct BadWay {
  ge::net::LinkState state;
  struct Held {
    int64_t at_us = 0;
    ge::net::Address other;  // who it goes to, or came from
    std::vector<uint8_t> bytes;
  };
  std::vector<Held> held;  // by arrival, equal times in the order sent
  uint64_t sent = 0, lost = 0, twice = 0;
};

struct BadLine {
  ge::net::LinkConditions conditions;
  ge::core::Rng rng{0};
  BadWay out, in;
};

// `bytes` set on one way of the line.
inline void bad_line_put(BadLine& line, BadWay& way, const ge::net::Address& other,
                         std::span<const uint8_t> bytes, int64_t now_us) {
  const ge::net::Fate fate =
      ge::net::decide(line.conditions, way.state, line.rng, now_us, bytes.size());
  way.sent++;
  way.lost += fate.copies == 0 ? 1 : 0;
  way.twice += fate.copies > 1 ? 1 : 0;
  for (int i = 0; i < fate.copies; i++) {
    const auto after =
        std::upper_bound(way.held.begin(), way.held.end(), fate.arrive_us[i],
                         [](int64_t at, const BadWay::Held& h) { return at < h.at_us; });
    way.held.insert(after, {fate.arrive_us[i], other, {bytes.begin(), bytes.end()}});
  }
}

// What has arrived on `way` by now, each handed to `take(other, bytes)`.
template <class Take>
void bad_line_take(BadWay& way, int64_t now_us, Take take) {
  size_t due = 0;
  while (due < way.held.size() && way.held[due].at_us <= now_us) due++;
  if (due == 0) return;
  const auto until = way.held.begin() + std::ptrdiff_t(due);
  const std::vector<BadWay::Held> now(std::make_move_iterator(way.held.begin()),
                                      std::make_move_iterator(until));
  way.held.erase(way.held.begin(), until);
  for (const BadWay::Held& h : now) take(h.other, std::span<const uint8_t>(h.bytes));
}

}  // namespace shooters_edge::labs
