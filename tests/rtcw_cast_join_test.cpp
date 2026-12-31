// Return to Castle Wolfenstein's character joins: the spaced tries, the line, the player, the
// four-a-frame cap and the slots.
//
// ge:summary Tests of Return to Castle Wolfenstein's character joins
// ge:keywords rtcw cast-join spawn-queue client-slot test
// ge:skill shooter
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_join.hpp"

namespace {

namespace sv = shooters_edge::server;

std::vector<sv::RtcwCastJoin> frame(sv::RtcwCastQueue& q, int32_t now, bool player_in = true) {
  std::vector<sv::RtcwCastJoin> joined;
  sv::rtcw_cast_queue_frame(q, now, player_in, joined);
  return joined;
}

}  // namespace

TEST(rtcw_cast_join_tries_are_spaced_by_the_crowd_queued_before) {
  sv::RtcwCastQueue q;
  for (int32_t n = 0; n < 7; ++n) sv::rtcw_cast_queue_add(q, 64 + n, 0);
  const int32_t want[] = {400, 400, 500, 500, 500, 600, 600};
  for (int32_t n = 0; n < 7; ++n) CHECK(q.waiting[static_cast<size_t>(n)].try_at == want[n]);
  struct Step {
    int32_t now;
    int32_t joins;
    int32_t first_slot;
  };
  const Step steps[] = {{300, 0, 0}, {400, 2, 1}, {500, 3, 3}, {600, 2, 6}};
  for (const Step& s : steps) {
    const std::vector<sv::RtcwCastJoin> j = frame(q, s.now);
    CHECK(static_cast<int32_t>(j.size()) == s.joins);
    if (!j.empty()) CHECK(j.front().slot == s.first_slot);
  }
  CHECK(q.waiting.empty());
}

TEST(rtcw_cast_join_four_a_frame_then_the_rest_a_frame_later) {
  sv::RtcwCastQueue q;
  for (int32_t n = 0; n < 6; ++n) q.waiting.push_back({64 + n, 1000});
  const std::vector<sv::RtcwCastJoin> first = frame(q, 1000);
  CHECK(first.size() == 4);
  CHECK(first.back().spawner == 67 && first.back().slot == 4);
  CHECK(q.waiting.size() == 2 && q.waiting[0].try_at == 1100);
  const std::vector<sv::RtcwCastJoin> second = frame(q, 1100);
  CHECK(second.size() == 2 && second[1].slot == 6);
}

TEST(rtcw_cast_join_waits_for_the_player_and_its_place_in_line) {
  sv::RtcwCastQueue q;
  q.waiting = {{64, 400}, {65, 400}};
  CHECK(frame(q, 400, false).empty());
  CHECK(q.waiting[0].try_at == 500 && q.waiting[1].try_at == 500);
  // A spawner below it not yet due still holds it back.
  q.waiting = {{70, 900}, {71, 500}};
  CHECK(frame(q, 500).empty());
  CHECK(q.waiting[1].try_at == 600);
}

TEST(rtcw_cast_join_with_every_slot_taken_names_no_slot) {
  sv::RtcwCastQueue q;
  q.taken.fill(true);
  q.waiting = {{64, 0}};
  const std::vector<sv::RtcwCastJoin> j = frame(q, 0);
  CHECK(j.size() == 1 && j[0].slot == -1);
  CHECK(q.waiting.empty());
}
