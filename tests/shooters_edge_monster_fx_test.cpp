// The monsters' attacks in the modern look (games/shooters_edge/app/monster_fx.hpp): the pack's
// shot models and the format's tracer bits name their kinds; the classic tracer lays specks either
// side of its line in turn; every modern kind but flesh glows and lights the place it lands, and
// the hot ones throw sparks off the face; a splash's light is gone by kSplashLightS.
//
// ge:summary Tests the monsters' missiles in the modern look: kinds, trails, glows, splashes
// ge:keywords test monster-fx acid flame void lava laser flesh tracer splash r_missiles shooter
// ge:skill shooter
#include <cstring>
#include <vector>

#include "check.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"

namespace {

namespace fx = shooters_edge::effects;
namespace gr = ge::render;

bool same(const fx::Particles& a, const fx::Particles& b) {
  return a.size() == b.size() &&
         (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof a[0]) == 0);
}

constexpr fx::MonsterShot kModern[] = {fx::MonsterShot::acid,      fx::MonsterShot::flame,
                                       fx::MonsterShot::void_ball, fx::MonsterShot::lava,
                                       fx::MonsterShot::laser,     fx::MonsterShot::flesh};

}  // namespace

TEST(the_packs_shot_models_and_the_tracer_bits_name_the_kinds) {
  const auto kind = [](const char* path) {
    const ge::classic::Replacement* r = ge::classic::replacement_of(path);
    return r == nullptr ? fx::MonsterShot::none : fx::monster_shot_of(r->effect);
  };
  CHECK(kind("progs/w_spike.mdl") == fx::MonsterShot::acid);
  CHECK(kind("progs/k_spike.mdl") == fx::MonsterShot::flame);
  CHECK(kind("progs/v_spike.mdl") == fx::MonsterShot::void_ball);
  CHECK(kind("progs/lavaball.mdl") == fx::MonsterShot::lava);
  CHECK(kind("progs/laser.mdl") == fx::MonsterShot::laser);
  CHECK(kind("progs/zom_gib.mdl") == fx::MonsterShot::flesh);
  CHECK(kind("progs/w_ball.mdl") == fx::MonsterShot::void_ball);
  CHECK(kind("progs/fireball.mdl") == fx::MonsterShot::lava);
  CHECK(kind("models/objects/loogy/tris.md2") == fx::MonsterShot::acid);
  CHECK(kind("progs/missile.mdl") == fx::MonsterShot::none);
  CHECK(fx::monster_shot_of_flags(fx::kTracerGreen) == fx::MonsterShot::acid);
  CHECK(fx::monster_shot_of_flags(fx::kTracerOrange) == fx::MonsterShot::flame);
  CHECK(fx::monster_shot_of_flags(fx::kTracerPurple) == fx::MonsterShot::void_ball);
  CHECK(fx::monster_shot_of_flags(fx::kTrailRocket) == fx::MonsterShot::none);
}

TEST(the_classic_tracer_lays_specks_either_side_of_its_line_in_turn) {
  const double from[3] = {0, 1, 0}, to[3] = {0.76, 1, 0};  // just over 30 units along x
  fx::Particles out;
  const int count = fx::classic_tracer(fx::MonsterShot::acid, from, to, 0, 1, {}, &out);
  CHECK(out.size() == size_t(10));
  CHECK(count == 10);
  CHECK(out[0].v[2] * out[1].v[2] < 0);  // one each side, square to the flight
  CHECK(out[0].v[0] == 0);
  CHECK(out[0].kelvin < 0 && out[0].life == 0.5f);
  fx::Particles none;
  fx::classic_tracer(fx::MonsterShot::laser, from, to, 0, 1, {}, &none);
  CHECK(none.empty());  // a laser is its model alone
}

TEST(a_splash_throws_off_the_face_it_hit_and_its_light_fades_out) {
  const double at[3] = {2, 1, 0}, normal[3] = {-1, 0, 0}, dir[3] = {1, 0, 0};
  for (const fx::MonsterShot k : {fx::MonsterShot::flame, fx::MonsterShot::laser}) {
    fx::Particles out;
    std::vector<gr::Blast> blasts;
    fx::monster_splash(k, at, normal, dir, 0, 3, 0, &blasts, &out);
    CHECK(!out.empty());
    for (const gr::Particle& p : out) CHECK(p.v[0] < 0.3f);  // back off the wall, never into it
    fx::Light light;
    CHECK(fx::splash_light(k, at, 0.01, &light));
    CHECK(!fx::splash_light(k, at, fx::kSplashLightS, &light));
  }
  // The fire bolt bursts into a small fireball.
  std::vector<gr::Blast> blasts;
  fx::Particles out;
  fx::monster_splash(fx::MonsterShot::flame, at, normal, dir, 0, 3, 0, &blasts, &out);
  CHECK(blasts.size() == size_t(1) && blasts[0].look == &fx::flame_burst_look());
}

TEST(the_shots_glow_and_light_the_place_they_land) {
  const double at[3] = {0, 1, 0}, dir[3] = {1, 0, 0};
  for (const fx::MonsterShot k : kModern) {
    fx::Light light;
    CHECK(fx::monster_glow(k, at, dir, 1, 0, &light) == (k != fx::MonsterShot::flesh));
    CHECK(fx::splash_light(k, at, 0, &light) == (k != fx::MonsterShot::flesh));
  }
}

TEST(q2_cables_and_flashes_are_known_by_name_and_drawn) {
  CHECK(fx::cable_of("te_parasite_attack") == fx::Cable::drain);
  CHECK(fx::cable_of("te_medic_cable_attack") == fx::Cable::heal);
  CHECK(fx::flash_of("te_monster_flash.rocket") == fx::Flash::rocket);
  CHECK(fx::flash_of("te_railtrail") == fx::Flash::none);
  const double from[3] = {0, 1, 0}, to[3] = {2, 1, 0}, dir[3] = {1, 0, 0};
  for (const fx::Cable c : {fx::Cable::drain, fx::Cable::heal}) {
    fx::Particles classic, again;
    fx::classic_cable(c, from, to, 3, &classic);
    fx::classic_cable(c, from, to, 3, &again);
    CHECK(!classic.empty() && same(classic, again));
  }
  fx::Light light;
  CHECK(fx::flash_light(fx::Flash::gun, from, 0, &light));
  CHECK(!fx::flash_light(fx::Flash::gun, from, 1, &light));
  ge::render::MuzzleFire fire;
  CHECK(fx::flash_fire(fx::Flash::gun, from, dir, 1, 0, &fire));
  CHECK(!fx::flash_fire(fx::Flash::rail, from, dir, 1, 0, &fire));
  fx::Particles sparks;
  fx::flash_sparks(fx::Flash::blaster, from, dir, 1, &sparks);
  CHECK(!sparks.empty());
}
