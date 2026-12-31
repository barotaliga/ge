// Quake III Arena's row of the effects' module table (shooters_edge/client/effects/world_fx.hpp's
// FxModule): no effect of the shared loop is its own (its frame's effects come sorted in its
// scene, q3_scene.hpp), and what it stands in a map drawn by its materials is q3_things.hpp's.
//
// ge:summary Quake III's effects module row: its things in the classic picture, no loop effects
// ge:keywords q3 fx-module q3_fx_module make_things world-things module-table q3_shared_fx
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "bsp/map.hpp"
#include "core/math.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/games/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/games/q3/client/q3_effect_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_effect_meshes_internal.hpp"
#include "shooters_edge/games/q3/client/q3_lent_names.hpp"
#include "shooters_edge/games/q3/client/q3_things.hpp"
#include "shooters_edge/games/q3/defs/q3_arm_strings.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;

// The lightning gun's bolt sent as its line (q3_scene_fx): the shared live beam under r_beams,
// else nothing of the shared loop's (its drawer's own bolt stands).
bool q3_beam(FxState&, const Effect&, bool beams, double) { return !beams; }

// Quake III Arena's rail in another game's window (its railgun fired whole by that game's rules,
// classic remix): its core as its own game draws it by default (`cg_oldRail` 1): one glowing line
// from the muzzle to where it ended, `r_railCoreWidth`'s 6 units each side, in the default first
// colour (blue) at three quarters, fading out over `cg_railTrailTime`'s 400 ms, lying 12 units
// below its shot at the muzzle's end and 8 at the far one. Its round's blow on a body is a slug's
// (fallen_blows.hpp's SlugLine).
constexpr double kRailCoreUnits = 6, kRailFadeS = 0.4;
using detail::q3_effect_meshes::kRailDropFar;  // the drops its own drawer gives it
using detail::q3_effect_meshes::kRailDropNear;
constexpr float kRailCoreRgb[3] = {0, 0, 0.75f};
constexpr uint32_t kRailTint = 0x4060ff;  // that blue as light
bool rail_line(const FxScene& l, FxState& s, const Effect& e, const double from[3],
               const double to[3], double t, FxFrame& out) {
  SlugLine slug;
  for (int k = 0; k < 3; ++k) slug.from[k] = from[k], slug.to[k] = to[k];
  slug.t = t;
  s.slugs.push_back(slug);
  if (take_lent_rail(l, s, e, out)) return true;  // its own drawer's: the core and the strike
  if (s.on.beams) {                               // the shared line, in its core's colour
    static const ge::render::StrandLook* const kRail = ge::render::strand_look("strand.rail");
    trail_line(l, *kRail, drawn_root(s, e.at), e.end, s.seed++, out, kRailTint);
    rail_light(s, drawn_root(s, e.at), e.end, t, kRailTint);
    return true;
  }
  HeldBeam b;         // held by no one: it stays where it was fired
  b.q2_trail = true;  // the shared fading line, drawn in either look
  b.shot.born_s = t;
  b.shot.end_s = t;  // let go at once: the whole of its life its fade
  b.shot.seed = s.seed++;
  for (int k = 0; k < 3; ++k) b.shot.from[k] = from[k], b.shot.to[k] = to[k];
  // It lies a little lower than its shot went, the muzzle's end lower than the far one.
  b.shot.from[1] -= double(kRailDropNear) * ge::bsp::kUnitM;
  b.shot.to[1] -= double(kRailDropFar) * ge::bsp::kUnitM;
  b.seen = t;
  b.trail_fade_s = float(kRailFadeS);
  b.trail_m = float(2 * kRailCoreUnits * ge::bsp::kUnitM);
  for (int k = 0; k < 3; ++k) b.trail_rgb[k] = kRailCoreRgb[k];
  s.beams.push_back(b);
  return true;
}

// The bubbles a shot or a missile leaves under water, sent as its line (q3_scene_fx, cut to the
// stretch under water by the shared loop): the engine's rising bubbles under r_bubbles, one every
// `count` units, each starting, drifting and lasting as its drawer's own would; else nothing of
// the shared loop's (its drawer's own bubbles stand).
bool q3_named_trail(const FxScene& l, FxState& s, const Effect& e, const double* from,
                    const double* to, double t, FxFrame& out) {
  if (e.name == gc::kQ3RailLine) return rail_line(l, s, e, from, to, t, out);
  if (e.name == kQ3RailStrand) {  // else its drawer's own core and rings
    static const ge::render::StrandLook* const kRail = ge::render::strand_look("strand.rail");
    if (s.on.beams) {
      const size_t was = out.trail_lines.size();
      trail_line(l, *kRail, drawn_root(s, e.at), e.end, s.seed++, out, uint32_t(e.colour));
      rail_light(s, drawn_root(s, e.at), e.end, t, uint32_t(e.colour));
      if (out.trail_lines.size() > was) out.trail_lines[was].gun_of = e.entity;
    }
    return true;
  }
  if (e.name != kQ3BubblesTrail) return false;
  // The trails' own strands boil and bubble there (r_trails: missiles, rounds and rails).
  if (s.on.trails || !s.on.bubbles) return true;
  const uint32_t seed = s.seed++;
  for (const Q3Mote& m : q3_bubbles_along(e.end, e.at, float(e.count), seed)) {
    effects::RisingBubble b;
    b.at[0] = m.at.x, b.at[1] = m.at.y, b.at[2] = m.at.z;
    b.vel[0] = m.drift.x, b.vel[1] = m.drift.y, b.vel[2] = m.drift.z;
    b.life = double(m.life_ms) / 1000;
    keep_bubble(s, b, t);
  }
  return true;
}

// Its BFG bursts as plasma; its other blasts are the shared ones.
void q3_blast_says(const FxState& /*s*/, const FxScene& /*l*/, int code, BlastSays& out) {
  out.known = code == kQ3PlasmaBlast;
  if (out.known) out.of = effects::BlastOf::great_plasma;
}

}  // namespace

extern const FxModule q3_fx_module;
const FxModule q3_fx_module = [] {
  FxModule row = no_fx();  // every effect answers "not its own"
  row.id = "q3";
  row.make_things = &make_q3_things;
  row.lends = &q3_lends;
  row.lend_things = &make_q3_lent_things;
  row.lent_fire = [](std::string_view model) -> LentFire {
    const int32_t weapon = q3_lent_weapon(model);
    if (weapon <= 0) return {};
    const std::string_view fire = q3_hand_fires()[size_t(weapon)];
    return {fire.empty() ? std::string_view("none") : fire, q3_flash_case(weapon, false)};
  };
  row.shots_enhanced_only = true;  // its rockets and blasts are its drawer's in the classic look
  row.flash_case = &q3_flash_case;
  row.gibs_its_dead = true;  // its bodies gib by its own rules
  row.body_sounds = {.thud = "sound/player/land1.wav",
                     .wet = "sound/player/gibimp1.wav",
                     .clatter = "sound/weapons/grenade/hgrenb1a.wav"};
  row.own_hand_fires = q3_hand_fires();
  row.own_arrivals = true;  // its teleport flash, unless r_warps draws the shared warp
  row.blast_says = &q3_blast_says;
  row.beam = &q3_beam;
  row.named_trail = &q3_named_trail;
  row.place_bubbles = &place_own_bubbles;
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
  out.blood = on.blood;
  out.shells = on.shells;
  out.muzzles = on.muzzles;
  out.warps = on.warps;
  out.beams = on.beams;
  out.burns = on.beams && on.decals;
  out.bubbles = on.bubbles;
  return out;
}

}  // namespace shooters_edge::client
