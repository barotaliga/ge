// CAPTURE THE FLAG'S SPLIT (bot/brain/ctf.hpp): a team of four by the flags' states: the carrier
// takes the flag home, the nearest member touches a dropped flag of its own, two chase a carrier
// of its own flag, one keeps the base, and the rest go for the enemy flag or escort a mate who
// carries it; every member works out the same split, and two or fewer keep no base.
//
// ge:summary Tests capture the flag's split of parts and where each part sends a member
// ge:keywords test ctf capture-the-flag ctf_role ctf_target carrier escort defend recover
// ge:skill bots testing
#include <array>
#include <string>
#include <vector>

#include "bot/brain/ctf.hpp"
#include "bot/brain/ctf_map.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/team.hpp"
#include "check.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// Our base at x 0, theirs at x 2000; four members along the line.
sb::CtfView view() {
  sb::CtfView v;
  v.on = true;
  v.ours.base = v.ours.at = {0, 0, 0};
  v.theirs.base = v.theirs.at = {2000, 0, 0};
  return v;
}
std::vector<sb::CtfMember> team(std::vector<float> xs) {
  std::vector<sb::CtfMember> t;
  for (size_t i = 0; i < xs.size(); i++)
    t.push_back({{xs[i], 0, 0}, static_cast<int32_t>(i + 1), true});
  return t;
}
std::vector<sb::CtfRole> roles(const sb::CtfView& v, const std::vector<sb::CtfMember>& t) {
  std::vector<sb::CtfRole> r;
  for (size_t i = 0; i < t.size(); i++) r.push_back(sb::ctf_role(v, t, i));
  return r;
}
int count(const std::vector<sb::CtfRole>& r, sb::CtfRole k) {
  int n = 0;
  for (sb::CtfRole x : r) n += x == k;
  return n;
}

}  // namespace

TEST(with_both_flags_home_half_keep_the_base_and_the_rest_attack) {
  const auto t = team({100, 600, 1200, 1800});
  const auto r = roles(view(), t);
  CHECK(r[0] == sb::CtfRole::defend && r[1] == sb::CtfRole::defend);
  CHECK(count(r, sb::CtfRole::attack) == 2);
  sh::Vec3f to;
  CHECK(sb::ctf_target(view(), t, 3, r[3], to) && to.x == 2000);
}

TEST(members_that_see_no_mates_still_agree_on_one_keeper) {
  // Each member sees only itself: the far one by number keeps the base, the rest attack.
  std::vector<sb::CtfRole> r;
  const std::vector<float> xs = {1800, 100, 600};
  for (size_t me = 0; me < xs.size(); me++) {
    auto t = team(xs);
    for (size_t i = 0; i < t.size(); i++) t[i].known = i == me;
    r.push_back(sb::ctf_role(view(), t, me));
  }
  CHECK(r[0] == sb::CtfRole::defend);
  CHECK(count(r, sb::CtfRole::attack) == 2);
}
TEST(two_or_fewer_keep_no_base) {
  const auto r = roles(view(), team({100, 600}));
  CHECK(count(r, sb::CtfRole::attack) == 2);
}

TEST(the_carrier_runs_home_and_the_others_escort_or_keep_the_base) {
  sb::CtfView v = view();
  v.theirs.state = sb::CtfFlagState::carried;
  v.theirs.carrier = 3;  // the third member
  const auto t = team({100, 600, 1200, 1800});
  const auto r = roles(v, t);
  CHECK(r[2] == sb::CtfRole::carry);
  CHECK(r[0] == sb::CtfRole::defend);
  CHECK(r[1] == sb::CtfRole::escort && r[3] == sb::CtfRole::escort);
  sh::Vec3f to;
  CHECK(sb::ctf_target(v, t, 2, r[2], to) && to.x == 0);
  CHECK(sb::ctf_target(v, t, 1, r[1], to) && to.x == 1200);  // to the carrier
}

TEST(an_escort_that_cannot_see_the_carrier_meets_him_at_home) {
  // Not after the flag's last seen place (the stand he took it from): stood on, it is empty.
  sb::CtfView v = view();
  v.theirs.state = sb::CtfFlagState::carried;
  v.theirs.carrier = 3;
  auto t = team({100, 600, 1200, 1800});
  t[2].known = false;
  sh::Vec3f to;
  CHECK(sb::ctf_target(v, t, 3, sb::CtfRole::escort, to) && to.x == 0);
}

TEST(a_dropped_flag_of_its_own_pulls_every_member_near_it) {
  // The one far away keeps the base: a quarter of four while its flag is away.
  sb::CtfView v = view();
  v.ours.state = sb::CtfFlagState::dropped;
  v.ours.at = {1150, 0, 0};
  auto r = roles(v, team({-500, 600, 1200, 1800}));
  CHECK(r[0] == sb::CtfRole::defend);
  CHECK(count(r, sb::CtfRole::recover) == 3);
  // Nobody near: the nearest still goes.
  v.ours.at = {5000, 0, 0};
  r = roles(v, team({-500, 600, 1200, 1800}));
  CHECK(r[3] == sb::CtfRole::recover && count(r, sb::CtfRole::recover) == 1);
}

TEST(their_dropped_flag_pulls_every_member_near_it_and_the_base_is_still_kept) {
  sb::CtfView v = view();
  v.theirs.state = sb::CtfFlagState::dropped;
  v.theirs.at = {1700, 0, 0};
  const auto t = team({-400, 100, 600, 1200, 1800});
  const auto r = roles(v, t);
  CHECK(r[2] == sb::CtfRole::attack && r[3] == sb::CtfRole::attack && r[4] == sb::CtfRole::attack);
  CHECK(r[0] == sb::CtfRole::defend);  // the two out of reach keep the base: half of five
  sh::Vec3f to;
  CHECK(sb::ctf_target(v, t, 3, r[3], to) && to.x == 1700);
}

TEST(two_chase_the_carrier_of_its_own_flag_in_a_team_of_four) {
  sb::CtfView v = view();
  v.ours.state = sb::CtfFlagState::carried;
  v.ours.at = {700, 0, 0};
  v.ours.carrier = 20;  // an enemy
  const auto t = team({100, 600, 1200, 1800});
  const auto r = roles(v, t);
  CHECK(r[1] == sb::CtfRole::recover && r[2] == sb::CtfRole::recover);
  // Out of sight, he is met on the way to his base.
  v.ours.at_known = false;
  sh::Vec3f to;
  CHECK(sb::ctf_target(v, t, 1, sb::CtfRole::recover, to) && to.x == 2000);
}

TEST(the_carrier_with_its_own_flag_away_hunts_that_carrier_when_known) {
  sb::CtfView v = view();
  v.theirs.state = sb::CtfFlagState::carried;
  v.theirs.carrier = 1;
  v.ours.state = sb::CtfFlagState::carried;
  v.ours.carrier = 20;
  v.ours.at = {900, 0, 0};
  const auto t = team({500, 1000});
  sh::Vec3f to;
  CHECK(sb::ctf_role(v, t, 0) == sb::CtfRole::carry);
  CHECK(sb::ctf_target(v, t, 0, sb::CtfRole::carry, to) && to.x == 900);
  v.ours.at_known = false;  // not known: home, to wait for it
  CHECK(sb::ctf_target(v, t, 0, sb::CtfRole::carry, to) && to.x == 0);
}

TEST(no_match_no_part) {
  sb::CtfView v = view();
  v.on = false;
  CHECK(sb::ctf_role(v, team({0, 1}), 0) == sb::CtfRole::none);
}

TEST(the_carrier_calls_its_taking_and_its_capture_and_a_seen_taker_is_called) {
  sb::Team tm;
  tm.say_gap_s = 0;
  sb::Fighter f;
  f.slot = 2;
  f.team = &tm;
  f.features.set(sb::Feature::talk, true);
  sb::CtfView v = view();
  f.ctf = &v;
  sb::ctf_calls(f, {0, 0, 0}, 1);
  CHECK(f.outbox.empty());
  v.theirs.state = sb::CtfFlagState::carried;
  v.theirs.carrier = 3;
  sb::ctf_calls(f, {0, 0, 0}, 1.1);
  CHECK(f.outbox.size() == 1 && f.outbox.back() == "i have the flag");
  f.ctf_role = sb::CtfRole::carry;
  v.theirs.state = sb::CtfFlagState::home;
  v.ours.state = sb::CtfFlagState::carried;
  v.ours.at_known = true;
  sb::ctf_calls(f, {0, 0, 0}, 1.2);  // two calls at once: the newer (its flag taken) is said
  CHECK(f.outbox.size() == 2 && f.outbox.back() == "enemy has our flag");
}

TEST(a_carrier_that_saw_nothing_for_a_while_calls_no_capture) {
  // Dead between: the flag it carried was dropped and returned while it lay there (QuakeWorld's
  // mod tells a return as it tells a capture: home again), so no "captured".
  sb::Team tm;
  tm.say_gap_s = 0;
  sb::Fighter f;
  f.slot = 2;
  f.team = &tm;
  f.features.set(sb::Feature::talk, true);
  sb::CtfView v = view();
  f.ctf = &v;
  sb::ctf_calls(f, {0, 0, 0}, 0.9);
  v.theirs.state = sb::CtfFlagState::carried;
  v.theirs.carrier = 3;
  sb::ctf_calls(f, {0, 0, 0}, 1);
  CHECK(f.outbox.size() == 1);
  f.ctf_role = sb::CtfRole::carry;
  v.theirs.state = sb::CtfFlagState::home;
  v.theirs.carrier = -1;
  sb::ctf_calls(f, {0, 0, 0}, 9);
  CHECK_MSG(f.outbox.size() == 1, "a call made off a gap in its watch of the flags");
  v.theirs.state = sb::CtfFlagState::carried;  // and once watched again, its calls are made
  v.theirs.carrier = 3;
  sb::ctf_calls(f, {0, 0, 0}, 9.1);
  CHECK(f.outbox.size() == 2 && f.outbox.back() == "i have the flag");
}

TEST(the_bases_are_the_maps_flag_items) {
  ge::brush::Map map;
  map.entities.push_back({{{"classname", "item_flag_team2"}, {"origin", "1000 0 24"}}});
  map.entities.push_back({{{"classname", "item_flag_team1"}, {"origin", "-1000 16 24"}}});
  std::array<sh::Vec3f, 2> b{};
  CHECK(ge::shooterbots::ctf_bases(map, b));
  CHECK(b[0].x == -1000 && b[0].y == 16 && b[1].x == 1000);
}

TEST(the_carrier_of_its_flag_is_fought_first_and_whatever_the_odds) {
  sb::Fighter f;
  f.slot = 0;
  sb::CtfView v = view();
  f.ctf = &v;
  sb::Contact near, carrier;
  near.ent = 5;
  near.visible = true;
  near.seen.x = 1500;
  carrier.ent = 7;
  carrier.visible = true;
  carrier.seen.x = 1200;
  f.bot.senses.contacts = {near, carrier};
  const sb::Contact* fresh = &f.bot.senses.contacts[0];
  CHECK(sb::ctf_foe(f, fresh) == fresh);  // its flag at home: the freshest
  CHECK(!sb::ctf_fight(f, fresh));        // far from its base: the odds decide
  v.ours.state = sb::CtfFlagState::carried;
  v.ours.carrier = 7;
  CHECK(sb::ctf_foe(f, fresh) == &f.bot.senses.contacts[1]);
  CHECK(sb::ctf_fight(f, &f.bot.senses.contacts[1]));
  f.bot.senses.contacts[1].visible = false;  // out of sight: the freshest again
  CHECK(sb::ctf_foe(f, fresh) == fresh);
}

TEST(a_foe_at_its_base_is_fought_unless_it_carries_theirs) {
  sb::Fighter f;
  f.slot = 0;
  sb::CtfView v = view();
  f.ctf = &v;
  sb::Contact c;
  c.ent = 5;
  c.visible = true;
  c.seen.x = 300;
  CHECK(sb::ctf_fight(f, &c));
  v.theirs.state = sb::CtfFlagState::carried;  // home with their flag: no stand at its base
  v.theirs.carrier = 1;
  CHECK(!sb::ctf_fight(f, &c));
  v.on = false;
  v.theirs.state = sb::CtfFlagState::home;
  CHECK(!sb::ctf_fight(f, &c));
}

TEST(a_member_with_only_its_starting_gun_arms_first_unless_it_carries_or_recovers) {
  CHECK(sb::ctf_arms_first(sb::CtfRole::attack, 1.0f));  // the blaster
  CHECK(sb::ctf_arms_first(sb::CtfRole::escort, 1.1f));  // the shotgun
  CHECK(sb::ctf_arms_first(sb::CtfRole::defend, 1.0f));
  CHECK(!sb::ctf_arms_first(sb::CtfRole::attack, 2.0f));  // the launcher
  CHECK(!sb::ctf_arms_first(sb::CtfRole::carry, 1.0f));
  CHECK(!sb::ctf_arms_first(sb::CtfRole::recover, 1.0f));
}

// A match map whose spawn rooms drop into it: past the drop the whole map has no way back on
// foot, a trap to every other goal, and a side refused its own part's place stood still there.
TEST(a_part_is_gone_to_past_a_drop_with_no_way_back) {
  namespace lb = ge::test::loop;
  lb::Bench bench;
  bench.start({lb::box({-512, -512, -64}, {2512, 512, 0})});
  struct View {
    const sh::Server& sv;
    sh::RulesWorld world;
    std::vector<std::string> models{"", "world"}, sounds{""};
    std::string map_name = "test";
  } seen{bench.sv, {}};
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {1500, 0, 24};
  g.nodes[1].origin = {0, 0, 24};  // home, down the drop
  g.cols = g.rows = 1;             // one column over both
  g.lo = {0, 0, 0};
  g.col_first = {0};
  g.col_n = {2};
  const std::vector<uint8_t> trap = {0, 1};
  sb::CtfView v = view();
  sb::Team tm;
  sb::Fighter f;
  f.slot = 0;
  f.team = &tm;
  f.ctf = &v;
  f.trap = &trap;
  f.reach_from = 0;
  f.objective = 7;
  f.bot.pilot.pilot.g = &g;
  v.theirs.state = sb::CtfFlagState::carried;  // by him: home it goes
  v.theirs.carrier = 1;
  const sb::BotArsenal arsenal;
  sb::Stats st;
  f.arsenal = st.arsenal = &arsenal;
  CHECK(sb::ctf_goal(f, sb::BotView(seen), st, {1500, 0, 24}, 1, nullptr));
  CHECK_MSG(f.goal_node == 1, "the part's place past the drop is refused: go_to's trap check");
  CHECK(f.objective == 7);  // the map's own way is kept
  // No way there and a step given up on: it is forgiven, so the next plan may take it.
  f.bot.pilot.pilot.cut = {{0, 1, sb::NavKind::jump, 1}};
  CHECK(sb::ctf_goal(f, sb::BotView(seen), st, {1500, 0, 24}, 1.1, nullptr));
  CHECK(f.bot.pilot.pilot.cut.empty());
}
