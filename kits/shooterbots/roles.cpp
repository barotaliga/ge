// Players' roles and the team's plan read off their tracks (roles.hpp).
//
// ge:summary player_roles' window over a track and team_plan's count of members' areas
// ge:keywords roles holding area-held team-plan camp take free window
// ge:skill shooterbots bots
// ge:test tests/shooterbots_roles_test.cpp
#include "shooterbots/roles.hpp"

#include <algorithm>

namespace ge::shooterbots {

std::vector<HeldArea> player_roles(std::span<const RolePoint> track, std::span<const KeyArea> areas,
                                   const RoleRules& rules) {
  const size_t n = track.size();
  std::vector<HeldArea> out(n, -1);
  if (n < 2 || areas.empty()) return out;
  // Each step's area (the nearest whose radius holds it, or -1), length and distance.
  std::vector<int> in(n, -1);
  for (size_t i = 0; i < n; i++) {
    float best = 0;
    for (size_t a = 0; a < areas.size(); a++) {
      const Vec3f d = track[i].origin - areas[a].centre;
      const float dd = dot(d, d), r = areas[a].radius;
      if (dd <= r * r && (in[i] < 0 || dd < best)) {
        in[i] = static_cast<int>(a);
        best = dd;
      }
    }
  }
  // Time and distance inside each area over the window, kept as the window slides.
  std::vector<double> time_in(areas.size(), 0), path_in(areas.size(), 0), kills_in(areas.size(), 0);
  size_t from = 0;  // the window's first step (step i runs from point i-1 to point i)
  const auto add = [&](size_t i, double sign) {
    const int a = in[i];
    if (a < 0 || in[i - 1] != a) return;  // only steps wholly inside one area count
    time_in[static_cast<size_t>(a)] += sign * (track[i].t - track[i - 1].t);
    path_in[static_cast<size_t>(a)] += sign * length(track[i].origin - track[i - 1].origin);
    kills_in[static_cast<size_t>(a)] += sign * std::max(0, track[i].frags - track[i - 1].frags);
  };
  for (size_t i = 1; i < n; i++) {
    add(i, 1);
    while (from + 1 < i && track[i].t - track[from].t > rules.window_s) {
      add(from + 1, -1);
      from++;
    }
    const double span = track[i].t - track[from].t;
    if (span < rules.window_s / 2) continue;
    if (rules.hold_drift > 0 &&
        length(track[i].origin - track[from].origin) / span >= rules.hold_drift)
      continue;  // leaving: not holding anything
    int best = -1;
    for (size_t a = 0; a < areas.size(); a++) {
      const double t = time_in[a];
      if (t < rules.hold_share * span) continue;
      if (rules.hold_speed > 0 && path_in[a] / t >= rules.hold_speed) continue;
      if (kills_in[a] < rules.hold_kills) continue;
      if (best < 0 || t > time_in[static_cast<size_t>(best)]) best = static_cast<int>(a);
    }
    out[i] = best;
  }
  return out;
}

TeamPlan team_plan(std::span<const HeldArea> members, int areas) {
  TeamPlan plan;
  if (members.empty() || areas <= 0) return plan;
  std::vector<int> count(static_cast<size_t>(areas), 0);
  for (const HeldArea r : members)
    if (r >= 0 && r < areas) count[static_cast<size_t>(r)]++;
  int first = -1, second = -1;
  for (int a = 0; a < areas; a++) {
    const int c = count[static_cast<size_t>(a)];
    if (c == 0) continue;
    if (first < 0 || c > count[static_cast<size_t>(first)]) {
      second = first;
      first = a;
    } else if (second < 0 || c > count[static_cast<size_t>(second)]) {
      second = a;
    }
  }
  const int holders = static_cast<int>(
      std::count_if(members.begin(), members.end(), [](HeldArea r) { return r >= 0; }));
  const int team = static_cast<int>(members.size());
  if (first >= 0 && 2 * count[static_cast<size_t>(first)] > team) {
    plan.plan = Plan::take;
    plan.area = first;
  } else if (holders >= 2 && second >= 0) {
    plan.plan = Plan::camp;
    plan.area = first;
    plan.area2 = second;
  }
  return plan;
}

}  // namespace ge::shooterbots
