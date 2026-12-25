// An action replay (action_replay.hpp): the moment's parts, and the head that plays them.
//
// ge:summary The parts of an action replay and the head that plays them
// ge:keywords replay action-replay plan_replay slow-motion parts head
// ge:skill replay
// ge:test tests/replay_action_replay_test.cpp
#include "replay/action_replay.hpp"

#include <algorithm>
#include <utility>

namespace ge::replay {

namespace {

constexpr double kLeast = 1e-6;  // a stretch shorter than this is none

struct Stretch {
  double from_s, to_s;
};

// The moment's window without the dull stretches between beats far apart.
std::vector<Stretch> kept_stretches(const Highlight& m, const ReplayPolicy& p, double first_s) {
  std::vector<Stretch> out;
  double from = std::max(m.from_s, first_s);
  for (size_t i = 1; i < m.beats.size(); i++) {
    const double before = m.beats[i - 1] + p.cut_hold_s, after = m.beats[i] - p.cut_lead_s;
    if (m.beats[i] - m.beats[i - 1] <= p.gap_s || after <= before) continue;
    if (before > from) out.push_back({from, before});
    from = std::max(after, first_s);
  }
  if (m.to_s > from) out.push_back({from, m.to_s});
  return out;
}

// `s` as parts: slow round each beat, the match's pace between.
void add_parts(const Stretch& s, const Highlight& m, const ReplayPolicy& p,
               std::vector<ReplayPart>& out) {
  double at = s.from_s;
  const auto add = [&](double to, double rate) {
    if (to - at <= kLeast) return;
    const bool joins = !out.empty() && out.back().rate == rate && out.back().to_s == at;
    if (joins) {
      out.back().to_s = to;
    } else {
      out.push_back({at, to, rate});
    }
    at = to;
  };
  for (const double beat : m.beats) {
    const double slow = beat - p.slow_lead_s, fast = beat + p.slow_hold_s;
    if (fast <= at || slow >= s.to_s) continue;
    add(std::min(slow, s.to_s), 1);
    add(std::min(fast, s.to_s), p.slow_rate);
  }
  add(s.to_s, 1);
}

double watched(const ReplayPart& p) { return (p.to_s - p.from_s) / p.rate; }

// The start given up until the rest fits in `most_s`.
void trim_start(std::vector<ReplayPart>& parts, double most_s) {
  double over = replay_seconds(parts) - most_s;
  size_t gone = 0;
  while (over > 0 && gone < parts.size() && watched(parts[gone]) <= over) {
    over -= watched(parts[gone++]);
  }
  parts.erase(parts.begin(), parts.begin() + static_cast<std::ptrdiff_t>(gone));
  if (over > 0 && !parts.empty()) parts[0].from_s += over * parts[0].rate;
}

}  // namespace

std::vector<ReplayPart> plan_replay(const Highlight& moment, const ReplayPolicy& policy,
                                    double first_s) {
  std::vector<ReplayPart> parts;
  for (const Stretch& s : kept_stretches(moment, policy, first_s)) {
    add_parts(s, moment, policy, parts);
  }
  if (policy.most_s > 0) trim_start(parts, policy.most_s);
  return parts;
}

double replay_seconds(const std::vector<ReplayPart>& parts) {
  double total = 0;
  for (const ReplayPart& p : parts) total += watched(p);
  return total;
}

void ReplayHead::start(std::vector<ReplayPart> plan) {
  parts = std::move(plan);
  part = 0;
  at_s = parts.empty() ? 0 : parts[0].from_s;
  cut = true;
}

ReplayStep ReplayHead::step(double wall_s) {
  ReplayStep out;
  if (std::exchange(cut, false)) out.seek_s = at_s;
  double left = wall_s;
  while (part < parts.size()) {
    const ReplayPart& p = parts[part];
    const double take = std::min(p.to_s - at_s, left * p.rate);
    out.play_s += take;
    at_s += take;
    left -= take / p.rate;
    if (at_s < p.to_s - kLeast) return out;
    part++;
    if (part == parts.size()) break;
    if (parts[part].from_s != p.to_s) {
      at_s = parts[part].from_s;
      cut = true;
      return out;
    }
    at_s = p.to_s;
  }
  out.over = true;
  return out;
}

}  // namespace ge::replay
