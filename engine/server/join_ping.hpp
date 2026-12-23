// THE PING A NEWCOMER MAY HAVE (`sv_join_minping`, `sv_join_maxping`), the same rule for every
// game's server: someone too far away is refused before they take a seat, and so is someone too
// near for a server meant for far players. Both are off unless a server sets them.
//
// - THE MEASURE: a connect starts with a question the server answers (its challenge) and the
//   connect that comes back. `join_ping_asked` is called as the answer is sent, `join_ping_heard`
//   as the connect arrives, and the time between is the ping, the server's own frame included.
// - A SPAN, NOT A NUMBER (`PingSpan`): a client that asked twice before its connect came may be
//   answering either, so the ping lies between the last answer's time and the first's. A newcomer
//   is refused only when the whole span is out of the limits: a lost packet refuses nobody.
// - NOT KNOWN, NOT REFUSED: no answer on record (the book is full, or `kJoinPingStale_us` went
//   by) lets the newcomer in. The limits sort players; they are no guard against a made-up client.
// - NEVER HELD TO THEM: a client on the server's own network (`rate_on_lan`). The game leaves out
//   whom it knows better: one taking back the seat its address holds, a VIP, a spectator.
// - A connect sent again gets the answer the first one got; a question asked again starts anew, so
//   a player refused once is measured afresh the next time.
//
// ge:summary sv_join_minping and sv_join_maxping: a newcomer refused by the handshake's round trip
// ge:keywords sv_join_minping sv_join_maxping ping-limit join-ping newcomer admission
// ge:keywords handshake-round-trip challenge join_ping_asked join_ping_heard join_ping_refusal
// ge:skill net
// ge:test tests/server_join_ping_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "server/server.hpp"

namespace ge::server {

inline constexpr GameRule kJoinPingRules[] = {
    {"sv_join_minping", "The lowest ping a newcomer may have, in milliseconds.", nullptr,
     "0: any (the default); 1..N: a newcomer below it is refused, one on the server's own network "
     "never",
     true, "sv_join_maxping"},
    {"sv_join_maxping", "The highest ping a newcomer may have, in milliseconds.", nullptr,
     "0: any (the default); 1..N: a newcomer above it is refused, one on the server's own network "
     "never",
     true, "sv_join_minping"},
};

struct JoinPingLimits {
  int min = 0;  // sv_join_minping (0: none); not read when above `max`
  int max = 0;  // sv_join_maxping (0: none)
};

// What is known of a newcomer's ping, whole milliseconds; -1 nothing.
struct PingSpan {
  int low_ms = -1;
  int high_ms = -1;
};

inline constexpr size_t kJoinPingsKept = 256;
inline constexpr int64_t kJoinPingStale_us = 10'000'000;

// The questions answered of late, one entry an address; the oldest makes room.
struct JoinPings {
  struct Asked {
    net::Address from;
    int64_t first_us = 0;
    int64_t last_us = 0;
    int64_t heard_us = -1;  // its connect's first arrival; -1 not yet
  };
  std::vector<Asked> asked;
};

void join_ping_asked(JoinPings& p, const net::Address& from, int64_t now_us);
PingSpan join_ping_heard(JoinPings& p, const net::Address& from, int64_t now_us);
// The newcomer's line when `ping` is out of `l`; empty when they may come in.
std::string join_ping_refusal(const JoinPingLimits& l, const PingSpan& ping,
                              const net::Address& from);

}  // namespace ge::server
