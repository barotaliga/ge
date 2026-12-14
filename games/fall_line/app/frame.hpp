// FALL LINE'S FRAME: the game's pass table over engine/render, and the one object that owns a
// frame's GPU half (docs/rendering.md § The frame). `kPassTable` lists the passes in the order
// they run, with the named targets each reads and writes; `draw` runs exactly that order, and
// `pass_table_faults` holds the order to the engine's check.
//
//   sky.tables           -> sky.transmittance sky.multiscatter sky.view sky.moon_view (at night)
//                           sky.light; sky.aerial (its own pass) -> sky.aerial
//   skinning             -> figures.posed (every racer's skier model posed into his mesh)
//   terrain.cull         -> terrain.tiles terrain.indirect (and terrain.normals, once)
//   instances.cull       -> instances.early (the forest, the figures and the crowd: the
//                           frustum, the last frame's pyramid)
//   terrain.horizon      -> terrain.horizon (the bakes due)
//   trails.fine          -> trails.fine (the tracks laid since, or the window redrawn as it moves)
//   trails.coarse        -> trails.coarse (the tracks laid since the last frame)
//   particles.sim        -> particles (the spray thrown since the last frame, flown a frame)
//   precip.sim           -> precip (the snow and rain round the eye, carried a frame on the wind)
//   shadows.cull         -> shadows.lists (the casters of the maps drawn this frame)
//   shadows.near, .far   -> shadows.maps (the two cascades: the forest, each when due)
//   shadows.figures      -> shadows.maps (the figures' atlas: the racers, the nearest amateurs)
//   lamps.cull, .shadows -> lamps.lists lamps.atlas (the lamps' due tiles, with light_shadows)
//   fog.inject           -> fog.media (render/fog.hpp: the scene's fog lit a froxel each)
//   fog.integrate        -> fog.volume (each column toward the eye; every haze reads it)
//   terrain.depth        -> depth (the prepass)
//   instances.depth      -> depth (the early lists' prepass)
//   hiz                  -> hiz (the depth's pyramid)
//   instances.cull.late  -> instances.late (what the last frame's pyramid hid, against this one)
//   instances.depth.late -> depth
//   terrain              -> hdr motion (the snow's material; reads the shadows and trail maps)
//   instances            -> hdr motion (both lists, where the depth is equal)
//   sky                  -> hdr motion (behind depth)
//   clouds               -> hdr (the cloud's layers, behind depth)
//   water.copy           -> water.scene (the opaque colour and depth the water reads through)
//   water                -> hdr motion depth (every body of water added, render/water.hpp)
//   water.below, water.under -> water.below, hdr (the surface from under it, the view under water)
//   particles            -> hdr motion (the spray, over the picture; the motion's reactive b)
//   precip               -> hdr motion (the snow and rain round the eye, the rain's splashes)
//   bolts                -> hdr motion (the lightning's channels, render/bolts.hpp)
//   taa                  -> taa.history (at the output's size; with FrameOptions::taa)
//   bloom                -> bloom (the glow's mip chain, from what post reads)
//   lens, motion_blur.tiles -> lens (the sun's rays and flare), the motion's fastest a tile
//   post                 -> final (bloom, lens, motion blur, the film, the grade's table)
//   ui                   -> final (the 2D layer's list over it: the console, render/ui_pass.hpp)
//
// With TAA the frame renders at FrameOptions::scale of the output's size, jittered, and the
// resolve brings it up; without it, at the output's size, unjittered, post reading the HDR target.
// The frame reads the game only through a FrameView (views.hpp), the map it was made for, and a
// FrameScene: the racers' skiers this frame, drawn as skinned skiers (scene.hpp: each racer's
// pose from skier/app/rig_pose.hpp's poser, its lags kept here between frames), laying their tracks
// (`track`: skier/app/tracks.hpp's prints into the trail maps) and throwing their spray
// (skier/app/spray.hpp's grains into the particle pool, render/particles.hpp, over the time between
// two frames' `FrameView::time_s`: a frame at the same time throws nothing and holds the spray
// still). The air is the map's at the view's time (mountain/air/air.hpp): its wind carries the
// spray and the falling snow, and its fall says how much of the snow is drawn. Every pipeline is
// made in `create_frame` (the manifest), and the device's load ends there: a pipeline made after it
// is an error.
// ge:summary Fall Line's frame: its pass table over engine/render and the GPU half it owns
// ge:keywords fall-line frame pass-table game-frame create_frame draw pass_table_faults fog
// ge:keywords render offscreen surface stats draw_wire wire-probe wireframe water add_water
// ge:keywords freeze_water lake-ice village-cold
// ge:skill render
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "fall_line/app/lamps.hpp"
#include "fall_line/app/scene.hpp"
#include "fall_line/cfg/cvars.hpp"
#include "fall_line/sim/village.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "mountain/app/night_lamps.hpp"
#include "mountain/app/snow.hpp"
#include "mountain/app/storm_look.hpp"
#include "mountain/app/trails.hpp"
#include "mountain/mapgen/types.hpp"
#include "render/ao.hpp"
#include "render/bloom.hpp"
#include "render/bolts.hpp"
#include "render/cloud_kinds.hpp"
#include "render/clouds.hpp"
#include "render/dof.hpp"
#include "render/emitters.hpp"
#include "render/flame.hpp"
#include "render/fog.hpp"
#include "render/frame.hpp"
#include "render/grade.hpp"
#include "render/hiz.hpp"
#include "render/instances.hpp"
#include "render/lamp_shadows.hpp"
#include "render/lens.hpp"
#include "render/lights.hpp"
#include "render/mirror.hpp"
#include "render/motion_blur.hpp"
#include "render/particles.hpp"
#include "render/post.hpp"
#include "render/precip.hpp"
#include "render/shadows.hpp"
#include "render/skinning.hpp"
#include "render/sky.hpp"
#include "render/taa.hpp"
#include "render/terrain.hpp"
#include "render/ui_pass.hpp"
#include "render/underwater.hpp"
#include "render/water.hpp"
#include "skier/app/breath.hpp"
#include "skier/app/rig_pose.hpp"
#include "skier/app/spray.hpp"
#include "skier/app/tracks.hpp"
#include "skier/skier.hpp"
#include "ui/draw.hpp"
#include "wind/precip.hpp"

namespace fall_line::app {

// The ground's clipmap: level 0's quad, m, and its levels (render/terrain.hpp): 8 km round the eye.
inline constexpr double kGroundSpacing = 1.0;
inline constexpr int kGroundLevels = 8;

struct FrameOptions {
  bool taa = true;
  double scale = 1.0;           // the render size over the output's, with TAA
  bool overdraw_probe = false;  // labs: the terrain's and the instances' overdraw pipelines
  bool wire_probe = false;      // labs and recordings: the terrain's and the instances' wireframes
  bool occlusion = true;        // cull the instances by the depth pyramid (off: the frustum only)
  uint32_t shadow_size = 2048;  // the sun's shadow maps' texels a side
  double bloom = 0.04;          // the share of the bloom's glow in the picture; 0: none
  // The lens and the film (render/post.hpp), the lens pass (render/lens.hpp) and the grade's
  // knobs (render/grade.hpp): Fall Line's defaults, cfg/cvars.hpp's r_ cvars'.
  ge::render::PostLook look{.sharpen = 0.3, .vignette = 0.25};
  ge::render::LensSettings lens{.rays = 0.5};
  ge::render::AoSettings ao{.strength = 0.6};  // the ambient occlusion (render/ao.hpp)
  // Depth of field (render/dof.hpp); a focus of 0 is how far the camera's subject is.
  ge::render::DofSettings dof{.focus_m = 0};
  ge::render::GradeKnobs grade;
  bool snow = true;    // the snow's material (mountain/app/snow.hpp); off: the albedo lit
  bool trails = true;  // the tracks (mountain/app/trails.hpp); drawn only with the snow
  bool spray = true;   // the racers' spray (skier/app/spray.hpp) thrown into the particles
  bool breath = true;  // the racers' breath in the cold (skier/app/breath.hpp), as particles
  bool cold = true;    // the night's frost and a freezing rain's glaze on the village
  ge::render::ParticleSettings particles;
  bool precip = true;     // what falls (snow, sleet, rain), when the map's sky snows
  bool splashes = true;   // the rain's splashes on the ground (with `precip`)
  bool wet = true;        // the rain wets the ground: darker, mirroring, pooled on the flats
  bool lightning = true;  // a map's thunderstorm's flashes and channels (mountain/app/storm_look)
  bool fog = true;        // the fog drawn: the map's mists (app/mists.hpp) and the scene's own
  bool mirror = true;     // the scene mirrored in the wet ground (render/mirror.hpp)
  // THE LAMPS AFTER DARK (app/lamps.hpp): the piste's floods, the street lamps, the windows'
  // spill and the racers' headlamps as local lights; `light_shadows`, the nearest and brightest
  // of them casting into the lamps' atlas (render/lamp_shadows.hpp), `lamp_tiles` of its tiles
  // (each a caster slot in every family that casts: a cost of memory).
  bool lights = true;
  bool light_shadows = true;
  uint32_t lamp_tiles = 16;
  bool weather =
      true;  // the map's sky and cloud in the picture (mountain/app/cloud_field.hpp): off, clear
  double clouds = 1.0;  // the share of the cloud march's steps (0.25..1); 0: no layer drawn
  double cover = -1;  // a broken sky's cover, its lowest layer's (the others kept in step); -1 own
  double thick =
      -1;  // how thick every layer is, 0 thin .. 1 thick (CloudLayer::thick_bias); -1 own
  double cloud_height = -1;     // the lowest layer's base over the floor, m (Aloft::base); -1 own
  double cloud_thickness = -1;  // the lowest layer's height, base to top, m (Aloft); -1 own
  double cloud_speed = -1;      // the layers' share of the true wind aloft (Aloft::speed); -1 own
  double sun_size = 1;   // the sun's disc drawn larger (render/view.hpp's FrameView::sun_size)
  double moon_size = 1;  // the moon's disc drawn larger (FrameView::moon_size)
  // The kinds of cloud drawn in place of the map's (sv_clouds, app/sky_type.hpp), lowest first;
  // a count of -1 keeps the map's own.
  const ge::render::CloudKind* cloud_kinds[ge::render::kCloudLayers] = {};
  int cloud_count = -1;
  bool cloud_quarter = true;  // the cloud marched at a quarter of the pixels (false: every one)
  // The march spread over four frames, the rest reprojected: the quarter's, or every pixel's own
  // ray (false with every pixel: each marched every frame, the reference).
  bool cloud_spread = true;
  double reach_m = 0;  // how far the picture draws, misted (render/view.hpp); 0: the whole ground
  ge::render::PrecipSettings fall;
  ge::render::FogSettings froxels;             // the fog in areas' froxel volume
  ge::mountain::app::TrailOptions trail_maps;  // their sizes
};

// The options a player's cfg chose (the r_ cvars, cfg/cvars.hpp) and the server's sv_cover, the
// rest at their defaults.
FrameOptions frame_options(const cfg::Settings& s);

// What of the run a frame draws, besides the map: the racers, the player's first. `settle` poses
// every figure settled, keeping nothing of the last frame (a still, or a jump in the run); off, the
// figures' lags run on over `dt`, the run's seconds since the last frame (0: no step was taken).
struct FrameScene {
  std::span<const ge::skier::SkierState> skiers;
  double dt = 0;
  bool settle = true;
  // The free ride's crowd (sim/crowd.hpp), by id: each drawn as the skier model in his own pose
  // (scene.hpp's `crowd_instance`); empty, none.
  std::span<const sim::Amateur> crowd = {};
  // The point the camera frames, world m (a rung's: camera/subject.hpp's `framed_point`): the
  // trees between the eye and it are seen through (render/instances.hpp § Seeing through). None:
  // every tree whole (a view of the mountain).
  std::optional<std::array<double, 3>> subject = std::nullopt;
  // The 2D layer's list drawn over the finished frame (the console, ui/console.hpp), begun at
  // the output's size; null or empty: nothing.
  const ge::ui::DrawList* overlay = nullptr;
  // The run's clock, s: where the village's traffic is drawn (sim/village.hpp's `vehicle_at`).
  double run_time = 0;
  // The fog in areas this frame (render/fog.hpp): mist, ground fog, dust; empty, none.
  std::span<const ge::render::FogVolume> fog = {};
  // The fires burning this frame (render/flame.hpp): drawn as gas, each lighting the snow and the
  // fog round it as a lamp (app/lamps.hpp's `glow_lights`, with the lamps on). Empty: none.
  std::span<const ge::render::Flame> flames = {};
  // What the scene's areas give off (render/emitters.hpp): embers, motes, drips, steam, born
  // into the particles' pool over the frame's span of time. Empty: none.
  std::span<const ge::render::AreaEmitter> emitters = {};
  // The lightning's channels this frame (render/bolts.hpp), drawn before the resolve; their light
  // is FrameView::flashes. Empty: none.
  std::span<const ge::render::BoltSegment> bolts = {};
  // The sky's solar hour (sim/sky.hpp's `sky_hour`): which of the village's windows are lit
  // once it is dark. Negative: the evening's (20:00).
  double hour = -1;
};

struct GameFrame {
  FrameOptions options;
  ge::gpu::PipelineSet pipelines;
  uint32_t output_width = 0, output_height = 0;
  ge::render::FrameTargets targets;  // at the render size
  ge::render::FrameHistory history;
  wgpu::Buffer uniforms;
  ge::render::FrameUniforms staged{};
  wgpu::BindGroupLayout frame_layout;
  ::ge::render::FrameGroup frame_group;  // group 0, and its parts for the passes that read few
  wgpu::BindGroup post_groups[2];  // over TAA's histories; [0] over the HDR target without TAA
  ge::render::Sky sky;
  ge::render::Terrain terrain;
  ge::mountain::app::SnowMaterial snow;
  ge::mountain::app::Trails trails;
  bool tracks = false;                    // the trails are made (FrameOptions::snow and ::trails)
  std::vector<ge::skier::TrackPen> pens;  // each racer's, by his place in the scene
  std::vector<ge::mountain::app::TrailStamp> laid;
  ge::render::Particles particles;
  ge::render::Flames flames;  // the scene's fires (`FrameScene::flames`)
  ge::render::Precip precip;
  ge::render::Fog fog;
  std::vector<ge::render::FogVolume>
      mists;  // this frame's fog: the map's (app/mists.hpp), the scene's
  ge::render::Bolts bolts;
  ge::wind::Wet wet;    // the water on the ground, stepped by the frames' clock
  double wet_time = 0;  // the last drawn frame's time_s
  // The map's thunderstorm (air::storm_of: none without `Weather::thunder`), laid once for the map
  // it was laid over, and its lightning chosen each frame from the last drawn frame's time.
  ge::wind::Storm storm;
  const ge::mountain::mapgen::Level* storm_level = nullptr;
  double storm_thunder = 0;
  ge::mountain::app::StormLights lightning;
  double lightning_time = 0;
  ge::render::CloudPass clouds;
  ge::render::Water water;  // its bodies, `add_water`'s; none: the passes draw nothing
  // `freeze_water`'s sheets, each over the body of the same place in `ice_bodies` (a deque: the
  // frame's family list points at them).
  std::deque<ge::render::InstanceFamily> ices;
  std::vector<int> ice_bodies;
  ge::render::Underwater under;  // the view when the eye is under a body (`under.look`)
  std::vector<ge::skier::SprayPen> spray_pens;    // each racer's, by his place in the scene
  std::vector<ge::skier::BreathPen> breath_pens;  // each racer's, by his place in the scene
  std::vector<ge::skier::SprayGrain> thrown;
  std::vector<ge::render::Particle> births;
  double spray_time = 0;          // the last drawn frame's time_s
  bool spray_placed = false;      // a frame has been drawn since the spray was last forgotten
  bool spray_forget = false;      // kill every particle at the next draw
  bool wet_placed = false;        // a frame has been drawn: off, the wet ground starts steady
  bool lightning_placed = false;  // a frame has been drawn since the storm's lightning was chosen
  bool lamps_glow = false;        // the posts' glass as last written, lit or dark
  ge::render::Hiz hiz;
  ge::render::Mirror mirror;  // the last frame kept for the wet ground's mirror (`options.mirror`)
  ge::render::Taa taa;
  ge::render::Bloom bloom;
  ge::render::Lens lens;        // made only when FrameOptions::lens has a half on
  bool lens_ready = false;      // its pipelines were made at the load (set_picture turns it on)
  ge::render::MotionBlur blur;  // made only with FrameOptions::look.motion_blur above 0
  ge::render::Ao ao;            // made only with FrameOptions::ao's strength above 0
  ge::render::Dof dof;          // made only with FrameOptions::dof's strength above 0
  ge::render::Post post;
  // THE LADDER'S READINESS (set_picture): the bloom's share its pipelines were made for (the
  // options', or the default's when it was off at the load), and the falling snow's capacity.
  double bloom_ready = 0;
  uint32_t fall_capacity = 0;
  ge::render::UiPass ui;
  ge::render::InstancePipelines instancing;
  ge::render::InstanceFamily forest, figures, crowd;
  // The free ride's village (`show_village`): its streets (casting nothing), its buildings and its
  // parked cars (casting into the cascades with the forest) and its traffic (into the figures'
  // atlas).
  ge::render::InstanceFamily streets, buildings, parked, traffic;
  std::vector<ge::render::InstanceFamily*> families{&forest, &figures, &crowd};
  // What casts into the cached cascades and what into the atlas's tiles, each frame.
  std::vector<ge::render::InstanceFamily*> still{&forest};
  std::vector<ge::render::InstanceFamily*> moving{&figures, &crowd};
  std::shared_ptr<const sim::Village> shown_village;  // kept while drawn
  // The cloud layers the last frame drew (each one's base and top over the sea), for a caption.
  ge::render::Clouds drawn_clouds;
  std::vector<ge::render::Instance> staged_traffic;
  // Each building's windows as last written, lit or dark (building_look.hpp's `lights_on`).
  std::vector<uint8_t> buildings_lit;
  // The village's frost and glaze as last written (village_look.hpp's `cold_steps`), and the run
  // time and the hour they were worked out at.
  double village_frost = -1, village_glaze = -1, cold_t = -1e9, cold_hour = -1e9;
  wgpu::BindGroup instance_light;
  ge::render::SunShadows shadows;
  // THE LAMPS (FrameOptions::lights): the light buffer and the lamps' shadow atlas, the masts and
  // the street lamps standing (their posts drawn as two families, the masts' made with the map and
  // the street lamps' with the village; casting into the cascades), and each frame's list.
  ge::render::Lights lights;
  ge::render::LampShadows lamp_shadows;
  ge::render::InstanceFamily masts, posts;
  std::vector<ge::mountain::app::Lamp> piste_lamps, street_lamps;
  double lamp_lux = 0;  // the last frame's: the lux the eye adapted to among the lamps
  std::vector<ge::render::LocalLight> lamp_list;
  std::vector<std::array<double, 4>> lamp_movers;
  // What casts the lamps' shadows: every family made with lamp tiles.
  std::vector<ge::render::InstanceFamily*> lamp_casters;
  const ge::mountain::mapgen::Level* level = nullptr;
  // The skinned skiers: the model (scene.hpp's `skier_model`), its rig binding, one skin and one
  // poser a racer, and the pose's scratch.
  const ge::assets::Model* skier = nullptr;
  ge::skier::RigBinding binding;
  uint32_t materials_per_racer = 0;
  ge::render::SkinPipelines skinning;
  std::array<ge::render::Skin, kMaxFigures> skins;
  std::array<ge::render::Skin*, kMaxFigures> skin_list{};
  std::array<ge::skier::RigPoser, kMaxFigures> posers;
  ge::skier::RigPose rig_pose;
  std::vector<ge::assets::Trs> locals;
  std::vector<ge::assets::Affine> globals, palette;
  std::vector<ge::render::Instance> staged_figures;
  std::array<Headlamp, kMaxFigures> headlamps;  // each racer's, where his posed head is
  std::vector<std::array<double, 3>> figure_centres;
  // The crowd: a poser an amateur by id, every amateur's palette in a row, his instance.
  std::vector<ge::skier::RigPoser> crowd_posers;
  std::vector<ge::assets::Affine> crowd_palettes;
  std::vector<ge::render::Instance> staged_crowd;
  ge::render::FrameRecorder recorder;
  std::vector<uint8_t> albedo;
};

// Empty when the pass table's order holds (render/frame.hpp's check).
std::string pass_table_faults();

// The frame for `level`, drawing outputs of width x height in `output` format. Null after an
// error line when a pipeline fails. Ends the device's load.
std::unique_ptr<GameFrame> create_frame(ge::gpu::Device& device,
                                        const ge::mountain::mapgen::Level& level, uint32_t width,
                                        uint32_t height, wgpu::TextureFormat output,
                                        const FrameOptions& options = {});

// THE FREE RIDE'S VILLAGE drawn in the frame from now on: the trees felled for it left out of the
// forest, its streets laid on the snow, its buildings on their plinths (building_look.hpp), its
// parked cars, and its traffic where each frame's `FrameScene::run_time` has it
// (mountain/app/village_look.hpp); the frame keeps it while it draws it. Nothing for null. The
// buildings and the parked cars cast into the cached cascades as the forest does, the traffic
// into the figures' atlas, so a vehicle under way casts only near a figure's tile. Its street
// lamps stand along its streets (mountain/app/night_lamps.hpp), lit with the dark.
void show_village(ge::gpu::Device& device, GameFrame& frame,
                  std::shared_ptr<const sim::Village> village);

// New targets for outputs of width x height (a resized window); the history starts over.
void resize(ge::gpu::Device& device, GameFrame& frame, uint32_t width, uint32_t height);

// A QUALITY LADDER STOP CHANGED ON A LIVE FRAME (app/ladder.hpp's rows: the fields `apply_picture`
// sets), with no pipeline made after the load: the spray, the falling snow (up to the capacity
// made at the load), the cloud's march, its quarter and the reach are each frame's; a new
// resolution makes the render-size targets again, a new shadow size the sun's maps (rebound into
// what receives them), the bloom on or off picks the post pass's pipeline with or without it (both
// made at the load), the lens goes off (and on when it was made at the load); the snow's material
// on or off picks the terrain's pipeline pair (both made at the load: TerrainSource::plain_too),
// and the trails on, off or at a new size make their maps again with every trail laid drawn back
// into them. `later` names what is kept until the frame is made again: a falling snow's count
// over the pool made at the load, a bloom's share other than the one its pipelines were made for,
// a lens not made at the load.
struct PictureChange {
  bool targets = false;  // the render-size targets were made again (the history starts over)
  bool shadows = false;  // the sun's shadow maps were made again
  bool trails = false;   // the trails' maps made again or turned on or off (the snow's group)
  std::string later;     // the settings kept until the frame is made again, by name; empty: none
};
PictureChange set_picture(ge::gpu::Device& device, GameFrame& frame, const FrameOptions& next);

// The camera cut: the next frame keeps nothing of the last (no motion, no history, the sun's
// cascades drawn again round the new camera). The tracks stay: they are the run's, not the
// camera's.
void cut(GameFrame& frame);

// Lay the scene's racers' tracks from where each was at the last call (or the last draw, which
// lays them too) to where they are now. A lab that steps a run between frames calls it every few
// steps so a turn is laid as a curve.
void track(GameFrame& frame, const FrameScene& scene);

// A body of water drawn in the frame (water/world.hpp's: a lake on the map, its waves laid by
// the wind); its index. `set_water` reads it again (its waves laid again, a new look).
int add_water(ge::gpu::Device& device, GameFrame& frame, const ge::water::Body& body,
              const ge::render::WaterDraw& draw = {});
void set_water(ge::gpu::Device& device, GameFrame& frame, int index, const ge::water::Body& body);
// THE ICE on lake `index` (`body` its water), `h` m thick (mountain/air/marks.hpp's `lake_ice`):
// from mountain/app/ice_look.hpp's `kIceShows` its water is not drawn and the ice sheet is, its
// look by `h`; thinner, open water again. Each lake has its own sheet, made the first time it is
// asked frozen. `swept_only`
// (read when the sheet is made): only the wind's bare patches, for ice on ground filled flat, whose
// own snow is the snow on the ice. Thawing (`thaw` 0..1, its look): the sheet stands `moat` m off
// the shore (read when it is made) and the water stays drawn round it.
void freeze_water(ge::gpu::Device& device, GameFrame& frame, int index, const ge::water::Body& body,
                  double h, bool swept_only = false, double moat = 0, double thaw = 0);

// Forget every track and all the spray (a new run on the same map).
void forget_tracks(GameFrame& frame);

// Encode and submit one frame of `view` and `scene` into `output` (a view of a texture of the
// output format at the output's size). `view.frame` indexes the jitter. The stats' GPU times
// arrive a frame or more later.
void draw(ge::gpu::Device& device, GameFrame& frame, const ge::render::FrameView& view,
          const FrameScene& scene, const wgpu::TextureView& output);

// The last drawn frame's meshes as lines (needs FrameOptions::wire_probe): the ground's tiles
// banded by distance and the trees and figures in one warm colour, over black, into `colour` (a
// kWireFormat view at the render size), hidden lines hidden by the frame's depth.
void draw_wire(ge::gpu::Device& device, GameFrame& frame, const wgpu::TextureView& colour);

}  // namespace fall_line::app
