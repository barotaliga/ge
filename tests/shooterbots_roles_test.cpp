// Players' roles and the team's plan (kits/shooterbots/roles.hpp): a player waiting slowly at
// an area holds it, one running through it or barely seen does not, and members' roles add up to
// camp, take or free.
//
// ge:summary Tests player_roles (held, passed through, too early) and team_plan (camp, take)
// ge:keywords test roles holding team-plan camp take free
// ge:skill shooterbots testing
#include <vector>

#include "check.hpp"
#include "core/libm/libm.hpp"
#include "shooterbots/roles.hpp"

namespace sb = ge::shooterbots;

namespace {

const std::vector<sb::KeyArea> kAreas = {{"ra", {0, 0, 0}, 384}, {"rl", {2000, 0, 0}, 384}};

// A track at 10 points a second: `f(t)` the place.
template <typename F>
std::vector<sb::RolePoint> track(double seconds, F f) {
  std::vector<sb::RolePoint> out;
  for (int i = 0; i <= static_cast<int>(seconds * 10); i++) {
    const double t = i / 10.0;
    out.push_back({t, f(t)});
  }
  return out;
}

}  // namespace

TEST(a_player_pacing_slowly_at_ra_holds_it) {
  // Walking a 200-unit line back and forth at 100 u/s beside the armour.
  const auto t = track(60, [](double s) {
    const double k = s - 4.0 * static_cast<int>(s / 4.0);
    const float x = static_cast<float>(k < 2 ? 100 * k : 400 - 100 * k);
    return ge::shooter::Vec3f{x, 0, 0};
  });
  const std::vector<sb::HeldArea> r = sb::player_roles(t, kAreas);
  CHECK(r[50] == -1);    // 5 s in: too little seen
  CHECK(r.back() == 0);  // ra
}

TEST(a_player_running_between_the_areas_holds_neither) {
  // 2000 units each way at 320 u/s.
  const auto t = track(60, [](double s) {
    const double period = 2 * 2000.0 / 320.0;
    const double k = s - period * static_cast<int>(s / period);
    const double x = k < period / 2 ? 320 * k : 4000 - 320 * k;
    return ge::shooter::Vec3f{static_cast<float>(x), 0, 0};
  });
  const std::vector<sb::HeldArea> r = sb::player_roles(t, kAreas);
  for (const sb::HeldArea x : r) CHECK(x == -1);
}

TEST(members_roles_add_up_to_the_teams_plan) {
  const std::vector<sb::HeldArea> camp = {0, 1, -1, -1};
  sb::TeamPlan p = sb::team_plan(camp, 2);
  CHECK(p.plan == sb::Plan::camp);
  CHECK((p.area == 0 && p.area2 == 1) || (p.area == 1 && p.area2 == 0));
  const std::vector<sb::HeldArea> take = {1, 1, 1, -1};
  p = sb::team_plan(take, 2);
  CHECK(p.plan == sb::Plan::take && p.area == 1);
  const std::vector<sb::HeldArea> free = {-1, 0, -1, -1};
  CHECK(sb::team_plan(free, 2).plan == sb::Plan::free);
}

TEST(a_holder_drifts_little_and_kills_inside_the_area) {
  // Circling ra at 300 u/s (a 200-unit circle): fast, yet he ends where he began; a kill every 8 s.
  const auto circling = track(60, [](double s) {
    const double a = s * 1.5;
    return ge::shooter::Vec3f{static_cast<float>(200 * ge::core::libm::cos(a)),
                              static_cast<float>(200 * ge::core::libm::sin(a)), 0};
  });
  std::vector<sb::RolePoint> killing = circling;
  for (sb::RolePoint& p : killing) p.frags = static_cast<int32_t>(p.t / 8);
  sb::RoleRules drift;
  drift.hold_drift = 60;
  CHECK(sb::player_roles(circling, kAreas, drift)[400] == 0);  // circling is holding
  // Standing at ra 10 s, then running off at 200 u/s: 6 s later still most of the window at ra,
  // but 1,200 units from where he was 16 s before.
  const auto leaving = track(40, [](double s) {
    return ge::shooter::Vec3f{static_cast<float>(s < 10 ? 0 : 200 * (s - 10)), 0, 0};
  });
  CHECK(sb::player_roles(leaving, kAreas)[160] == 0);          // near enough by time alone
  CHECK(sb::player_roles(leaving, kAreas, drift)[160] == -1);  // but leaving
  sb::RoleRules kills;
  kills.hold_kills = 1;
  CHECK(sb::player_roles(circling, kAreas, kills)[400] == -1);  // no kills: not holding
  CHECK(sb::player_roles(killing, kAreas, kills)[400] == 0);
}
