// THE CONNECTION SIGN'S TRIAL: a player on a server over one simulated link, as any of the games
// plays it, and what the poor connection's sign (hud/net_sign.hpp) says about it frame by frame.
// The client sends a move a frame; the server answers on its own frames with one packet that names
// the newest move it has, holds packets back when the player's rate is used up and says how many
// in the next one; the client records what comes into a `NetHistory` and the sign judges it. The
// link can change once on the way (a download starts, somebody walks out of the room). Everything
// runs on a virtual clock off one seed.
//
// ge:summary A player on a server over a simulated link, and what the connection sign says of it
// ge:keywords net-sign connection-warning trial simulated-link choke rate server-frame
// ge:skill net labs
// ge:test tests/hud_net_sign_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/prng.hpp"
#include "hud/net_graph.hpp"
#include "hud/net_sign.hpp"
#include "net/conditions.hpp"

namespace ge::lab {

struct NetSignPlan {
  net::LinkConditions link;  // both ways
  net::LinkConditions then;  // from `change_s` on
  double change_s = 1e9;
  double seconds = 60;
  double server_hz = 20;
  double client_hz = 72;
  size_t packet_bytes = 400;  // the server's packets; a move is 60
  double rate = 0;            // bytes a second the server may send the player; 0: no limit
  double then_rate = 0;       // the same from `change_s` on
  uint32_t seed = 1;
};

struct NetSignReport {
  int frames = 0;       // the client's, once the sign has settled
  int shown = 0;        // of those, with the sign up
  int said[6] = {};     // by hud::NetTrouble
  int shows = 0;        // how often it came up
  double first_s = -1;  // when it first did after `change_s` (or the start), seconds from it
  double last_s = -1;   // when it was last up, seconds from the same
  hud::NetTrouble end = hud::NetTrouble::none;
  hud::NetWatch watch;  // as it ended
  double shown_share() const { return frames > 0 ? static_cast<double>(shown) / frames : 0; }
};

inline NetSignReport run_net_sign(const NetSignPlan& plan) {
  struct Move {
    int64_t at_us;  // when it reaches the server
    int32_t move;
  };
  struct Packet {
    int64_t at_us;
    uint32_t seq, held;  // `held`: packets held back before this one
    int32_t move;        // the newest move the server had
  };
  core::Rng rng = core::make_rng(plan.seed);
  net::LinkState up, down;
  std::vector<Move> moves;
  std::vector<Packet> packets;
  std::vector<int64_t> sent_us;  // each move's time
  hud::NetHistory history;
  NetSignReport r;
  const double origin_s = plan.change_s < plan.seconds ? plan.change_s : 0;
  int32_t newest = -1;  // the server's newest move
  uint32_t seq = 0, seen = 0, held = 0;
  double budget = 0;
  int server_frame = 0;
  const int frames = static_cast<int>(plan.seconds * plan.client_hz);
  for (int f = 0; f < frames; f++) {
    const auto now = static_cast<int64_t>(1e6 * f / plan.client_hz);
    const double now_s = static_cast<double>(f) / plan.client_hz;
    const net::LinkConditions& link = now_s >= plan.change_s ? plan.then : plan.link;
    // The server's frames up to now.
    while (true) {
      const auto at = static_cast<int64_t>(1e6 * server_frame / plan.server_hz);
      if (at > now) break;
      server_frame++;
      for (const Move& m : moves)
        if (m.at_us <= at) newest = std::max(newest, m.move);
      std::erase_if(moves, [&](const Move& m) { return m.at_us <= at; });
      const size_t bytes = plan.packet_bytes + net::kWireOverhead;
      const double rate = now_s >= plan.change_s ? plan.then_rate : plan.rate;
      if (rate > 0) {
        budget = std::min(budget + rate / plan.server_hz, 2.0 * static_cast<double>(bytes));
        if (budget < static_cast<double>(bytes)) {
          held++;
          continue;
        }
        budget -= static_cast<double>(bytes);
      }
      const net::Fate fate = net::decide(link, down, rng, at, plan.packet_bytes);
      seq++;
      if (fate.copies > 0) packets.push_back({fate.arrive_us[0], seq, held, newest});
      held = 0;
    }
    // The client reads what has come, oldest first; one that comes after a newer one is dropped.
    std::stable_sort(packets.begin(), packets.end(),
                     [](const Packet& a, const Packet& b) { return a.at_us < b.at_us; });
    size_t read = 0;
    for (; read < packets.size() && packets[read].at_us <= now; read++) {
      const Packet& p = packets[read];
      if (p.seq <= seen) continue;
      hud::net_lost(history, p.seq - seen - 1);
      hud::net_choked(history, p.held);
      seen = p.seq;
      hud::net_arrived(
          history, p.move < 0
                       ? -1
                       : static_cast<double>(now - sent_us[static_cast<size_t>(p.move)]) / 1000.0);
    }
    packets.erase(packets.begin(), packets.begin() + static_cast<std::ptrdiff_t>(read));
    sent_us.push_back(now);
    const net::Fate fate = net::decide(link, up, rng, now, 60);
    if (fate.copies > 0) moves.push_back({fate.arrive_us[0], f});

    const bool was = r.watch.trouble != hud::NetTrouble::none;
    hud::watch_net(r.watch, history, now_s);
    const hud::NetTrouble t = r.watch.trouble;
    if (now_s < r.watch.limits.settle_s + hud::kNetWatchS) continue;
    r.frames++;
    r.said[static_cast<int>(t)]++;
    if (t == hud::NetTrouble::none) continue;
    r.shown++;
    if (!was || r.shown == 1) r.shows++;
    if (now_s >= origin_s) {
      if (r.first_s < 0) r.first_s = now_s - origin_s;
      r.last_s = now_s - origin_s;
    }
  }
  r.end = r.watch.trouble;
  return r;
}

}  // namespace ge::lab
