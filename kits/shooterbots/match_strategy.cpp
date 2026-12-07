// Match strategies read off the minute ahead (match_strategy.hpp).
//
// ge:summary match_strategies' walk: control now, control at the minute's end, frags traded
// ge:keywords match-strategy strategy-label hold retake trade give control
// ge:skill shooterbots
// ge:test tests/shooterbots_match_strategy_test.cpp
#include "shooterbots/match_strategy.hpp"

#include <algorithm>

namespace ge::shooterbots {

const char* match_strategy_name(MatchStrategy s) {
  switch (s) {
    case MatchStrategy::hold:
      return "hold";
    case MatchStrategy::retake:
      return "retake";
    case MatchStrategy::trade:
      return "trade";
    case MatchStrategy::give:
      return "give";
    case MatchStrategy::none:
      break;
  }
  return "none";
}

std::vector<MatchStrategy> match_strategies(std::span<const SideMoment> mine,
                                            std::span<const SideMoment> theirs,
                                            const StrategyRules& rules) {
  const size_t n = std::min(mine.size(), theirs.size());
  std::vector<MatchStrategy> out(mine.size(), MatchStrategy::none);
  size_t last = 0;  // the first moment at or past each moment's horizon, moving forward with it
  for (size_t i = 0; i < n; i++) {
    const double horizon = mine[i].t + rules.ahead_s;
    last = std::max(last, i);
    while (last < n && mine[last].t < horizon) last++;
    if (last >= n) break;  // the minute ahead is not all recorded
    double sum = 0;
    int count = 0;
    for (size_t k = last + 1; k-- > i;) {
      if (mine[k].t < horizon - rules.end_s) break;
      sum += mine[k].control;
      count++;
    }
    const bool now = mine[i].control >= 0.5f;
    const bool then = count > 0 && sum / count >= 0.5;
    if (then) {
      out[i] = now ? MatchStrategy::hold : MatchStrategy::retake;
    } else {
      const int32_t won = mine[last].frags - mine[i].frags;
      const int32_t lost = theirs[last].frags - theirs[i].frags;
      out[i] = won >= lost ? MatchStrategy::trade : MatchStrategy::give;
    }
  }
  return out;
}

}  // namespace ge::shooterbots
