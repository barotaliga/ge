// Spirits (shooters_edge/games/rtcw/client/rtcw_spirits.cpp): four about their caller, one let
// loose at the prey, the hunt and its end at a wall, whom it reaches, the gates' ghosts through
// walls.
//
// ge:summary Spirits: four circle, one is let loose, it hunts, dies at a wall, hurts; gates' ghosts
// ge:keywords rtcw rtcw_spirits spirit ghost skull zombie helga gate hunt test
// ge:skill testing
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_spirits.hpp"

namespace {

namespace cl = shooters_edge::client;
using Vec = std::array<float, 3>;

// Nothing in the way but what lies past `wall` along x.
struct Night {
  cl::RtcwSpirits spirits;
  cl::RtcwTrails trails;
  ge::core::Rng dice = ge::core::make_rng(7);
  std::vector<cl::RtcwHaunt> haunts;
  std::vector<cl::RtcwGate> gates;
  float wall = 1e6f;
  int32_t now = 1000, touches = 0;
  size_t cries = 0, gasps = 0, darks = 0, hums = 0;

  void to(int32_t until) {
    for (; now < until; now += 20) {
      cl::step_rtcw_trails(trails, {}, now, dice, [](const float(&)[3]) { return false; });
      cl::step_rtcw_spirits(
          spirits, {.haunts = haunts, .gates = gates, .eye = {500, 0, 20}}, now, dice,
          [this](const Vec& from, const Vec& to_, bool) {
            cl::RtcwSpiritMet met{.stuck = from[0] > wall, .normal = {-1, 0, 0}};
            if (!met.stuck && to_[0] > wall) met.part = (wall - from[0]) / (to_[0] - from[0]);
            return met;
          },
          trails);
      touches += static_cast<int32_t>(spirits.touches.size());
      for (const cl::RtcwEffectSound& s : spirits.heard)
        ++(std::string_view(s.name) == "helgaSpiritGasp" ? gasps : cries);
      for (const cl::RtcwSpirits::Touch& t : spirits.touches) darks += t.darkens ? 1 : 0;
      hums = std::max(hums, spirits.hums.size());
    }
  }
};

cl::RtcwHaunt zombie(bool calls) {
  cl::RtcwHaunt h{.entity = 5, .prey_entity = 0, .calls = calls, .called_ms = 1000};
  h.prey[0] = 500, h.prey[2] = 20;
  return h;
}

float strength(const cl::RtcwSpirits& s) {
  float most = 0;
  for (const cl::RtcwSpirits::Shown& one : s.shown) most = std::max(most, one.strength);
  return most;
}

TEST(rtcw_spirits_circle_and_fade_in) {
  Night n;
  n.haunts = {zombie(false)};
  n.to(1500);
  CHECK(n.spirits.shown.empty());
  n.haunts[0] = zombie(true);
  n.haunts[0].called_ms = 1500;
  n.to(1800);
  CHECK(n.spirits.shown.size() == 4);
  const float pale = strength(n.spirits);
  CHECK(n.spirits.glooms.size() == 1);
  const float dim = n.spirits.glooms.empty() ? 0 : n.spirits.glooms[0].depth;
  n.to(2500);
  CHECK(pale > 0 && strength(n.spirits) > pale);
  CHECK(dim > 0 && n.spirits.glooms.size() == 1 && n.spirits.glooms[0].depth > dim);
  for (const cl::RtcwSpirits::Shown& s : n.spirits.shown)
    CHECK(std::hypot(s.at[0], s.at[1]) <= 41 && std::fabs(s.at[2]) <= 80);
  CHECK(std::ranges::count_if(n.trails.ribbons, [](const cl::RtcwRibbon& r) {
          return r.look == cl::RtcwRibbonLook::kSpirit && r.joints.size() > 5;
        }) == 4);
}

TEST(rtcw_spirits_go_out_with_the_calling) {
  Night n;
  n.haunts = {zombie(true)};
  n.to(1800);
  n.haunts[0].calls = false;
  n.to(2800);
  CHECK(!n.spirits.shown.empty());
  n.to(4200);
  CHECK(n.spirits.shown.empty() && n.spirits.loose.empty());
  CHECK(n.spirits.glooms.empty());
}

TEST(rtcw_spirits_one_is_loosed_and_reaches_its_prey) {
  Night n;
  n.haunts = {zombie(true)};
  n.to(5000);
  CHECK(!n.spirits.loose.empty());
  n.to(9000);
  CHECK(n.touches > 0);
  // The dead caller's spirits do no harm.
  n.haunts[0].dead = true;
  n.to(9040);
  n.touches = 0;
  n.to(11000);
  CHECK(n.touches == 0);
}

TEST(rtcw_spirits_are_heard_and_only_ghosts_make_it_dark) {
  Night skulls, ghosts;
  skulls.haunts = {zombie(true)};
  ghosts.haunts = {zombie(true)};
  ghosts.haunts[0].kind = cl::RtcwSpiritKind::kGhost;
  for (Night* n : {&skulls, &ghosts}) n->to(12000);
  // Every 300 to 1400 ms.
  CHECK_MSG(skulls.cries >= 7 && skulls.cries <= 36, std::to_string(skulls.cries));
  CHECK(skulls.touches > 0 && skulls.gasps == 0 && skulls.darks == 0 && skulls.hums > 0);
  CHECK(ghosts.touches > 0 && ghosts.darks == static_cast<size_t>(ghosts.touches));
  CHECK(ghosts.gasps == ghosts.darks && ghosts.cries > 0);
  const size_t before = ghosts.cries;
  ghosts.haunts[0].calls = false;
  ghosts.to(20000);
  CHECK(ghosts.cries == before && ghosts.spirits.hums.empty());
}

TEST(rtcw_spirits_die_at_a_wall_but_a_gates_do_not) {
  Night n;
  n.wall = 200;
  n.haunts = {zombie(true)};
  n.to(12000);
  CHECK(n.touches == 0);
  for (const cl::RtcwSpirits::Loose& one : n.spirits.loose) CHECK(one.at[0] <= 200);

  Night last;
  last.wall = 200;
  cl::RtcwGate gate{.haunt = zombie(false), .turn = 3};
  gate.haunt.kind = cl::RtcwSpiritKind::kWarrior;
  gate.haunt.after_viewer = true;
  last.gates = {gate};
  last.to(1100);
  CHECK(last.spirits.loose.size() == 1);
  last.to(3400);
  // Told again and again, it is still the one.
  CHECK(last.spirits.loose.size() == 1 && last.touches > 0);
  CHECK(last.trails.ribbons.empty());
  last.gates.clear();
  last.to(7100);
  CHECK(last.spirits.loose.empty());
}

}  // namespace
