// games/shooters_edge/games/q3/client/q3_strikes.hpp: Quake III Arena's rails, bullets, pellets,
// bolts and hard bursts are strikes on a slime, one key each for as long as they are told; a bullet
// comes from its muzzle; a plasma's burst, blood with no muzzle and an old rail are none.
//
// ge:summary Tests for Quake III's shots read as strikes on a slime
// ge:keywords test q3_strikes slime rail bullet pellet lightning blast key
// ge:skill shooter water testing
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/client/q3_strikes.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

std::vector<cl::LiquidStrike> read(const cl::Q3Scene& scene) {
  std::vector<cl::LiquidStrike> out;
  cl::q3_strikes(scene, out);
  return out;
}

}  // namespace

TEST(a_rail_is_one_strike_while_it_is_drawn) {
  cl::Q3Scene s;
  s.time_ms = 1050;
  s.effects.push_back(
      {.kind = cl::Q3EffectKind::rail, .born_ms = 1000, .at = {0, 0, 64}, .to = {0, 128, 0}});
  const auto first = read(s);
  s.time_ms = 1200;
  const auto again = read(s);
  CHECK(first.size() == 1);
  CHECK(again.size() == 1);
  CHECK(first[0].key != 0 && first[0].key == again[0].key);
  CHECK(!first[0].blast && first[0].from[1] > first[0].to[1]);  // down, world y up
  s.time_ms = 1500;
  CHECK(read(s).empty());
}

TEST(what_bursts_hard_is_a_blast_and_plasma_is_not) {
  cl::Q3Scene s;
  s.time_ms = 10;
  for (const int32_t w :
       {gc::kQ3RocketLauncher, gc::kQ3GrenadeLauncher, gc::kQ3Bfg, gc::kQ3PlasmaGun})
    s.effects.push_back({.kind = cl::Q3EffectKind::burst, .weapon = w, .at = {float(w), 0, 0}});
  s.effects.push_back({.kind = cl::Q3EffectKind::blood});
  const auto got = read(s);
  CHECK(got.size() == 3);
  for (const cl::LiquidStrike& g : got) CHECK(g.blast && g.key != 0);
  CHECK(got[0].key != got[1].key);
}

TEST(a_bullet_comes_from_its_muzzle_and_a_bolt_is_held) {
  cl::Q3Scene s;
  s.effects.push_back({.kind = cl::Q3EffectKind::burst,
                       .from_muzzle = true,
                       .weapon = gc::kQ3Machinegun,
                       .at = {0, 0, 0},
                       .to = {0, 0, 100}});
  s.lines.push_back({.weapon = gc::kQ3LightningGun, .owner = 3, .to = {0, 0, -10}});
  s.lines.push_back({.weapon = gc::kQ3Shotgun, .owner = 3, .to = {1, 0, -10}});
  s.lines.push_back({.weapon = gc::kQ3Shotgun, .owner = 3, .to = {1, 0, -10}});
  const auto got = read(s);
  CHECK(got.size() == 4);
  CHECK(got[0].from[1] > 2 && got[0].to[1] == 0);
  CHECK(got[1].held == 4 && got[1].key == 0);
  CHECK(got[2].key != 0 && got[2].key != got[3].key);  // two pellets on one line are two
}
