// The window's world frame (world_draw.hpp).
//
// ge:summary The window's world frame: the BSP map, the effects, sky, bloom, post, the overlay
// ge:keywords world-draw bsp frame create_world_draw draw_world resize_world particles
// ge:keywords enhanced-textures texture-cache relief normal-map parallax
// ge:keywords muzzle-fire explosions-pass hide-hands beams-pass lightning-bolt heat-haze
// ge:keywords burning body-burn r_burning
// ge:skill render brush shooter
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/xray.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <sstream>
#include <vector>

#include "assets/pcx.hpp"
#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_fog.hpp"
#include "brush/app/bsp_sky.hpp"
#include "brush/app/bsp_views.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/sky_box.hpp"
#include "brush/app/world_rays.hpp"
#include "brush/light_probe.hpp"
#include "brush/map.hpp"
#include "brush/survey.hpp"
#include "camera/pose.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"
#include "render/ao.hpp"
#include "render/beams.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/explosions.hpp"
#include "render/far_land.hpp"
#include "render/frame.hpp"
#include "render/haze.hpp"
#include "render/mirror.hpp"
#include "render/particles.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/taa.hpp"
#include "render/ui_pass.hpp"
#include "render/viewmodel.hpp"
#include "render/xray.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/client/burning.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/gpu_busy.hpp"
#include "shooters_edge/client/picture_files.hpp"
#include "shooters_edge/client/room_ear.hpp"
#include "shooters_edge/client/screen_2d.hpp"
#include "shooters_edge/client/world_extras.hpp"
#include "shooters_edge/client/world_materials.hpp"
#include "shooters_edge/q2/defs/q2_fx_switches.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace sv = shooters_edge::server;
namespace gr = ge::render;

struct WorldDraw {
  const look::Picture* picture = nullptr;
  bool has_map = false;
  // This frame's stops of the dear rows (look.hpp's Stops: each switch and its level as set) and
  // the switches as drawn, which the extras read.
  look::Stops stops;
  ge::classic::Switches on;
  ba::Scene scene;
  ba::BspDraw bsp;
  gr::FarLand far;  // the land round the map, seen through its sky faces (r_farland)
  ba::SkyPick sky;
  ba::SkyPick night;  // the map's own classic night, for an sv_hour after dusk (bsp_sky.hpp)
  bool dark = false;  // its sky texture is dark: the map is seen under its night (dark_sky)
  bool grade_software = true;  // vid_ref soft as the classic grade was last made
  ge::brush::MapFog fog;       // the map's own fog (its worldspawn's `fog` and `skyfog`)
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
  wgpu::BindGroup post_group[2][2];
  // r_scale: the output's size (the window's), the scale the targets were made at, and TAA-U's
  // resolve to the output while it is under 1 (its jitter counted by `taa_frame`).
  uint32_t out_w = 1, out_h = 1;
  double scale = 1;
  gr::Taa taa;
  uint64_t taa_frame = 0;
  gr::Sky skypass;
  gr::CloudPass clouds;
  gr::Bloom bloom;
  // The scene kept a frame for the faces' reflections (r_reflections), and the last frame's camera
  // its march steps through.
  gr::Ao ao;  // the contact shade (r_ao): its passes run only while it is on
  gr::Mirror mirror;
  // The room round the eye the reflections fall back to off the screen (r_reflections_probe):
  // made with the map (its pipeline at load), drawn only while asked for.
  ba::BspProbe room;
  gr::FrameHistory history;
  gr::Post post[2];
  // The classic look's grade to the palette (look.hpp's palette_grade; none: the identity), worked
  // once on the read's thread.
  std::vector<float> classic_grade;
  double gamma = 1;    // the gamma the grades were last made with
  double sharpen = 1;  // the post passes' live sharpen strength (create_post starts them at 1)
  double hdr_white = 0, hdr_room = 1;  // the HDR the post passes were last set to (set_world_hdr)
  double wave_clock = -1;  // the GL look's sky and ripple clock when 0 or more (else the view's)
  look::Picture made;      // the picture as it was when the world was made
  gr::Particles particles;
  gr::Explosions explosions;  // the muzzle fire, the enhanced blasts, a rocket's flame, hits' dust
  gr::Beams beams;            // the arc guns' bolts (r_beams)
  gr::Haze haze;              // the hot air behind a nail or a rocket (r_trails)
  std::vector<Placed> kept_models;              // this frame's models less those the player hides
  std::vector<ba::PlacedModel> placed_brushes;  // a 46 map's picture: this frame's doors and lifts
  std::vector<float> casters;  // this frame's models as world triangles, for their shadows
  std::vector<ba::CasterBox> caster_boxes;  // and each one's box
  // The players seen through walls while watching (demo_xray, xray.hpp): this frame's figures as
  // world triangles, a body each.
  gr::Xray xray;
  std::vector<float> xray_soup;
  std::vector<gr::XrayBody> xray_bodies;
  std::vector<effects::Light> kept;        // this frame's lights less the kinds put out
  std::vector<effects::Light> lit;         // and with the lights the game's own things light
  std::vector<gr::BeamShape> beam_shapes;  // kMaxBeamDraws, built each frame
  std::vector<gr::BeamLook> beam_looks;    // a laser's own look, beside its shape
  std::vector<gr::BeamDraw> beam_draws;
  // This frame's births, blasts and flames with the room's light on their smoke (light_at).
  std::vector<gr::Particle> lit_births;
  std::vector<gr::Blast> lit_puffs;
  std::vector<gr::MuzzleFire> lit_flames;
  WorldModels models;
  std::vector<ba::Mover> movers;  // this frame's (place_brushes)
  gr::HeldModels held;
  bool has_held = false;
  ge::viewmodel::Placement last_place;                 // the weapon's placement a frame ago
  std::vector<ge::viewmodel::PointLight> held_lights;  // the lights on it this frame
  RoomEar ear;  // the room round the listener on the synth (s_acoustics)
  bool held_fresh = true;
  bool own_sky = false;     // the view's sky as the caller dressed it (the title's)
  bool from_above = false;  // the level seen from above (the live map's fly-down)
  ge::brush::LightProbe probe;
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
  wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
  std::span<const ge::viewmodel::HeldModel> weapons;
  std::string build_error;
};

void WorldDrawDeleter::operator()(WorldDraw* w) const { delete w; }

namespace {
ge::audio::Synth* g_ear = nullptr;  // the synth every world's room is heard on (hear_worlds_on)
const UnderEar* g_under = nullptr;  // its muffle under water's settings (null: never muffled)
}  // namespace

namespace {
double g_hdr_white = 0, g_hdr_room = 1;  // set_world_hdr's
}  // namespace

void set_world_hdr(double sdr_white, double headroom) {
  g_hdr_white = sdr_white;
  g_hdr_room = headroom;
}

void hear_worlds_on(ge::audio::Synth* synth, const UnderEar* under) {
  g_ear = synth;
  g_under = under;
}

namespace {

// The weapon's light off the floor's: the share that is all round and the share from above, and
// the brightest the floor's light is taken as (twice the light as baked).
constexpr float kHeldAmbient = 0.55f, kHeldDirect = 0.45f, kHeldMost = 1.6f;
// THE GUN'S ROLL-OFF (viewmodel::tone_held), measured against the floor's light under the eye (the
// light the walls around the player show, `level`, its brightest channel, at least kHeldLeast):
// the gun's light shows as it adds up to `level`, and past it eases toward kHeldMostShare times
// it. The room's lamps (r_viewmodel_light) light the gun by an inverse square on top of the floor's
// light, which already holds them as baked, so a step from a torch they add several whites: with no
// roll-off the gun outshone the wall behind it and the frame's tone map paled it almost to white.
// Now the lamp's side reads at most twice as bright as the room, its colours kept. The
// classic flat light never passes `level`, so the classic look is as it was. kHeldLeast lets a
// muzzle flash still light the gun in a dark corridor.
constexpr float kHeldMostShare = 2.0f, kHeldLeast = 0.5f;
constexpr float kParticleSoftM = 0.06f;  // the particles' softening against what is behind them

// THE LIGHT AT A POINT (engine metres), for the smoke there: the open sky's share (1 when a march
// straight up the map's tree meets a sky leaf before a solid one) and the lightmap's light on the
// floor under it, in whites (a luxel of 128 a surface as painted). No map: the open air's.
constexpr float kSkyStepU = 32;
constexpr int kSkySteps = 128;  // 4096 units up
gr::BlastLight light_at(const WorldDraw& f, const double e[3]) {
  gr::BlastLight l;
  if (!f.has_map) return l;
  const ge::brush::Map& m = f.scene.map;
  float p[3] = {static_cast<float>(e[0] / ge::brush::kUnitM),
                static_cast<float>(e[2] / ge::brush::kUnitM),
                static_cast<float>(e[1] / ge::brush::kUnitM)};
  float rgb[3];
  if (ge::brush::light_below(f.probe, m, p, rgb))
    for (int k = 0; k < 3; ++k) l.lit[k] = 2 * rgb[k];
  const double from[3] = {p[0], p[1], p[2]}, up[3] = {0, 0, 1};
  l.sky =
      ge::brush::march(m, from, up, kSkyStepU * (kSkySteps - 1), kSkyStepU) == ge::brush::Cell::sky
          ? 1
          : 0;
  return l;
}

// The open sky's light on a smoke puff, in whites, as `light_at`'s share of it.
constexpr float kOpenWhites = 0.8f;

// A view that moves further than this between two frames has cut (a teleport, a respawn, a
// demo's jump): TAA-U's history starts over, m.
constexpr double kCutM = 3.0;

// Everything sized to the targets: made at create and again at a resize.
void make_targets(ge::gpu::Device& d, WorldDraw& f) {
  f.scale = f.picture ? look::render_step(*f.picture) : 1.0;
  const bool upscale = f.scale < 1;
  f.w = upscale ? gr::taa_render_size(f.out_w, f.scale) : f.out_w;
  f.h = upscale ? gr::taa_render_size(f.out_h, f.scale) : f.out_h;
  f.targets = gr::create_targets(d, "shooters_edge", f.w, f.h);
  // Group 0 with the scene the faces reflect, kept at the targets' size.
  gr::create_mirror_targets(d, f.mirror, f.targets, f.uniforms);
  f.frame = gr::frame_group(d, f.layout, f.uniforms, f.skypass, nullptr, nullptr, nullptr, nullptr,
                            f.mirror.last_view);
  f.history = {};
  gr::bind_cloud_targets(d, f.clouds, f.targets);
  // The bloom and the post pass read TAA's two histories at the output's size, or the HDR target.
  wgpu::TextureView inputs[2] = {f.targets.hdr_view, f.targets.hdr_view};
  if (upscale) {
    gr::create_taa_targets(d, f.taa, f.targets, f.out_w, f.out_h);
    inputs[0] = f.taa.history_views[0];
    inputs[1] = f.taa.history_views[1];
  }
  gr::create_bloom_targets(d, f.bloom, f.out_w, f.out_h, inputs);
  for (int p = 0; p < 2; ++p)
    for (int k = 0; k < 2; ++k)
      f.post_group[p][k] = gr::post_group(d, f.post[p], inputs[k], f.bloom.view);
  gr::bind_particle_targets(d, f.particles, f.targets);
  gr::bind_explosion_targets(d, f.explosions, f.targets);
  gr::bind_beam_targets(d, f.beams, f.targets);
  gr::bind_haze_targets(d, f.haze, f.targets);
  if (f.has_map) ba::create_bsp_targets(d, f.bsp, f.targets);
  if (f.materials) size_materials(d, *f.materials, f.bsp, f.w, f.h, f.out_w, f.out_h);
  if (f.extras) bind_extras_targets(d, *f.extras, f.targets);
  if (f.ao.p_apply != 0) gr::create_ao_targets(d, f.ao, f.w, f.h, f.uniforms, f.targets.depth_view);
}

// The pack's textures as classic-enhance left them in its cache (`user` the pack's cache folder):
// upscaled, with their glow; the map's own where the cache has none.
bool from_cache(void* user, std::string_view name, uint32_t w, uint32_t h,
                std::span<const uint8_t> /*indexed*/, std::span<const uint8_t> /*palette*/,
                std::vector<uint8_t>* rgba) {
  return ge::classic::cached_texture(*static_cast<const std::filesystem::path*>(user), name, w, h,
                                     rgba);
}

// Their relief (normal, height, roughness) beside them, for the modern look to light them by.
bool surface_from_cache(void* user, std::string_view name, uint32_t w, uint32_t h,
                        std::vector<uint8_t>* rgba) {
  return ge::classic::cached_surface(*static_cast<const std::filesystem::path*>(user), name, w, h,
                                     rgba);
}

// THE WEAPON LIT BY THE ROOM (r_viewmodel_light): the moment's lights (a rocket going by, a blast,
// another player's flash) and the map's nearest lamps and flames, each its classic light at half
// its reach matched by an inverse square as the walls' are (bsp_draw.cpp), at this share of it: the
// floor's light under the eye already holds the room's light as baked. The player's own flash is
// the hand's
// (`HandFrame::flash`), so a moment's light this near the eye is left to it.
constexpr double kHeldRoomShare = 0.5;
constexpr int kHeldMapLights = 4;
constexpr double kOwnFlashM = 0.9;

void room_lights(const WorldDraw& f, std::span<const effects::Light> moment, const double eye[3],
                 bool flashing, std::vector<ge::viewmodel::PointLight>& out) {
  const auto dist2 = [&](const double p[3]) {
    const double d[3] = {p[0] - eye[0], p[1] - eye[1], p[2] - eye[2]};
    return d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
  };
  const auto add = [&](const double p[3], const double rgb[3], double at_half, double half,
                       double range) {
    ge::viewmodel::PointLight l;
    for (int k = 0; k < 3; ++k) {
      l.position[k] = p[k];
      l.colour[k] = static_cast<float>(rgb[k]);
    }
    l.intensity = static_cast<float>(at_half * half * half * kHeldRoomShare);
    l.range_m = static_cast<float>(range);
    l.radius_m = 0.2f;
    out.push_back(l);
  };
  for (const effects::Light& m : moment) {
    if (m.radius <= 0 || dist2(m.pos) >= m.radius * m.radius) continue;
    if (flashing && dist2(m.pos) < kOwnFlashM * kOwnFlashM) continue;
    // Its light at its middle in the lightmaps' units, straight to nothing at its radius: half of
    // it half way out, in whites (a lightmap's 1 is half a white).
    const double rgb[3] = {m.colour[0] * m.boost, m.colour[1] * m.boost, m.colour[2] * m.boost};
    add(m.pos, rgb, 0.5 * 2 * 0.5, m.radius / 2, m.radius);
  }
  if (!f.has_map) return;
  std::vector<std::pair<double, size_t>> near;
  for (size_t i = 0; i < f.scene.lights.size(); ++i) {
    const ba::PointLight& l = f.scene.lights[i];
    if (l.physical || dist2(l.pos) >= l.reach * l.reach) continue;
    near.push_back({dist2(l.pos), i});
  }
  std::sort(near.begin(), near.end());
  for (size_t n = 0; n < near.size() && n < size_t(kHeldMapLights); ++n) {
    const ba::PointLight& l = f.scene.lights[near[n].second];
    // The classic's light at half its reach: value / 2 of 128, in whites.
    add(l.pos, l.colour, l.value / 256.0 * l.gain, l.value * ge::brush::kUnitM / 2, l.reach * 1.5);
  }
}

// The weapon's draw this frame: its model and placement, lit by the baked light on the floor under
// the eye (the lightmap's 0.5 the light as baked, from above), by its own flash and by the room's
// lights (r_viewmodel_light); with r_viewmodel_light off, the classic's flat light: the floor's all
// round alone. Either way rolled off past the floor's light (kHeldMostShare), so no lamp washes it
// out to white.
gr::HeldDraw held_draw(WorldDraw& f, const shooters_edge::view::HandFrame& h,
                       const gr::FrameView& view, bool engine_fire, float shown,
                       std::span<const effects::Light> moment) {
  namespace vm = ge::viewmodel;
  gr::HeldDraw g;
  g.model = static_cast<uint32_t>(h.weapon);
  // A spawn assembles it muzzle first, along the held frame's forward.
  if (shown < 1 && g.model < f.weapons.size()) {
    float lo[3], hi[3];
    vm::held_bounds(f.weapons[g.model], lo, hi);
    g.warp.shown = shown;
    g.warp.axis[0] = g.warp.axis[1] = 0;
    g.warp.axis[2] = 1;
    g.warp.low = lo[2];
    g.warp.high = hi[2];
  }
  g.frame_a = h.frame_a;
  g.frame_b = h.frame_b;
  g.blend = static_cast<float>(h.frame_t);
  g.now = h.placement;
  g.last = f.held_fresh ? h.placement : f.last_place;
  f.last_place = h.placement;
  f.held_fresh = false;
  g.fov_y = h.placement.fov_y;
  g.lamps = false;
  g.hide_flame = !h.flashing || engine_fire;  // the engine's muzzle fire burns in its place
  g.hide_hands = !h.hands;
  g.opacity = h.opacity;
  vm::Probe probe;
  float rgb[3];
  const float at[3] = {static_cast<float>(view.eye[0] / ge::brush::kUnitM),
                       static_cast<float>(view.eye[2] / ge::brush::kUnitM),
                       static_cast<float>(view.eye[1] / ge::brush::kUnitM)};
  const bool lit_by_room = f.picture == nullptr || f.picture->ce.weapons;
  float level = 1;  // the floor's light, its brightest channel (1: the light as baked, no map)
  if (f.has_map && ge::brush::light_below(f.probe, f.scene.map, at, rgb)) {
    level = 0;
    for (int k = 0; k < 3; ++k) {
      const float lit = std::min(2 * rgb[k], kHeldMost);
      level = std::max(level, lit);
      probe.ambient[k] = lit_by_room ? kHeldAmbient * lit : lit;
      probe.direct[k] = lit_by_room ? kHeldDirect * lit : 0;
    }
  }
  ge::camera::Pose pose;
  pose.eye = {view.eye[0], view.eye[1], view.eye[2]};
  pose.yaw = view.heading;
  pose.pitch = view.pitch;
  pose.fov_y = view.fov_y;
  pose.near_m = view.near_m;
  // A gun drawn on the left is lit where it is seen (its flash is already beside it).
  const double right = h.placement.mirror ? -h.placement.m[3] : h.placement.m[3];
  const float grip[3] = {static_cast<float>(right), static_cast<float>(h.placement.m[7]),
                         static_cast<float>(h.placement.m[11])};
  f.held_lights.clear();
  if (lit_by_room) {
    if (h.flashing) f.held_lights.push_back(h.flash);
    room_lights(f, moment, view.eye, h.flashing, f.held_lights);
  }
  g.light = vm::light_held(probe, f.held_lights, pose, grip);
  g.light.knee = std::max(level, kHeldLeast);
  g.light.most = kHeldMostShare * g.light.knee;
  if (h.placement.mirror) vm::mirror_lighting(g.light);
  return g;
}

// THE MAP'S OWN SKY BOX: the one `sky` typed for this map (shooters_edge/classic/sky_typed.hpp,
// turned as typed), else `r_skyname`, else the worldspawn's `sky` (or `_sky`, or `skyname`), names
// six pictures (files.hpp's `sky_box_files`), read and built into the scene's box
// (brush/app/sky_box.hpp), drawn where the pack's sky is drawn. A box with a picture missing or
// unreadable is not drawn: the sky texture's layers are, with a status line saying why. A Quake II
// map's sky is the one its server sends (`q2_sky`: the world's `sky`, else the server's own),
// turned by its `skyaxis` and `skyrotate`. A map in a sky group (`skygroup`,
// shooters_edge/classic/content/map_groups.hpp) draws the box named after its group in place of any
// other.
void read_sky_box(const SearchPath& files, std::span<const uint8_t> palette, ba::Scene& scene,
                  const look::Picture& picture, std::string_view map) {
  const bool typed = picture.sky_typed.for_map(map);
  std::string name = typed ? picture.sky_typed.name : picture.sky_name;
  if (scene.map.family == ge::brush::Family::v38) {
    std::string sky, sky_axis, sky_rotate;
    for (const ClientModule* m : client_modules())
      if (m->map_sky != nullptr && m->map_sky(scene.map, sky, sky_axis, sky_rotate)) break;
    if (name.empty()) name = sky;
    std::istringstream axis(sky_axis);
    for (double& a : scene.sky_axis)
      if (!(axis >> a)) a = 0;
    scene.sky_rotate = std::strtod(sky_rotate.c_str(), nullptr);
  }
  if (name.empty() && !scene.map.entities.empty()) {
    const ge::brush::Entity& world = scene.map.entities[0];
    name = world.get("sky");
    if (name.empty()) name = world.get("_sky");
    if (name.empty()) name = world.get("skyname");
  }
  if (typed) {
    std::copy(picture.sky_typed.axis.begin(), picture.sky_typed.axis.end(), scene.sky_axis);
    scene.sky_rotate = picture.sky_typed.rotate;
  }
  if (files.groups && !typed)
    if (std::string group = ge::classic::content::group_of(files.groups->skies, map);
        !group.empty())
      name = std::move(group);
  if (name.empty()) return;
  GE_ZONE("world.sky_box");
  SkyBoxFiles found;
  std::string missing;
  if (!sky_box_files(files, name, &found, &missing)) {
    ge::core::output::status("shooters_edge: the sky box " + name + " has no " + missing +
                             " picture under env/ or gfx/env/; the map's sky is drawn");
    return;
  }
  std::array<ge::assets::Image, 6> pictures;
  for (size_t i = 0; i < 6; ++i) {
    const std::string& at = found.paths[i];
    const std::span<const uint8_t> bytes = found.bytes[i];
    std::string why;
    std::optional<ge::assets::Image> img = decode_picture(bytes, at, palette, &why);
    if (!img || img->width <= 0 || img->height <= 0) {
      std::string line = "shooters_edge: " + at + " did not read";
      if (!why.empty()) line.append(" (").append(why).append(")");
      ge::core::output::status(line + "; the map's sky is drawn");
      return;
    }
    pictures[i] = std::move(*img);
  }
  std::string why;
  if (!ba::build_sky_box(pictures, &scene, &why)) {
    ge::core::output::status("shooters_edge: " + why + "; the map's sky is drawn");
    return;
  }
  ge::core::output::status("shooters_edge: the sky box " + name + " from " + found.paths[0] +
                           " and its five fellows");
}

}  // namespace

struct WorldRead {
  look::Picture picture;  // as it was when the read began: the world is made in it
  bool has_map = false;
  ba::Scene scene;
  ba::SkyPick sky;
  ba::SkyPick night;  // the map's own classic night, for an sv_hour after dusk
  bool dark = false;
  double top_y = 0;
  std::vector<uint8_t> grade_palette;
  std::vector<float> classic_grade;  // the classic look's grade to the palette (look.hpp)
  ge::brush::LightProbe probe;
  ge::render::TracePack trace;  // the map's faces for r_raytrace's rays (world_rays.hpp)
  MaterialsReadPtr materials;   // a 46 map's (world_materials.hpp)
  ModelsRead models;
  // The far land (r_farland: render/far_land.hpp), its mesh built on the read's thread.
  const gr::FarLandKind* far_kind = nullptr;
  gr::FarSite far_site;
  gr::FarMesh far_mesh;
};

void WorldReadDeleter::operator()(WorldRead* r) const { delete r; }

WorldReadPtr read_world(const SearchPath& files, const LoadedMap& map, const look::Picture& picture,
                        const ModelLoad& models, std::string& error, const GameAdapter& game) {
  GE_ZONE("world.read");
  WorldReadPtr r(new WorldRead);
  r->picture = picture;
  r->classic_grade = look::palette_grade({});
  if (!map.from_file) return r;
  std::vector<uint8_t> store;
  const ge::classic::content::Profile& content = profiles::content_of(*game.game);
  std::span<const uint8_t> palette = game_palette(files, store, content);
  std::vector<uint8_t> grey;
  if (palette.size() < 768) {  // no palette in the packs: a grey ramp, so the map still shows
    grey.resize(768);
    for (size_t i = 0; i < 768; i++) grey[i] = static_cast<uint8_t>(i / 3);
    palette = grey;
    ge::core::output::status("shooters_edge: no palette in " + std::string(content.palette) +
                             " in the game's files; drawing grey");
  }
  const std::vector<uint8_t> palette_copy(palette.begin(), palette.end());
  // Another game's map (classic remix): its textures and sky in its own game's palette, the
  // played game's models in the played game's.
  std::vector<uint8_t> map_palette = palette_copy;
  if (const ge::classic::content::Profile* from = ge::classic::content::find_profile(map.from_game);
      from != nullptr && !map.from_game.empty()) {
    std::vector<uint8_t> other_store;
    const std::span<const uint8_t> other = game_palette(files, other_store, *from);
    if (other.size() >= 768) map_palette.assign(other.begin(), other.end());
  }
  if (grey.empty() && game.game->palette_look) r->grade_palette = palette_copy;
  r->classic_grade = look::palette_grade(r->grade_palette);  // a search of the palette: on here
  // The enhanced cache, when this pack's were enhanced (the in-game menu's ENHANCE): keyed by the
  // packs' bytes, looked up once for the textures, the rebake and the skins.
  const bool any = picture.ce.textures || picture.ce.rebake || picture.ce.models;
  const std::filesystem::path cache = any ? content_cache(files) : std::filesystem::path{};
  // r_textures_upscale: the enhanced textures.
  ba::TextureSource source;
  if (picture.ce.textures && !cache.empty()) {
    source.replace = from_cache;
    source.surface = surface_from_cache;
    source.user = const_cast<std::filesystem::path*>(&cache);
    ge::core::output::status("shooters_edge: the enhanced textures from " + cache.string());
  }
  // The map's textures as the game's adapter reads them.
  std::vector<uint8_t> picture_store;
  // Another game's map (classic remix) reads its textures as its own game stores them.
  const GameAdapter& map_game = map.from_game.empty() ? game : adapter_of(map.from_game);
  // A 46 map's come by its materials, made for the look the world is read in.
  r->materials =
      read_materials(files, map.name, map.file, look::look_of(picture) == look::Look::classic,
                     picture.q3fx.flame_pace);
  const std::vector<ge::brush::MapPicture> pictures =
      r->materials ? std::vector<ge::brush::MapPicture>{}
                   : map_game.map_textures(map_game, files, map.name, map.file, picture_store);
  source.pictures = r->materials ? &materials_pictures(*r->materials) : &pictures;
  // The 3D-card renderers' own mips beside the map's, for `vid_ref gl`.
  {
    const ge::classic::content::Profile* from =
        map.from_game.empty() ? nullptr : ge::classic::content::find_profile(map.from_game);
    source.box_gamma = (from != nullptr ? *from : content).gl_gamma;
    source.warp_grid = (from != nullptr ? *from : content).gl_warp_grid;
    source.warp_centre = (from != nullptr ? *from : content).gl_warp_centre;
    source.warp_reach = (from != nullptr ? *from : content).gl_warp_reach;
  }
  source.lamps =
      picture.ce.glow;  // r_glow: a lamp's bright texels glow (Quake II's surface lights)
  // The map's coloured light, a .lit file beside it or in lits/, over the light it carries.
  std::vector<uint8_t> lit_store;
  std::string lit_path, lit_refused;
  const std::span<const uint8_t> lit = picture.load_lit
                                           ? map_lit(files, map.name, lit_store, &lit_path, content)
                                           : std::span<const uint8_t>{};
  ba::Pack pack;  // the map file alone, as the scene reader takes it
  pack.bytes = map.file;
  pack.files.push_back({"maps/" + map.name + ".bsp", 0, static_cast<uint32_t>(map.file.size())});
  if (!ba::load_scene(pack, pack.files[0].name, map_palette, &r->scene, &error, source, lit,
                      &lit_refused)) {
    error = "the map " + map.name + " cannot be drawn: " + error;
    return nullptr;
  }
  if (!lit.empty()) {
    ge::core::output::status(
        lit_refused.empty()
            ? "shooters_edge: the coloured light of " + map.name + " from " + lit_path
            : "shooters_edge: " + lit_path + " was made for another build of " + map.name +
                  "; drawn with the map's own light");
  }
  // The software look's colourmap: the map's own game's (a remixed map keeps its game's shades).
  {
    const ge::classic::content::Profile* map_content =
        ge::classic::content::find_profile(map.from_game);
    if (map_content == nullptr || map.from_game.empty()) map_content = &content;
    ba::set_colormap(r->scene, ge::classic::content::game_colormap(files, *map_content),
                     map_palette);
  }
  read_sky_box(files, map_palette, r->scene, picture, map.name);
  // r_rebake: the map's light rebaked into the cache (its lightmaps stage); the modern look
  // adds its bounce under the live lights (look.cpp).
  if (picture.ce.rebake && !cache.empty()) {
    ge::brush::Rebaked baked;
    if (ge::classic::cached_rebake(cache, map.name, r->scene.map.vertices.size(), &baked)) {
      ba::attach_rebake(r->scene, std::move(baked));
      ge::core::output::status("shooters_edge: the rebaked light of " + map.name + " from " +
                               cache.string());
    }
  }
  r->has_map = true;
  // A Quake II map's sky is its box: our sky's style is picked by what the box shows.
  if (r->scene.map.family == ge::brush::Family::v38 && r->scene.sky_box_face > 0)
    r->scene.sky_colours = ba::sky_box_colours(r->scene);
  r->sky = ba::pick_sky(r->scene.sky_colours, map.name);
  r->night = r->sky;
  ba::night_over(r->night, map.name);
  r->dark = ba::dark_sky(r->sky);
  r->top_y = r->scene.maxs[1];
  // The loaded game's own things in the classic picture: its module's, found by its adapter.
  MakeThings make_things = nullptr;
  for (const ClientModule* m : client_modules()) {
    // By the game it plays, not by address: the window reads with its own copy of the adapter.
    if (m->adapter != nullptr && m->adapter().game == game.game) {
      make_things = fx_of(m->id).make_things;
    }
  }
  if (r->materials &&
      !read_materials_scene(*r->materials, files, r->scene.map, r->sky, error, make_things,
                            models.figures, models.listed.empty() ? models.names : models.listed)) {
    error = "the map " + map.name + " cannot be drawn by its materials: " + error;
    return nullptr;
  }
  bool known = true;
  r->far_kind = ba::far_land_for(r->sky, map.name, picture.far_land, &known);
  if (!known) {
    ge::core::output::status("shooters_edge: r_farland " + picture.far_land +
                             " names no far land; next: set it to auto, off or a kind its help "
                             "lists");
  }
  if (r->far_kind != nullptr) {
    GE_ZONE("world.far_land");
    r->far_site = ba::far_site_of(r->scene, map.name);
    r->far_mesh = gr::build_far_land(*r->far_kind, r->far_site);
  }
  r->probe = ge::brush::make_light_probe(r->scene.map);
  {
    GE_ZONE("world.rays");
    r->trace = ba::world_trace(r->scene.map);
  }
  // r_models_upscale: the models' enhanced skins, when this pack's were enhanced.
  ModelLoad load = models;
  if (picture.ce.models) load.cache = cache;
  r->models = read_models(files, palette_copy, r->scene.map, load, game);
  return r;
}

namespace {

// The build's steps, each a few to twenty ms (the shaders parsed, the textures uploaded): the
// frame's passes; the effects, the weapon and the 2D layer; the map; its models; then the extras'
// parts.
constexpr int kBuildSteps = 4 + kExtrasParts;

void build_step(ge::gpu::Device& d, WorldDraw& f) {
  const look::Picture& made = f.made;
  WorldRead& read = *f.pending;
  const int step = f.built++;
  if (step == 0) {
    f.uniforms = gr::make_buffer(d, "shooters_edge.uniforms", sizeof(gr::FrameUniforms),
                                 wgpu::BufferUsage::Uniform);
    f.layout = gr::frame_layout(d);
    gr::create_sky(d, f.pipelines, f.skypass, f.uniforms, f.layout);
    gr::create_clouds(d, f.pipelines, f.clouds, f.layout);
    gr::create_mirror(d, f.pipelines, f.mirror);
    gr::create_ao_pipelines(d, f.pipelines, f.ao);  // r_ao's, run only while it is on
    gr::create_ao_apply(d, f.pipelines, f.ao);
    gr::BloomSettings bs;
    bs.strength = made.ce.bloom ? look::post_settings(look::Look::modern, made).bloom : 0;
    gr::create_bloom_pipelines(d, f.pipelines, f.bloom, bs);
    // The sharpen after the upscale compiled in, so r_scale turns it on live (its strength is set
    // every frame below: 0, off, at r_scale 1).
    for (int p = 0; p < 2; ++p) {
      gr::PostSettings ps =
          look::post_settings(p == 0 ? look::Look::classic : look::Look::modern, made);
      ps.look.sharpen = 1;
      gr::create_post(d, f.pipelines, f.post[p], f.layout, f.format, ps);
    }
    f.sharpen = 1;  // the start strength above
    // TAA-U's resolve, made whether r_scale is under 1 or not, so the setting turns it on live.
    gr::create_taa(d, f.pipelines, f.taa, f.layout, gr::TaaSettings{});
    f.gamma = f.picture->gamma;
    f.classic_grade = std::move(read.classic_grade);
    f.grade_software = f.picture->software();
    gr::set_grade(
        d, f.post[0],
        look::gamma_grade(f.grade_software ? f.classic_grade : gr::identity_grade(), f.gamma));
    gr::set_grade(d, f.post[1], look::gamma_grade(gr::identity_grade(), f.gamma));
  } else if (step == 1) {
    // Softened over a few centimetres only: a hit's dust and a scorch's smoke live a hand's width
    // off the wall, where a wider softening would fade them to nothing.
    gr::ParticleSettings ps;
    ps.soft_m = kParticleSoftM;
    ps.collide = true;  // sparks, chips and debris meet the map's brushes and its models
    gr::create_particles(d, f.pipelines, f.particles, f.layout, ps);
    gr::create_explosions(d, f.pipelines, f.explosions, f.layout);
    // The marks' burns too (world_fx.hpp's marks, render/marks.hpp).
    gr::create_beams(d, f.pipelines, f.beams, f.layout, gr::mark_beam_settings(kMarks));
    gr::create_haze(d, f.pipelines, f.haze, f.layout);
    f.beam_shapes.resize(gr::kMaxBeamDraws);
    f.beam_looks.resize(gr::kMaxBeamDraws);
    f.beam_draws.reserve(gr::kMaxBeamDraws);
    if (!f.weapons.empty()) {
      if (gr::create_viewmodel(d, f.pipelines, f.held, f.layout, f.weapons))
        f.has_held = true;
      else
        f.build_error = "the weapons did not upload: their skins do not fit the atlas";
    }
    if (f.has_map) f.probe = std::move(read.probe);
    gr::create_ui_pass(d, f.pipelines, f.ui, f.format);
    gr::create_xray(d, f.pipelines, f.xray, f.format);
  } else if (!f.has_map) {
    f.built = kBuildSteps;  // no map: nothing more to make
  } else if (step == 2) {
    GE_ZONE("load.bsp");
    // The world's pipelines of the look the world is made in and no other look's (bsp_draw.hpp's
    // looks); a look set later is added before its first frame (`world_look_step`). A 46 map read
    // for the classic look is its materials' picture: no pipeline of the world's is made.
    const look::Look in = look::look_of(made);
    const bool pictured = read.materials && in == look::Look::classic;
    ba::set_bsp_trace(d, f.bsp, read.trace);  // r_raytrace's world, before the pipelines
    ba::create_bsp(d, f.pipelines, f.bsp, f.scene, f.layout,
                   pictured ? 0 : ba::looks_for(look::world_options(in, {}, made), f.scene));
    // r_raytrace's contact shade: r_ao's search walks the same world's rays.
    gr::create_ao_traced(d, f.pipelines, f.ao, f.bsp.trace.layout, f.bsp.trace.group);
    ba::create_bsp_probe(d, f.pipelines, f.room, f.layout,
                         f.skypass);  // drawn under r_reflections_probe
    gr::create_far_land(d, f.pipelines, f.far, f.layout);
    if (read.far_kind != nullptr)
      gr::set_far_land(d, f.far, *read.far_kind, read.far_site, read.far_mesh);
    if (read.materials) {
      f.materials = create_materials(d, f.pipelines, std::move(read.materials), f.bsp, f.layout,
                                     f.skypass, f.format);
      materials_picture(*f.materials, f.picture);
    }
  } else if (step == 3) {
    GE_ZONE("load.models");
    create_models(d, f.pipelines, f.models, f.layout, std::move(read.models));
  } else {
    // The live switches and air (read every frame), not the snapshot the world was made in.
    if (!f.extras) f.extras = new_extras(f.scene, f.on, f.picture->air, f.stops);
    create_extras_part(d, f.pipelines, f.layout, f.skypass, *f.extras, step - 4);
  }
  if (f.built >= kBuildSteps) f.pending.reset();
}

}  // namespace

WorldDrawPtr begin_world(ge::gpu::Device& d, WorldReadPtr read, uint32_t width, uint32_t height,
                         wgpu::TextureFormat format, const look::Picture& picture,
                         std::span<const ge::viewmodel::HeldModel> weapons, std::string& error) {
  // A map's frame is made while the map loads, the first and every later one: its pipelines are
  // the load's, not a hitch mid-run.
  d.loading = true;
  WorldDrawPtr f(new WorldDraw);
  f->picture = &picture;
  f->made = read->picture;
  f->w = std::max(1u, width);
  f->h = std::max(1u, height);
  f->has_map = read->has_map;
  f->scene = std::move(read->scene);
  f->fog = ge::brush::map_fog(f->scene.map);
  look::map_liquid_alphas(f->scene.map, f->liquid_alpha);
  f->sky = read->sky;
  f->night = read->night;
  f->dark = read->dark;
  f->top_y = read->top_y;
  f->format = format;
  f->weapons = weapons;
  f->pending = std::move(read);
  build_step(d, *f);
  if (!f->build_error.empty()) {
    error = f->build_error;
    return nullptr;
  }
  return f;
}

bool world_compiled(ge::gpu::Device& d, WorldDraw& f) {
  if (!f.build_error.empty()) return true;  // finish_world says it
  if (f.built < kBuildSteps) {
    GE_ZONE("load.build_step");  // one step of the world's GPU half a frame
    build_step(d, f);
    return false;
  }
  GE_ZONE("load.pipelines");  // asking whether the pipelines compiled
  return f.pipelines.ready(d);
}

bool finish_world(ge::gpu::Device& d, WorldDraw& f, uint32_t width, uint32_t height,
                  std::string& error) {
  while (f.built < kBuildSteps && f.build_error.empty()) build_step(d, f);
  if (!f.build_error.empty()) {
    error = f.build_error;
    return false;
  }
  if (!f.pipelines.finish(d)) {
    error = "the world's pipelines did not build (the log's gpu: lines say why)";
    return false;
  }
  ge::gpu::end_load(d);
  f.rec.init(d, "shooters_edge.timer", gr::kMaxPasses);  // every pass timed
  f.out_w = std::max(1u, width);
  f.out_h = std::max(1u, height);
  make_targets(d, f);
  return true;
}

WorldDrawPtr create_world_draw(ge::gpu::Device& d, const SearchPath& files, const LoadedMap& map,
                               uint32_t width, uint32_t height, wgpu::TextureFormat format,
                               const look::Picture& picture,
                               std::span<const ge::viewmodel::HeldModel> weapons,
                               std::string& error, const ModelLoad& models,
                               const GameAdapter& game) {
  WorldReadPtr read = read_world(files, map, picture, models, error, game);
  if (!read) return nullptr;
  WorldDrawPtr f = begin_world(d, std::move(read), width, height, format, picture, weapons, error);
  if (!f || !finish_world(d, *f, width, height, error)) return nullptr;
  return f;
}

const WorldModels& world_models(const WorldDraw& w) { return w.models; }

std::span<const ba::Mover> world_movers(const WorldDraw& w) { return w.movers; }

std::span<const BehindMover> behind_movers(const WorldDraw* w,
                                           const std::vector<ge::shooter::BrushModel>* models,
                                           std::vector<BehindMover>& scratch) {
  scratch.clear();
  if (w == nullptr || models == nullptr) return {};
  for (const ba::Mover& m : w->movers) {
    if (m.hidden || m.model >= models->size()) continue;
    BehindMover b{.model = &(*models)[m.model]};
    const double unit = ge::brush::kUnitM;  // engine x, z, y to map x, y, z
    b.offset[0] = m.offset[0] / unit;
    b.offset[1] = m.offset[2] / unit;
    b.offset[2] = m.offset[1] / unit;
    scratch.push_back(b);
  }
  return scratch;
}

std::span<const ba::PointLight> world_lights(const WorldDraw& w) { return w.scene.lights; }

std::vector<gr::Particle> world_particles(ge::gpu::Device& d, const WorldDraw& w) {
  return gr::read_particles(d, w.particles);
}

void resize_world(ge::gpu::Device& d, WorldDraw& f, uint32_t width, uint32_t height) {
  f.out_w = std::max(1u, width);
  f.out_h = std::max(1u, height);
  make_targets(d, f);
}

void own_sky(WorldDraw& f, bool own) { f.own_sky = own; }

void wave_clock(WorldDraw& f, double seconds) { f.wave_clock = seconds; }

void from_above(WorldDraw& f, bool on) { f.from_above = on; }

double time_refresh(ge::gpu::Device& d, WorldDraw& f, gr::FrameView view, const FxFrame& fx,
                    int frames, bool one_frame, int width, int height,
                    const std::function<wgpu::TextureView()>& acquire,
                    const std::function<void()>& present) {
  ge::ui::DrawList none;
  none.begin(width, height);
  const double heading = view.heading;
  const auto from = std::chrono::steady_clock::now();
  wgpu::TextureView target;
  for (int i = 0; i < frames; ++i) {
    if (!one_frame || !target) target = acquire();
    if (!target) return 0;
    view.heading = heading + 2 * std::numbers::pi * i / frames;
    draw_world(d, f, view, fx, nullptr, 0, none, target);
    if (!one_frame) present();
  }
  if (one_frame) present();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
}

bool world_stale(const WorldDraw& f) {
  const look::Picture& a = f.made;
  const look::Picture& b = *f.picture;
  return a.ce.textures != b.ce.textures || a.ce.models != b.ce.models ||
         a.ce.rebake != b.ce.rebake || a.ce.bloom != b.ce.bloom || a.bloom != b.bloom ||
         a.far_land != b.far_land ||
         // A 46 map's flames are paced when its materials are read (r_fire_speed).
         (f.materials && a.q3fx.flame_pace != b.q3fx.flame_pace) ||
         // A 46 map is read for one look: the other look asks for it again.
         (f.materials &&
          materials_classic(*f.materials) != (look::look_of(b) == look::Look::classic));
}

bool look_stale(const WorldDraw* w, bool loading, bool loading_too) {
  if (w == nullptr || loading || loading_too || !w->materials) return false;
  return materials_classic(*w->materials) != (look::look_of(*w->picture) == look::Look::classic);
}

namespace {

// The map's own sky (its pick) at the picture's sv_hour (the map's own at -1), dressed on `view`;
// the title dresses its own.
ba::SkyPick dress_world_sky(const WorldDraw& f, gr::FrameView& view) {
  // At the map's own hour (-1) a dark sky texture is the map's night, a bright one its day.
  ba::SkyPick sky = f.dark ? f.night : f.sky;
  if (f.picture->air.hour >= 0) ba::at_hour(sky, f.night, f.picture->air.hour);
  if (!f.own_sky) ba::dress_sky(view, sky, f.top_y, view.time_s);
  return sky;
}

// THE MAP'S FLAT FOG (brush/app/bsp_fog.hpp's `map_flat_fog`): the `fog` command's words when it
// was typed (or sent) since the world was made, else the map's own; its sky share the map's
// `skyfog`, else r_skyfog. A new map is its own fog again.
gr::FlatFog world_fog(const WorldDraw& f) {
  if (!f.picture->q2fx.fog) return {};  // Quake II's gl_fog 0: none at all
  ge::brush::MapFog fog = f.fog;
  if (f.picture->fog_serial != f.made.fog_serial) ge::brush::parse_fog(f.picture->fog, &fog);
  return ba::map_flat_fog(fog, f.picture->sky_fog);
}

}  // namespace

void world_sun(const WorldDraw& f, gr::FrameView view, double out[3]) {
  dress_world_sky(f, view);
  gr::sun_direction(view, out);
}

bool world_wants_figures(const WorldDraw& f) {
  return f.materials && materials_stood_in(*f.materials);
}

namespace {

// A LOOK SET INSIDE THE MAP (r_quality across 0, vid_ref): the pipelines of the look this frame
// is drawn in, when the load did not make them, as a load step: the frame waits for them once,
// and none is made mid-run.
void world_look_step(ge::gpu::Device& d, WorldDraw& f, uint32_t looks) {
  if (ba::world_looks_made(f.bsp, looks)) return;
  GE_ZONE("load.look");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  ba::add_world_looks(d, f.pipelines, f.bsp, looks);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set; the world is then not drawn
  if (!in_load) ge::gpu::end_load(d);
}

// The players seen through walls this frame (demo_xray, only while the window watches: `fx.xray`):
// the figures among `drawn` and the game's own things' figures, tested against `depth` and drawn
// into `rect` of the output after post.
void prepare_players_xray(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                          const FxFrame& fx, std::span<const Placed> drawn,
                          const gr::XrayDepth& depth, gr::XrayRect rect) {
  GE_ZONE("world.xray");
  f.xray_soup.clear();
  f.xray_bodies.clear();
  gr::XrayLook look;
  if (fx.xray != nullptr) {
    const XrayRead r = xray_read(*fx.xray);
    look.mode = r.mode;
    for (int k = 0; k < 4; ++k) look.colour[k] = r.colour[k];
    look.range_m = r.range_m;
  }
  if (look.mode != 0) {
    player_bodies(f.models, drawn, view.time_s, f.xray_soup, f.xray_bodies);
    if (f.materials) materials_bodies(*f.materials, view.eye, f.xray_soup, f.xray_bodies);
  }
  gr::prepare_xray(d, f.xray, f.xray_soup, f.xray_bodies, view, look, depth, f.out_w, f.out_h,
                   rect);
}

// A 46 MAP'S CLASSIC PICTURE as the frame: its materials' own draw at the surface's size, shown
// as the display showed it, the overlay over it. The player's `gamma` (under 1 brightens) is the
// display's turned over.
void draw_classic_picture(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                          const FxFrame& fx, const ge::ui::DrawList& overlay,
                          const wgpu::TextureView& target) {
  GE_ZONE("world.classic_picture");
  f.rec.begin_frame(d);
  const double gamma = f.picture->gamma > 0 ? 1.0 / f.picture->gamma : 1.0;
  // A frame of the game's own stands the map's doors and lifts where it has them; before the
  // first one (the map just loaded, a picture of the map alone) they rest where the map has them.
  ba::MaterialView eye = materials_view(view, f.out_w, f.out_h);
  const bool placed = fx.q3 != nullptr;
  if (placed) {
    place_brush_models(f.models, fx.models, materials_rest(*f.materials), f.placed_brushes);
    eye.models = f.placed_brushes;
  }
  eye.swaps = materials_swaps(*f.materials, fx.material_swaps);
  prepare_materials_classic(d, *f.materials, f.scene.map, eye, gamma, &fx, placed);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  encode_materials_classic(d, *f.materials, f.pipelines, f.rec, e, target);
  if (gr::XrayDepth depth; fx.xray != nullptr && materials_classic_depth(*f.materials, depth)) {
    gr::FrameView seen = view;
    seen.shift_y = 0;  // the picture's own lens is not shifted over the bars
    prepare_players_xray(d, f, seen, fx, {}, depth, {});
    gr::encode_xray(f.xray, f.pipelines, f.rec, e, target);
  }
  if (overlay.size() > 0) {
    f.ui.hdr_white = static_cast<float>(g_hdr_white);
    gr::prepare_ui(d, f.ui, overlay, f.out_w, f.out_h);
    gr::encode_ui(f.ui, f.pipelines, f.rec, e, target);
  }
  f.rec.end_frame(e);
  const wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
}

}  // namespace

void draw_world(ge::gpu::Device& d, WorldDraw& f, gr::FrameView view, const FxFrame& fx,
                const shooters_edge::view::HandFrame* held, double dt,
                const ge::ui::DrawList& overlay, const wgpu::TextureView& target) {
  GE_ZONE("world");
  // A 46 map is read for one look. One read for the modern look has no classic picture to show
  // (its materials' stages were never made): it stays in the modern look until the window has
  // made it again (`look_stale`), as one read for the classic picture stays in that below.
  const look::Look lk = f.materials && !materials_classic(*f.materials) ? look::Look::modern
                                                                        : look::look_of(*f.picture);
  const int p = lk == look::Look::classic ? 0 : 1;
  f.stops = look::custom_stops(*f.picture);
  f.on = f.picture->ce;
  // The classic look's pull to the palette is the software renderer's (vid_ref soft); the 3D-card
  // renderer's picture keeps every colour its filter and light make.
  if (f.picture->gamma != f.gamma || f.picture->software() != f.grade_software) {
    f.gamma = f.picture->gamma;
    f.grade_software = f.picture->software();
    gr::set_grade(
        d, f.post[0],
        look::gamma_grade(f.grade_software ? f.classic_grade : gr::identity_grade(), f.gamma));
    gr::set_grade(d, f.post[1], look::gamma_grade(gr::identity_grade(), f.gamma));
  }
  // The room round the ear on the synth (s_acoustics), from the eye drawn.
  if (g_ear != nullptr)
    hear_room(f.ear, *g_ear, f.has_map ? &f.scene.map : nullptr, f.picture->ce.acoustics, view.eye,
              view.heading, view.time_s);
  if (g_ear != nullptr && g_under != nullptr)  // muffled under water (s_underwater)
    hear_under(f.ear, *g_ear, *g_under, fx.screen.medium != effects::Medium::air);
  // A 46 map in the classic look: the whole frame is its materials' picture.
  if (f.materials && materials_classic(*f.materials)) {
    if (f.warm_cubes < 0) draw_classic_picture(d, f, view, fx, overlay, target);
    return;
  }
  // The map's own sky (its pick), keeping the eye and the look the caller set.
  const ba::SkyPick sky = dress_world_sky(f, view);
  view.altitude_m = 100;
  view.flat_fog = world_fog(f);
  if (!f.own_sky) {  // a map's cloud seen through its sky faces: every pixel, every frame
    view.clouds.quarter = false;
    view.clouds.spread = false;
  }
  ba::Options o = look::world_options(lk, {}, *f.picture, f.stops);
  // A sky with no air (a space map's): the map's own sky pictures through its sky faces in the
  // modern look too, its stars and planets where the map has them and as bright as it has them.
  // A 46 map's sky is its materials' in either look.
  if (f.has_map && !f.own_sky && ba::no_air(f.sky) && f.scene.map.family != ge::brush::Family::v46)
    o.pack_sky = true;
  // A 46 map's own sky is its materials', played over the frame where its surfaces left the depth
  // clear: its sky faces are left clear for it whatever r_skies says, never drawn as the sky's
  // bare picture with the layers played over that.
  if (f.materials && materials_own_sky(*f.materials) && !f.own_sky) o.pack_sky = false;
  // The software look's light, as the map's game's renderer worked it out (a 46 map has no
  // software look: its classic picture is its materials').
  if (f.has_map && f.scene.map.family != ge::brush::Family::v46) {
    const ge::classic::content::Profile* light = f.scene.map.family == ge::brush::Family::v38
                                                     ? ge::classic::content::find_profile("q2")
                                                     : &ge::classic::content::q1_profile();
    if (light != nullptr) {
      o.software_step = light->light_step;
      o.software_brightest = light->light_brightest;
      // The modern look's light at the level the game's own renderer showed it: a style's normal
      // level there against Quake's (Quake II's is half again as bright).
      o.painted_gain *= light->light_step / double{ba::Options{}.software_step};
      o.wave_clock = f.wave_clock;
      o.gl_gamma = light->gl_gamma;  // the 3D-card renderer's look (vid_ref gl)
      o.gl_light_gain = light->gl_light_gain;
      o.gl_light_cap = light->gl_light_cap;
      o.gl_intensity = light->gl_intensity;
      o.face_alpha = light->face_alpha;  // Quake II's see-through water, face by face
    }
    o.software_view[0] = f.w;  // the mip a face, by the picture's own pixels
    o.software_view[1] = f.h;
  }
  // The modern look lights a map by its lightmaps (look.cpp's world_options); with r_rebake on and
  // the cache's rebake of the map attached, that light is the rebake's in the file's place: its
  // bounce off the walls coloured by them, and its direction lighting the relief.
  if (o.mode == ba::Mode::v2 && f.has_map && o.lighting == ba::Lighting::lightmaps &&
      o.rebake_bounce && !f.scene.rebaked.rgb9e5.empty())
    o.lighting = ba::Lighting::rebaked;
  if (f.warm_cubes >= 0) {  // warmed up over frames: the first frame's cubes under a budget too
    o.first_all = false;
    o.fresh_cubes = f.warm_cubes;
  }
  // See-through liquids: the map's, else the player's, solid where the server keeps them so.
  look::liquid_alphas(*f.picture, f.liquid_alpha, fx.see_through, o.liquid_alpha);
  o.sky_light = sky.sky_light;
  o.sky_seen = sky.sky_seen;
  for (int k = 0; k < 3; ++k) o.sky_tint[k] = sky.tint[k];
  // The switches on the options, before the uniforms take the view.
  if (f.extras) {
    GE_ZONE("world.dress");
    if (f.picture) set_extras_flames(*f.extras, f.picture->draw_flame);
    dress_extras(*f.extras, view, o);
  }
  // The contact shade (r_ao): its passes made the first frame it is on, off with no map.
  const bool ao = o.ao > 0 && f.has_map;
  if (ao) gr::set_ao(d, f.ao, {.strength = o.ao, .radius_m = o.ao_radius_m});
  f.ao.traced = o.raytrace > 0 && f.ao.p_traced != 0;
  // From above (the live map's dive): faces seen from behind left out, every leaf's faces drawn.
  o.from_above = f.from_above;
  if (f.from_above) o.pvs = false;
  f.rec.begin_frame(d);
  // The last frame's camera for the reflections' march (none with them off: nothing reads it).
  // The night lifted through the sky faces (the veil): the moon's disc drawn so as to come out as
  // the eye sees it, not lifted with the dark sky round it (a red moon clipped to flat pink).
  if (o.mode == ba::Mode::v2 && !o.pack_sky)
    view.sky_lift = std::max(o.sky_light * o.sky_seen, 1e-6);
  // r_scale changed: the targets made again at the new size (the history starts over).
  if (look::render_step(*f.picture) != f.scale) make_targets(d, f);
  const bool upscale = f.scale < 1;
  // TAA-U: this frame's sub-pixel jitter, and a cut (a teleport, a respawn, a jump of the view)
  // starts its history over so nothing of the last place is smeared over the new.
  double jitter[2] = {0, 0};
  // r_scale_smooth 0: each drawn pixel a crisp square of the window's (no jitter, no history).
  // r_scale_smooth 2: each frame enlarged along its edges (FSR 1's upscale; no jitter, no history).
  const bool edge = upscale && f.picture->scale_smooth == 2;
  // r_scale_smooth 3: as 1, through the temporal FSR resolve.
  const bool fsr = upscale && f.picture->scale_smooth == 3;
  const bool smooth = upscale && (f.picture->scale_smooth == 1 || fsr);
  if (upscale && (f.taa.settings.blocks != (!smooth && !edge) || f.taa.settings.edge != edge ||
                  f.taa.settings.temporal_fsr != fsr)) {
    f.taa.settings.blocks = !smooth && !edge;
    f.taa.settings.edge = edge;
    f.taa.settings.temporal_fsr = fsr;
    gr::reset_taa(f.taa);
  }
  if (smooth) {
    gr::taa_jitter(f.taa_frame++, gr::taa_phases(f.scale), jitter);
    double moved = 0;
    for (int k = 0; k < 3; ++k)
      moved += (view.eye[k] - f.history.eye[k]) * (view.eye[k] - f.history.eye[k]);
    if (!f.history.valid || moved > kCutM * kCutM) {
      f.history.valid = false;
      gr::reset_taa(f.taa);
    }
  }
  gr::fill_uniforms(f.staged, view, f.w, f.h, o.reflections > 0 || upscale ? &f.history : nullptr,
                    smooth ? jitter : nullptr);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  gr::prepare_sky(f.skypass, view);
  // The moment's lights less the kinds the player puts out (r_rocketlight and its kin).
  const std::span<const effects::Light> lights =
      f.picture ? look::kept_lights(*f.picture, fx.lights, f.kept)
                : std::span<const effects::Light>(fx.lights);
  // r_drawentities 0: no figure, item or missile drawn, nor its shadow; the doors stay. The gibs
  // and still bodies the player hides go too, and the flames under r_drawflame 0
  // (model_filters.hpp). The visible weapons are swapped in here too (r_drawvweps).
  if (f.picture) f.models.vweps.draw = f.picture->draw_vweps;
  const std::span<const Placed> drawn =
      f.picture
          ? filtered_models(
                f.models,
                {f.picture->gib_filter, f.picture->dead_body_filter, !f.picture->draw_flame},
                look::drawn_models(*f.picture, std::span<const Placed>(fx.models)), f.kept_models)
          : std::span<const Placed>(fx.models);
  if (f.has_map) {
    GE_ZONE("world.bsp");
    // gl_flashblend: the moment's lights glow as discs (prepare_models) and light no wall, door or
    // lift; the figures still take them.
    // The game's own things of the frame (world_things.hpp) are made first: what they light
    // joins the moment's lights.
    std::span<const effects::Light> lit = lights;
    // The stages played over the frame, with the materials the rules swap now.
    ba::MaterialView over_eye = materials_view(view, f.w, f.h);
    if (f.materials) over_eye.swaps = materials_swaps(*f.materials, fx.material_swaps);
    if (f.materials) {
      const std::span<const effects::Light> more =
          begin_materials_over(*f.materials, f.scene.map, over_eye, &fx);
      if (!more.empty()) {
        f.lit.assign(lights.begin(), lights.end());
        f.lit.insert(f.lit.end(), more.begin(), more.end());
        lit = f.lit;
      }
    }
    ba::set_dynamic_lights(
        f.bsp, f.picture && f.picture->flash_blend ? std::span<const effects::Light>() : lit);
    for (size_t k = 0; k < fx.light_styles.size();
         k++)  // the server's flicker, pulses and switches
      if (f.bsp.light_styles[k] != fx.light_styles[k])
        ba::set_light_style(f.bsp, static_cast<int>(k), fx.light_styles[k]);
    ba::set_areas(f.bsp,
                  f.from_above ? std::span<const uint8_t>() : std::span<const uint8_t>(fx.areas));
    // The moving models' shadows (M54): every model near the eye and the player himself.
    const bool self = fx.has_self && (!f.picture || f.picture->draw_entities);
    shadow_casters(f.models, drawn, self ? &fx.self : nullptr, view, f.casters, f.caster_boxes);
    // A 46 map's game draws its own figures (world_things.hpp): theirs join.
    if (f.materials && (!f.picture || f.picture->draw_entities))
      materials_casters(*f.materials, view.eye, kCasterReachM, f.casters, f.caster_boxes);
    ba::set_shadow_casters(f.bsp, f.casters, f.caster_boxes);
    place_brushes(f.models, fx.models, view.time_s, f.movers);
    ba::set_movers(f.bsp, f.movers);
    // Quake II's world turns its textures twice a second.
    ba::set_texture_rate(f.bsp, f.scene.map.family == ge::brush::Family::v38 ? 2 : ba::kFrameRate);
    world_look_step(d, f, ba::looks_for(o, f.scene));
    ba::prepare_bsp(d, f.bsp, view, o);
    if (f.materials) {
      prepare_materials_over(d, *f.materials, f.scene.map, over_eye, f.staged, o.brightness);
    }
    // The far land shows through the sky faces where our sky does (the modern look's own sky), at
    // the skies' top stop.
    const bool far =
        o.mode == ba::Mode::v2 && !o.pack_sky && !f.own_sky && look::far_land_at(f.stops.skies);
    gr::prepare_far_land(d, f.far, view, f.picture->far_warm, far);
  }
  if (f.warm_cubes >= 0) {  // a warm-up (warm_world): the sky's tables and the new shadows alone
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    gr::encode_sky_tables(f.skypass, f.pipelines, f.rec, e);
    if (f.has_map) ba::encode_bsp_shadows(f.bsp, f.pipelines, f.rec, e);
    f.rec.end_frame(e);
    const wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    f.rec.after_submit(d);
    return;
  }
  {
    // Who is burning in lava or fuming in slime (r_burning, the modern look's): their plumes over
    // the liquid go to the extras before they are prepared.
    GE_ZONE("world.burning");
    const bool on = f.has_map && o.mode == ba::Mode::v2 && f.on.burning;
    step_burning(f.burning, f.scene.map, drawn, view.time_s, on,
                 f.extras ? extras_level_at : nullptr, f.extras.get());
    if (f.extras) stir_extras(*f.extras, f.burning.stirs, f.burning.fell_in, view.time_s);
  }
  if (f.extras) {
    GE_ZONE("world.extras");
    // The players wading in lava or slime part its surface (r_wade).
    wade_extras(*f.extras, fx.models, fx.has_self ? &fx.self : nullptr, view.time_s);
    shot_extras(*f.extras, fx.liquid_hits, view.time_s);  // rounds into the liquids
    burn_extras(*f.extras, fx.fires);                     // the hot marks' flames (r_decals)
    prepare_extras(d, *f.extras, f.bsp, view, o, f.staged);
  }
  {
    // The room round the eye (r_reflections_probe, under r_reflections and the modern look): its
    // six faces drawn this frame before the map, and every reader bound to it, or to none.
    const bool probe = f.has_map && o.mode == ba::Mode::v2 && o.reflections > 0 &&
                       f.picture != nullptr && f.picture->reflect_probe > 0.5;
    ba::prepare_bsp_probe(d, f.room, f.staged, probe);
    const wgpu::TextureView* cube = ba::probe_cube(f.room);
    if (f.has_map) ba::set_bsp_probe(d, f.bsp, cube);
    gr::set_beam_probe(d, f.beams, cube);
    if (f.extras) set_extras_probe(d, *f.extras, cube);
  }
  {
    GE_ZONE("world.effects");
    // The smoke lit as the room round it is: a puff (a particle that spreads) shines the light
    // where it was born, the blasts' and the flames' smoke the light where they are.
    f.lit_births.assign(fx.births.begin(), fx.births.end());
    f.lit_births.insert(f.lit_births.end(), f.burning.births.begin(), f.burning.births.end());
    // r_particles_scale: the specks (not the smoke's puffs, which grow) as large as the player
    // asks.
    const auto speck = static_cast<float>(f.picture->particle_scale);
    if (speck != 1)
      for (gr::Particle& q : f.lit_births)
        if (q.grow <= 0) q.size *= speck;
    // Quake II's gl_partscale: each speck sized by its depth in front of the eye.
    if (f.picture->q2fx.part_scale > 0) {
      const double forward[3] = {std::sin(view.heading) * std::cos(view.pitch),
                                 std::sin(view.pitch),
                                 std::cos(view.heading) * std::cos(view.pitch)};
      for (gr::Particle& q : f.lit_births) {
        if (q.grow > 0) continue;  // a puff of smoke keeps its own
        double depth = 0;
        for (int k = 0; k < 3; ++k) depth += (q.p[k] - view.eye[k]) * forward[k];
        q.size *= static_cast<float>(
            ge::classic::q2_speck_scale(f.picture->q2fx, depth / ge::brush::kUnitM));
      }
    }
    for (gr::Particle& q : f.lit_births) {
      if (q.grow <= 0 || q.kelvin != 0) continue;
      const double at[3] = {q.p[0], q.p[1], q.p[2]};
      const gr::BlastLight l = light_at(f, at);
      for (int k = 0; k < 3; ++k)
        q.tint[k] *= q.albedo * (l.lit[k] + kOpenWhites * static_cast<float>(l.sky));
      q.albedo = 0;
      q.kelvin = -1;
      q.cool_s = 0;
    }
    f.lit_puffs.assign(fx.puffs.begin(), fx.puffs.end());
    for (gr::Blast& b : f.lit_puffs) b.light = light_at(f, b.at);
    f.lit_flames.assign(fx.flames.begin(), fx.flames.end());
    for (gr::MuzzleFire& m : f.lit_flames) m.light = light_at(f, m.pose.at);
    // r_particles 0: nothing new is thrown (the specks in flight fade out as they would).
    if (f.picture->particles) gr::emit_particles(f.particles, f.lit_births);
    if (f.extras && f.picture->particles) {
      f.fire_births.clear();
      extras_births(*f.extras, view.time_s, f.fire_births);
      gr::emit_particles(f.particles, f.fire_births);
    }
    f.particles.settings.glow = static_cast<float>(look::effects_glow(lk, *f.picture));
    // Quake II's gl_partshape and gl_partstyle (-1 and 0 in another game: the engine's own).
    f.particles.settings.shape =
        f.picture->q2fx.part_shape < 0
            ? gr::ParticleShape::capsule
            : static_cast<gr::ParticleShape>(f.picture->q2fx.part_shape + 1);
    f.particles.settings.additive = f.picture->q2fx.additive_parts;
    gr::prepare_particles(d, f.particles, dt, view, f.w, f.h);
    gr::prepare_explosions(d, f.explosions, f.lit_puffs, view, f.w, f.h, f.lit_flames);
    f.beam_draws.clear();
    for (const HeldBeam& b : fx.beams) {
      if (f.beam_draws.size() >= f.beam_shapes.size()) break;
      gr::BeamShape& shape = f.beam_shapes[f.beam_draws.size()];
      if (b.laser) f.beam_looks[f.beam_draws.size()] = effects::laser_look(b.laser_m, b.laser_rgb);
      if (b.q2_trail)
        f.beam_looks[f.beam_draws.size()] =
            effects::q2_rail_trail_look(b.trail_m, b.trail_radius_m, b.trail_rgb, b.trail_fade_s);
      // Quake II's gl_beamstyle 1: a laser or the rail's core a plain solid tube, no glow.
      if ((b.laser || b.q2_trail) && f.picture->q2fx.round_beams)
        effects::round_beam(f.beam_looks[f.beam_draws.size()]);
      const gr::BeamLook* look = b.laser || b.q2_trail ? &f.beam_looks[f.beam_draws.size()]
                                 : b.coil              ? &effects::rail_coil_look()
                                 : b.rail              ? &effects::rail_look()
                                 : b.plasma            ? &effects::plasma_look()
                                 : b.across            ? &effects::prong_arc_look()
                                                       : &effects::bolt_look();
      gr::build_beam(*look, b.shot, view.time_s, shape);
      if (shape.count > 0) f.beam_draws.push_back({&shape, look, b.shot.seed});
    }
    // Wet blood on a floor mirrors the room with the faces (r_reflections, r_blood_reflect).
    const float paint_mirror = o.reflections > 0 && f.picture != nullptr
                                   ? static_cast<float>(f.picture->blood_reflect)
                                   : 0.0f;
    gr::prepare_beams(d, f.beams, f.beam_draws, fx.burns, view, gr::kHotEmberCd, paint_mirror);
    gr::prepare_haze(d, f.haze, fx.haze, view);
  }
  if (f.has_map) {
    GE_ZONE("world.models");
    const FxSwitches on = fx_switches(*f.picture);
    const InPlace in_place{.flames = o.mode == ba::Mode::v2 && f.picture->ce.flames,
                           .flares = on.flares,
                           .bubbles = on.bubbles,
                           .explosions = on.explosions,
                           .bubbles_share = f.picture->bubbles_share,
                           .power_shells = f.picture->power_shells,
                           .item_pulse = f.picture->item_pulse && !f.picture->no_glow,
                           .items_still = f.picture->items_still,
                           .light = look::model_light(*f.picture, lk),
                           .flat = !f.picture->q2fx.dot_shading,
                           .roll_hack = f.picture->q2fx.roll_hack,
                           .self = fx.has_self ? fx.self.entity : 0,
                           .shadows = f.picture->model_shadows,
                           .flash_blend = f.picture->flash_blend,
                           .full_lit_once = on.beams,
                           .soft_light = o.mode == ba::Mode::classic && f.picture->software()};
    f.models.skin_choice = {.noskins = f.picture->noskins,
                            .stock = f.picture->stock_figures,
                            .base = f.picture->base_skin,
                            .all = f.picture->all_skins,
                            .figure = f.picture->all_figures,
                            .team = f.picture->team_skin,
                            .enemy = f.picture->enemy_skin,
                            .team_top = f.picture->team_top,
                            .team_bottom = f.picture->team_bottom,
                            .enemy_top = f.picture->enemy_top,
                            .enemy_bottom = f.picture->enemy_bottom};
    f.models.fullbright = f.picture->fullbright_skins;
    // r_models_smooth: the models shaded smooth across their facets where the textures are
    // filtered.
    // v_ragdoll: the dead fall limp in the map's world, pushed by the blows (ragdolls.hpp).
    const RagdollWorld limp{.hull = fx.hull,
                            .brushes = fx.brushes,
                            .blows = fx.blows,
                            .gravity_m = kGravityUnits * ge::brush::kUnitM,
                            .movers = {}};  // prepare_models adds this frame's
    prepare_models(d, f.models, f.scene.map, drawn, view, o.brightness, o.minlight,
                   !o.crisp && f.picture->ce.smooth, in_place, lights, o.dynamic_strength,
                   &f.burning, fx.bloodied, f.picture->ce.ragdolls ? &limp : nullptr);
  }
  // Under a lava's or a slime's level the modern look draws the liquid round the eye itself.
  const bool round = f.extras && liquid_round_eye(*f.extras);
  {
    // The screen's tint toned by the player (v_contentblend and kin, v_cshiftpercent,
    // v_blend; Quake II's the rules' own), a hit's flash round the edge at
    // v_damagecshift_frac.
    look::Tints tints = look::toned_tints(*f.picture, round ? fx.screen_dry : fx.screen,
                                          fx.rules_blend, fx.blend, fx.apart, fx.damage);
    // An eye inside one of gl_flashblend's glows: the screen tinted orange, as the other tints
    // (v_blend 0 none).
    if (f.has_map && f.picture->poly_blend)
      ge::classic::flash_tint(f.models.flash_tint, tints.flat);
    gr::set_post_blend(d, f.post[p], tints.flat);
    gr::set_post_edge_blend(d, f.post[p], tints.edge, f.picture->damage_frac);
  }
  // The sharpen after the upscale (r_scale_sharpen), off at r_scale 1.
  if (const double sh = look::upscale_sharpen(*f.picture); sh != f.sharpen) {
    for (auto& post : f.post) gr::set_post_look(d, post, {.sharpen = sh});
    f.sharpen = sh;
  }
  // HDR output (set_world_hdr): the classic look under the white, the modern one up to the room.
  if (g_hdr_white != f.hdr_white || g_hdr_room != f.hdr_room) {
    gr::set_post_hdr(d, f.post[0], g_hdr_white, 1);
    gr::set_post_hdr(d, f.post[1], g_hdr_white, g_hdr_room);
    f.hdr_white = g_hdr_white, f.hdr_room = g_hdr_room;
  }
  // The local player's own arrival opens the whole view out of a flash and a warp (r_arrival).
  gr::set_post_warp(
      d, f.post[p],
      gr::arrival_warp(fx.arrival_s, fx_switches(*f.picture).arrival, fx.arrival_tint));
  // Quake II's gl_waterwarp: under a liquid the whole view ripples, 0.25 % of the screen, five
  // waves, a radian a second.
  gr::PostRipple ripple;
  if (f.picture->q2fx.water_warp && fx.screen.medium != effects::Medium::air) {
    ripple.share = 0.0025;
    ripple.phase = view.time_s;
  }
  gr::set_post_ripple(d, f.post[p], ripple);
  // Quake II's viewsize under 100: the whole view drawn smaller in the middle.
  const ViewRect vr = view_rect(f.out_w, f.out_h, f.picture->view_size);
  gr::set_post_view(d, f.post[p], {vr.x, vr.y, vr.w, vr.h}, f.out_w, f.out_h);
  prepare_players_xray(d, f, view, fx, drawn, {f.targets.depth_view, f.w, f.h, view.near_m, 0},
                       {uint32_t(vr.x), uint32_t(vr.y), uint32_t(vr.w), uint32_t(vr.h)});
  const bool weapon = f.has_held && held != nullptr && held->drawn;
  if (weapon) {
    // The engine's fire burns in place of the file's flash, and its arc across a lightning gun's
    // prongs in place of the file's.
    const FxSwitches on = fx_switches(*f.picture);
    gr::HeldDraw draw =
        held_draw(f, *held, view, on.muzzles || (held->arc && on.beams), fx.held_shown, lights);
    if (f.extras) {
      // Wading: the part of the gun under the water is seen through its surface, lit as the gun is.
      const float lit = std::clamp(std::max({draw.light.ambient[0], draw.light.ambient[1],
                                             draw.light.ambient[2], draw.light.floor}),
                                   0.0f, 1.0f);
      extras_held_liquid(*f.extras, view.eye, lit, draw.liquid);
    }
    gr::prepare_viewmodel(d, f.held, std::span<const gr::HeldDraw>(&draw, 1), view, f.w, f.h);
  } else {
    f.held_fresh = true;
  }
  wgpu::CommandBuffer c;
  {
    GE_ZONE("world.encode");
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    gr::encode_particles_sim(f.particles, f.pipelines, f.rec, e);
    gr::encode_sky_tables(f.skypass, f.pipelines, f.rec, e);
    if (f.has_map) ba::encode_bsp_probe(f.bsp, f.room, f.pipelines, f.rec, e);
    if (f.materials)
      encode_materials_portal(d, *f.materials, f.bsp, f.pipelines, f.rec, e, f.frame);
    // The world without its see-through faces: they are blended in after the models and the
    // flames (encode_extras), which would otherwise be drawn over them from behind.
    if (f.has_map) ba::encode_bsp(f.bsp, f.pipelines, f.rec, e, f.targets, f.frame, false);
    encode_models(f.models, f.pipelines, f.rec, e, f.targets, f.frame);
    if (ao) {  // over the map and its models as drawn, before the sky and what is see-through
      gr::encode_ao(f.ao, f.pipelines, f.rec, e);
      gr::encode_ao_apply(f.ao, f.pipelines, f.rec, e, f.targets.hdr_view);
    }
    // The marks (blood, scorches, a beam's burnt line) are part of the walls and floors: drawn on
    // them here, under the liquids, the particles and the smoke, which lie over them.
    if (!fx.burns.empty())
      gr::encode_beams(f.beams, f.pipelines, f.rec, e, f.targets, f.frame, gr::BeamParts::burns);
    // A 46 map's own sky is its material's, played over the frame below: no sky of the engine's
    // under it, nor its land, cloud or veil.
    const bool map_sky = f.materials && materials_own_sky(*f.materials) && !f.own_sky;
    if (!map_sky) {
      gr::encode_far_land(f.far, f.pipelines, f.rec, e, f.targets, f.frame, false);
      gr::encode_sky(f.skypass, f.pipelines, f.rec, e, f.targets, f.frame);
      // The map's cloud from the skies' medium stop up (none to fill under the pack's own sky).
      if (f.picture->ce.clouds && (f.own_sky || look::cloud_at(f.stops.skies)))
        gr::encode_clouds(f.clouds, f.pipelines, f.rec, e, f.targets, f.frame, view, f.staged);
      if (f.has_map) ba::encode_bsp_veil(f.bsp, f.pipelines, f.rec, e, f.targets);
    }
    if (f.materials)
      encode_materials_over(d, *f.materials, f.pipelines, f.rec, e, f.targets, f.frame);
    const ba::BspDraw* over = f.has_map ? &f.bsp : nullptr;
    if (f.extras)
      encode_extras(*f.extras, f.pipelines, f.rec, e, f.targets, f.frame, over);
    else if (over)
      ba::encode_bsp_over(*over, f.pipelines, f.rec, e, f.targets, f.frame);
    gr::encode_particles(f.particles, f.pipelines, f.rec, e, f.targets, f.frame);
    gr::encode_explosions(f.explosions, f.pipelines, f.rec, e, f.targets, f.frame);
    // The beams' ribbons over the smoke they shine through.
    if (!f.beam_draws.empty())
      gr::encode_beams(f.beams, f.pipelines, f.rec, e, f.targets, f.frame, gr::BeamParts::ribbons);
    // After everything the hot air is in front of: it bends the smoke and the fire behind it too.
    gr::encode_haze(f.haze, f.pipelines, f.rec, e, f.targets, f.frame);
    encode_model_sprites(f.models, f.pipelines, f.rec, e, f.targets, f.frame);
    // The world as drawn kept for the next frame's reflections, before the weapon in front of it.
    if (o.reflections > 0) gr::encode_mirror(f.mirror, f.pipelines, f.rec, e);
    if (weapon) gr::encode_viewmodel(f.held, f.pipelines, f.rec, e, f.targets, f.frame);
    if (upscale) gr::encode_taa(d, f.taa, f.pipelines, f.rec, e, f.frame);
    const int input = upscale ? f.taa.written : 0;
    gr::encode_bloom(f.bloom, f.pipelines, f.rec, e, input);
    gr::encode_post(f.post[p], f.pipelines, f.rec, e, f.frame, f.post_group[p][input], target);
    gr::encode_xray(f.xray, f.pipelines, f.rec, e, target);  // over the picture, under the 2D
    if (overlay.size() > 0) {
      f.ui.hdr_white = static_cast<float>(g_hdr_white);
      gr::prepare_ui(d, f.ui, overlay, f.out_w, f.out_h);
      gr::encode_ui(f.ui, f.pipelines, f.rec, e, target);
    }
    f.rec.end_frame(e);
    c = e.Finish();
  }
  GE_ZONE("world.submit");
  d.queue.Submit(1, &c);
  f.rec.after_submit(d);
}

bool warm_world(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view, int cubes) {
  f.warm_cubes = std::max(cubes, 0);
  draw_world(d, f, view, FxFrame{}, nullptr, 0, ge::ui::DrawList{}, {});
  f.warm_cubes = -1;
  return !f.has_map || f.bsp.shadows_waiting == 0;
}

gr::MorphBurn world_burn(const WorldDraw& f, int entity) { return burn_skin_of(f.burning, entity); }

MaterialsStats world_materials_stats(const WorldDraw& w) {
  return w.materials ? materials_stats(*w.materials) : MaterialsStats{};
}

void set_air_draws(WorldDraw& f, int n) {
  if (f.extras) set_extras_air_draws(*f.extras, n);
}

const gr::FrameStats& world_stats(const WorldDraw& f) { return f.rec.stats; }

double after_world_frame(const WorldDraw& w, gr::GpuWatch& watch,
                         shooters_edge::menu::QualityAuto& quality, double wall,
                         ge::console::Console& con, int width, int height) {
  const gr::FrameStats& drawn = w.rec.stats;
  gr::gpu_watch_frame(watch, drawn, wall, con);
  const double ms = gpu_busy_ms(drawn.passes, drawn.count);  // the drawable wait left out
  shooters_edge::menu::quality_auto_frame(con, quality, ms, width, height);
  return ms;
}

void record_span(const WorldDraw& f, PassTimes& p) {
  span_add(p, f.rec.stats.gpu_span_ms());
  for (int i = 0; i < f.rec.stats.count; i++) {
    const gr::PassStat& s = f.rec.stats.passes[size_t(i)];
    if (s.draws > 0 || s.dispatches > 0) pass_add(p, s.name, s.gpu_ms);
  }
}

}  // namespace shooters_edge::client
