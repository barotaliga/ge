// Quake III Arena's row of the effects' module table (shooters_edge/client/world_fx.hpp's
// FxModule): no effect of the shared loop is its own (its frame's effects come sorted in its
// scene, q3_scene.hpp), and what it stands in a map drawn by its materials is q3_things.hpp's.
// Its rail's, plasma's and BFG's wall marks come as named points the shared glowing melts take.
//
// ge:summary Quake III's effects module row: its things in the classic picture, no loop effects
// ge:keywords q3 fx-module q3_fx_module make_things world-things module-table q3_shared_fx
// ge:keywords q3_pack_point glow-mark melt r_decals
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "core/math.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/q3/client/q3_things.hpp"

namespace shooters_edge::client {

namespace {

// The shared glowing melts in place of Quake III's own marks (q3_demo_fx.cpp's q3_glow_name),
// pressed on the face each burst stood off, out along its way.
bool q3_pack_point(FxState& s, const Effect& e, const double p[3], double t, FxFrame&) {
  const ge::render::GlowMark* look = e.name == "q3_slug_mark"   ? &effects::kSlugMark
                                     : e.name == "q3_bolt_mark" ? &effects::kBoltMark
                                     : e.name == "q3_ball_mark" ? &effects::kEnergyBallMark
                                                                : nullptr;
  if (look == nullptr) return false;
  const ge::camera::Vec3 way = engine_point(e.way);
  double n[3] = {way.x, way.y, way.z};
  const double len = ge::core::hypot3(n[0], n[1], n[2]);
  if (len <= 0) return true;  // no face under it: no mark
  for (double& k : n) k /= len;
  glow_mark(s, p, n, *look, t);
  return true;
}

// The lightning gun's bolt sent as its line (q3_scene_fx): the shared live beam under r_beams,
// else nothing of the shared loop's (its drawer's own bolt stands).
bool q3_beam(FxState&, const Effect&, bool beams, double) { return !beams; }

}  // namespace

extern const FxModule q3_fx_module;
const FxModule q3_fx_module = [] {
  FxModule row = no_fx();  // every effect answers "not its own"
  row.id = "q3";
  row.make_things = &make_q3_things;
  row.shots_enhanced_only = true;  // its rockets and blasts are its drawer's in the classic look
  row.flash_case = &q3_flash_case;
  row.gibs_its_dead = true;  // its bodies gib by its own rules
  row.own_hand_fires = q3_hand_fires();
  row.pack_point = &q3_pack_point;
  row.own_arrivals = true;  // its teleport flash, unless r_warps draws the shared warp
  row.beam = &q3_beam;
  return row;
}();

Q3SharedFx q3_shared_fx(const ge::classic::look::Picture* picture, bool classic) {
  Q3SharedFx out;
  if (picture == nullptr || classic) return out;
  const FxSwitches on = fx_switches(*picture);  // all off in the classic look
  out.trails = on.trails;
  out.explosions = on.explosions;
  out.scorches = on.explosions && on.decals;
  out.hits = on.hits;
  out.holes = on.hits && on.decals;
  out.glows = on.decals;
  out.blood = on.blood;
  out.shells = on.shells;
  out.muzzles = on.muzzles;
  out.warps = on.warps;
  out.beams = on.beams;
  return out;
}

}  // namespace shooters_edge::client
