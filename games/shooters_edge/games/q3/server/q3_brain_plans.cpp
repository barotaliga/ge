// Who does what on a team, an order each, in the flag games and Team Arena's: the team leader's
// plans (q3_brain_team.cpp gives the orders). Pure functions of the team's order, its carrier,
// where the flags are and how bold the leader is.
//
// - **Capture the flag**: by whether each flag is away from its base; the mates nearest their
//   base defend it, the farthest take the enemy's flag or keep near the team's carrier.
// - **One flag**: with the flag at the centre or dropped by the enemy, the nearest defend and the
//   farthest take it; with the team holding it, a few defend and the rest keep near the carrier;
//   with the enemy holding it, nearly all defend and one or two go to get it back.
// - **Obelisks and cubes**: the nearest defend, the farthest attack the enemy's obelisk or gather
//   cubes; a bold leader sends more out.
//
// A team of two or three has its own plan; larger, the shares are tenths of the team rounded to
// the nearest mate and capped.
//
// ge:summary Quake III Arena's bots' team leader's plans: who defends, takes, escorts, attacks
// ge:keywords q3 bot-brain team-orders team-plan ctf-orders one-flag-orders obelisk-orders
// ge:keywords harvester-orders q3_brain_flag_plan q3_brain_arena_plan
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"

namespace shooters_edge::server {

std::vector<std::pair<int32_t, Q3FlagRole>> q3_brain_flag_plan(const std::vector<int32_t>& mates,
                                                               int32_t carrier, bool own_away,
                                                               bool enemy_away, bool bold) {
  std::vector<std::pair<int32_t, Q3FlagRole>> plan;
  const auto n = static_cast<int32_t>(mates.size());
  if (n < 2) return plan;
  const auto at = [&mates](int32_t i) { return mates[static_cast<size_t>(i)]; };
  // The mate at `i`, or at `other` when the one at `i` carries the flag.
  const auto not_carrier = [&](int32_t i, int32_t other) {
    return at(i) != carrier ? at(i) : at(other);
  };
  // `tenths` of the team, to the nearest mate, at most `most`.
  const auto share = [n](int32_t tenths, int32_t most) {
    return std::min((n * tenths + 5) / 10, most);
  };
  const Q3FlagRole escort_or_take = carrier >= 0 ? Q3FlagRole::escort : Q3FlagRole::take;
  // The first `defenders` at home, the last `takers` out; the carrier skipped when `skip`.
  const auto split = [&](int32_t defenders, Q3FlagRole home, int32_t takers, Q3FlagRole out,
                         bool skip) {
    for (int32_t i = 0; i < std::min(defenders, n); ++i)
      if (!skip || at(i) != carrier) plan.emplace_back(at(i), home);
    for (int32_t i = 0; i < std::min(takers, n); ++i)
      if (!skip || at(n - i - 1) != carrier) plan.emplace_back(at(n - i - 1), out);
  };
  if (!own_away && !enemy_away) {  // both flags home
    if (n == 2) {
      split(1, Q3FlagRole::defend, 1, Q3FlagRole::take, false);
    } else if (n == 3) {
      plan = {{at(0), Q3FlagRole::defend},
              {at(1), bold ? Q3FlagRole::take : Q3FlagRole::defend},
              {at(2), Q3FlagRole::take}};
    } else if (bold) {
      split(share(4, 4), Q3FlagRole::defend, share(5, 5), Q3FlagRole::take, false);
    } else {
      split(share(5, 5), Q3FlagRole::defend, share(4, 4), Q3FlagRole::take, false);
    }
  } else if (!own_away) {  // the team holds the enemy's flag
    if (n == 2) {
      plan = {{at(0) == carrier ? at(1) : at(0), Q3FlagRole::defend}};
    } else if (n == 3) {
      plan = {{not_carrier(0, 1), Q3FlagRole::defend}, {not_carrier(2, 1), Q3FlagRole::defend}};
    } else {
      split(share(6, 6), Q3FlagRole::defend, share(3, 3), escort_or_take, true);
    }
  } else if (!enemy_away) {  // the enemy holds the team's flag
    if (n == 2) {
      plan = {{at(0), bold ? Q3FlagRole::take : Q3FlagRole::defend}, {at(1), Q3FlagRole::take}};
    } else if (n == 3) {
      plan = {{at(0), Q3FlagRole::defend}, {at(1), Q3FlagRole::take}, {at(2), Q3FlagRole::take}};
    } else if (bold) {
      split(share(2, 2), Q3FlagRole::defend, share(7, 7), Q3FlagRole::take, false);
    } else {
      split(share(3, 3), Q3FlagRole::defend, share(7, 6), Q3FlagRole::take, false);
    }
  } else if (n == 2) {  // both flags away
    plan = {{not_carrier(0, 1), Q3FlagRole::take}};
  } else if (n == 3) {
    plan = {{not_carrier(0, 1), escort_or_take}, {not_carrier(2, 1), Q3FlagRole::take}};
  } else {
    split(share(4, 4), escort_or_take, share(5, 5), Q3FlagRole::take, true);
  }
  return plan;
}

std::vector<std::pair<int32_t, Q3FlagRole>> q3_brain_arena_plan(const std::vector<int32_t>& mates,
                                                                int32_t carrier, int32_t game_type,
                                                                int32_t neutral_flag, bool bold) {
  std::vector<std::pair<int32_t, Q3FlagRole>> plan;
  const auto n = static_cast<int32_t>(mates.size());
  if (n < 2) return plan;
  const auto at = [&mates](int32_t i) { return mates[static_cast<size_t>(i)]; };
  const auto not_carrier = [&](int32_t i, int32_t other) {
    return at(i) != carrier ? at(i) : at(other);
  };
  const auto share = [n](int32_t tenths, int32_t most) {
    return std::min((n * tenths + 5) / 10, most);
  };
  const auto split = [&](int32_t defenders, int32_t out_count, Q3FlagRole out, bool skip) {
    for (int32_t i = 0; i < std::min(defenders, n); ++i)
      if (!skip || at(i) != carrier) plan.emplace_back(at(i), Q3FlagRole::defend);
    for (int32_t i = 0; i < std::min(out_count, n); ++i)
      if (!skip || at(n - i - 1) != carrier) plan.emplace_back(at(n - i - 1), out);
  };
  const bool one_flag = game_type == gc::kQ3GameOneFlag;
  const int32_t flag = one_flag ? neutral_flag : 0;
  using R = Q3FlagRole;
  if (flag == 1) {  // the team holds the flag
    const R escort_or_take = carrier >= 0 ? R::escort : R::take;
    if (n == 2) {
      plan = {{not_carrier(0, 1), bold ? R::defend : R::attack}};
    } else if (n == 3) {
      plan = {{not_carrier(0, 1), R::defend}, {not_carrier(2, 1), escort_or_take}};
    } else if (bold) {
      split(share(2, 2), share(8, 8), escort_or_take, true);
    } else {
      split(share(3, 3), share(7, 7), escort_or_take, true);
    }
  } else if (flag == 2) {  // the enemy holds it
    if (n == 2) {
      plan = {{at(0), R::defend}, {at(1), R::defend}};
    } else if (n == 3) {
      plan = {{at(0), R::defend}, {at(1), R::defend}, {at(2), bold ? R::give_back : R::defend}};
    } else if (bold) {
      split(share(7, 8), share(2, 2), R::give_back, false);
    } else {
      split(share(8, 8), share(1, 2), R::give_back, false);
    }
  } else {  // the flag at the centre or dropped; the obelisk games
    const R out = one_flag ? R::take : game_type == gc::kQ3GameHarvester ? R::harvest : R::attack;
    if (n == 2) {
      plan = {{at(0), R::defend}, {at(1), out}};
    } else if (n == 3) {
      plan = {{at(0), R::defend}, {at(1), bold ? out : R::defend}, {at(2), out}};
    } else if (bold) {
      const int32_t most = one_flag ? 6 : 7;
      split(share(3, 3), share(most, most), out, false);
    } else {
      split(share(5, 5), share(4, 4), out, false);
    }
  }
  return plan;
}

}  // namespace shooters_edge::server
