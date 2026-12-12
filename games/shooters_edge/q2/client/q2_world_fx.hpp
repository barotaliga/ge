// QUAKE II'S OWN EFFECTS IN THE WORLD, as the effect loop asks for them (client/world_fx.hpp's
// FxModule, its row of the effects'
// module table, `q2_fx_module`): its named effects, its
// trails, its model effects in the classic look, the mission packs' hits and lines, and the marks
// a flying entity's effect bits leave.
//
// ge:summary Quake II's own effects as the effect loop's module hooks (q2_fx_module)
// ge:keywords q2-effects fx-module module_fx q2_fx_module fx_modules q2_named_fx q2_model_fx
// ge:keywords q2_classic_blast
// ge:keywords q2_cable q2_held_line q2_pack_point q2_sustains q2_mark_fx client-module
// ge:skill render shooter
// ge:test tests/shooters_edge_q2_pack_fx_test.cpp
#pragma once

#include "shooters_edge/client/world_fx.hpp"

namespace shooters_edge::client {

// QUAKE II'S OWN (q2/client/q2_world_fx.cpp): a named `sq_*` effect `e` at `p` (engine m; `dust`:
// a warp's dust already covers it), a trail `sq_bubbles`/`sq_force_wall` over `from`..`to` (false
// for any other name; the bubbles as the engine's own under r_bubbles), and a flying entity's
// effect-bit mark (`Q2Look::Missile`) and spinning lights at `to` (`moved`: it has a stretch from
// `from`) at `t` s.
void q2_named_fx(FxState& s, const Effect& e, const double p[3], bool dust, double t, FxFrame& out);
bool q2_named_trail(FxState& s, const Effect& e, const double from[3], const double to[3], double t,
                    FxFrame& out);
// Quake II's bubbles under r_bubbles (the trail above made them into `own_bubbles`): each live
// one placed as the engine's bubble sprite (EffectModel::bubble), the spent ones dropped.
void q2_place_bubbles(FxState& s, int effect_models, double t, FxFrame& out);
// QUAKE II'S MODEL EFFECTS in the classic look (q2/client/q2_world_fx.cpp, q2_model_fx.hpp): the
// pool's effects of kind `code` at `at` off a face along `way` (map units); a blast of kind `code`
// (its specks unless `no_specks`, its ball or burst and its light; false: not one of Quake II's
// own, drawn as any game's); a monster's or the grapple's cable held for 0.2 s by its source (false
// for any other effect); the BFG's laser; and each frame every live one placed as a model (the
// cables' segments, `me` the player's own origin for his own) and lit, the lasers as strips.
void q2_model_fx(FxState& s, int code, const sh::Vec3f& at, const sh::Vec3f& way, double t);
// A mission pack's hit that is not a bullet's under r_hits (q2_enhance_fx.hpp), its spark light
// with it: false for any other code.
bool q2_enhance_pack_hit(FxState& s, int code, const double p[3], const double normal[3], double t,
                         FxFrame& out);
// The same for an effect named by our rules (q2_temp_fx.hpp's kQ2PackTes; false for any other).
bool q2_named_pack_hit(FxState& s, const Effect& e, const double p[3], double t, FxFrame& out);
bool q2_classic_blast(FxState& s, int code, const sh::Vec3f& at, const double p[3], bool no_specks,
                      double t, FxFrame& out);
bool q2_cable(FxState& s, const Effect& e, double t);
// Its own branch of the effect loop at `stage` (q2/client/q2_world_fx_hits.cpp): a round's puff and
// the blood's when the enhanced hits are off, cl_disable_particles's blood, the blaster's and the
// BFG's landings, the monsters' cables and flashes, the rail as cl_railtrail_type draws it.
bool q2_effect(FxStage stage, const FxHit& h, FxState& s, double t, FxFrame& out);
// What it says of a blast of its kind `code`: its switches' specks and ball, and with our weapons
// what it burns as (q2_world_fx_hits.cpp).
void q2_blast_says(const FxState& s, const FxScene& l, int code, BlastSays& out);
// Its switches on the lights (cl_dlight_hacks, cl_muzzleflashes, cl_smooth_explosions), a blast's
// age as cl_smooth_explosions shows it, and a flash's light's age as cl_muzzlelight_time makes it.
void q2_lights_say(const FxState& s, LightsSay& out);
double q2_blast_age_of(const FxState& s, double age);
double q2_muzzle_age_of(const FxState& s, double age);
// Its missiles' own: cl_disable_particles's trails cut, the blaster's specks and the thinning smoke
// with our weapons; a bleeding piece's own reds; the flies round a corpse.
bool q2_flight(FlightStage stage, const FxScene& l, FxState& s, const Missile& m,
               const double from[3], const double to[3], double t, FxFrame& out);
bool q2_piece_trail(FxState& s, const Placed& m, const double from[3], const double to[3],
                    int& count, FxFrame& out);
void q2_scene_fx(const FxScene& l, FxState& s, double t, double dt, FxFrame& out);
void q2_laser(FxState& s, const Effect& e, double t);
// Ground Zero's: a tesla's bolt or a heat beam held by its source (false for any other effect),
// and a point effect by our rules' name (q2_temp_fx.hpp's kQ2PackTes; false for any other).
bool q2_held_line(FxState& s, const Effect& e, double t);
bool q2_pack_point(FxState& s, const Effect& e, const double p[3], double t, FxFrame& out);
// Its beams by code (the BFG's laser 23; a heat beam 38 or 39 under r_beams, `beams`) and by our
// rules' name (`te_heatbeam`, `te_monster_heatbeam` under r_beams); false for any other.
bool q2_beam(FxState& s, const Effect& e, bool beams, double t);
bool q2_named_beam(FxState& s, const Effect& e, bool beams, double t);
// A heat beam (38, 39) under r_beams: a hot strip in kQ2HeatBeamRgb, kQ2HeatBeamU units
// wide, as long as the BFG's laser lives (the next message brings the next), never the arc gun's
// bolt.
void q2_enhance_heat_beam(FxState& s, const Effect& e, double t);
void q2_draw_model_fx(FxState& s, int effect_models, const PlayerState& me, int me_entity, double t,
                      FxFrame& out);
// The widow beam-outs and the A-M bomb's blasts still growing at `t`: a sphere of specks each frame
// (q2/client/q2_world_fx.cpp).
void q2_sustains(FxState& s, double t, FxFrame& out);
void q2_mark_fx(FxState& s, const Missile& m, bool moved, const double from[3], const double to[3],
                double t, FxFrame& out);

// Quake II's effects as the effect loop's hooks (the functions above), its row of the effects'
// module table (fx_modules.cpp.in).
extern const FxModule q2_fx_module;

}  // namespace shooters_edge::client
