// THE WORLD AS THE WINDOW DRAWS IT: one map's frame on the GPU from the player's eye, then the
// 2D overlay (the HUD, the console) over it, into the window's surface. The map is drawn by the
// bsp plugin's BSP renderer (bsp/app/bsp_draw.hpp) over the engine's sky, the game's effects
// (world_fx.hpp: the particles, their dynamic lights on the walls, the screen's blend) in it, with
// bloom and the post pass, in the game's look (app/look.hpp: `vid_classic` 1 or 0 and the
// picture's `r_` cvars: the look and the effects' strength read every frame, the post's when the
// map loads), and the models standing in it (world_models.hpp: the items, the flames, the other
// players). The classic look grades the picture to the packs' palette. Over it all, the weapon
// in hand (view/hand.hpp's frame, the game's free models) on the engine's view-model pass, lit by
// the map's baked light on the floor under the player (bsp/light_probe.hpp) and by its own
// muzzle flash. The built-in arena has no drawn world: the sky, the effects and the weapon alone.
//
// It is the client's one seam onto the renderer: `create_world_draw` and `draw_world`. A window
// that keeps drawing while a map loads makes it in three steps instead: `read_world` on any
// thread (the map's textures decoded, its rebaked light and its models read, the enhanced cache
// found: the seconds of it), `begin_world` on the GPU's thread (the uploads, the pipelines
// started), then `finish_world` once `world_compiled` says the pipelines are done.
//
// ge:summary The window's world frame: the BSP map, the effects, sky, bloom, post, the overlay
// ge:keywords world-draw bsp render frame sky bloom post overlay ui-pass vid_classic 1 modern
// ge:keywords create_world_draw draw_world resize_world palette particles dynamic-lights blend
// ge:keywords models items flames read_world begin_world world_compiled finish_world own_sky
// ge:keywords background-load async-load title warm_world warm-up shadow-cubes
// ge:keywords viewmodel held-weapon light-probe time_refresh timerefresh
// ge:keywords picture_rect view_box
// ge:skill render bsp shooter
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "gpu/device.hpp"
#include "render/debug_views.hpp"
#include "render/frame.hpp"
#include "render/gpu_watch.hpp"
#include "render/morph.hpp"
#include "render/view.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/sound/room_ear.hpp"
#include "shooters_edge/client/view/view_behind.hpp"
#include "shooters_edge/client/window/freeze_watch.hpp"
#include "shooters_edge/client/world/reload_watch.hpp"

namespace ge::audio {
class Synth;
}  // namespace ge::audio
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/view/hand.hpp"
#include "ui/draw.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client {

struct WorldDraw;
struct WorldDrawDeleter {
  void operator()(WorldDraw* w) const;
};
using WorldDrawPtr = std::unique_ptr<WorldDraw, WorldDrawDeleter>;

// The frame for `map` (its textures through the search path's palette, `gfx/palette.lmp`) at
// width x height into a surface of `format`, drawn in `picture`'s look (read every frame: it must
// outlive the frame), with `weapons` (view/weapons.hpp's load_weapon_models, in `view::Weapon`
// order; empty: no weapon is drawn) and the models on `models.names` (the server's list:
// world_models.hpp) standing in it; the map's textures come from the game's adapter
// (game_adapter.hpp's `map_textures`). Null with the reason in `error`.
WorldDrawPtr create_world_draw(ge::gpu::Device& device, const SearchPath& files,
                               const LoadedMap& map, uint32_t width, uint32_t height,
                               wgpu::TextureFormat format, const look::Picture& picture,
                               std::span<const ge::viewmodel::HeldModel> weapons,
                               std::string& error, const ModelLoad& models = {},
                               const GameAdapter& game = home_adapter());

// The world's CPU half, read on any thread: `picture` is copied (the world is made in it), and
// `models.names` must outlive the call.
struct WorldRead;
struct WorldReadDeleter {
  void operator()(WorldRead* r) const;
};
using WorldReadPtr = std::unique_ptr<WorldRead, WorldReadDeleter>;
WorldReadPtr read_world(const SearchPath& files, const LoadedMap& map, const look::Picture& picture,
                        const ModelLoad& models, std::string& error,
                        const GameAdapter& game = home_adapter());
// How many `fog` commands had been given when `w`'s level began (look.hpp's `fog_level`); and the
// same level's world made again (its look changed): `next` keeps the fog the player stands in.
int world_fog_level(const WorldDraw& w);
void keep_world_fog(WorldDraw& next, const WorldDraw& last);
// Its GPU half on the device's thread: the uploads made and the pipelines started; drawn once
// `finish_world` is done (`world_compiled` true, or it waits). Null with the reason in `error`.
WorldDrawPtr begin_world(ge::gpu::Device& device, WorldReadPtr read, uint32_t width,
                         uint32_t height, wgpu::TextureFormat format, const look::Picture& picture,
                         std::span<const ge::viewmodel::HeldModel> weapons, std::string& error);
bool world_compiled(ge::gpu::Device& device, WorldDraw& w);
float world_built_share(const WorldDraw& w);  // of its steps, the pipelines aside, 0..1
// The pipelines finished and the targets made at the window's size now. False with the reason.
bool finish_world(ge::gpu::Device& device, WorldDraw& w, uint32_t width, uint32_t height,
                  std::string& error);
// Its living light, worked out beside the load, is there; waited for, with its fog, so its first
// picture is lit as its last.
bool world_settled(const WorldDraw& w);
void settle_world(WorldDraw& w);
// How many of the server's models the world was read with (its model list's length): a list
// grown past it has models the world draws nothing for until `remake_world_models`.
size_t world_listed_models(const WorldDraw& w);
// The held weapons it was begun with (the span given to `begin_world`): the set a hand drawn in it
// is stepped with.
std::span<const ge::viewmodel::HeldModel> world_held_set(const WorldDraw& w);
// A recording's or the window's own server's model list grown mid-level (a model the server first
// precached after the level began): the models on `models.names` read and uploaded again, the map,
// its passes and what is in flight (particles, marks) kept, as the classic clients load the one
// model where it arrives. False (with the reason in `error` when one failed) where the world is not
// made yet or draws no models of its own: make the world again then.
bool remake_world_models(ge::gpu::Device& device, WorldDraw& w, const SearchPath& files,
                         const ModelLoad& models, std::string& error,
                         const GameAdapter& game = home_adapter());

// HDR output (vid_hdr on a float swap chain): every world's picture and 2D drawn at the display's
// SDR white, the modern look's highlights up to `headroom` times it; the classic look keeps its
// picture under the white. `sdr_white` 0 is SDR output (the default).
void set_world_hdr(double sdr_white, double headroom);

double world_hdr_white();  // as set

// The last frame's depth, at the size the scene was drawn at, and what it holds where nothing
// was drawn (a film's page lays what was drawn over a colour of its own: movie_page.hpp).
struct WorldDepth {
  wgpu::TextureView view;
  float empty = 0;
};
WorldDepth world_depth(const WorldDraw& w);

void resize_world(ge::gpu::Device& device, WorldDraw& w, uint32_t width, uint32_t height);
// Where the 3D view goes in a `width` x `height` window: the picture's `view_box`, or `view_size`'s
// rectangle with none. The world's targets are made at its size, so its lens has the box's
// proportions; the rest of the window is black for the 2D to cover.
inline ViewRect picture_rect(const look::Picture& picture, int width, int height) {
  const auto& box = picture.view_box;
  return view_rect(width, height, picture.view_size, {box.x, box.y, box.w, box.h});
}
// vid_framegen (window_frame_gen.hpp): every world's frame from now on drawn into its shared
// image and shown through it, the made frames between; null: drawn into the caller's target.
struct WindowFrameGen;
void set_world_frame_gen(WindowFrameGen* fg);
WindowFrameGen* world_frame_gen();
// The models it draws (world_models.hpp): their shapes, for where a warp's ash lands.
const WorldModels& world_models(const WorldDraw& w);
// A film's told dead brought to `t` ahead of the picture (fallen_figures.hpp's `fall_told`).
void fall_told(WorldDraw& w, std::span<const Placed> placed, const FallenWorld& world, double t);
// The same as cam_chase's camera stops at them (view_behind.hpp's `BehindMover`): each one
// shown with its model among `models` and its offset in map units, written into `scratch`; empty
// with no world or no models.
std::span<const BehindMover> behind_movers(const WorldDraw* w,
                                           const std::vector<ge::shooter::BrushModel>* models,
                                           std::vector<BehindMover>& scratch);
// The map's light entities as it draws them (bsp/app/draw_data.hpp's PointLight), each one's
// `seen` set: for a lab to stand by a light whose source shows.
std::span<const ge::bsp::app::PointLight> world_lights(const WorldDraw& w);
// Labs (blocks): every slot of its particle pool as the GPU holds it.
std::vector<ge::render::Particle> world_particles(ge::gpu::Device& device, const WorldDraw& w);
// With `own` the frame's sky is the view's as the caller dressed it (the title's), not the map's.
void own_sky(WorldDraw& w, bool own);
// The clock the 3D-card look scrolls a sky's layers and ripples a liquid on, when it is not the
// view's (Quake's 3D-card renderer ran both on the program's clock, not the level's): seconds, or
// under 0 for the view's again. A lab matching a picture sets it.
void wave_clock(WorldDraw& w, double seconds);
// The synth every world drawn gives its listener's room to (s_acoustics;
// client/sound/room_ear.hpp); null (the default) hears none.
void hear_worlds_on(ge::audio::Synth* synth, const UnderEar* under = nullptr);
// The synth `w`'s liquids sound on (acid_ear.hpp) in place of the rooms', at `volume` (a recording
// turned into a film has its own); it must outlive the world.
void hear_liquids(WorldDraw& w, ge::audio::Synth& synth, float volume);
// With `on` the level is seen from above (the live map's fly-down, engine/overview/fly.hpp): the
// ceilings and the sky faces over the rooms left out so the floors show, every leaf drawn.
void from_above(WorldDraw& w, bool on);
// Whether the window makes `w` again now, as `r_reload` does, because a setting read only when a
// world is made changed since it was (reload_watch.hpp: once, when the settings stand still). Asked
// each frame wherever a world is drawn; never with no world, nor while one loads (`busy`).
bool world_reload_due(ReloadWatch& watch, const WorldDraw* w, bool busy, bool typing, double t);
// Whether the last frame drew a figure in another's look, its own not being among those the
// world was read with (`ModelLoad::figures`: a player who joined since, or changed figure). The
// window makes the world again with the match's figures when the moment suits (the viewer down,
// the scores up, the next map).
bool world_wants_figures(const WorldDraw& w);
// The muzzle of the gun a game draws in the viewer's own hands, as its last frame drew it
// (world_things.hpp); none for a game that draws no gun of its own, or with no world.
ThingsMuzzle world_own_muzzle(const WorldDraw* w);
// Whether another game's things draw the weapon in hand whose model is `model` (lent_hand.hpp).
bool world_draws_hand(const WorldDraw* w, std::string_view model);
// The world's things while another game lends them (FxState::lent); null: none.
const WorldThings* world_lent(const WorldDraw* w);

// One sRGB-encoded colour as the world is shown now with the player's `gamma`, each look its own
// way
// (`w` null: none drawn yet): the tone of the menu's brightness test picture.
void world_tone(const WorldDraw* w, const ge::classic::look::Picture& picture, float rgb[3]);

// One frame of `dt` s from `view` (its eye and look set; the sky is the map's own) with this
// frame's effects `fx` and its models (`fx.models`) and the weapon in hand `held` (null: none),
// the overlay over it.
void draw_world(ge::gpu::Device& device, WorldDraw& w, ge::render::FrameView view,
                const FxFrame& fx, const shooters_edge::view::HandFrame* held, double dt,
                const ge::ui::DrawList& overlay, const wgpu::TextureView& target);
// The GPU's time in the upscaler on its own device (r_scale_smooth 4) since the last call, in ms:
// no pass of the frame's own holds it. 0 where none runs.
double take_upscaler_ms(WorldDraw& w);

// `timerefresh` (render_words.hpp): the world drawn `frames` times from `view`'s eye, turning a
// whole circle, with `fx` and no weapon or overlay; each frame shown through `acquire` and
// `present`, or with `one_frame` all into one target shown once. The wall seconds it took (0: no
// target came).
double time_refresh(ge::gpu::Device& device, WorldDraw& w, ge::render::FrameView view,
                    const FxFrame& fx, int frames, bool one_frame, int width, int height,
                    const std::function<wgpu::TextureView()>& acquire,
                    const std::function<void()>& present);

// A WARM-UP frame of a world not shown yet, from `view` (where the player will see it from first):
// nothing drawn but its sky's tables and at most `cubes` new shadow cubes (each the map drawn six
// times, about 6 ms of GPU on dm6; a map's first frame shown would draw every one at once). Once
// every caster near the view has its cube, or on the `last` frame the caller gives it, a whole
// frame with a shot going off is drawn where nobody sees it (world_draw_warm.cpp), so the driver
// has readied what the first shot draws. True then: the world can be shown with no hitch.
bool warm_world(ge::gpu::Device& device, WorldDraw& w, const ge::render::FrameView& view, int cubes,
                bool last);

// The way to the sun (engine frame, unit) a frame drawn from `view` lights the map with: the map's
// own sky, at the picture's sv_hour.
void world_sun(const WorldDraw& w, ge::render::FrameView view, double out[3]);

// The passes of a frame that drew something, told to the watch over long frames (freeze_watch.hpp).
void watch_passes(FreezeWatch& watch, const ge::render::FrameStats& drawn);
// The number of the frame `w` drew last, from 1: what a GPU reading names its frame by.
uint64_t world_frame(const WorldDraw& w);
// The GPU's newest reading into `p`: the span and the passes of the frame it is OF, a frame or more
// before the last one drawn (p.timed_frame says which). Nothing when that frame is in `p` already,
// or the GPU has no timestamp queries.
void record_span(const WorldDraw& w, PassTimes& p);
// The last frame's stats (its passes, their CPU and GPU times): what gpustats reads
// (render/gpu_watch.hpp).
const ge::render::FrameStats& world_stats(const WorldDraw& w);
// After a frame drawn, in every mode (a map played here, a server joined, a demo): `gpustats`'
// look at it, the line the frame left for the console (r_showcluster's), and r_quality auto's at
// its GPU time, `wall` s the whole frame. Returns that time, ms.
double after_world_frame(const WorldDraw& w, ge::render::GpuWatch& watch,
                         shooters_edge::menu::QualityAuto& quality, double wall,
                         ge::console::Console& con, int width, int height);

// The burn entity `entity` shows this frame (client/effects/burning.hpp; all 0 when none).
ge::render::MorphBurn world_burn(const WorldDraw& w, int entity);

// `imagelist`, `shaderlist`, `modellist` and `skinlist` over whatever world `world` holds when
// asked (render/debug_views.hpp's AssetLists; `world` must outlive the console): a 46 map's
// pictures and materials and its game's models and skins; a 29 or 38 map's wall pictures and the
// models and skins its model list opened (no materials).
ge::render::AssetLists world_asset_lists(const WorldDrawPtr& world);

// What a 46 map's materials drew in the last frame (world_materials.hpp); all 0 for a map of
// another family.
struct MaterialsStats;
MaterialsStats world_materials_stats(const WorldDraw& w);

// A bench's: the air over the map's lava and slime drawn `n` times a frame, so its cost stands
// out of the frame's own noise (the se-burn lab's --air-draws).
void set_air_draws(WorldDraw& w, int n);

}  // namespace shooters_edge::client
