// engine/server/join_ping: a newcomer's ping is the time from the challenge's answer to the
// connect, a span when it was asked twice; one wholly out of sv_join_minping..sv_join_maxping is
// refused in words, one on the LAN or not measured never.
//
// ge:summary Test: the newcomer's ping over the handshake, lost packets, the limits, the LAN
// ge:keywords test sv_join_minping sv_join_maxping join_ping_heard join_ping_refusal ping-limit
// ge:skill net testing
#include <string_view>

#include "check.hpp"
#include "server/join_ping.hpp"

using namespace ge::server;
namespace gn = ge::net;

namespace {
constexpr int64_t kMs = 1000;
const gn::Address kFar = gn::ipv4(198, 51, 100, 7, 27901);
}  // namespace

TEST(the_ping_is_the_time_from_the_answer_to_the_connect) {
  JoinPings p;
  CHECK(join_ping_heard(p, kFar, 0).low_ms == -1);  // never asked
  join_ping_asked(p, kFar, 1000 * kMs);
  const PingSpan ping = join_ping_heard(p, kFar, 1180 * kMs);
  CHECK(ping.low_ms == 180 && ping.high_ms == 180);
  CHECK(join_ping_heard(p, kFar, 4180 * kMs).high_ms == 180);  // the connect sent again
  join_ping_asked(p, kFar, 9000 * kMs);                        // another try, measured afresh
  CHECK(join_ping_heard(p, kFar, 9040 * kMs).high_ms == 40);
}

TEST(a_client_that_asked_twice_is_refused_only_when_either_answer_would) {
  JoinPings p;
  join_ping_asked(p, kFar, 0);
  join_ping_asked(p, kFar, 1000 * kMs);  // the first answer was lost, or is only late
  const PingSpan ping = join_ping_heard(p, kFar, 1060 * kMs);
  CHECK(ping.low_ms == 60 && ping.high_ms == 1060);
  CHECK(join_ping_refusal({0, 150}, ping, kFar).empty());
  CHECK(join_ping_refusal({100, 0}, ping, kFar).empty());
  CHECK(!join_ping_refusal({0, 50}, ping, kFar).empty());
}

TEST(a_connect_long_after_its_answer_says_nothing_of_the_ping) {
  JoinPings p;
  join_ping_asked(p, kFar, 0);
  CHECK(join_ping_heard(p, kFar, kJoinPingStale_us + kMs).low_ms == -1);
}

TEST(a_newcomer_out_of_the_limits_is_refused_in_words) {
  CHECK(join_ping_refusal({}, {900, 900}, kFar).empty());  // off by default
  CHECK(join_ping_refusal({50, 150}, {50, 50}, kFar).empty());
  CHECK(join_ping_refusal({50, 150}, {150, 150}, kFar).empty());
  CHECK(join_ping_refusal({50, 150}, {240, 240}, kFar) ==
        "Your ping is 240 ms. This server takes players with a ping of 150 ms or less.");
  CHECK(join_ping_refusal({50, 150}, {20, 20}, kFar) ==
        "Your ping is 20 ms. This server takes players with a ping of 50 ms or more.");
  CHECK(
      join_ping_refusal({200, 100}, {20, 20}, kFar).empty());  // a floor above the top is not read
  CHECK(join_ping_refusal({50, 150}, {}, kFar).empty());       // not measured
  CHECK(join_ping_refusal({50, 0}, {1, 1}, gn::ipv4(192, 168, 1, 5, 27901)).empty());
}

TEST(a_full_book_lets_the_oldest_go) {
  JoinPings p;
  for (size_t i = 0; i <= kJoinPingsKept; ++i)
    join_ping_asked(p, gn::ipv4(198, 51, 100, 7, static_cast<uint16_t>(1000 + i)),
                    static_cast<int64_t>(i) * kMs);
  CHECK(p.asked.size() == kJoinPingsKept);
  CHECK(join_ping_heard(p, gn::ipv4(198, 51, 100, 7, 1000), 300 * kMs).low_ms == -1);
  CHECK(join_ping_heard(p, gn::ipv4(198, 51, 100, 7, 1256), 300 * kMs).low_ms == 44);
}

TEST(both_limits_are_off_unless_set) {
  for (const GameRule& r : kJoinPingRules) {
    CHECK(r.fallback == nullptr);
    CHECK(std::string_view(r.name).starts_with("sv_join_"));
  }
}
