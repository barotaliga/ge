// WHAT THE MODERN LOOK ADDS TO A MAP, EACH BEHIND ITS SWITCH: the passes the world frame
// (world_draw.hpp) draws over the BSP renderer's walls in the modern look: the water (reflecting,
// refracting, rippled), the lava and the slime (render/liquid.hpp), the torches' burning gas and
// the braziers' bonfires throwing sparks into the wind (bsp/app/bsp_flames.hpp, r_bonfires,
// the wind bsp/app/bsp_air.hpp's). Each reads the player's
// switch (games/shooters_edge/enhance's `Switches`, the switches' cvars) every frame, so
// `r_water 0` in the console shows the pack's own warped water on the next frame; the classic look
// draws none of them.
//
// The lava's heat haze and the gas over lava and slime are the liquids' own (r_heathaze,
// r_fumes), stirred into plumes round the bodies burning or fuming in them (`stir_extras`).
//
// The switches that change the BSP renderer's own options (the teleporters' and the pools' light)
// are applied by `dress_extras`. THE WATER'S STOP
// (app/look.hpp's Stops, read every frame): low a still surface lit by the room (no chop, no
// reflection, no wet band at the waterline, no sun under it), medium the chop and the screen
// marched for its reflection, high the map drawn again in the pool's plane for its mirror (the
// dearest part: the whole map's faces again) and the sun's caustics and shafts. A liquid
// switched off is drawn by the BSP renderer as the pack's warped surface. Under the water the view
// is the engine's (render/underwater.hpp), and the room over the surface is drawn without the
// map's visibility, which the map's tools often worked out with the liquids opaque.
//
// The water mirrors the room it lies in (the map drawn again in its plane,
// bsp/app/bsp_views.hpp), its waves grown by the map's wind (sv_wind, sv_wind_dir) as far as
// the pool is open to it (bsp/app/bsp_liquids.hpp's pool site; r_wind 0: still air), and the eye
// is in it when the map says so (the leaf at the eye), at any depth and in a flooded passage beyond
// the top.
//
// ge:summary The modern look's water, lava, slime and flames in the window, by switch
// ge:keywords world-extras water lava slime liquids flames torches wind
// ge:keywords underwater warped-liquids planar-mirror bsp-views pool-wind
// ge:keywords wade_extras wading r_wade plunge splash fireball lava-ball
// ge:keywords swim_extras swimmer wake stroke water-entry crater ragdoll-splash
// ge:keywords enhance switches r_water r_lava r_slime r_flames r_shadows_live
// ge:keywords bonfires r_bonfires sparks extras_births r_water_quality water-stop
// ge:keywords r_heathaze r_fumes stir_extras extras_level_at heat-haze fumes
// ge:keywords acid_extras hear_extras extras_liquid_near acid slime contacts corpse gib item
// ge:skill render shooter enhance
#pragma once

#include <memory>
#include <span>

#include "audio/synth.hpp"
#include "bake/scene.hpp"
#include "bsp/app/bsp_air.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/draw_data.hpp"
#include "gpu/device.hpp"
#include "render/flame.hpp"
#include "render/frame.hpp"
#include "render/liquid.hpp"
#include "render/particles.hpp"
#include "render/sky.hpp"
#include "render/view.hpp"
#include "render/viewmodel.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/client/world/acid_things.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace shooters_edge::client {

struct WorldExtras;
struct LiquidHit;  // world_fx.hpp
struct FxFrame;
struct WorldExtrasDeleter {
  void operator()(WorldExtras* x) const;
};
using WorldExtrasPtr = std::unique_ptr<WorldExtras, WorldExtrasDeleter>;

// The passes for `scene` (its liquids found and laid out), their pipelines into `pipelines` while
// the map loads. `switches` (the switches as drawn), `air` and `stops` are read every frame
// and must outlive the extras.
WorldExtrasPtr create_extras(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines,
                             const wgpu::BindGroupLayout& frame, const ge::bsp::app::Scene& scene,
                             const ge::classic::Switches& switches,
                             const ge::bsp::app::AirCvars& air,
                             const shooters_edge::look::Stops& stops, const ge::render::Sky& sky);
// The same in parts, so a window can make one a frame (each parses its shaders: 10 to 20 ms):
// `new_extras` (`water_lit`: the game's, bsp_liquids.hpp), then every part from 0 to kExtrasParts -
// 1 in order (0 the water, 1 the lava and slime, 2 the flames and the map's bodies laid out).
inline constexpr int kExtrasParts = 3;
WorldExtrasPtr new_extras(const ge::bsp::app::Scene& scene, const ge::classic::Switches& switches,
                          const ge::bsp::app::AirCvars& air,
                          const shooters_edge::look::Stops& stops, double water_lit = 1);
void create_extras_part(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines,
                        const wgpu::BindGroupLayout& frame, const ge::render::Sky& sky,
                        WorldExtras& x, int part);
// Again at every resize, after the frame's targets are made.
void bind_extras_targets(ge::gpu::Device& device, WorldExtras& x,
                         const ge::render::FrameTargets& targets);

// Before the frame's uniforms are filled: the switches on the renderer's `options`, the wind at
// the view's time on the fires.
void dress_extras(WorldExtras& x, const ge::render::FrameView& view,
                  ge::bsp::app::Options& options);
// What the switches alone set on the renderer's `options` (dress_extras's part that needs no
// extras): a world in the classic look, whose extras are not made yet, is dressed by this.
void dress_switches(const ge::classic::Switches& on, ge::bsp::app::Options& options);
// After the BSP renderer is prepared: each pass's upload (hidden by its switch or by the classic
// look); `uniforms` the frame's own block as filled for this frame (the water's mirror is its
// camera turned over), `movers` the brush models where they stand (they hold the lava's smoke under
// them), `guests` the living light's lights of the moment, which fall on the liquids too.
void prepare_extras(ge::gpu::Device& device, WorldExtras& x, ge::bsp::app::BspDraw& bsp,
                    const ge::render::FrameView& view, const ge::bsp::app::Options& options,
                    const ge::render::FrameUniforms& uniforms,
                    std::span<const ge::bsp::app::Mover> movers,
                    std::span<const ge::bake::Light> guests = {});
// The living light on the liquids worked out before the frame that asks for it (a lab's pictures).
void wait_extras_living(WorldExtras& x);
// The room's cube (render/room_probe.hpp) the water falls back to off its mirror; nullptr none.
void set_extras_probe(ge::gpu::Device& device, WorldExtras& x, const wgpu::TextureView* cube);
// After prepare_extras: whether the water needs that cube at `t_s`: some is in view from over it,
// or was a moment ago, and it may mirror nothing off the screen (r_mirrors 2).
bool extras_want_room(WorldExtras& x, double t_s);
// Before prepare_extras: the players wading in lava or slime this frame (`models`' players and
// `self`, the local player, when not null) stamped onto the surface they stand in (r_wade,
// render/liquid_wade.hpp), at the frame's time `t_s`, with the players a game draws itself
// (`game_bodies`, FxFrame's); and every other thing in `models` that crossed a lava's surface since
// the frame before (a ball of lava hurled out of it) a plunge: a heave going out, a crater and a
// splash coming down.
void wade_extras(WorldExtras& x, std::span<const Placed> models,
                 std::span<const Placed> game_bodies, const Placed* self, double t_s);
// THE STEPS IN THE WATER (the modern look's water): each foot of `figures` that comes down in the
// shallows sets off a ring where it lands, the larger the faster and the heavier its owner; a leap
// that ends in them one larger ring; standing still none (shooter/footfalls.hpp, which says where
// and when the feet land). Before swim_extras, which leaves whoever wades to his steps.
void step_extras(WorldExtras& x, std::span<const FigureBox> figures, const FxFrame& fx, double t_s);
// THE WATER ROUND THE FIGURES (the modern look's water): every figure by a water body this frame
// (`figures`, world_models.hpp's figure_boxes: the players, the local one among them, the monsters,
// the gibs, the limp bodies), at `t_s`: one whose feet go through the surface opens a crater with
// its ring (water/entry.hpp, by its weight and speed; a body tossed up out of it a ring alone), no
// drops thrown up; one in it with its head at the
// surface leaves the rings of its strokes behind it while it swims (water/wake.hpp's wake_trail,
// the Kelvin wake of its length and draught), and a small ring now and then treading water. The
// rings run on across a pool's seams as a shot's do.
void swim_extras(WorldExtras& x, std::span<const FigureBox> figures, double t_s);
// Whether `at` (world m, a figure's origin) is within a few metres of a drawn water body's surface
// (`x` a WorldExtras; figure_boxes' `near`).
bool extras_water_near(const void* x, const double at[3]);
// Whether `at` is by one of the map's fires that burns as the modern look draws them, near enough
// the eye to see it bend (figure_boxes' `near`, `x` a WorldExtras).
bool extras_fire_near(const void* x, const double at[3]);
// THE FIRES IN THE WIND OF WHAT GOES BY (passing_flames.hpp): the map's torches lean as `figures`,
// a shot or a blast (`fx`'s, and `own`: materials_strikes) passes, their shadows with them; `on`
// false: they stand. After dress_extras, before prepare_extras.
void bend_extras(WorldExtras& x, std::span<const FigureBox> figures, const FxFrame& fx,
                 std::span<const LiquidStrike> own, bool on, double t_s);
// Whether `at` is by a drawn slime near enough the eye for the acid to take it, or by the water
// (extras_water_near): figure_boxes' `near` for the frame's figures.
bool extras_liquid_near(const void* x, const double at[3]);
// THE THINGS IN THE SLIME (the modern look's, r_slime; acid_things.hpp), after wade_extras: every
// figure by a slime near the eye (`figures`, extras_liquid_near: the bodies, limp or walking, the
// gibs, the items, the shots in flight) and this frame's shots and blasts (acid_strikes.hpp, off
// `fx`, and the game's `own`: materials_strikes) told to the acid at `t_s`; what goes through the
// surface opens a crater in it and throws a crown of it.
void acid_extras(WorldExtras& x, std::span<const FigureBox> figures, const FxFrame& fx,
                 std::span<const LiquidStrike> own, double t_s);
// The slime and the lava heard on `synth` (acid_ear.hpp, lava_ear.hpp), after prepare_extras; `on`
// false, or a world whose extras are gone, falls silent. `dt` the frame's length, s.
void hear_extras(WorldExtras& x, ge::audio::Synth& synth, const ge::render::FrameView& view,
                 double dt, bool on, float volume);
// This frame's rounds into the liquids (after wade_extras): a ring on the water where each went in,
// a crater and its drops in lava, at `t_s` (the frame's clock); a slime's are acid_extras'.
void shot_extras(WorldExtras& x, std::span<const LiquidHit> hits, double t_s);
// Before prepare_extras: this frame's stirs over the liquids round the bodies burning or fuming in
// them (client/effects/burning.hpp), and where one has just fallen into lava (its crust broken
// there at `t_s`).
void stir_extras(WorldExtras& x, std::span<const ge::render::LiquidStir> stirs,
                 std::span<const ge::render::LiquidStir> fell_in, double t_s);
// A bench's: the air over the liquids drawn `n` times a frame (render/liquid.hpp's air_draws).
void set_extras_air_draws(WorldExtras& x, int n);
// Before prepare_extras: this frame's small flames on the hot marks (world_fx.hpp's
// FxFrame::fires), drawn in the modern look beside the map's fires whatever r_drawflame says.
void burn_extras(WorldExtras& x, std::span<const ge::render::Flame> fires);
// r_drawflame: the map's fires (the torches' and braziers' burning gas) drawn; off, none.
void set_extras_flames(WorldExtras& x, bool on);
// r_mirrors: whether the lava and slime drawn mirror the room over them; off, they glow alone.
// 2: the level alone, no player, item, shot nor any of their light or ripples. `clear`:
// r_water_clear, which waters are seen through. `window`: r_water_under, whether an eye in the
// water sees the room over it; a water `clear` lets nobody see through has no window whatever this
// says.
void set_extras_mirrors(WorldExtras& x, int mirrors, int clear, bool window);
// The level (m) of the drawn lava or slime body whose box holds `at` (m), or -1e9 when none does;
// `x` a WorldExtras (burning.hpp's LevelAt).
double extras_level_at(const void* x, const double at[3]);
// After prepare_extras: the bonfires' sparks since the last call, to `t_s`, appended to `out` for
// the frame's particle pool (none when r_bonfires is off, or on the first call), and the drops
// of this frame's splashes (wade_extras, acid_extras) and those the acid spits. Returns how many
// of the first appended came off the lava and the slime: the caller lights the cold ones by the
// map's light where they fly, as it does the smoke.
size_t extras_births(WorldExtras& x, double t_s, std::vector<ge::render::Particle>& out);
// After prepare_extras: the water the held weapon dips into, for the view-model pass
// (render/viewmodel.hpp's HeldLiquid): the drawn body over or round `eye` (m) whose surface is
// within a metre under it, its level and optics, its veil at `lit` (the share of white the gun's
// own light is, so dark water does not glow). False, `out` untouched, when none is.
bool extras_held_liquid(const WorldExtras& x, const double eye[3], float lit,
                        ge::render::HeldLiquid& out);
// After prepare_extras: whether the eye is under a lava's or a slime's level and the liquid is
// drawn round it (render/liquid.hpp's view from below), so the screen's blend leaves it out.
bool liquid_round_eye(const WorldExtras& x);
// m: the least an eye in a liquid sees (render/liquid.hpp's `under_reach`).
inline constexpr double kUnderReach = 3;
// The share of the "pool" underwater look's fog the classic games keep under water: as clear as
// their own view there (a tint, the room seen to its far wall).
inline constexpr double kUnderClear = 0.35;
// The shortest ripple a pool keeps, m (water/wake.hpp's Wakes::shortest): a few centimetres.
inline constexpr double kRippleShortestM = 0.04;
// After prepare_extras: whether a water on the screen mirrors the sky. `overhead`: only one with
// sky straight over some of it, which shows it with no sky in view.
bool mirrors_sky(const WorldExtras& x, bool overhead);
// Nothing see-through or liquid is on the screen: no face of `over` (null: none), no water.
bool nothing_between(const WorldExtras& x, const ge::bsp::app::BspDraw* over);
// After prepare_extras: whether a pool the eye is over mirrors the room this frame, the models in
// it (encode_extras) and the player's own figure too.
bool mirrors_figures(const WorldExtras& x);
// After the world's veil: the water's views of the map and `models` in them, the flames, `over`'s
// see-through faces (bsp/app/bsp_draw.hpp's encode_bsp_over; null: none), the water and the
// liquids. The see-through faces after the flames, as the engine's water is: a flame behind a
// teleporter's face is seen through it, never drawn over it. True: nothing see-through or liquid is
// on the screen, and the flames are left for the pass the smoke and the sparks share
// (`draw_extras_flames`).
[[nodiscard]] bool encode_extras(const WorldExtras& x, const ge::gpu::PipelineSet& pipelines,
                                 ge::render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                                 const ge::render::FrameTargets& targets,
                                 const ge::render::FrameGroup& frame,
                                 const ge::bsp::app::BspDraw* over, const WorldModels& models);
void draw_extras_flames(const WorldExtras& x, const ge::gpu::PipelineSet& pipelines,
                        ge::render::OverPass& over, const wgpu::BindGroup& frame);

}  // namespace shooters_edge::client
