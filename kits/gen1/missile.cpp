// The throw of a missile and its burst (missile.hpp).
//
// ge:summary A missile's start, aim with its stray, climb by its tics of flight, first half step
// ge:keywords missile throw slope tics stray half-step burst
// ge:skill gen1
// ge:test tests/gen1_monster_test.cpp
#include "gen1/missile.hpp"

#include <algorithm>

#include "gen1/fit.hpp"
#include "gen1/step.hpp"

namespace ge::gen1 {

namespace {

constexpr Fixed kHandHeight = from_units(32);
constexpr int kStray = 20;  // half what a monster's facing strays (monster.cpp)

}  // namespace

Body& throw_missile(Cast& cast, const Body& thrower, const Body& target, int kind) {
  const Kind& k = cast.kinds[size_t(kind)];
  Body& missile = make_body(cast, kind, thrower.x, thrower.y);
  missile.z = thrower.z + kHandHeight;
  cast.play(missile, k.wake_sound);
  missile.target = thrower.self;

  missile.facing = angle_to(target.x - thrower.x, target.y - thrower.y);
  if (target.is(kShadow)) {
    const int first = cast.chance->play();
    const int second = cast.chance->play();
    missile.facing.raw += static_cast<uint32_t>(first - second) << kStray;
  }
  const Fixed speed = from_units(k.speed);
  missile.vx = product(speed, cosine(missile.facing));
  missile.vy = product(speed, sine(missile.facing));
  const int tics = rough_distance(target.x - thrower.x, target.y - thrower.y).raw / speed.raw;
  missile.vz = {(target.z - thrower.z).raw / std::max(tics, 1)};

  hurry(cast, missile);
  missile.x += Fixed{missile.vx.raw >> 1};
  missile.y += Fixed{missile.vy.raw >> 1};
  missile.z += Fixed{missile.vz.raw >> 1};
  if (!move_to(*cast.level, missile, missile.x, missile.y)) burst(*cast.level, missile);
  return missile;
}

void burst_missile(Cast& cast, Body& missile) {
  if (!enter_state(cast, missile, cast.kind_of(missile).die)) return;
  hurry(cast, missile);
  cast.play(missile, cast.kind_of(missile).burst_sound);
}

}  // namespace ge::gen1
