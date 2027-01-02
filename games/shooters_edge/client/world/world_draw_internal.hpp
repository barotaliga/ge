// What the world's draw files share (world_draw.cpp, world_draw_read.cpp, world_draw_build.cpp):
// the world's state (WorldDraw), the read's (WorldRead) and the helpers more than one calls. Not
// part of the API: world_draw.hpp is.
//
// ge:summary The world's draw state and helpers shared by its files
// ge:keywords world-draw internal world-draw-state world-read
// ge:skill render bsp shooter
#pragma once

#include "shooters_edge/client/tv/xray.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_draw_creatures.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <sstream>
#include <unordered_map>
#include <vector>

#include "assets/pcx.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/bsp_fog.hpp"
#include "bsp/app/bsp_glass.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/app/fire_holders.hpp"
#include "bsp/app/ground_shades.hpp"
#include "bsp/app/living_shades.hpp"
#include "bsp/app/sky_box.hpp"
#include "bsp/app/world_rays.hpp"
#include "bsp/fittings.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/survey.hpp"
#include "bsp/windows.hpp"
#include "camera/pose.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"
#include "render/ao.hpp"
#include "render/beams.hpp"
#include "render/bloom.hpp"
#include "render/casings.hpp"
#include "render/clouds.hpp"
#include "render/dof.hpp"
#include "render/explosions.hpp"
#include "render/far_land.hpp"
#include "render/fog.hpp"
#include "render/frame.hpp"
#include "render/gas_globe.hpp"
#include "render/haze.hpp"
#include "render/metalfx.hpp"
#include "render/mirror.hpp"
#include "render/orb.hpp"
#include "render/particles.hpp"
#include "render/portal_water.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/strands.hpp"
#include "render/strikes.hpp"
#include "render/taa.hpp"
#include "render/ui_pass.hpp"
#include "render/viewmodel.hpp"
#include "render/xray.hpp"
#include "shooter/app/power_skins.hpp"
#include "shooters_edge/app/classic_particles.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/classic/power_looks.hpp"
#include "shooters_edge/client/content/picture_files.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/effects/burning.hpp"
#include "shooters_edge/client/figures/figures_living.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/sound/room_ear.hpp"
#include "shooters_edge/client/view/flashlight.hpp"
#include "shooters_edge/client/window/gpu_busy.hpp"
#include "shooters_edge/client/window/window_frame_gen.hpp"
#include "shooters_edge/client/world/behind_sky.hpp"
#include "shooters_edge/client/world/hung_lamps.hpp"
#include "shooters_edge/client/world/world_draw_fog.hpp"
#include "shooters_edge/client/world/world_extras.hpp"
#include "shooters_edge/client/world/world_living.hpp"
#include "shooters_edge/client/world/world_materials.hpp"
#include "shooters_edge/client/world/world_tele_view.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace sv = shooters_edge::server;
namespace gr = ge::render;

// Our held weapon over a 46 map's classic picture (world_held_classic.cpp).
struct HeldClassic {
  bool made = false;
  gr::FrameGroup frame;
  ge::gpu::Target picture;  // the weapon alone, clear round it, the view's size
  wgpu::Texture depth;
  wgpu::TextureView depth_view;
  gr::UiPass over;    // lays it over the frame
  ge::ui::Image key;  // what `over` knows the picture by
  ge::ui::DrawList list;
};

// THE POWERS IN THE FRAME (r_powerups, world_draw_powers.cpp): what lies there as a power or wears
// one, nearest first, and what is kept of each from frame to frame.
struct Powers {
  bool later = true;  // the pass is made by the first frame with a power in it
  ge::shooter::app::PowerSkins skins;
  struct Wearer {
    double seen_s = 0, at[3] = {0, 0, 0};
    float going[3] = {0, 0, 0};                           // m/s, eased
    std::array<float, ge::classic::kWornPowers> share{};  // how much of each power's look is on
    std::array<double, ge::classic::kWornPowers> since_s{};
  };
  struct Ground {
    double seen_s = 0, at[3] = {0, 0, 0}, y = 0;
  };
  struct Found {
    const Placed* placed = nullptr;  // a model of the frame's, or
    int thing = -1;                  // one of the game's own things (materials_things)
    const ge::shooter::PowerTint* tint = nullptr;
    const Wearer* wearer = nullptr;  // null: an item
    int key = 0, slot = 0;           // its entity, and which of its powers
    float amount = 1, age_s = 0;
    double near2 = 0, mid[3] = {0, 0, 0};
  };
  std::unordered_map<int, Wearer> worn;
  std::unordered_map<int, Ground> grounds;
  std::vector<Found> found;
  std::vector<effects::Light> lights;
  Wearer hand;                      // the player himself, as his own weapon shows it
  std::vector<float> local, world;  // scratch: a body's triangles
};

struct WorldDraw {  // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
  const look::Picture* picture = nullptr;
  bool has_map = false;
  // A 46 map read for the classic look: the frame is its materials' picture alone
  // (draw_classic_picture), so none of the modern frame's passes, targets or pipelines is made
  // (the sky, post, bloom, TAA, the effects, the extras). Another look reads the map again.
  bool pictured = false;
  // A world made in the classic look: its extras (the modern look's water, lava, slime and flames,
  // hidden in the classic look) are made at the first frame that draws one (make_extras_late).
  bool extras_later = false;
  bool sky_rows = false;  // its game keeps a table of its maps' skies (ClientModule::sky_rows)
  // The map's sky is the player's (a box they named, or their pictures in place of the game's): it
  // is drawn in the modern look too, whatever r_skies says.
  bool players_sky = false;
  bool lent_specks = false;  // Quake's specks may fly in Quake II (WorldRead's)
  // A world made in the classic look: the modern frame's own passes that the classic frame never
  // runs (the cloud, the contact shade, the room probe, the far land) are made at the first frame
  // that asks for one (make_modern_late).
  bool modern_later = false;
  // The classic load leaves the fireballs' march unmade too, until a frame has a blast or a flame
  // to draw (make_explosions_late): its shaders are a load's few milliseconds the look rarely uses.
  bool explosions_later = false;
  // Nor the rounds' strikes, until a frame has a hit (world_draw_strikes.cpp).
  bool strikes_later = false;
  // Nor the trails, until something flies (world_draw_strands.cpp).
  bool strands_later = false;
  bool orbs_later = false;    // nor the energy balls (world_draw_orbs.cpp)
  bool globes_later = false;  // nor the blasts under water (world_draw_orbs.cpp)
  bool cases_later = false;   // nor the guns' spent cases (world_draw_casings.cpp)
  bool exits_read = false;    // `exits` holds this map's
  bool portals_warm = false;  // the first frame of all has been asked for (warm_portals)
  bool held_plain = false;    // his weapon stopped being built: he fired it or put it away
  // This frame's stops of the dear rows (look.hpp's Stops: each switch and its level as set) and
  // the switches as drawn, which the extras read.
  look::Stops stops;
  ge::classic::Switches on;
  // r_lockpvs: where the eye stood when it was set; r_showcluster: the cluster and area last
  // said, and the line waiting to be said.
  float sight_kept[3] = {};
  bool sight_held = false;
  // Whether the world's models were read with their enhanced skins (ModelLoad::caches):
  // `remake_world_models` reads the grown list the same way.
  bool models_enhanced = false;
  int32_t said_cluster = -2, said_area = -2;
  double overdraw_said_s = -1;  // r_measureOverdraw's last line, view seconds (-1 none)
  // r_showtris over a 29 or 38 map (world_debug_views.cpp): its pipeline made the first frame it
  // is on.
  ba::MaterialLines tris;
  std::vector<float> tris_points;
  mutable std::string note;  // said by after_world_frame
  ba::Scene scene;
  const ge::classic::OwnFigure* own_figure = nullptr;  // r_player_model's, as the models were read
  const ge::classic::OwnWeapons* own_weapons = nullptr;  // `cr_items se`'s, the same
  const ge::classic::OwnItems* own_items = nullptr;      // and our own items, the same
  const ge::classic::OwnItems* lamp_set = nullptr;       // and our lamps (ModelLoad::lamps)
  std::vector<ge::bsp::LampFitting> lamps;  // where they hang (r_lamps, hung_lamps.hpp)
  // Another game's map's own torches, which no rules stand there (hung_lamps.hpp).
  std::vector<MapTorch> torches;
  std::unique_ptr<ModelMemo> models_memo;  // the files the models were read from, kept
  size_t listed = 0;  // the server's model list's length the models were read for
  ba::BspDraw bsp;
  Living living;    // the map's living light being worked out (r_living), from `scene`
  gr::FarLand far;  // the land round the map, seen through its sky faces (r_farland)
  // The far land's mesh being built beside the load (WorldRead's, handed on), until finish_world
  // takes it for `far_later`'s land.
  gr::FarLandBuild far_build;
  // A far land the map was read without (the classic look, the skies below their top stop, or a
  // 46 map's own sky over it): its mesh built the first frame that draws it (a switch to the
  // modern look or a higher quality, the title's sky), so such a load never pays for it.
  const gr::FarLandKind* far_later = nullptr;
  gr::FarSite far_later_site;
  // Its sky at its own hour (its mood, sky_moods.hpp); and for a server's own hour (sv_hour) the
  // same air by day and by night (bsp_sky.hpp's at_hour).
  ba::SkyPick own;
  // The classic look's: it draws the pack's own sky, and this one only keys the frame, so it is
  // the same whatever mood the map stands under (r_quality 0 to the last bit).
  ba::SkyPick classic;
  ba::SkyPick sky, night;
  double water_lit = 1;  // the game's (GameProfile::water_lit)
  ge::bsp::MapFog fog;   // the map's own fog (its worldspawn's `fog` and `skyfog`)
  double liquid_alpha[4] = {-1, -1, -1, -1};  // the map's own `wateralpha` and kin (-1: none)
  double top_y = 0;  // the map's highest point, m: the clouds stand over it
  ge::gpu::PipelineSet pipelines;
  gr::FrameTargets targets;
  wgpu::Buffer uniforms;
  gr::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  ::ge::render::FrameGroup frame;  // group 0, and its parts for the passes that read few
  // The post pass's groups: [look][the history it reads] (classic, modern; with r_scale under 1
  // the TAA history the last resolve wrote, else the HDR target for both).
  // The third is the modern one with a film's lens (world_draw_lens.cpp), once one was asked for.
  wgpu::BindGroup post_group[3][2];
  // r_scale: the output's size (the window's), the scale the targets were made at, and TAA-U's
  // resolve to the output while it is under 1 or smoothed at full size (its jitter counted by
  // `taa_frame`).
  uint32_t out_w = 1, out_h = 1;
  // The part of it the 3D view is drawn in (world_draw.hpp's picture_rect), its size the targets'.
  ViewRect seen;
  double scale = 1;
  gr::Taa taa;
  uint64_t taa_frame = 0;
  // r_scale_smooth 4: MetalFX's temporal scaler in TAA-U's place on Apple GPUs (`metalfx_why`:
  // why it cannot run here; its flags sit with the other flags below).
  gr::MetalFx metalfx;
  std::string metalfx_why = "its pass did not build";
  gr::Sky skypass;
  gr::CloudPass clouds;
  gr::Bloom bloom;
  // The scene kept a frame for the faces' reflections (r_reflections), and the last frame's camera
  // its march steps through.
  gr::Ao ao;                   // the contact shade (r_ao): its passes run only while it is on
  bool grade_software = true;  // vid_ref soft as the classic grade was last made
  // The map's areas of fog (bsp/app/bsp_fog.hpp): the froxel volume, made with the
  // modern passes, and the map's volumes (its placed ones, its fog brushes, the haze over its
  // slime), read on the first frame that draws them.
  gr::Fog area_fog;
  // The light in the fog that fills the air (world_draw_fog.cpp), its volume behind the areas'.
  AirFog air_fog;
  bool area_fog_made = false, area_fog_read = false, area_fog_cut = true;
  gr::MirrorKeep mirror_kept = gr::MirrorKeep::none;  // what the last frame kept (`mirror`)
  // The open sky's light on a cloud of smoke, whites (this frame's): the day's, a night's or none.
  float open_sky = 0.8f;
  double area_fog_gain = 1;           // the hour's gain on the liquids' hazes they were read at
  bool area_fog_slime = false;        // the slime's switch the volumes were read with
  float liquid_volume = kDemoVolume;  // hear_liquids's
  std::vector<gr::FogVolume> area_fogs;
  ba::HazeLids area_fog_lids;  // area_fogs as drawn: lowered under the doors over them
  // The scene kept for the next frame's reflections, at the size `mirror_size` says, and group 0
  // with each size of it, by gr::MirrorKeep: a frame is drawn with the one the frame before it kept
  // (`mirror_kept`, above), never with an older picture.
  gr::Mirror mirror;
  gr::FrameGroup frame_of[3];
  // The room round the eye the reflections fall back to off the screen (r_reflections_probe):
  // made with the map (its pipeline at load), drawn only while asked for.
  ba::BspProbe room;
  TeleView tele;  // the view through a teleporter (r_teleports_view)
  gr::FrameHistory history;
  gr::Post post[3];
  gr::Dof lens;            // a film camera's depth of field, made while `lens_made`
  bool lens_made = false;  // by the first frame with one
  // The 2D with the software renderers' whole-screen tint over it, drawn in the 2D's place; empty
  // in a frame with none.
  ge::ui::DrawList tinted_2d;
  // The classic look's grade to the palette (look.hpp's palette_grade; none: the identity), worked
  // once on the read's thread.
  std::vector<float> classic_grade;
  double gamma = 1;  // the gamma the grades were last made with
  // The tables last handed to the post passes: the classic look's, the modern one's (hand_grades).
  std::vector<float> graded[2];
  double sharpen = 1;  // the post passes' live sharpen strength (create_post starts them at 1)
  double hdr_white = 0, hdr_room = 1;  // the HDR the post passes were last set to (set_world_hdr)
  double wave_clock = -1;  // the GL look's sky and ripple clock when 0 or more (else the view's)
  look::Picture made;      // the picture as it was when the world was made
  int fog_level = 0;       // the `fog` commands given before its level (world_fog_level)
  gr::Particles particles;
  gr::Explosions explosions;  // the muzzle fire, the enhanced blasts, a rocket's flame, hits' dust
  gr::Beams beams;            // the arc guns' bolts (r_beams)
  gr::Strikes strikes;        // the rounds' holes and what flies out of them (r_hits, r_decals)
  gr::Strands strands;        // what flies' trails (r_trails)
  gr::Orbs orbs;              // the energy balls in flight (r_trails, r_missiles)
  Powers powers;              // the powerups and their carriers (r_powerups)
  gr::Casings casings;        // the guns' spent cases (r_shells)
  detail::world_draw::CreatureDraw creatures;  // the creatures' attacks (r_missiles)
  gr::GasGlobes globes;                        // the blasts under water (r_explosions)
  double globes_at = 0;
  double casings_at = 0;
  // The trails being laid, by FxFrame::trails' keys, and the clock they were last laid at.
  struct Trail {
    uint32_t id = 0, begun = 0;
    const gr::StrandLook* look = nullptr;
    bool now = false;
  };
  std::unordered_map<int, Trail> trails;
  double trails_at = 0;
  // Each texture's colour, as the first round to strike it found it (world_draw_strikes.cpp).
  std::unordered_map<uint32_t, std::array<float, 3>> strike_walls;
  gr::Haze haze;  // the hot air behind a nail or a rocket (r_trails)
  // The game's own things in the living light (world_draw_shades.cpp): their shadows' pass, and
  // this frame's, their triangles in `casters`.
  ba::LivingShades living_shades;
  std::vector<ba::ShadeBody> shade_bodies;
  ba::FireHolders fire_holders;         // what the map's fires burn on, casting before its flame
  size_t holders_from = 0;              // the first of them among the light's figures
  std::vector<int> caster_keys;         // each box's number among the light's figures
  std::vector<LitThing> things_lit;     // the game's things it lights (things_living.hpp)
  std::vector<int32_t> things_figures;  // and the figure each is
  ba::GroundShades ground_shades;       // the soft shade by every figure's feet under it (r_ao)
  std::vector<Placed> stood;            // scratch: the models drawn and the player's own (r_living)
  BehindSky behind_sky;                 // Quake II's things its sky stands before
  std::vector<Placed> lamp_models;      // scratch: the frame's models with the lamps hung
  std::vector<Placed> torch_models;     // scratch: and with the map's own torches stood
  std::vector<Placed> face_models;      // with the places of those who speak in a film
  std::vector<Placed> kept_models;      // this frame's models less those the player hides
  std::vector<Placed> rules_models;     // the frame's models but those another game's things draw
  std::vector<ba::PlacedModel> placed_brushes;  // a 46 map's picture: this frame's doors and lifts
  std::vector<float> casters;  // this frame's models as world triangles, for their shadows
  std::vector<ba::CasterBox> caster_boxes;  // and each one's box
  effects::FigureRounds figure_rounds;      // and its ball, for the models' light (effects.hpp)
  std::vector<FigureBox> figures;           // this frame's figures by the water (swim_extras)
  // The players seen through walls while watching (demo_xray, xray.hpp): this frame's figures as
  // world triangles, a body each.
  gr::Xray xray;
  std::vector<float> xray_soup;
  std::vector<gr::XrayBody> xray_bodies;
  std::vector<effects::Light> lit;            // and with the lights the game's own things light
  std::vector<effects::Light> lit_left;       // those less the ones that take light away
  std::vector<ge::bsp::app::DarkLight> dark;  // and those (part_dark)
  std::vector<effects::Light> moment_lit;     // the moment's lights as drawn (`drawn_lights`)
  Flashlight flashlight;
  double lamp_kelvin = 0;                  // r_flashlight_kelvin as last met, and the colour it is
  float lamp_colour[3] = {1, 1, 1};        // the lamp on his chest (r_flashlight)
  std::vector<gr::BeamShape> beam_shapes;  // kMaxBeamDraws, built each frame
  std::vector<gr::BeamLook> beam_looks;    // a laser's own look, beside its shape
  std::vector<gr::BeamDraw> beam_draws;
  // This frame's births, blasts and flames with the room's light on their smoke (light_at).
  std::vector<gr::Particle> lit_births;
  // Quake's classic look: the effects' specks stepped by the classic rules (app/classic_particles),
  // in the pack's palette.
  shooters_edge::effects::ClassicParticles classic_specks;
  uint32_t fx_jumps = 0;  // FxFrame::jumps of the last frame drawn (let_go_of_specks)
  std::vector<uint8_t> speck_palette;
  // The same raised to the 3D-card renderer's gamma (the content row's gl_gamma), made once.
  double speck_gamma = 0;
  std::vector<uint8_t> speck_gl_palette;
  std::vector<gr::Blast> lit_puffs;
  std::vector<gr::MuzzleFire> lit_flames;
  WorldModels models;
  std::vector<ge::shooter::Vec3f> exits;  // WorldModels::exits
  std::vector<ba::Mover> movers;          // this frame's (place_brushes)
  gr::HeldModels held;
  ge::viewmodel::Placement last_place;                 // the weapon's placement a frame ago
  std::vector<ge::viewmodel::PointLight> held_lights;  // the lights on it this frame
  // How much of each map light (Scene::lights) the gun saw last frame, 0..1, -1 not asked
  // (world_held.cpp's sight), and the frame's time it was asked at.
  std::vector<float> held_sight;
  FiguresLiving::Kept held_living;  // its light under r_living
  // The living light by the place and the way it faces (living_light_at), and the clock it was
  // read at. For one world's light.
  struct LitCell {
    float light[3] = {0, 0, 0};
    double at_s = 0;
  };
  std::unordered_map<uint64_t, LitCell> lit_cells;
  const void* lit_cells_of = nullptr;
  double lit_read_s = -1;  // the clock of the frame `lit_reads` counts for
  int lit_reads = 0;       // places in the air read this frame
  bool has_held = false;
  bool held_fresh = true;
  bool held_room = false;  // whether the held weapon reflects the room's cube (`room`)
  HeldClassic held_classic;
  double held_sight_t = -1;
  RoomEar ear;  // the room round the listener on the synth (s_acoustics)
  ge::audio::Synth* liquid_synth = nullptr;  // hear_liquids's (null: the rooms' own)
  bool own_sky = false;          // the view's sky as the caller dressed it (the title's)
  bool from_above = false;       // the level seen from above (the live map's fly-down)
  bool clouds_in_water = false;  // the water's mirror holds a cloud (encode_clouds_in_water)
  // MetalFX's side device was asked for (the first targets that want it), and came up; the targets
  // are made for it (else the temporal FSR resolve stands in); the log was told it is missing or
  // failed.
  bool resolved = false;  // the targets made for a resolve (look::resolves)
  bool metalfx_tried = false, metalfx_ready = false, metalfx_on = false, metalfx_said = false;
  ge::bsp::LightProbe probe;
  // THE WINDOWS AS REAL GLASS (r_glass, world_draw_glass.cpp): what the read found, kept until the
  // level first asked for makes the panes; `glass` then, with the figures its mirror shows.
  ge::bsp::WindowPlan windows;
  std::unique_ptr<ba::BspGlass> glass;
  std::unique_ptr<gr::PortalWater> portals;  // the map's teleporters as water, made with `glass`
  int glass_level = 0;                       // r_glass's level `glass` was made at
  gr::FrameGroup glass_figures_frame;
  WorldExtrasPtr extras;  // the modern look's water, liquids and flames (a map's only)
  // A 46 map's materials (world_materials.hpp): the classic picture, or the stages played over
  // the modern frame; null for a map of another family.
  WorldMaterialsPtr materials;
  Burning burning;  // the bodies burning in lava or fuming in slime (r_burning)
  std::vector<gr::Particle> fire_births;  // this frame's sparks off the bonfires
  gr::UiPass ui;
  gr::FrameRecorder rec;
  uint32_t w = 0, h = 0;
  // The build in steps (begin_world, then a step a frame in world_compiled): the read it is made
  // from, the steps made, what they need and the first step's error.
  WorldReadPtr pending;
  int built = 0;
  int warm_cubes = -1;  // a warm-up frame's cube budget (warm_world); -1: a frame shown
  const PortalEvents* warm_water =
      nullptr;  // and what its teleporters' water is told (warm_portals)
  wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
  std::span<const ge::viewmodel::HeldModel> weapons;
  std::span<const ge::viewmodel::HeldModel> held_set;  // as given (world_held_set)
  // The held weapons with their skins raised to the 3D-card renderer's gamma (the classic look
  // under vid_ref gl), `weapons` then pointing here.
  std::vector<ge::viewmodel::HeldModel> gl_weapons;
  std::string build_error;
};

struct WorldRead {
  look::Picture picture;  // as it was when the read began: the world is made in it
  bool has_map = false;
  ba::Scene scene;
  ba::SkyPick own, classic, sky, night;  // WorldDraw's
  bool sky_rows = false;
  bool players_sky = false;
  bool lent_specks = false;     // both paletted games' files are open: the specks are Quake's
  ge::bsp::WindowPlan windows;  // the map's, by its game's table (ClientModule::window_rows)
  double water_lit = 1;
  double top_y = 0;
  std::vector<uint8_t> grade_palette;
  // The classic look's grade to the palette (look.hpp), a search of the palette for every entry:
  // on a thread of its own beside the read. Always valid.
  std::future<std::vector<float>> classic_grade;
  std::vector<uint8_t> speck_palette;  // the pack's, for the classic specks (WorldDraw's)
  ge::bsp::LightProbe probe;
  ge::render::TracePack trace;  // the map's faces for r_raytrace's rays (world_rays.hpp)
  MaterialsReadPtr materials;   // a 46 map's (world_materials.hpp)
  std::optional<ge::bsp::MaterialLights> lights;  // what they say of its light (r_living)
  ModelsRead models;
  bool models_enhanced = false;  // the models were read with their enhanced skins
  const ge::classic::OwnFigure* own_figure = nullptr;    // ModelLoad::own_figure
  const ge::classic::OwnItems* own_items = nullptr;      // ModelLoad::own_items
  const ge::classic::OwnItems* lamp_set = nullptr;       // ModelLoad::lamps
  std::vector<ge::bsp::LampFitting> lamps;               // WorldDraw's
  std::vector<MapTorch> torches;                         // the same
  const ge::classic::OwnWeapons* own_weapons = nullptr;  // ModelLoad::own_weapons
  std::unique_ptr<ModelMemo> models_memo;  // what the models' read opened (ModelLoad::memo)
  size_t listed = 0;  // the server's model list's length its models were read for
  // The far land (r_farland: render/far_land.hpp), its mesh built on a thread of its own beside
  // the rest of the load and taken at its end (finish_world).
  const gr::FarLandKind* far_kind = nullptr;
  gr::FarSite far_site;
  gr::FarLandBuild far_build;
  bool far_later = false;  // the mesh left to the first frame that draws it (see WorldDraw)
};

// The specks in the air let go of when what is watched jumped in time (`FxFrame::jumps`): they
// belong to another moment. The holes, cases and strands see the clock go back themselves.
void let_go_of_specks(ge::gpu::Device& d, WorldDraw& f, uint32_t jumps);

// One frame drawn into `target` (draw_world's work; draw_world puts frame generation round it).
void draw_world_into(ge::gpu::Device& d, WorldDraw& f, ge::render::FrameView view,
                     const FxFrame& fx, const shooters_edge::view::HandFrame* held, double dt,
                     const ge::ui::DrawList& overlay, const wgpu::TextureView& target);

namespace detail::world_draw {

inline ge::audio::Synth* g_ear =
    nullptr;  // the synth every world's room is heard on (hear_worlds_on)

inline const UnderEar* g_under =
    nullptr;  // its muffle under water's settings (null: never muffled)

inline double g_hdr_white = 0, g_hdr_room = 1;  // set_world_hdr's

inline WindowFrameGen* g_frame_gen = nullptr;  // set_world_frame_gen's (vid_framegen)

// THE FOG IN THE FRAME (world_draw_fog.cpp), in a frame's order. A 46 map's display brightening:
// how many times it brightens a frame, which its fogs' colours are before and its white lightmap
// shows as.
float frame_brightening(const WorldDraw& f);
// How far off the clouds hang this frame, asked only where the game's air lies over them.
float sky_away(const WorldDraw& f, const gr::FrameView& view, const FxFrame& fx);
// The fog in all the air: the `fog` command's, else the game's own air, else the map's; in the
// modern look as thick as r_fog_density says.
gr::FlatFog world_fog(const WorldDraw& f, const gr::FrameView& view, const FxFrame& fx,
                      bool modern);
// Whether the map brings a fog of its own that the modern look will light, asked at its load.
bool brings_lit_fog(const WorldDraw& f);
// Its light's passes, with the volume of the fog in areas made with room for it.
void create_air_fog(ge::gpu::Device& d, WorldDraw& f);
// Whether the fog this frame is the game's own air (`FxFrame::distance_fog`), its colour the
// game's.
bool games_air(const WorldDraw& f, const FxFrame& fx);
// What lights the fog: nothing, it is drawn in the one colour it was given (the classic look, a
// game's own air); the light round the eye, one colour that follows it from room to room (the
// modern look without the living light: r_raytrace, r_living 0); or the living light, by the sky,
// the lamps and the moment's lights where each part of it hangs, as soon as the map's air is worked
// out, faded in from the light round the eye.
enum class FogLight : uint8_t { none, eye, living };
// Lights `view.flat_fog`, before the frame's uniforms.
void light_air_fog(ge::gpu::Device& d, WorldDraw& f, gr::FrameView& view, FogLight by);
// The fog in areas, into `f.staged`.
void prepare_area_fog(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view, bool modern,
                      double gain);
// The lit fog's frame, after the living light's own: `f.staged` told and sent again, so the views
// staged off it before this (a portal's, a mirror's) keep the one colour.
void prepare_air_fog(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view);
// Its passes, after the living light's and before the world's.
void encode_air_fog(WorldDraw& f, wgpu::CommandEncoder& encoder);

// A view that moves further than this between two frames has cut (a teleport, a respawn, a
// demo's jump): what is kept over the frames starts again, m.
inline constexpr double kCutM = 3.0;

// Everything sized to the targets: made at create and again at a resize.
// The modern frame's own passes (world_draw_build.cpp), made at the load or by make_modern_late.
void create_modern(ge::gpu::Device& d, WorldDraw& f);
void create_modern_map(ge::gpu::Device& d, WorldDraw& f);

// The windows' mirror at the targets' size (world_draw_glass.cpp).
void bind_world_glass(ge::gpu::Device& d, WorldDraw& f);

// r_scale_smooth 4 asked for.
inline bool wants_metalfx(const WorldDraw& f) {
  return f.picture && f.resolved && f.picture->scale_smooth == 4;
}

// MetalFX's shared images and scaler for the targets and the window's size, its side device and its
// pack made the first time they are wanted (about 27 ms on an M3 Max, which a load at full size
// never pays). False where it cannot run here, said once to the player; the temporal FSR resolve
// then stands in.
inline bool make_metalfx_targets(ge::gpu::Device& d, WorldDraw& f) {
  if (!f.metalfx_tried) {
    GE_ZONE("load.metalfx");
    f.metalfx_tried = true;
    const bool in_load = d.loading;
    if (!in_load) ge::gpu::begin_load(d);
    f.metalfx_ready =
        gr::create_metalfx(d, f.pipelines, f.metalfx, &f.metalfx_why) && f.pipelines.finish(d);
    if (!in_load) ge::gpu::end_load(d);
  }
  std::string why = f.metalfx_why;
  bool ok = f.metalfx_ready;
  if (ok) {
    gr::bind_metalfx_targets(d, f.metalfx, f.targets);
    ok = gr::create_metalfx_targets(d, f.metalfx, f.targets, uint32_t(f.seen.w), uint32_t(f.seen.h),
                                    &why);
  }
  if (!ok && !f.metalfx_said) {
    f.metalfx_said = true;
    ge::core::output::warn("shooters_edge: MetalFX cannot upscale here (" + why +
                           "), so r_scale_smooth 4 rebuilds the picture as 3 does; next: "
                           "see docs/rendering.md § Anti-aliasing and resolution");
  }
  // Said each time the scaler is made (the start, a resize, a new r_scale), so a log shows it ran.
  if (ok)
    ge::core::output::info("shooters_edge: MetalFX temporal scaler on: " + std::to_string(f.w) +
                           "x" + std::to_string(f.h) + " to " + std::to_string(f.seen.w) + "x" +
                           std::to_string(f.seen.h));
  return ok;
}

// The look the world is drawn in: the one it was read for until it is made again (world_draw.cpp).
look::Look world_look(const WorldDraw& f);

// A film's lens (world_draw_lens.cpp): bound to the frame's targets, and set for this frame before
// anything of it is staged. Gives the post pass to draw with: `p`, or the one with the lens.
inline constexpr int kPostLens = 2;
void bind_film_lens(ge::gpu::Device& d, WorldDraw& f, const wgpu::TextureView inputs[2]);
// The post passes' tables made by `f.gamma` and `f.grade_software` (world_draw_grade.cpp).
void hand_grades(ge::gpu::Device& d, WorldDraw& f);
int prepare_film_lens(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx, int p);

inline void make_targets(ge::gpu::Device& d, WorldDraw& f) {
  f.scale = f.picture ? look::render_step(*f.picture) : 1.0;
  f.resolved = f.picture && look::resolves(*f.picture, world_look(f));
  const bool upscale = f.resolved;
  if (f.picture)
    f.seen = picture_rect(*f.picture, int(f.out_w), int(f.out_h));
  else
    f.seen = {0, 0, int(f.out_w), int(f.out_h)};
  const auto seen_w = uint32_t(f.seen.w), seen_h = uint32_t(f.seen.h);
  f.w = upscale ? gr::taa_render_size(seen_w, f.scale) : seen_w;
  f.h = upscale ? gr::taa_render_size(seen_h, f.scale) : seen_h;
  f.targets = gr::create_targets(d, "shooters_edge", f.w, f.h);
  if (f.pictured) {  // the materials' picture is drawn at its own size, onto the window's target
    if (f.materials) size_materials(d, *f.materials, f.bsp, f.w, f.h, seen_w, seen_h);
    return;
  }
  // Group 0 with the scene the faces reflect, kept at the targets' size.
  gr::create_mirror_targets(d, f.mirror, f.targets, f.uniforms);
  for (const gr::MirrorKeep keep :
       {gr::MirrorKeep::none, gr::MirrorKeep::half, gr::MirrorKeep::full})
    f.frame_of[size_t(keep)] = gr::frame_group(d, f.layout, f.uniforms, f.skypass, nullptr,
                                               f.area_fog_made ? f.area_fog.volume_view : nullptr,
                                               nullptr, nullptr, gr::mirror_view(f.mirror, keep));
  f.mirror_kept = gr::MirrorKeep::none;
  f.frame = f.frame_of[0];
  f.history = {};
  if (!f.modern_later) gr::bind_cloud_targets(d, f.clouds, f.targets);
  // The bloom and the post pass read TAA's two histories at the output's size, or the HDR target.
  wgpu::TextureView inputs[2] = {f.targets.hdr_view, f.targets.hdr_view};
  f.metalfx_on = wants_metalfx(f) && make_metalfx_targets(d, f);
  if (f.metalfx_on) {  // MetalFX's output at the output's size, read whichever index is passed
    inputs[0] = gr::metalfx_output(f.metalfx);
    inputs[1] = inputs[0];
  } else if (upscale) {
    gr::create_taa_targets(d, f.taa, f.targets, seen_w, seen_h);
    inputs[0] = f.taa.history_views[0];
    inputs[1] = f.taa.history_views[1];
  }
  gr::create_bloom_targets(d, f.bloom, seen_w, seen_h, inputs);
  for (int p = 0; p < 2; ++p)
    for (int k = 0; k < 2; ++k)
      f.post_group[p][k] = gr::post_group(d, f.post[p], inputs[k], f.bloom.view);
  bind_film_lens(d, f, inputs);
  gr::bind_particle_targets(d, f.particles, f.targets);
  if (!f.explosions_later) gr::bind_explosion_targets(d, f.explosions, f.targets);
  if (!f.strikes_later) gr::bind_strike_targets(d, f.strikes, f.targets);
  if (!f.strands_later) gr::bind_strand_targets(d, f.strands, f.targets);
  if (!f.orbs_later) gr::bind_orb_targets(d, f.orbs, f.targets);
  if (!f.globes_later) gr::bind_globe_targets(d, f.globes, f.targets);
  if (!f.powers.later) ge::shooter::app::bind_power_targets(d, f.powers.skins, f.targets);
  if (!f.cases_later) gr::bind_casing_targets(d, f.casings, f.targets);
  bind_world_creatures(d, f);
  gr::bind_beam_targets(d, f.beams, f.targets);
  gr::bind_haze_targets(d, f.haze, f.targets);
  bind_world_glass(d, f);
  if (f.has_map) ba::create_bsp_targets(d, f.bsp, f.targets);
  if (f.materials) size_materials(d, *f.materials, f.bsp, f.w, f.h, seen_w, seen_h);
  if (f.extras) bind_extras_targets(d, *f.extras, f.targets);
  if (f.ao.p_apply != 0) gr::create_ao_targets(d, f.ao, f.w, f.h, f.uniforms, f.targets.depth_view);
}

// The weapon's draw this frame: its model and placement, lit by the floor's light under the eye,
// its own flash and the room's lights the gun sees (r_viewmodel_light; world_held.cpp); built up in
// his hands while he is (FxFrame::held_built_s).
ge::render::HeldDraw held_draw(WorldDraw& f, const shooters_edge::view::HandFrame& h,
                               const ge::render::FrameView& view, bool engine_fire,
                               const FxFrame& fx, std::span<const effects::Light> moment);

// The weapon in hand `held` drawn over a 46 map's classic picture on `target`, when it is ours to
// draw and not the picture's own (world_held_classic.cpp).
void encode_held_classic(ge::gpu::Device& d, WorldDraw& f, const ge::render::FrameView& view,
                         const FxFrame& fx, const shooters_edge::view::HandFrame* held,
                         double hdr_white, wgpu::CommandEncoder& encoder,
                         const wgpu::TextureView& target);

// The frame's hits handed to the strikes' pass and the pass made ready (world_draw_strikes.cpp).
void prepare_world_strikes(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const ge::render::FrameView& view);

// The frame's trails handed to the strands' pass and the pass made ready (world_draw_strands.cpp).
void prepare_world_strands(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const ge::render::FrameView& view);
// The way the light at a place of front `normal` comes from: the map's lamps that reach it, each by
// its strength there, `toward` as render/strike.hpp's. None in reach: left as it was.
void lamps_from(const WorldDraw& f, const double at[3], const double normal[3], float toward[3]);

// The cases kept to draw: a chain gun's and a nail gun's last seconds at once.
inline constexpr uint32_t kCasesDrawn = 256;
// The cases thrown this frame, lit where they come to lie, handed to their pass
// (world_draw_casings.cpp).
void prepare_world_casings(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const ge::render::FrameView& view);
// The game's own figures, items and shots in the living light (world_draw_shades.cpp): their
// shadows' pipeline is still to be made; made; those within reach of `eye` read into `f.casters`
// (while the materials' frame is begun); the gun before the viewer's eyes stood among this frame's
// figures (first, so it always has a place), then the rest (both between begin_living_figures and
// light_models_living), each lit as its figure is; the shade on the ground under each figure of the
// frame, ours and the game's, given its tile (`o.ground_shade`); those a tile sees sent; and drawn
// into the tiles (after encode_models_living).
bool living_shades_due(const WorldDraw& f);
void add_living_shades(ge::gpu::Device& d, WorldDraw& f);
void read_things_living(WorldDraw& f, const double eye[3]);
void stand_held_living(WorldDraw& f);
void stand_things_living(WorldDraw& f, std::span<const Placed> placed, const double eye[3]);
void prepare_ground_living(ge::gpu::Device& d, WorldDraw& f, const ba::Options& o);
void prepare_things_living(ge::gpu::Device& d, WorldDraw& f);
void encode_things_living(WorldDraw& f, wgpu::CommandEncoder& encoder);
// The frame's blasts under water handed to their pass (world_draw_orbs.cpp).
void prepare_world_globes(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                          const ge::render::FrameView& view);
// The frame's energy balls handed to their pass (world_draw_orbs.cpp).
void prepare_world_orbs(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                        const ge::render::FrameView& view);
// The frame's powers (world_draw_powers.cpp): found among the models drawn, the light each throws
// (good until the next frame); posed and handed to their pass; drawn over what is solid.
bool powers_shown(const WorldDraw& f);  // r_powerups, in the look the world is drawn in
std::span<const effects::Light> gather_world_powers(WorldDraw& f, std::span<const Placed> drawn,
                                                    const FxFrame& fx,
                                                    const ge::render::FrameView& view);
void prepare_world_powers(WorldDraw& f, const ge::render::FrameView& view);
// Then the powers the player wears (`wears`, WornPower bits) on the weapon `draw` in his own hands
// (null: none drawn), and all of the frame's sent.
void hold_world_powers(ge::gpu::Device& d, WorldDraw& f, const ge::render::HeldDraw* draw,
                       uint32_t wears, const ge::render::FrameView& view);
// The world's, and after the weapon in hand is drawn (`held`) its own.
void encode_world_powers(WorldDraw& f, wgpu::CommandEncoder& encoder, bool held);
// Whether the map is lit by its own lamps this frame (r_living): what is drawn beside its faces
// then takes `living_at`'s light, not the lightmaps' (figures_living.hpp).
bool lit_living(const WorldDraw& f);
// After the sky's passes: the cloud a water mirrors (render/clouds.hpp's encode_clouds_seen), made
// anew while one on the screen does (`wanted`), and taken away once the sky has none (`clouds`).
void encode_clouds_in_water(WorldDraw& f, wgpu::CommandEncoder& e, const gr::FrameView& view,
                            bool clouds, bool wanted);
// The sky its living light is worked out under and shown by, with the frame's options `o`.
LivingSky living_sky(const WorldDraw& f, const ba::Options& o, const LivingLook& lit);
// `living_at`'s light (figures_living.hpp), read once for a place and the way it faces and kept two
// seconds: for everything a shot leaves, which asks for the same few places over and over.
void living_light_at(WorldDraw& f, const double at[3], const double* normal, float light[3]);
// THE WINDOWS (r_glass, world_draw_glass.cpp). `make_world_glass`: the panes with the modern look's
// other passes at a load. `take_world_glass`: before prepare_bsp and after set_movers, the panes
// made or made again when r_glass's level changed, and which of the map's own see-through faces
// they stand in for this frame, the teleporters' among them (`o`'s teleport_water, told here).
void make_world_glass(ge::gpu::Device& d, WorldDraw& f);
void take_world_glass(ge::gpu::Device& d, WorldDraw& f, ba::Options& o);
// The panes for this frame's eye, after the frame's block is staged: `drawn` the models as placed,
// `lights` the moment's. Whether a pane mirrors whoever stands before it (the player too).
bool prepare_world_glass(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                         const ge::render::FrameView& view, const ba::Options& o,
                         std::span<const Placed> drawn, std::span<const effects::Light> lights);
// The rooms' faces due and the figures the mirror shows, before the world.
void encode_world_glass(ge::gpu::Device& d, WorldDraw& f, wgpu::CommandEncoder& e);
// THE TELEPORTERS' WATER: whether one drawn as water stands within `within` of `at` (world m); the
// frame's step, after the glass's and the figures' boxes (`figures`, those within kPortalBodyM of
// one); and its passes, over the world and its liquids and under the windows.
inline constexpr double kPortalBodyM = 3.5;
bool near_world_portal(const WorldDraw& f, const double at[3], double within);
void prepare_world_portals(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                           const ge::render::FrameView& view);
void encode_world_portals(WorldDraw& f, wgpu::CommandEncoder& e);
// Drawn once offscreen before the map's first frame: a driver finishes a pass's pipelines and
// clears its targets as it first runs them, some 10 ms of a frame when a teleporter came into view.
// `view` is the first frame's; the eye is stood before a teleporter for it.
void warm_portals(ge::gpu::Device& d, WorldDraw& f, ge::render::FrameView view);
// Such a frame's passes: the rooms, the water and the panes.
void encode_warm_water(ge::gpu::Device& d, WorldDraw& f, const ge::render::FrameView& view,
                       wgpu::CommandEncoder& e);
// The light at a point (engine metres), for the smoke there (world_draw.cpp).
ge::render::BlastLight light_at(WorldDraw& f, const double e[3]);
// Adds the moment's lights (a gun's flash, another blast) to a blast's smoke at `e` under the
// living light. `age_s` old: a light where it stands is its own fire at first, which its shader
// has.
void flashes_on_smoke(const WorldDraw& f, const double e[3], double age_s,
                      ge::render::BlastLight& light);
// `light` (the lightmaps' units) made what the engine's passes take: in the frame's whites, as the
// look lights the map's own faces (bsp/app/bsp_draw.hpp's `face_light`), so what is drawn beside
// a wall is as bright as it. `albedo`: the lit thing's own colour, linear.
void as_faces_lit(const WorldDraw& f, const float albedo[3], float light[3]);
// The light on gas at a point: `light_at`'s as the faces show it, the open sky's where it is more,
// and the share of it gas lit from one side sends back.
void gas_light_at(WorldDraw& f, const double e[3], float light[3]);
// The same on a grain of ash, which no cloud shades.
void ash_light_at(WorldDraw& f, const double e[3], float light[3]);
// The moment's `lights` with the lamp on the player's chest (r_flashlight, flashlight.hpp) after
// them while it shines, kept in `f.moment_lit`: stepped once a frame. `modern`: the look has it.
std::span<const effects::Light> with_flashlight(WorldDraw& f, const gr::FrameView& view,
                                                const FxFrame& fx,
                                                std::span<const effects::Light> lights,
                                                bool modern);
// Hands the moment's lights to `view` for the trails and puffs already in the air, so a flash
// brightens them while it shines (FrameView::gas). None but under the living light.
void flashes_in_view(const WorldDraw& f, ge::render::FrameView& view);

// THE MAP'S DEBUG VIEWS (world_debug_views.cpp). Quake III Arena's cheats on its classic picture's
// view, the eye's cluster and area noted while r_showcluster asks; r_measureOverdraw's line once
// a second.
void classic_view_switches(WorldDraw& f, ba::MaterialView& eye);
void say_overdraw(WorldDraw& f, double now_s);
// r_drawworld 0 and r_nocull on a 29 or 38 map's options; r_showtris's lines made for the frame
// (after prepare_bsp: the cull's set) and drawn over the finished picture, under the 2D.
void bsp_debug_views(const WorldDraw& f, ba::Options& o);
void prepare_bsp_tris(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                      const ba::Options& o);
void encode_bsp_tris(WorldDraw& f, wgpu::CommandEncoder& e, const wgpu::TextureView& target);

}  // namespace detail::world_draw

}  // namespace shooters_edge::client
