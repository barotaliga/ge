// The grapple of capture the flag (games/shooters_edge/games/q2/server/q2_grapple.hpp): the hook
// thrown at a wall and at a man, the pull, and each way it is let go.
//
// ge:summary Tests Quake II's grapple: the hook bites a wall, strikes flesh, pulls, and lets go
// ge:keywords q2-grapple grapple hook cable pull let-go test
// ge:skill shooter
#include <string>

#include "check.hpp"
#include "shooters_edge/games/q2/server/q2_grapple.hpp"
#include "shooters_edge_q2_ctf_rig.hpp"

namespace {

using namespace ctf_rig;
using sv::Q2Hook;
using sv::SqWeapon;

constexpr int kGrapple = int(SqWeapon::grapple);

// Ana at `x` on the middle line, facing blue's wall, the grapple up.
std::unique_ptr<Match> armed(float x, const char* setting = kNoTechs) {
  auto m = match(setting);
  step_to(*m, 0, x);
  m->r.client_command(0, "use Grapple");
  run(*m, 2);
  CHECK(m->p(0).hand.weapon == kGrapple);
  return m;
}

float x_of(const Match& m, int i) { return float(m.p(i).move.origin[0]) / 8; }

int hooks(const Match& m) {
  int n = 0;
  for (const sv::Q2Missile& h : m.s().missiles) n += h.live && h.kind == sv::SqShot::grapple;
  return n;
}

std::unique_ptr<Match> hung() {
  auto m = armed(700);
  m->buttons[0] = sh::kButtonAttack;
  run(*m, 1.6);
  CHECK(m->p(0).grapple.hook == Q2Hook::hanging);
  return m;
}

TEST(everyone_has_a_grapple_in_capture_the_flag_and_keeps_it) {
  auto m = match();
  for (int i = 0; i < kPlayers; i++) CHECK(sv::sq_holds(m->p(i).body, kGrapple));
  CHECK(!sv::fight_droppable(m->s(), sv::sq_item("weapon_grapple", gc::Q2Pack::ctf)));
  auto plain = match("", gc::Q2Pack::base);
  CHECK(!sv::sq_holds(plain->p(0).body, kGrapple));
}

TEST(the_hook_bites_a_wall_and_draws_him_to_it) {
  auto m = armed(500);
  m->buttons[0] = sh::kButtonAttack;
  run(*m, 0.3);
  CHECK(m->p(0).grapple.hook == Q2Hook::flying && hooks(*m) == 1);
  CHECK(x_of(*m, 0) < 501);
  run(*m, 0.8);
  CHECK(sv::grapple_has(m->s(), 0));
  run(*m, 0.8);
  CHECK(m->p(0).grapple.hook == Q2Hook::hanging);
  CHECK_MSG(x_of(*m, 0) > kWallX - 40, std::to_string(x_of(*m, 0)));
  CHECK(heard(*m, "te_grapple_cable", sv::EventKind::trail_effect));
  for (const char* sample : sv::grapple_sounds())
    if (std::string(sample).find("grreset") == std::string::npos)
      CHECK_MSG(heard(*m, sample, sv::EventKind::sound), sample);
}

TEST(he_hangs_in_the_air_standing_still_not_in_his_jump) {
  auto m = hung();
  m->p(0).move.origin[2] = 150 * 8;
  run(*m, 0.12);
  CHECK(!m->p(0).on_ground);
  CHECK_MSG(m->p(0).pose.frame == 0, std::to_string(m->p(0).pose.frame));
}

TEST(letting_go_of_attack_lets_go_of_the_hook) {
  auto m = hung();
  m->buttons[0] = 0;
  run(*m, 0.22);
  CHECK(!sv::grapple_has(m->s(), 0) && hooks(*m) == 0);
  CHECK((m->p(0).move.flags & gc::kSqNoPrediction) == 0);
  CHECK(heard(*m, "grreset", sv::EventKind::sound));
}

TEST(a_man_is_struck_for_ten_and_the_hook_is_gone) {
  auto m = armed(100);
  step_to(*m, 2, 300);
  m->p(2).body.armour_count = 0;
  m->p(2).invulnerable_until = 0;
  const float before = m->p(2).health;
  m->buttons[0] = sh::kButtonAttack;
  for (int i = 0; i < 12 && m->p(2).health == before; i++) run(*m, 0.04);
  m->buttons[0] = 0;
  run(*m, 0.22);
  CHECK_MSG(before - m->p(2).health == 10, std::to_string(before - m->p(2).health));
  CHECK(!sv::grapple_has(m->s(), 0) && hooks(*m) == 0);
}

TEST(his_hands_are_free_while_he_hangs) {
  auto m = hung();
  m->r.client_command(0, "use Blaster");
  run(*m, 1.5);
  CHECK(m->p(0).hand.weapon == int(SqWeapon::blaster));
  m->buttons[0] = 0;
  run(*m, 0.5);
  CHECK(sv::grapple_has(m->s(), 0) && hooks(*m) == 1);
  m->r.client_command(0, "use Grapple");  // taken up again, attack not held
  run(*m, 1.5);
  CHECK(!sv::grapple_has(m->s(), 0));
}

TEST(death_and_a_new_life_let_go) {
  auto m = hung();
  kill(*m, 0, 2);
  CHECK(!sv::grapple_has(m->s(), 0));
  run(*m, 0.12);
  CHECK(hooks(*m) == 0);
}

TEST(no_fall_hurts_him_on_the_hook_nor_just_after) {
  auto m = hung();
  CHECK(sv::grapple_breaks_fall(m->s(), 0));
  m->buttons[0] = 0;
  run(*m, 0.05);
  CHECK(sv::grapple_breaks_fall(m->s(), 0));
  run(*m, 0.4);
  CHECK(!sv::grapple_breaks_fall(m->s(), 0));
}

TEST(any_match_may_have_the_grapple_in_the_hand_and_on_a_key) {
  auto m = match("sv_grapple q2", gc::Q2Pack::base);
  CHECK(!m->s().ctf.on && !m->s().techs);
  CHECK(sv::sq_holds(m->p(kLast).body, kGrapple));
  CHECK(m->p(kLast).hand.weapon == int(SqWeapon::blaster));
  step_to(*m, kLast, 700);
  m->r.client_command(kLast, "hook");
  run(*m, 1.6);
  CHECK(m->p(kLast).grapple.hook == Q2Hook::hanging);
  CHECK_MSG(x_of(*m, kLast) > kWallX - 40, std::to_string(x_of(*m, kLast)));
  CHECK(m->p(kLast).hand.weapon == int(SqWeapon::blaster));
  m->r.client_command(kLast, "unhook");
  CHECK(!sv::grapple_has(m->s(), kLast));
  step_to(*m, kLast, 500);
  m->r.client_command(kLast, "use Grapple");
  run(*m, 2);
  m->buttons[kLast] = sh::kButtonAttack;
  run(*m, 0.3);
  CHECK(m->p(kLast).grapple.hook == Q2Hook::flying);
}

TEST(the_key_does_nothing_where_the_match_took_no_grapple) {
  auto m = match("", gc::Q2Pack::base);
  m->r.client_command(0, "hook");
  CHECK(hooks(*m) == 0 && heard(*m, "There is no grapple in this match."));
  auto flags = match();  // capture the flag's own is held in the hand alone
  flags->r.client_command(0, "hook");
  CHECK(hooks(*flags) == 0);
}

}  // namespace
