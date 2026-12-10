// The where head (kits/shooterbots/where.hpp): the view lays out each kind's distance, mates and
// standing within, then the one-hots, as the trainer reads them; a net trained on another view is
// refused; the pick is the best score, with its share.
//
// ge:summary Tests where_view's layout, where_net_fits and where_pick
// ge:keywords test where-head where_view where_pick
// ge:skill shooterbots testing
#include <array>

#include "check.hpp"
#include "shooterbots/where.hpp"

namespace sb = ge::shooterbots;

TEST(the_where_view_lays_out_kinds_then_one_hots) {
  sb::WhereSeen s;
  s.distance.fill(-1);
  s.distance[0] = 1024;  // ra
  s.mates[2] = 2;        // rl held by two mates
  s.within[0] = true;
  s.held = 0;
  s.plan = 2;
  s.plan_kind = sb::kWhereRoam;
  std::array<float, sb::kWhereInputs> v{};
  sb::where_view(s, v);
  CHECK(sb::kWhereInputs == 45);
  CHECK(v[0] == 0.5f && v[1] == 0.f && v[2] == 1.f);  // ra: half of 2048 away, within
  CHECK(v[3] == 2.f);                                  // ya: none on the map
  CHECK(v[7] == 0.5f);                                 // rl: two mates of four
  CHECK(v[24] == 1.f);                                 // holds ra
  CHECK(v[33 + 2] == 1.f);                             // the plan is camp
  CHECK(v[36 + 8] == 1.f);                             // with no area
  float sum = 0;
  for (size_t i = 24; i < v.size(); i++) sum += v[i];
  CHECK(sum == 3.f);  // one hot in each of the three
}

TEST(the_where_pick_is_the_best_score_and_only_on_its_own_view) {
  // One layer: answer k scores input 2 (ra within) for ra, and a bias for roaming.
  sb::Net net;
  net.view_version = sb::kWhereViewVersion;
  net.inputs = sb::kWhereInputs;
  sb::NetLayer l;
  l.inputs = sb::kWhereInputs;
  l.outputs = sb::kWhereOutputs;
  l.weights.assign(static_cast<size_t>(l.inputs) * l.outputs, 0.f);
  l.biases.assign(l.outputs, 0.f);
  l.weights[2] = 5.f;               // ra's answer from "within ra"
  l.biases[sb::kWhereRoam] = 1.f;  // else roam
  net.layers.push_back(l);
  CHECK(sb::where_net_fits(net));
  sb::NetScratch scratch;
  sb::WhereSeen s;
  s.distance.fill(-1);
  float share = 0;
  CHECK(sb::where_pick(net, s, scratch, &share) == sb::kWhereRoam);
  s.within[0] = true;
  CHECK(sb::where_pick(net, s, scratch, &share) == 0);
  CHECK(share > 0.9f && share < 1.f);
  net.view_version = sb::kWhereViewVersion + 1;
  CHECK(!sb::where_net_fits(net));
  CHECK(sb::where_kind("quad") == 4 && sb::where_kind("sng") == sb::kWhereRoam);
}
