// The techs of capture the flag (games/shooters_edge/games/q2/server/q2_techs.hpp): one of each on
// the map, one to a player, thrown down and lost, and what each does for the one who has it.
//
// ge:summary Tests Quake II's four techs: the set kept whole, one each, dropping, and each effect
// ge:keywords q2-techs techs disruptor-shield power-amplifier time-accel autodoc drop-tech test
// ge:skill shooter
#include <string>

#include "check.hpp"
#include "shooters_edge/games/q2/server/q2_techs.hpp"
#include "shooters_edge_q2_ctf_rig.hpp"

namespace {

using namespace ctf_rig;
using sv::Q2Tech;

int row(Q2Tech tech) {
  const int n = static_cast<int>(tech);
  return sv::sq_item("item_tech" + std::to_string(n), gc::Q2Pack::ctf);
}

int lying(const Match& m, Q2Tech tech) {
  int n = 0;
  for (const sv::Q2Drop& d : m.s().drops) n += d.live && d.item == row(tech);
  return n;
}
constexpr Q2Tech kAll[] = {Q2Tech::shield, Q2Tech::amplifier, Q2Tech::accel, Q2Tech::autodoc};

void give(Match& m, int i, Q2Tech tech) {
  for (sv::Q2Drop& d : m.s().drops)
    if (d.live && d.item == row(tech)) d.live = false;
  m.p(i).body.counts[row(tech)] = 1;
}

float hurt(Match& m, int target, int attacker, int damage) {
  m.p(target).health = 200;
  m.p(target).invulnerable_until = 0;
  sv::fight_hurt(m.s(), target, attacker, {1, 0, 0}, damage, 0, 0);
  return 200 - m.p(target).health;
}

TEST(one_of_each_comes_two_seconds_in_and_moves_after_a_minute) {
  auto m = match("");
  for (const Q2Tech t : kAll) CHECK(lying(*m, t) == 0);
  run(*m, 2.2);
  for (const Q2Tech t : kAll) CHECK(lying(*m, t) == 1);
  double gone = 0;
  for (sv::Q2Drop& d : m->s().drops)
    if (d.live) gone = std::max(gone, d.dies_at);
  for (sv::Q2Drop& d : m->s().drops)
    if (d.live) d.dies_at = m->s().level_time;  // the minute over
  run(*m, 0.3);
  for (const Q2Tech t : kAll) CHECK(lying(*m, t) == 1);
  for (const sv::Q2Drop& d : m->s().drops)
    if (d.live) CHECK(d.dies_at > gone);
}

TEST(dmflags_524288_plays_without_them) {
  auto m = match(kNoTechs);
  run(*m, 2.5);
  for (const Q2Tech t : kAll) CHECK(lying(*m, t) == 0);
}

TEST(a_player_has_one_tech_and_throws_it_down) {
  auto m = match(kNoTechs);
  sv::Q2Drop* d = sv::fight_drop_at(m->s(), {0, 0, 24}, "item_tech1");
  CHECK(d != nullptr);
  step_to(*m, 0, 0);
  CHECK(sv::tech_of(m->s(), 0) == Q2Tech::shield);
  CHECK(m->s().world.images[size_t(m->s().world.clients[0].numbers.stats[26])] == "tech1");
  sv::fight_drop_at(m->s(), {0, 0, 24}, "item_tech2");
  step_to(*m, 0, 0);
  CHECK(sv::tech_of(m->s(), 0) == Q2Tech::shield);
  CHECK(heard(*m, "One tech at a time"));
  CHECK(lying(*m, Q2Tech::amplifier) == 1);
  m->r.client_command(0, "drop tech");
  CHECK(sv::tech_of(m->s(), 0) == Q2Tech::none);
  CHECK(lying(*m, Q2Tech::shield) == 1);
  m->r.client_command(0, "drop tech");
  CHECK(heard(*m, "You have no tech"));
}

TEST(a_dead_players_tech_is_flung_off_and_a_leavers_too) {
  auto m = match(kNoTechs);
  give(*m, 0, Q2Tech::accel);
  give(*m, 1, Q2Tech::shield);
  kill(*m, 0, 2);
  CHECK(sv::tech_of(m->s(), 0) == Q2Tech::none && lying(*m, Q2Tech::accel) == 1);
  m->r.drop(1);
  CHECK(lying(*m, Q2Tech::shield) == 1);
}

TEST(the_shield_halves_harm_and_the_amplifier_doubles_it) {
  auto m = match(kNoTechs);
  m->p(0).body.armour_count = m->p(2).body.armour_count = 0;
  CHECK(hurt(*m, 2, 0, 40) == 40);
  give(*m, 0, Q2Tech::amplifier);
  CHECK(hurt(*m, 2, 0, 40) == 80);
  give(*m, 2, Q2Tech::shield);
  CHECK(hurt(*m, 2, 0, 40) == 40);
  CHECK(heard(*m, "ctf/tech1.wav", sv::EventKind::sound));
}

TEST(the_time_accel_fires_twice_as_fast) {
  int shots[2] = {};
  for (const bool fast : {false, true}) {
    auto m = match(kNoTechs);
    run(*m, 1.5);
    if (fast) give(*m, 0, Q2Tech::accel);
    const int blaster = m->p(0).hand.weapon;
    CHECK(blaster == int(sv::SqWeapon::blaster));
    int was = -1;
    for (int i = 0; i < 40; i++) {
      sv::fight_step(m->s(), 0, true);
      for (sv::Q2Missile& b : m->s().missiles)
        if (b.live) shots[fast]++, b.live = false;
      was = m->p(0).hand.frame;
    }
    CHECK(was >= 0);
  }
  CHECK_MSG(shots[1] >= 2 * shots[0] - 1 && shots[0] > 3,
            std::to_string(shots[0]) + " and " + std::to_string(shots[1]));
}

TEST(the_autodoc_heals_to_150_and_mends_the_armour_worn) {
  auto m = match(kNoTechs);
  give(*m, 0, Q2Tech::autodoc);
  sv::Q2Player& p = m->p(0);
  p.health = 100;
  p.body.armour_count = 0;
  run(*m, 1.05);
  CHECK_MSG(p.health >= 110 && p.health <= 115, std::to_string(p.health));  // 5 each half second
  CHECK(p.body.armour_count == 0);  // none worn, none mended
  p.body.armour = sv::SqArmour::jacket;
  p.body.armour_count = 140;
  p.health = 149;
  run(*m, 3);
  CHECK_MSG(p.health == 150 && p.body.armour_count == 150,
            std::to_string(p.health) + " " + std::to_string(p.body.armour_count));
}

TEST(any_match_may_have_the_techs) {
  auto m = match("sv_techs q2", gc::Q2Pack::base);
  CHECK(!m->s().ctf.on && !m->s().hooks);
  CHECK(!sv::sq_holds(m->p(kLast).body, int(sv::SqWeapon::grapple)));
  run(*m, 2.2);
  for (const Q2Tech t : kAll) {  // one of each, on the floor or with who stands where it fell
    int held = 0;
    for (int i = 0; i < kPlayers; i++) held += sv::tech_of(m->s(), i) == t;
    CHECK(lying(*m, t) + held == 1);
  }
  m = match("sv_techs q2;dmflags 524288", gc::Q2Pack::base);
  give(*m, kLast, Q2Tech::amplifier);
  CHECK(sv::tech_of(m->s(), kLast) == Q2Tech::amplifier);
  run(*m, 0.12);
  CHECK(m->s().world.images[size_t(m->s().world.clients[kLast].numbers.stats[26])] == "tech2");
  CHECK(m->s().world.status_bar.find("if 26") != std::string::npos);
  int other = 0;
  while (!m->p(other).alive) other++;
  CHECK(other != kLast && hurt(*m, other, kLast, 20) == 40);
  kill(*m, kLast, -1);
  CHECK(lying(*m, Q2Tech::amplifier) == 1);
}

}  // namespace
