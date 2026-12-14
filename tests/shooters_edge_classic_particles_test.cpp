// Quake's classic specks stepped frame by frame (games/shooters_edge/app/classic_particles.hpp):
// the effects mark what they throw, the mark comes off for the other looks, an explosion's specks
// step along their ramps and are gone when the ramp ends, blood falls and goes at its time, and a
// paused frame hands nothing new to the pool.
//
// ge:summary Tests the classic look's stepped specks: marks, ramps, gravity, life, the pause
// ge:keywords test classic-particles specks ramp explosion blood mark
// ge:skill shooter
#include <vector>

#include "check.hpp"
#include "shooters_edge/app/classic_particles.hpp"
#include "shooters_edge/app/effects.hpp"

namespace {

namespace fx = shooters_edge::effects;

std::vector<uint8_t> grey_palette() {
  std::vector<uint8_t> p(768);
  for (size_t i = 0; i < 768; ++i) p[i] = uint8_t(i / 3);
  return p;
}

}  // namespace

TEST(the_effects_mark_their_specks_and_the_mark_comes_off) {
  const std::vector<uint8_t> pal = grey_palette();
  const double at[3] = {0, 0, 0};
  fx::Particles out;
  fx::explosion(at, 7, pal, &out);
  fx::blood(at, 20, false, 8, pal, &out);
  CHECK(out.size() == 1044u);
  for (const auto& q : out) CHECK(fx::is_classic(q));
  ge::render::Particle q = out.front();
  fx::unmark_classic(q);
  CHECK(!fx::is_classic(q));
  CHECK(q.hops == 0 && q.accel[0] == 0 && q.accel[1] == 0 && q.accel[2] == 0);
}

TEST(an_explosion_steps_its_ramps_and_is_gone_within_a_second) {
  const std::vector<uint8_t> pal = grey_palette();
  const double at[3] = {0, 0, 0};
  fx::Particles births;
  fx::explosion(at, 7, pal, &births);
  fx::ClassicParticles c;
  fx::take_classic(c, births);
  CHECK(births.empty());
  CHECK(c.live.size() == 1024u);
  // The first frame shows every speck at the bright ramp's first entry, opaque and unmoving.
  fx::Particles shown;
  const double dt = 1.0 / 72;
  fx::step_classic(c, dt, pal, shown);
  CHECK(shown.size() == 1024u);
  for (const auto& q : shown) {
    CHECK(q.tint[0] == shown.front().tint[0]);
    CHECK(q.v[0] == 0 && q.v[1] == 0 && q.v[2] == 0 && q.fall == 0);
    CHECK(q.age > 0 && q.age < q.life);
  }
  // Then each one's entry is on its ramp, and all are gone by 0.8 s (8 steps at 10 a second).
  for (int i = 0; i < 20; ++i) fx::step_classic(c, dt, pal, shown);
  for (const fx::ClassicSpeck& s : c.live) {
    bool on = false;
    for (int e : fx::kClassicRamp1) on = on || s.colour == e;
    for (int e : fx::kClassicRamp2) on = on || s.colour == e;
    CHECK(on);
  }
  for (int i = 0; i < 40; ++i) fx::step_classic(c, dt, pal, shown);
  CHECK(c.live.empty());
}

TEST(blood_falls_and_goes_at_its_time) {
  const std::vector<uint8_t> pal = grey_palette();
  const double at[3] = {0, 1, 0};
  fx::Particles births;
  fx::blood(at, 40, false, 3, pal, &births);
  fx::ClassicParticles c;
  fx::take_classic(c, births);
  fx::Particles shown;
  fx::step_classic(c, 0.1, pal, shown);
  for (const fx::ClassicSpeck& s : c.live) {
    CHECK(s.kind == fx::ClassicKind::fall);
    CHECK(s.v[1] < 0);  // gravity's pull, 40 units/s² a frame of 0.1 s
    CHECK(s.colour >= 72 && s.colour < 80);
  }
  for (int i = 0; i < 6; ++i) fx::step_classic(c, 0.1, pal, shown);
  CHECK(c.live.empty());  // at most 0.4 s
}

TEST(a_paused_frame_hands_nothing_new) {
  const std::vector<uint8_t> pal = grey_palette();
  const double at[3] = {0, 0, 0};
  fx::Particles births;
  fx::explosion(at, 1, pal, &births);
  fx::ClassicParticles c;
  fx::take_classic(c, births);
  fx::Particles shown;
  fx::step_classic(c, 0, pal, shown);
  CHECK(shown.empty());
  CHECK(c.live.size() == 1024u);
}
