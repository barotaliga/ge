// Tests: a soldier shot with the quad bursts, whichever game's shotgun fired it. Quake's rules
// count a shotgun's shot as one blow: 30 health less a quad shot's damage is far under the
// soldier's gib limit (-35), so its body turns its head and three gibs fly. Another game's shotgun
// in Quake's slot (classic remix's `cr_items`) must do the same: told pellet by pellet, the first
// two would kill it at a few points below nothing and the rest meet a body that takes no more.
//
// ge:summary Tests: a quad shotgun's kill gibs a soldier with Quake's, Quake II's and III's guns
// ge:keywords test gib gibbed quad shotgun pellets one-blow soldier cr_items campaign-mod
// ge:skill quakec shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge_campaign_fixture.hpp"

using namespace campfix;
namespace pf = shooters_edge::profiles;

namespace {

const char* kSoldier = R"({
"classname" "monster_army"
"origin" "-320 0 24"
"angle" "180"
}
)";

struct Killed {
  std::string body;  // the model the soldier's entity shows after the shot
  int gibs = 0;      // the pieces thrown beside it
};

std::string model_of(Game& g, int e) {
  const sh::Edict& ed = g.s().sv.edicts[static_cast<size_t>(e)];
  if (ed.free || ed.modelindex <= 0) return "";
  return g.s().models[static_cast<size_t>(ed.modelindex)];
}

// The soldier 96 units off shot once with the weapon on key `gun`, the quad on or not.
Killed shot_dead(int gun, bool quad, const std::vector<std::string>& arsenal) {
  Game g(kSoldier, arsenal);
  sh::Edict& me = g.s().sv.edicts[1];
  me.flags |= 64 | 128;          // unhurt and unseen
  g.set(1, g.f().items, 1 | 2);  // the shotgun and the super shotgun
  g.set(1, g.f().ammo_shells, 50);
  for (int i = 0; i < 2 * kFrames; i++)
    CHECK_MSG(g.frame(0, 0, static_cast<uint8_t>(i == 0 ? gun : 0)), g.error);  // raised
  int soldier = 0;
  for (int e = 2; e < g.s().sv.num_edicts; e++)
    if (model_of(g, e) == "progs/soldier.mdl") soldier = e;
  CHECK(soldier != 0);
  if (quad) {
    const pg::Def* until = pg::find_field(mod(), "super_damage_finished");
    CHECK(until != nullptr);
    if (until != nullptr) g.set(1, until->offset, static_cast<float>(g.s().sv.time) + 30);
  } else {
    g.s().sv.edicts[static_cast<size_t>(soldier)].health = 1;
  }
  for (int i = 0; i < 12; i++) CHECK_MSG(g.frame(0, 1), g.error);
  Killed out;
  out.body = model_of(g, soldier);
  for (int e = 2; e < g.s().sv.num_edicts; e++)
    if (model_of(g, e).starts_with("progs/gib")) out.gibs++;
  CHECK_MSG(g.s().q.faults == 0, g.s().q.last_fault);
  return out;
}

void bursts(int gun, const std::vector<std::string>& arsenal, const char* whose) {
  const Killed k = shot_dead(gun, true, arsenal);
  CHECK_MSG(k.body == "progs/h_guard.mdl", std::string(whose) + ": the body is " + k.body);
  CHECK_MSG(k.gibs == 3, std::string(whose) + ": gibs " + std::to_string(k.gibs));
}

}  // namespace

TEST(quakes_quad_shotgun_bursts_a_soldier) {
  bursts(2, {}, "the shotgun");
  bursts(3, {}, "the double shotgun");
  const Killed plain = shot_dead(2, false, {});
  CHECK_MSG(plain.body == "progs/soldier.mdl" && plain.gibs == 0, plain.body);
}

#if SE_BUILT_Q2
TEST(quake_iis_quad_shotguns_burst_a_soldier_in_quake) {
  const std::vector<std::string> worn = pf::arsenal_lines(pf::remix_arsenal("q1", "q2")->arsenal);
  bursts(2, worn, "Quake II's shotgun");
  bursts(3, worn, "Quake II's super shotgun");
}
#endif

#if SE_BUILT_Q3
TEST(quake_iii_arenas_quad_shotgun_bursts_a_soldier_in_quake) {
  bursts(3, pf::arsenal_lines(pf::remix_arsenal("q1", "q3")->arsenal), "Quake III's shotgun");
}
#endif
