// A party of bots splitting a campaign map's work (bot/brain/party.hpp): each stop to
// the nearest bot, a stop a bot is on kept by him, a held stop skipped by the others, the people's
// leash, what one bot saw or walked through told to the rest, and what heals left to a hurt person,
// a member stranded far from everyone asking for a new start, a lift taken one at a time, and a
// member out of the field of a door he holds open.
//
// ge:summary The party's share: nearest takes the stop, knowledge shared, the people's leash
// ge:keywords party party_share co-op split mates leash test party_leave_items heal-tally
// ge:keywords party_stranded party_lift_turns lift-turns party_clear_door
// ge:skill shooterbots bots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/party.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

namespace {

// The least a BotView reads: the server's entities and the names.
struct Rules {
  sh::Server sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// The same over a bench's server, whose world has walls.
struct BenchView {
  const sh::Server& sv;
  sh::RulesWorld world{};
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

std::unique_ptr<Rules> rules_with(int clients, int ents) {
  auto r = std::make_unique<Rules>();
  r->sv.set.maxclients = clients;
  r->sv.edicts.assign(static_cast<size_t>(ents), sh::Edict{});
  r->sv.num_edicts = ents;
  for (sh::Edict& e : r->sv.edicts) e.free = true;
  return r;
}

sb::WayStep step_at(sh::Vec3f p, sb::WayKind kind) {
  sb::WayStep st;
  st.lo = p - sh::Vec3f{8, 8, 8};
  st.hi = p + sh::Vec3f{8, 8, 8};
  st.kind = kind;
  return st;
}

// Two bots at x = -1000 and x = +1000; steps near each, a monster near the second, the exit.
struct Two {
  std::unique_ptr<Rules> r = rules_with(2, 8);
  sb::MapNav nav;
  sb::WayThrough a, b;
  sb::Party party;
  std::vector<sb::PartyMember> members;
  Two() {
    r->sv.edicts[1].free = false;
    r->sv.edicts[1].origin = {-1000, 0, 0};
    r->sv.edicts[2].free = false;
    r->sv.edicts[2].origin = {1000, 0, 0};
    sh::Edict& m = r->sv.edicts[5];  // a monster by the second
    m.free = false;
    m.flags = sh::kFlagMonster;
    m.solid = sh::kSolidSlidebox;
    m.health = 30;
    m.origin = {900, 0, 0};
    for (sb::WayThrough* w : {&a, &b}) {
      w->complete = true;
      w->steps = {step_at({-900, 0, 0}, sb::WayKind::button),
                  step_at({800, 0, 0}, sb::WayKind::secret), step_at({0, 0, 0}, sb::WayKind::exit)};
      w->seen.assign(4, 0);
    }
    members = {{&a, 1, true}, {&b, 2, true}};
  }
  void share(const sb::PartyOptions& opt = {}) {
    sb::party_share(party, members, nav, sb::BotView(*r), opt);
  }
};

}  // namespace

TEST(each_stop_goes_to_the_nearest_bot_and_the_exit_to_everyone) {
  Two t;
  t.share();
  CHECK(t.a.mates_steps.size() == 3 && t.b.mates_steps.size() == 3);
  CHECK(t.a.mates_steps[0] == 0 && t.b.mates_steps[0] == 1);  // the button: the first's
  CHECK(t.a.mates_steps[1] == 1 && t.b.mates_steps[1] == 0);  // the secret: the second's
  CHECK(t.a.mates_steps[2] == 0 && t.b.mates_steps[2] == 0);  // the exit: no one holds it
  CHECK(t.a.mates_prey[5] == 1 && t.b.mates_prey[5] == 0);    // the monster: the second's
  CHECK(t.a.mates_prey[3] == 0 && t.b.mates_prey[3] == 0);    // a free slot: nothing
  CHECK(t.party.stats.shares == 1);
}

TEST(a_stop_a_bot_is_on_stays_his_and_a_dead_bot_holds_nothing) {
  Two t;
  t.b.step = 0;  // the second is already on his way to the first's button
  t.b.kind = sb::WayKind::button;
  t.share();
  CHECK(t.a.mates_steps[0] == 1 && t.b.mates_steps[0] == 0);
  // Off it, the last holder keeps it until another is kPartyKeep nearer.
  t.b.step = -1;
  t.r->sv.edicts[2].origin = {-1050, 0, 0};  // 150 from the button, the first 100: kept
  t.share();
  CHECK(t.a.mates_steps[0] == 1 && t.b.mates_steps[0] == 0);
  t.r->sv.edicts[2].origin = {-700, 0, 0};  // now 200 from it: the first takes it back
  t.share();
  CHECK(t.a.mates_steps[0] == 0 && t.b.mates_steps[0] == 1);
  t.members[1].alive = false;
  t.share();
  CHECK(t.a.mates_steps[1] == 0 && t.a.mates_prey[5] == 0);  // all the first's now
}

TEST(what_one_bot_saw_or_walked_through_the_others_know) {
  Two t;
  t.a.seen[2] = 1;
  t.b.steps[1].ever = true;  // the second found the secret
  t.b.steps[0].ever = true;  // and pressed... a button is read from the world, not told
  t.share();
  CHECK(t.b.seen[2] == 1);
  CHECK(t.a.steps[1].ever);
  CHECK(!t.a.steps[0].ever);
  CHECK(t.party.stats.seen_told == 1 && t.party.stats.ever_told == 1);
}

TEST(with_people_playing_a_stop_far_from_all_of_them_is_no_ones) {
  Two t;
  sb::PartyOptions opt;
  opt.leash = 400;
  opt.humans = {{-1100, 0, 0}};  // a person by the first bot
  t.share(opt);
  CHECK(t.a.mates_steps[0] == 0);                             // the button near him: the first's
  CHECK(t.a.mates_steps[1] == 2 && t.b.mates_steps[1] == 2);  // the far secret: no one's
  CHECK(t.a.mates_prey[5] == 2 && t.b.mates_prey[5] == 2);    // and the far monster
  CHECK(t.party.stats.leashed == 2);
}

TEST(by_the_walk_a_stop_behind_a_wall_goes_to_the_bot_who_reaches_it_first) {
  Two t;
  // Every step on a node of its own; each bot's search from his last plan times the walk there.
  for (sb::WayThrough* w : {&t.a, &t.b})
    for (size_t i = 0; i < w->steps.size(); i++) w->steps[i].node = static_cast<int32_t>(i);
  t.a.search.reset(4);
  t.b.search.reset(4);
  t.a.search.seed(3);
  t.b.search.seed(3);
  // The button by the first bot is 0.3 s from him but behind a wall he must walk round: 9 s; the
  // second bot reaches it by a door in 6 s. The secret by the second only he reaches at all.
  t.a.search.reach(0, 9.0, 3);
  t.b.search.reach(0, 6.0, 3);
  t.b.search.reach(1, 0.5, 3);
  t.share();
  CHECK(t.a.mates_steps[0] == 1 && t.b.mates_steps[0] == 0);  // the button: the second's now
  CHECK(t.a.mates_steps[1] == 1 && t.b.mates_steps[1] == 0);  // the secret: his, the only one
  CHECK(t.party.stats.walked == 2);
  // Within kPartyKeep_s the holder keeps it: the first's walk now 6.1 s.
  t.a.search.reach(0, 6.1, 3);
  t.share();
  CHECK(t.b.mates_steps[0] == 0);
}

TEST(with_people_playing_the_exit_is_theirs_and_no_bots) {
  Two t;
  sb::PartyOptions opt;
  opt.leash = 4000;
  opt.humans = {{0, 0, 0}};
  opt.exit_held = true;
  t.share(opt);
  CHECK(t.a.mates_steps[2] == 2 && t.b.mates_steps[2] == 2);
  CHECK(t.a.mates_steps[0] == 0 && t.b.mates_steps[1] == 0);  // the work still split
}

namespace {

// A bot (entity 2) with three items before him: a health box, a mega health and an armour; the
// person (entity 1) beside them.
struct Heals {
  std::unique_ptr<Rules> r = rules_with(2, 4);
  sb::BotArsenal arsenal;
  sb::Fighter f;
  sb::PartyOptions opt;
  Heals() {
    arsenal.read = [](const sh::PlayerNumbers&, sb::Stats&) {};
    f.arsenal = &arsenal;
    r->world.entities.resize(4);
    for (int e : {1, 2}) {
      r->sv.edicts[static_cast<size_t>(e)].free = false;
      r->world.entities[static_cast<size_t>(e)].health = 100;
    }
    const sb::ItemKind kinds[] = {sb::ItemKind::health, sb::ItemKind::mega, sb::ItemKind::armor2,
                                  sb::ItemKind::shells};
    for (sb::ItemKind k : kinds) {
      sb::ItemSpot it;
      it.kind = k;
      it.at = {static_cast<float>(100 * f.items.size()), 0, 0};
      f.items.push_back(it);
    }
    opt.leash = sb::kPartyLeash;
    opt.humans = {{0, 0, 0}};
    opt.facing = {0};
  }
  void hold(int ent, float health, float armour, float type) {
    sh::PlayerNumbers& n = r->world.clients[static_cast<size_t>(ent) - 1].numbers;
    n.health = health;
    n.armour = armour;
    n.armour_type = type;
    r->world.entities[static_cast<size_t>(ent)].health = health;
  }
  int leave() {
    const sb::BotView s(*r);
    const sb::PartyHeld p = sb::party_held(s, 1);
    opt.health = {p.health};
    opt.armour = {p.armour};
    return sb::party_leave_items(f, s, 2, opt);
  }
};

}  // namespace

TEST(what_heals_is_left_to_a_person_who_needs_it_more) {
  Heals t;
  t.hold(1, 40, 0, 0);  // the person hurt, no armour
  t.hold(2, 90, 50, 0.6f);
  CHECK(t.leave() == 3);  // the box, the mega and the armour: his; the shells nobody's to keep
  CHECK(t.f.left_to_people[0] == 1 && t.f.left_to_people[1] == 1 && t.f.left_to_people[2] == 1);
  CHECK(t.f.left_to_people[3] == 0);
  // Both whole: the box heals nobody, the mega and the armour still the person's first.
  t.hold(1, 100, 200, 0.8f);
  t.hold(2, 100, 0, 0);
  CHECK(t.leave() == 1);  // the mega alone: the bot's armour stops less, so the armour is his
  CHECK(t.f.left_to_people[0] == 0 && t.f.left_to_people[1] == 1 && t.f.left_to_people[2] == 0);
}

TEST(a_bot_near_death_heals_and_a_dead_or_far_person_is_left_nothing) {
  Heals t;
  t.hold(1, 30, 0, 0);
  t.hold(2, sb::kPartyOwnNeed, 0, 0);  // down to kPartyOwnNeed: he heals beside the hurt person
  CHECK(t.leave() == 0);
  t.hold(2, 80, 0, 0);
  t.f.goal_item = 0;  // he was going for the box: let go
  CHECK(t.leave() == 3);
  CHECK(t.f.goal_item == -1);
  t.hold(1, 0, 0, 0);  // the person lying dead: nothing kept for him
  CHECK(t.leave() == 0);
  t.hold(1, 30, 0, 0);
  t.opt.humans = {{5000, 0, 0}};  // beyond the leash from every item
  CHECK(t.leave() == 0);
}

TEST(the_tally_counts_healing_a_member_took_from_a_person_in_need) {
  sb::PartyHealTally tally;
  const std::vector<sb::PartyHeld> before = {{40, 0}, {60, 10}, {0, 0}};
  // The person healed 15; member 1 took 25 health and 30 armour while the person had less; member
  // 2 came back from the dead (no pickup).
  const std::vector<sb::PartyHeld> after = {{55, 0}, {85, 40}, {100, 0}};
  sb::party_heal_tally(tally, before, after);
  CHECK(tally.person_healed == 15);
  CHECK(tally.health_in_need == 25);
  CHECK(tally.armour_in_need == 30);
  // The person whole: a member healing takes nothing from him.
  sb::PartyHealTally whole;
  sb::party_heal_tally(whole, std::vector<sb::PartyHeld>{{100, 50}, {60, 100}},
                       std::vector<sb::PartyHeld>{{100, 50}, {85, 100}});
  CHECK(whole.health_in_need == 0 && whole.armour_in_need == 0);
}

TEST(a_member_stuck_far_from_everyone_asks_for_a_new_start_now_and_then) {
  std::unique_ptr<Rules> r = rules_with(2, 4);
  sh::Edict& e = r->sv.edicts[2];
  e.free = false;
  e.health = 100;
  e.origin = {1000, 0, 0};
  sb::MapNav nav;
  nav.graph.nodes.resize(2);
  nav.graph.nodes[1].origin = {-1000, 0, 0};  // his goal, with no route to it
  sb::Fighter f;
  f.objective = 1;
  sb::PartyOptions opt;
  opt.humans = {{0, 0, 0}};
  sb::PartyStrand st;
  const sb::BotView s(*r);
  const int stranded = static_cast<int>(sb::kPartyStranded_s);
  const int every = static_cast<int>(sb::kPartyKillEvery_s);
  int t = 0;  // whole seconds
  for (; t < stranded; t++) CHECK(!sb::party_stranded(st, f, nav, s, 2, t, opt));
  CHECK(sb::party_stranded(st, f, nav, s, 2, t, opt));  // 20 s stuck: he asks
  // Still stuck: not again until kPartyKillEvery_s after he asked.
  for (t++; t < stranded + every; t++) CHECK(!sb::party_stranded(st, f, nav, s, 2, t, opt));
  CHECK(sb::party_stranded(st, f, nav, s, 2, t, opt) && st.kills == 2);
  // Near a person, on his way, or dead: never stranded.
  sb::PartyStrand near, moving, dead;
  opt.humans = {{1000, 100, 0}};
  for (t = 0; t <= 100; t++) CHECK(!sb::party_stranded(near, f, nav, s, 2, t, opt));
  opt.humans = {{0, 0, 0}};
  f.bot.pilot.pilot.route = {0, 1};
  for (t = 0; t <= 100; t++) CHECK(!sb::party_stranded(moving, f, nav, s, 2, t, opt));
  f.bot.pilot.pilot.route.clear();
  e.health = 0;
  for (t = 0; t <= 100; t++) CHECK(!sb::party_stranded(dead, f, nav, s, 2, t, opt));
}

TEST(a_member_left_behind_at_the_nearest_place_he_can_reach_asks_for_a_new_start) {
  // bunk1's two helpers, at their goal in the pit under a lift the leader had ridden up.
  std::unique_ptr<Rules> r = rules_with(2, 4);
  sh::Edict& e = r->sv.edicts[2];
  e.free = false;
  e.health = 100;
  e.origin = {-440, 298, -168};
  sb::MapNav nav;
  nav.graph.nodes.resize(1);
  nav.graph.nodes[0].origin = {-448, 296, -168};
  sb::Fighter f;
  f.objective = 0;
  f.bot.pilot.pilot.mode = sb::PilotMode::arrived;
  f.bot.pilot.pilot.route = {0};
  sb::PartyOptions opt;
  opt.humans = {{-1700, 1452, 24}};
  const sb::BotView s(*r);
  const int left = static_cast<int>(sb::kPartyLeft_s);
  sb::PartyStrand st, near;
  for (int t = 0; t < left; t++) CHECK(!sb::party_stranded(st, f, nav, s, 2, t, opt));
  CHECK(sb::party_stranded(st, f, nav, s, 2, left, opt));
  opt.humans = {{-440, 900, 24}};  // within the leash: he waits there
  for (int t = 0; t <= 2 * left; t++) CHECK(!sb::party_stranded(near, f, nav, s, 2, t, opt));
}

TEST(a_leader_whose_way_ran_out_where_he_stands_asks_for_a_new_start) {
  std::unique_ptr<Rules> r = rules_with(2, 4);
  sh::Edict& e = r->sv.edicts[1];
  e.free = false;
  e.health = 100;
  e.origin = {-3, 696, -80};
  const sb::BotView s(*r);
  const int stood = static_cast<int>(sb::kLeaderStranded_s);
  sb::PartyStrand st, busy, moving;
  for (int t = 0; t < stood; t++) CHECK(!sb::party_leader_stranded(st, 20, s, 1, t));
  CHECK(sb::party_leader_stranded(st, 20, s, 1, stood) && st.kills == 1);
  // His way still has something to reach (it last ran out before he came here): only once he has
  // stood there longer than any map makes him wait. Moving on: never.
  const int rooted = static_cast<int>(sb::kLeaderRooted_s);
  for (int t = 100; t <= 300; t++) {
    if (t <= 100 + rooted)
      CHECK(sb::party_leader_stranded(busy, 20, s, 1, t) == (t == 100 + rooted));
    e.origin.x = static_cast<float>(t) * 8;
    CHECK(!sb::party_leader_stranded(moving, 1e9, s, 1, t));
    e.origin.x = -3;
  }
}

TEST(a_lift_is_taken_one_member_at_a_time) {
  std::unique_ptr<Rules> r = rules_with(3, 5);
  sh::Edict& lift = r->sv.edicts[4];
  lift.free = false;
  lift.absmin = {0, 0, -100};
  lift.absmax = {128, 128, 0};
  for (int e : {1, 2, 3}) {
    r->sv.edicts[static_cast<size_t>(e)].free = false;
    r->sv.edicts[static_cast<size_t>(e)].health = 100;
  }
  r->sv.edicts[1].origin = {-60, 64, 24};   // 60 off the lift's edge
  r->sv.edicts[2].origin = {-100, 64, 24};  // 100 off
  r->sv.edicts[3].origin = {-400, 64, 24};  // far off
  sb::MapNav nav;
  nav.graph.nodes.resize(2);
  nav.graph.nodes[1].mover = 4;  // the lift's top
  std::vector<sb::Fighter> fs(3);
  for (sb::Fighter& f : fs) f.bot.pilot.pilot.route = {0, 1};
  const std::vector<const sb::Fighter*> members = {&fs[0], &fs[1], &fs[2]};
  const std::vector<int> ents = {1, 2, 3};
  std::vector<uint8_t> hold;
  const sb::BotView s(*r);
  sb::party_lift_turns(members, ents, nav, s, hold);
  CHECK(hold[0] == 0);  // the nearest: his turn
  CHECK(hold[1] == 1);  // the next holds back
  CHECK(hold[2] == 0);  // far off: walks on
  // The second aboard (his route's node on the lift): his turn now, the first waits.
  fs[1].bot.pilot.pilot.route = {1, 0};
  r->sv.edicts[2].origin = {64, 64, 24};
  sb::party_lift_turns(members, ents, nav, s, hold);
  CHECK(hold[0] == 1 && hold[1] == 0);
  // A member alone at a lift, or one whose route has no lift, is never held.
  fs[1].bot.pilot.pilot.route = {0};
  sb::party_lift_turns(members, ents, nav, s, hold);
  CHECK(hold[0] == 0 && hold[1] == 0);
  sh::MoveCmd cmd;
  cmd.forward = 320;
  cmd.buttons = sh::kButtonJump;
  sb::party_hold_back(cmd);
  CHECK(cmd.forward == 0 && cmd.buttons == 0);
}

TEST(a_member_by_a_person_steps_away_unless_a_lift_stands_over_him) {
  std::unique_ptr<Rules> r = rules_with(2, 5);
  for (int e : {1, 2}) r->sv.edicts[static_cast<size_t>(e)].free = false;
  r->sv.edicts[1].origin = {841, 264, -424};  // the person, at the lift's foot
  r->sv.edicts[2].origin = {776, 289, -432};  // the helper, 69 from him
  sh::Edict& lift = r->sv.edicts[4];          // base3's east lift, raised over the helper
  lift.free = false;
  lift.absmin = {760, 272, -448};
  lift.absmax = {904, 408, -128};
  static const sh::BrushModel kModel{};
  sb::MapNav nav;
  sb::NavMover m;
  m.ent = 4;
  m.model = &kModel;
  nav.graph.movers = {m};
  const std::vector<sh::Vec3f> people = {r->sv.edicts[1].origin};
  const sb::BotView s(*r);
  sh::MoveCmd cmd;
  CHECK(!sb::party_give_way(nav, s, 2, people, cmd));  // the pilot steps him clear of it
  CHECK(cmd.forward == 0 && cmd.side == 0);
  lift.absmin.z = -636;  // down: its top level with the floor he stands on
  lift.absmax.z = -316;
  CHECK(sb::party_give_way(nav, s, 2, people, cmd));
  CHECK(cmd.forward != 0 || cmd.side != 0);
}

// He steps along (yaw 0: forward is +x, side is -y), the person at (0, 0) and himself 40 east of
// him.
sh::MoveCmd gives_way_in(const std::vector<sh::Brush>& halls) {
  lb::Bench bench;
  bench.start(halls);
  sh::Edict& me = bench.ent(1);
  me.free = false;
  me.solid = sh::kSolidSlidebox;
  me.origin = {40, 0, 24};
  const BenchView view{bench.sv};
  const sb::MapNav nav;
  sh::MoveCmd cmd;
  CHECK(sb::party_give_way(nav, sb::BotView(view), 1, {{0, 0, 24}}, cmd));
  return cmd;
}

TEST(a_member_sent_to_wait_by_a_person_waits_beside_a_lift_not_on_it) {
  auto r = rules_with(2, 4);
  r->sv.edicts[1].free = false;
  r->sv.edicts[1].origin = {1000, 0, 24};
  sb::MapNav nav;
  sb::NavNode on;  // on the lift, the nearest to where he would wait
  on.origin = {160, 0, 24};
  on.mover = 3;
  sb::NavNode beside;
  beside.origin = {160, 96, 24};
  sb::NavNode below;  // nearer than that one, a floor down
  below.origin = {160, 32, -200};
  nav.graph.nodes = {on, beside, below};
  nav.graph.cols = nav.graph.rows = 1;  // one cell holds them all
  nav.graph.set.spacing = 1024;
  nav.graph.lo = {-512, -512, -256};
  nav.graph.col_first = {0};
  nav.graph.col_n = {3};
  sb::NavMover lift;
  lift.ent = 3;
  static const sh::BrushModel kModel{};
  lift.model = &kModel;
  nav.graph.movers.push_back(lift);
  sb::PartyOptions opt;
  opt.leash = 512;
  opt.humans = {{0, 0, 24}};
  sb::Fighter f;
  f.objective = -1;
  CHECK(sb::party_stay(f, nav, sb::BotView(*r), 1, opt));
  CHECK(f.objective == 1);
  nav.graph.movers.clear();  // no lift: there
  f.objective = -1;
  CHECK(sb::party_stay(f, nav, sb::BotView(*r), 1, opt));
  CHECK(f.objective == 0);
}

TEST(a_member_with_a_wall_or_a_drop_behind_him_steps_to_the_open_side) {
  const sh::Brush floor = lb::box({-512, -512, -64}, {512, 512, 0});
  const sh::Brush wall = lb::box({60, -512, 0}, {128, 512, 128});  // behind him, across his step
  const sh::Brush left = lb::box({-512, 20, 0}, {60, 128, 128});   // and along his left
  const sh::MoveCmd open = gives_way_in({floor});
  CHECK(open.forward > 300 && open.side == 0);  // nothing in the way: straight away from him
  const sh::MoveCmd walled = gives_way_in({floor, wall, left});
  CHECK(walled.forward < 100 && walled.side > 300);  // the right is the one way open
  const sh::MoveCmd brink = gives_way_in({lb::box({-512, -512, -64}, {60, 512, 0}), left});
  CHECK(brink.forward < 100 && brink.side > 300);  // no floor behind him: the same
  // Shut in all round, he presses on away from him as before.
  const sh::Brush right = lb::box({-512, -128, 0}, {60, -20, 128});
  const sh::MoveCmd shut = gives_way_in({floor, wall, left, right});
  CHECK(shut.forward > 300 && shut.side == 0);
}

TEST(a_member_waiting_in_the_field_of_a_door_he_holds_open_steps_out_of_it) {
  std::unique_ptr<Rules> r = rules_with(2, 5);
  sh::Edict& me = r->sv.edicts[2];
  me.free = false;
  me.health = 100;
  me.origin = {25, 120, 24};  // in the doorway, the door slid open into the pocket at y 8..108
  sh::Edict& door = r->sv.edicts[4];
  door.free = false;
  sb::MapNav nav;
  sb::NavMover mv;  // a sliding door: no model, no stops; at rest across x 0..50, y 100..200
  mv.ent = 4;
  mv.absmin = {0, 100, 0};
  mv.absmax = {50, 200, 128};
  nav.graph.movers.push_back(mv);
  nav.graph.nodes.resize(4);
  nav.graph.nodes[0].origin = {25, 40, 24};    // in the pocket
  nav.graph.nodes[1].origin = {200, 40, 24};   // clear of the door's field
  nav.graph.nodes[2].origin = {25, 340, 24};   // past the doorway, farther
  nav.graph.nodes[3].origin = {25, -900, 24};  // far off
  sb::Fighter f;
  f.bot.pilot.pilot.mode = sb::PilotMode::wait;
  f.bot.pilot.pilot.route = {2, 0};  // his way on runs into the pocket
  sb::PartyDoorOut out;
  sh::MoveCmd cmd;
  cmd.buttons = sh::kButtonJump;
  const sb::BotView s(*r);
  // At rest: nothing held.
  door.absmin = mv.absmin;
  door.absmax = mv.absmax;
  CHECK(!sb::party_clear_door(out, f, 2, nav, s, cmd));
  // Open and still across the link: the wait starts; kPartyDoorHeld_s on he steps out to the
  // nearest node clear of the field (+x on a view of yaw 0), the jump let go.
  door.absmin = {0, 8, 0};
  door.absmax = {50, 108, 128};
  r->sv.time = 10;
  CHECK(!sb::party_clear_door(out, f, 2, nav, s, cmd));
  r->sv.time = 10 + sb::kPartyDoorHeld_s / 2;
  CHECK(!sb::party_clear_door(out, f, 2, nav, s, cmd));
  r->sv.time = 10 + sb::kPartyDoorHeld_s;
  CHECK(sb::party_clear_door(out, f, 2, nav, s, cmd));
  CHECK(out.door == 4 && out.to == 1 && out.steps == 1);
  CHECK(cmd.forward > 0 && cmd.side > 0 && cmd.buttons == 0);  // ahead, and right (-y)
  // Still out while it stands open; let go once it is back at rest.
  r->sv.time = 14;
  CHECK(sb::party_clear_door(out, f, 2, nav, s, cmd));
  door.absmin = mv.absmin;
  door.absmax = mv.absmax;
  CHECK(!sb::party_clear_door(out, f, 2, nav, s, cmd) && out.door == -1);
  // Not waiting (walking on), or a door on its way: never held.
  door.absmin = {0, 8, 0};
  door.absmax = {50, 108, 128};
  sb::PartyDoorOut walking;
  f.bot.pilot.pilot.mode = sb::PilotMode::walk;
  for (double t : {20.0, 30.0}) {
    r->sv.time = t;
    CHECK(!sb::party_clear_door(walking, f, 2, nav, s, cmd));
  }
  sb::PartyDoorOut on_its_way;
  f.bot.pilot.pilot.mode = sb::PilotMode::wait;
  door.velocity = {0, -400, 0};
  for (double t : {40.0, 50.0}) {
    r->sv.time = t;
    CHECK(!sb::party_clear_door(on_its_way, f, 2, nav, s, cmd));
  }
}

TEST(a_member_stuck_against_a_rides_side_asks_for_a_new_start_however_near_the_people_are) {
  // mine4's track: an ore cart with a leader in it stands still for the partner beside it.
  std::unique_ptr<Rules> r = rules_with(2, 4);
  sh::Edict& e = r->sv.edicts[2];
  e.free = false;
  e.health = 100;
  sh::Edict& cart = r->sv.edicts[3];
  cart.free = false;
  cart.absmin = {17, -40, -24};
  cart.absmax = {97, 40, 40};
  const sh::BrushModel box;
  sb::MapNav nav;
  nav.graph.nodes.resize(2);
  nav.graph.nodes[1].origin = {200, 0, 0};
  nav.graph.movers.resize(1);
  nav.graph.movers[0].ent = 3;
  nav.graph.movers[0].model = &box;
  sb::Fighter f;
  f.objective = 1;
  sb::PartyOptions opt;
  opt.humans = {{57, 0, 0}};
  const sb::BotView s(*r);
  const int stranded = static_cast<int>(sb::kPartyStranded_s);
  sb::PartyStrand st, clear, aboard;
  for (int t = 0; t < stranded; t++) CHECK(!sb::party_stranded(st, f, nav, s, 2, t, opt));
  CHECK(sb::party_stranded(st, f, nav, s, 2, stranded, opt));
  e.origin = {-40, 0, 0};  // off its way: he waits by them
  for (int t = 0; t <= 2 * stranded; t++) CHECK(!sb::party_stranded(clear, f, nav, s, 2, t, opt));
  e.origin = {57, 0, 64};  // stood on it
  for (int t = 0; t <= 2 * stranded; t++) CHECK(!sb::party_stranded(aboard, f, nav, s, 2, t, opt));
}
