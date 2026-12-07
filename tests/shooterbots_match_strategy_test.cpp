// The match strategy a side followed (genres/shooterbots/match_strategy.hpp): control kept is hold,
// control won back is retake, control lacked is trade or give by the frags taken, and the last
// minute of a recording has no label.
//
// ge:summary Tests match_strategies (hold, retake, trade, give, none at the end)
// ge:keywords test match-strategy hold retake trade give control
// ge:skill shooterbots testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooterbots/match_strategy.hpp"

namespace sb = ge::shooterbots;

namespace {

// A side sampled every second for `seconds`: its control and frags by time.
template <typename C, typename F>
std::vector<sb::SideMoment> side(int seconds, C control, F frags) {
  std::vector<sb::SideMoment> out;
  for (int s = 0; s <= seconds; s++) out.push_back({double(s), control(s), frags(s)});
  return out;
}

}  // namespace

TEST(control_kept_or_won_back_is_hold_or_retake) {
  const auto mine = side(200, [](int s) { return s < 100 ? 0.25f : 0.75f; }, [](int) { return 0; });
  const auto theirs =
      side(200, [](int s) { return s < 100 ? 0.75f : 0.25f; }, [](int) { return 0; });
  const std::vector<sb::MatchStrategy> got = sb::match_strategies(mine, theirs);
  CHECK(got[100] == sb::MatchStrategy::hold);
  CHECK(got[60] == sb::MatchStrategy::retake);  // lacking at 60, held from 100: the end is held
  CHECK(got[10] == sb::MatchStrategy::trade);  // the minute from 10 ends at 70: lacking, frags even
  const std::vector<sb::MatchStrategy> them = sb::match_strategies(theirs, mine);
  CHECK(them[60] == sb::MatchStrategy::trade);  // lost control, but no frags lost either
  CHECK(them[10] == sb::MatchStrategy::hold);
}

TEST(lacking_control_the_frags_say_trade_or_give) {
  const auto mine = side(120, [](int) { return 0.f; }, [](int s) { return s / 10; });
  const auto theirs = side(120, [](int) { return 1.f; }, [](int s) { return s / 20; });
  const std::vector<sb::MatchStrategy> got = sb::match_strategies(mine, theirs);
  CHECK(got[0] == sb::MatchStrategy::trade);
  CHECK(sb::match_strategies(theirs, mine)[0] == sb::MatchStrategy::hold);
  const auto losing = side(120, [](int) { return 0.f; }, [](int s) { return s / 30; });
  CHECK(sb::match_strategies(losing, theirs)[0] == sb::MatchStrategy::give);
}

TEST(the_last_minute_has_no_label) {
  const auto a = side(90, [](int) { return 0.5f; }, [](int) { return 0; });
  const std::vector<sb::MatchStrategy> got = sb::match_strategies(a, a);
  CHECK(got[30] == sb::MatchStrategy::hold);
  CHECK(got[31] == sb::MatchStrategy::none && got[90] == sb::MatchStrategy::none);
  CHECK(std::string(sb::match_strategy_name(sb::MatchStrategy::retake)) == "retake");
}
