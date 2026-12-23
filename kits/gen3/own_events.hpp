// A PLAYER'S OWN EVENTS, EACH FELT ONCE. A shot, a step, a landing or a pickup is raised by the
// move itself, so the run ahead (gen3/run_ahead.hpp) raises it the moment the key goes down, and
// the server's answer brings the same one again a round trip later. The state counts what was
// raised (`event_sequence`) and still holds the newest few (`events`, `event_parms`), so one
// record says which count was handed out ahead and as what:
//
// - **Ahead** (`own_events_ahead`): what a guess raised past the server's count, each once however
//   often the guess is made again. A guess that raises another event at a count already told (the
//   replay went another way) is told too.
// - **Answered** (`own_events_answered`): what the server raised past its last answer, less what
//   was told ahead. An answer other than the guess is news and is told.
// - **A count that fell** is another life's or another player's: nothing of it is old news.
//
// The game hands in what of an event's number says which event it is (`bits` cleared: a flip bit
// two events in a row differ by) and hears of each by `tell(event, parm)`. Event 0 is none.
// Two events with one number and other parms count as the same: a guess of a fall's worth or of
// a surface may be a little off, and is not worth hearing twice.
//
// ge:summary A player's own events felt once: told off the run ahead, news only when answered else
// ge:keywords own-events run-ahead prediction hear-ahead felt-at-once event-sequence shot step
// ge:keywords landing pickup own_events_ahead own_events_answered told-once
// ge:skill gen3 net
// ge:test tests/gen3_run_ahead_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace ge::gen3 {

struct OwnEvents {
  static constexpr size_t kKept = 16;     // told ahead and remembered: a long round trip's worth
  int32_t answered = 0;                   // the server's count as last read
  int32_t ahead_to = 0;                   // the count past the last one told ahead
  std::array<int32_t, kKept> ahead = {};  // those told ahead, by their count
};

namespace own_events_detail {

// The events of `ps` from the count `from` on that it still holds, as `each(count, event, parm)`.
template <class PlayerState, class Each>
void each_from(const PlayerState& ps, int32_t from, int32_t bits, Each&& each) {
  constexpr auto kHeld = int32_t(std::size(decltype(ps.events){}));
  static_assert((kHeld & (kHeld - 1)) == 0, "the state's events are kept by the count's low bits");
  for (int32_t n = std::max(from, ps.event_sequence - kHeld); n < ps.event_sequence; n++) {
    const auto slot = size_t(n & (kHeld - 1));
    if (const int32_t event = ps.events[slot] & ~bits; event != 0)
      each(n, event, ps.event_parms[slot]);
  }
}

}  // namespace own_events_detail

// What the guess `ps` raised that nobody has heard of; how many were told.
template <class PlayerState, class Tell>
int own_events_ahead(OwnEvents& o, const PlayerState& ps, int32_t bits, Tell&& tell) {
  int told = 0;
  own_events_detail::each_from(ps, o.answered, bits, [&](int32_t n, int32_t event, int32_t parm) {
    int32_t& kept = o.ahead[size_t(n) % OwnEvents::kKept];
    if (n < o.ahead_to && kept == event) return;
    kept = event;
    tell(event, parm);
    told++;
  });
  o.ahead_to = std::max(o.ahead_to, ps.event_sequence);
  return told;
}

// What the server's `ps` raised that was not told ahead; how many were told.
template <class PlayerState, class Tell>
int own_events_answered(OwnEvents& o, const PlayerState& ps, int32_t bits, Tell&& tell) {
  if (ps.event_sequence < o.answered) {
    o.answered = ps.event_sequence;
    o.ahead_to = std::min(o.ahead_to, ps.event_sequence);
  }
  int told = 0;
  own_events_detail::each_from(ps, o.answered, bits, [&](int32_t n, int32_t event, int32_t parm) {
    if (n < o.ahead_to && o.ahead[size_t(n) % OwnEvents::kKept] == event) return;
    tell(event, parm);
    told++;
  });
  o.answered = ps.event_sequence;
  return told;
}

}  // namespace ge::gen3
