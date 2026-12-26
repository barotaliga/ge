// A fight broken off for health (bot/brain/heal_run.hpp): how far a weak player runs for a box, the
// foe who keeps him from it and the one who does not, a box that is gone, and one given up on.
//
// ge:summary Tests the run for a health box out of a campaign's fight
// ge:keywords test heal_run heal weak health-box retreat campaign monster fight
// ge:skill shooterbots bots testing
#include "bot/brain/heal_run.hpp"

#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// The least a BotView reads.
struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "box"}, sounds{""};
  std::string map_name = "test";
};

// Him at the origin with a health box 640 to the east and one 640 to the north, each `run_s` away.
// The way to the east one bends: by (320, -300).
struct Room {
  ge::test::loop::Bench bench;
  View view{bench.sv};
  sb::NavGraph g;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  Room(float east_s, float north_s) {
    bench.start();
    g.nodes.resize(5);
    g.nodes[0].origin = {0, 0, 24};
    g.nodes[1].origin = {640, 0, 24};
    g.nodes[2].origin = {0, 640, 24};
    g.nodes[3].origin = {320, -300, 24};
    g.nodes[4].origin = {0, 320, 24};
    const auto link = [&](size_t from, int32_t to, float s) {
      sb::NavLink l;
      l.to = to;
      l.time_s = s;
      if (g.nodes[from].links++ == 0)
        g.nodes[from].first_link = static_cast<int32_t>(g.links.size());
      g.links.push_back(l);
    };
    link(0, 3, east_s / 2);
    link(0, 4, north_s / 2);
    link(3, 1, east_s / 2);
    link(4, 2, north_s / 2);
    for (const int to : {1, 2}) {
      sb::ItemSpot it;
      it.kind = sb::ItemKind::health;
      it.present = true;
      it.amount = 25;
      it.node = to;
      it.at = g.nodes[static_cast<size_t>(to)].origin;
      it.ent = bench.spawn_box(it.at, {-16, -16, -24}, {16, 16, 32}, sh::kSolidTrigger,
                               sh::kMovetypeToss);
      bench.ent(it.ent).modelindex = 1;
      f->items.push_back(it);
    }
    f->bot.pilot.pilot.g = &g;
    sb::nav_reach(g, 0, f->reach);
    f->reach_at = 0;
    f->items_once = true;
  }
  void foe(sh::Vec3f at) {
    sb::Contact c;
    c.ent = 9;
    c.seen.x = at.x;
    c.seen.y = at.y;
    c.seen.z = at.z;
    c.seen.at = 0;
    f->bot.senses.contacts.push_back(c);
  }
  int32_t run(float strong, double t = 1) {
    return sb::heal_run(*f, sb::BotView(view), strong, {0, 0, 24}, t);
  }
};

}  // namespace

TEST(the_weaker_he_is_the_farther_he_runs_and_fit_he_fights_on) {
  CHECK(sb::heal_run_most_s(100) == 0);
  CHECK(sb::heal_run_most_s(20) > sb::heal_run_most_s(45) && sb::heal_run_most_s(45) > 0);
  Room r(3, 4);
  CHECK(r.run(100) == -1);
  CHECK(r.run(20) == 0);  // the nearer of the two
  CHECK(Room(60, 60).run(20) == -1);
}

TEST(a_foe_on_the_way_to_the_box_or_at_it_sends_him_to_the_other) {
  Room way(3, 4);
  way.foe({330, -290, 24});
  CHECK(way.run(20) == 1);
  Room at(3, 4);
  at.foe({640, 60, 24});
  CHECK(at.run(20) == 1);
}

TEST(a_foe_on_the_straight_line_but_off_the_way_there_does_not_keep_him) {
  Room r(3, 4);
  r.foe({330, 0, 24});
  CHECK(r.run(20) == 0);
}

TEST(in_a_campaign_a_box_the_guard_stands_behind_is_not_run_for) {
  Room match(3, 4);
  match.foe({1000, 0, 24});  // past the east box, off the way that bends to it
  CHECK(match.run(20) == 0);
  Room campaign(3, 4);
  campaign.f->range_fall = true;
  campaign.foe({1000, 0, 24});
  CHECK(campaign.run(20) == 1);
}

TEST(a_foe_beside_or_behind_him_is_run_from) {
  Room beside(3, 4);
  beside.foe({20, -90, 24});
  CHECK(beside.run(20) == 0);
  Room behind(3, 4);
  behind.foe({-90, 0, 24});
  CHECK(behind.run(20) == 0);
}

TEST(a_box_that_is_gone_is_not_run_for) {
  Room r(3, 4);
  r.bench.ent(r.f->items[0].ent).modelindex = 0;
  CHECK(r.run(20) == 1);
  r.f->items_once = false;  // a match: its boxes come back, the mode's own choice stands
  CHECK(r.run(20) == -1);
}

TEST(a_box_whose_solid_the_view_does_not_tell_is_run_for_until_he_believes_it_taken) {
  // Quake II's rows and the network's mirror show an item's model and no solid.
  Room r(3, 4);
  r.bench.ent(r.f->items[0].ent).solid = sh::kSolidNot;
  CHECK(r.run(20) == 0);
  r.f->items[0].present = false;
  CHECK(r.run(20) == 1);
}

TEST(a_vial_is_worth_no_run_out_of_a_fight) {
  Room r(3, 4);
  r.f->items[0].amount = 2;
  CHECK(r.run(20) == 1);
}

TEST(a_box_not_had_in_time_is_given_up_for_a_while) {
  Room r(3, 4);
  CHECK(r.run(20, 1) == 0 && r.run(20, 10) == 0);
  CHECK(r.run(20, 14) == -1 && r.run(20, 20) == -1);
  CHECK(r.run(20, 40) == 0);
}

TEST(armour_over_little_health_does_not_make_him_strong) {
  sb::Stats st;
  st.health = 100;
  CHECK(sb::heal_strength(st) == 100);
  st.armortype = 0.6f;
  st.armor = 20;
  CHECK(sb::heal_strength(st) == 120);
  st.health = 40;
  st.armor = 200;
  CHECK(sb::heal_strength(st) > 99 && sb::heal_strength(st) < 101);  // it takes 60 in the hundred
  st.health = 28;
  CHECK_MSG(sb::heal_run_most_s(sb::heal_strength(st)) > 0,
            "28 health and he fights on for his armour: a rocket from dead (boss2)");
}
